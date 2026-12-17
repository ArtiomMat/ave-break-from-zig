#include "ave/core/Log.hpp"
#include "ave/mem/BitSet.hpp"
#include "ave/mem/ConcurrentVector.hpp"

#include <absl/container/inlined_vector.h>
#include <vector>
#include <vulkan/vulkan.h>

// void Test(ecs::Query<ecs::Or<int&, const long&>> )

int main()
{
  ave::core::Log().Error("Let's RAVE");

  std::vector<int> y;

  ave::mem::ConcurrentVector<int, 32> z;
  z.capacity();
  std::ignore = z.reserve(100, []() { return 1; });

  ave::mem::DynamicBitSet x;
  x.Resize(100, false);
  x.Set(1, true);
  x.Set(11, true);
  x.Set(55, true);
  x.Set(63, true);
  x.Set(64, true);
  x.Set(65, true);
  x.Set(101, true);

  for (auto bit : x) {
    ave::core::Log().Debug("{}", bit);
  }

  return 0;
}
