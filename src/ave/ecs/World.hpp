#pragma once

#include "Storages/ComponentStorage.hpp"
#include "ave/core/TypeId.hpp"

#include <absl/container/flat_hash_map.h>
#include <memory>

namespace ave::ecs
{
class World
{
  public:
    World() {}

    template <typename T>
    void AddComponent(Entity entity, T &&component)
    {
        const auto typeId = core::TypeId::Of<T>();

        auto [it, inserted] = m_componentStorages.try_emplace(typeId);
        if (inserted)
            it->second = std::make_unique<ComponentStorage<T>>();

        auto* storage = static_cast<ComponentStorage<T>*>(it->second.get());
        storage->Push(entity, std::forward<T>(component));
    }

  private:
    absl::flat_hash_map<core::TypeId, std::unique_ptr<IComponentStorage>> m_componentStorages;
};
} // namespace ave::ecs
