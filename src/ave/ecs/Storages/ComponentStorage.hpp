#pragma once

#include "IComponentStorage.hpp"
#include "ave/ecs/Entity.hpp"
#include "ave/mem/BitSet.hpp"

#include <absl/container/flat_hash_map.h>
#include <algorithm>
#include <utility>
#include <vector>

namespace ave::ecs
{

template <typename T>
class ComponentStorage : public IComponentStorage
{
  public:
    ComponentStorage() = default;

    void Push(Entity entity, T &&component)
    {
        const auto slotIndex = entity.genBit.bit;

        if (m_entityBitset[slotIndex])
            m_slots[slotIndex].Destroy();

        m_slots[slotIndex].Construct(std::move(component));
        m_entityMap[slotIndex] = &m_slots[slotIndex];
        m_entityBitset.insert_resizing(slotIndex, true);
    }

    void Push(Entity entity, void *component) override
    {
        Push(entity, std::move(*static_cast<T *>(component)));
    }

    void Pop(Entity) override
    {}

    // void Pop(Entity entity)

  private:
    struct Slot
    {
        alignas(T) std::byte buffer[sizeof(T)];

        void Construct(T &&component)
        {
            std::construct_at(reinterpret_cast<T *>(buffer), std::move(component));
        }

        void Destroy()
        {
            std::destroy_at(reinterpret_cast<T *>(buffer));
        }
    };

    /**
     * A map between an entity an `Entity`'s bit index part of the slot pointer.
     */
    absl::flat_hash_map<std::size_t, Slot *> m_entityMap;
    /**
     * Each bit here corresponds to an `Entity`'s bit index part of the
     * generational bit. This allows us to intersect other component storage
     * bitsets to narrow down how many entities we need to iterate during queries.
     */
    mem::DynamicBitSet<> m_entityBitset;
    std::vector<Slot> m_slots;
};

} // namespace ave::ecs
