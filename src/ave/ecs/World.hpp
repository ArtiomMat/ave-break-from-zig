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
    World();

    void AddComponent();

private:
    absl::flat_hash_map<core::TypeId, std::unique_ptr<IComponentStorage>> m_componentStorages;
};
} // namespace ave::ecs
