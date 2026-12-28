#include "ave/core/ControlFlow.hpp"
#include "ave/core/Log.hpp"
#include "ave/mem/BitSet.hpp"
// #include "ave/mem/ConcurrentVector.hpp"

#include "ave/hawk/Gpu.hpp"

#include "ave/mem/AtomicTuple.hpp"

#include <absl/container/inlined_vector.h>
#include <cstddef>
#include <vector>
#include <vulkan/vulkan.h>

// void Test(ecs::Query<ecs::Or<int&, const long&>> )

int main()
{
    ave::core::Log().Error("Let's RAVE");

    // AVE_ASSERT(0, "Fuck");

    std::vector<int> c;

    ave::mem::DynamicBitSet b;
    b.Resize(100, false);
    b.Set(1, true);
    b.Set(11, true);
    b.Set(55, true);
    b.Set(63, true);
    b.Set(64, true);
    b.Set(65, true);
    b.Set(101, true);

    ave::mem::AtomicTuple<std::int32_t, std::int32_t> a(std::int32_t{-1}, std::int32_t{5});
    auto [x, y] = a.load();
    AVE_ASSERT_EQ(x, -1, "Help me");
    AVE_ASSERT_EQ(y, 5, "Help me");

    auto [one, two] = std::tuple{1, 2};
    if (!a.compare_exchange_strong(one, two, 1, 2)) {
        ave::core::Log().Debug("{} {}", one, two);
    }

    for (auto bit : b)
    {
        ave::core::Log().Debug("{}", bit);
    }

    return 0;
}
