#pragma once

#include "IComponentStorage.hpp"
#include <vector>

namespace ave::ecs {

template <typename T> class ComponentStorage : IComponentStorage {
public:
  ComponentStorage() = default;

  void push(Entity entity, T component);

private:
  struct Slot {
    T data;
    Entity entity;
  };

  std::vector<T> components;
};

template<typename T>
void ComponentStorage<T>::push(Entity entity, T component) {
  
}

} // namespace ave::ecs
