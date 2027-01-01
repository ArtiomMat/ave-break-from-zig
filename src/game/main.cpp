#include "ave/core/ControlFlow.hpp"
#include "ave/core/Log.hpp"
#include "ave/ecs/World.hpp"
#include "ave/mem/BitSet.hpp"
// #include "ave/mem/ConcurrentVector.hpp"

#include "ave/hawk/Gpu.hpp"

#include "ave/mem/AtomicTuple.hpp"
#include "ave/mem/ConcurrentVector.hpp"
#include "ave/mem/Pool.hpp"

#include <absl/container/inlined_vector.h>
#include <cstddef>
#include <cstdint>
#include <vector>
#include <vulkan/vulkan.h>

// void Test(ecs::Query<ecs::Or<int&, const long&>> )

using Log = ave::core::ScopedLog<"game">;

int main()
{
    Log().Error("Let's RAVE");

    // AVE_ASSERT(0);
    ave::mem::Pool<std::string> pool;
    const std::string text(100, 'x'); // long enough to defeat SSO

    const auto first = pool.Acquire(text);
    for (std::size_t live = 1; live < pool.Capacity(); ++live)
        pool.Acquire(text);

    const auto copy = pool.Acquire(std::string(100, 'x'));
    AVE_ASSERT(*pool.Get(copy) == text);

    // ave::ecs::World world;
    // world.AddComponent(ave::ecs::Entity{}, 123);

    std::vector<int> c;

    ave::mem::DynamicBitSet<> b;
    b.resize(100, false);
    b.insert(1, true);
    b.insert(11, true);
    b.insert(55, true);
    b.insert(63, true);
    b.insert(64, true);
    b.insert(65, true);
    b.insert(101, true);

    ave::mem::AtomicTuple<std::int32_t, std::int32_t> a(std::int32_t{-1}, std::int32_t{5});
    auto [x, y] = a.load();
    AVE_ASSERT_EQ(x, -1, "Help me");
    AVE_ASSERT_EQ(y, 5, "Help me");

    auto [one, two] = std::tuple{1, 2};
    if (!a.compare_exchange_strong(one, two, 1, 2))
    {
        Log().Debug("{} {}", one, two);
    }

    ave::mem::ConcurrentVector<uint8_t> myVec;
    uint8_t index = 0;
    const auto result = myVec.resize(100, [&] {
        index++;
        return static_cast<uint8_t>(index);
    });
    AVE_ASSERT(result.has_value());

    // for (auto bit : b)
    // {
    //     Log().Debug("{}", bit);
    // }

    return 0;
}
