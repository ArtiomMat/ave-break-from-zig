#include <print>

#include "ave/core/Log.hpp"
#include "ave/ecs/World.hpp"
#include "ave/mem/BitSet.hpp"


int main() {
  ave::core::Log().Error("Let's RAVE");

  ave::mem::DynamicBitSet x;
  x.Resize(100, true);
  x.Set(1, true);
  x.Set(11, true);
  x.Set(99, true);

  for (auto bit : x) {
    ave::core::Log().Debug("{}", bit);
  }

  return 0;
}
