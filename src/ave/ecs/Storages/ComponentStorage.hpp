#pragma once

#include "IComponentStorage.hpp"
#include "ave/core/IObject.hpp"
#include "ave/ecs/Entity.hpp"
#include "ave/mem/BitSet.hpp"

#include <absl/container/flat_hash_map.h>
#include <algorithm>
#include <utility>
#include <vector>

namespace ave::ecs
{

template <typename T>
class ComponentStorage : public IComponentStorage, public core::IObject
{
public:
  ComponentStorage() = default;

  void Push(Entity entity, T&& component);
  void Push(Entity entity, const void* component) override;

  // void Pop(Entity entity)

private:
  struct Slot
  {
    alignas(T) std::byte buffer[sizeof(T)];

    void Set(T&& component)
    {
      std::copy(buffer, component);
    }

    void Destruct()
    {
      T::~T(buffer);
    }
  };

  /**
   * A map between an entity an `Entity`'s bit index part of the slot pointer.
   */
  absl::flat_hash_map<std::size_t, Slot*> m_entityMap;
  /**
   * Each bit here corresponds to an `Entity`'s bit index part of the
   * generational bit. This allows us to intersect other component storage
   * bitsets to narrow down how many entities we need to iterate during queries.
   */
  mem::DynamicBitSet<> m_entityBitset;
  std::vector<Slot> m_slots;
};

template <typename T>
void ComponentStorage<T>::Push(Entity entity, T&& component)
{
  if (m_entityBitset.Get(entity.genBit.i)) {
    m_slots[entity.genBit.i].Destruct();
  }

  m_slots.push_back(std::forward(component));
  m_entityMap.insert(entity.genBit.i, &m_slots.back());
  m_entityBitset.ResizeAndSet(entity.genBit.i, true);
}

}  // namespace ave::ecs
