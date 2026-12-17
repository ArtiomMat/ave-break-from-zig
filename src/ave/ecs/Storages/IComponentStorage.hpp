#pragma once

#include "../Entity.hpp"

namespace ave::ecs
{
/**
 * A type-erased interface for `ComponentStorage`.
 */
class IComponentStorage
{
public:
  virtual void Pop(Entity) = 0;
  virtual void Push(Entity, const void* data) = 0;
};
}  // namespace ave::ecs
