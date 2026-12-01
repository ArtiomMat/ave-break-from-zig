#pragma once

#include "../Entity.hpp"

namespace ave::ecs {
  /**
   * A type-erased interface for `ComponentStorage`.
   */
  class IComponentStorage {
  public:
    virtual void pop(Entity) = 0;
    virtual void push(Entity, void* data) = 0;
  };

}
