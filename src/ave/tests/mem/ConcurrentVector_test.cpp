#include "ave/mem/ConcurrentVector.hpp"

#include <gtest/gtest.h>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <thread>
#include <utility>
#include <vector>

namespace ave::mem
{
namespace
{

struct LifetimeTracker
{
    inline static std::atomic<int> live_count{0};
    inline static std::atomic<int> ctor_count{0};
    inline static std::atomic<int> dtor_count{0};

    int value = 0;

    static void Reset()
    {
        live_count.store(0, std::memory_order_relaxed);
        ctor_count.store(0, std::memory_order_relaxed);
        dtor_count.store(0, std::memory_order_relaxed);
    }

    explicit LifetimeTracker(int v = 0) : value(v)
    {
        live_count.fetch_add(1, std::memory_order_relaxed);
        ctor_count.fetch_add(1, std::memory_order_relaxed);
    }

    LifetimeTracker(const LifetimeTracker &other) : value(other.value)
    {
        live_count.fetch_add(1, std::memory_order_relaxed);
        ctor_count.fetch_add(1, std::memory_order_relaxed);
    }

    LifetimeTracker(LifetimeTracker &&other) noexcept : value(other.value)
    {
        other.value = -1;
        live_count.fetch_add(1, std::memory_order_relaxed);
        ctor_count.fetch_add(1, std::memory_order_relaxed);
    }

    LifetimeTracker &operator=(const LifetimeTracker &) = default;
    LifetimeTracker &operator=(LifetimeTracker &&) noexcept = default;

    ~LifetimeTracker()
    {
        live_count.fetch_sub(1, std::memory_order_relaxed);
        dtor_count.fetch_add(1, std::memory_order_relaxed);
    }
};

// Helper matching the documented retry pattern for ConcurrentVector::resize().
template <typename Vec, typename F>
void ResizeUntilAtLeast(Vec &vec, std::uint32_t target, F &&factory)
{
    while (vec.size() < target)
    {
        auto res = vec.resize(target, factory);
        if (res.has_value())
        {
            break;
        }
        std::this_thread::yield();
    }
}

TEST(ConcurrentVectorTest, DefaultConstructedIsEmpty)
{
    ConcurrentVector<int> vec;
    EXPECT_EQ(vec.size(), 0u);
}

TEST(ConcurrentVectorTest, ResizeWithDefaultFactory)
{
    ConcurrentVector<int> vec;

    auto res = vec.resize(10, []() { return 0; });
    ASSERT_TRUE(res.has_value());
    EXPECT_EQ(vec.size(), 10u);

    for (std::size_t i = 0; i < 10; ++i)
    {
        EXPECT_EQ(vec[i], 0);
    }
}

TEST(ConcurrentVectorTest, ResizeWithCustomFactory)
{
    ConcurrentVector<int> vec;
    int next = 100;

    auto res = vec.resize(5, [&next]() { return next++; });
    ASSERT_TRUE(res.has_value());
    EXPECT_EQ(vec.size(), 5u);

    for (std::size_t i = 0; i < 5; ++i)
    {
        EXPECT_EQ(vec[i], 100 + static_cast<int>(i));
    }
}

TEST(ConcurrentVectorTest, ResizeSmallerOrEqualIsNoOp)
{
    ConcurrentVector<int> vec;
    ASSERT_TRUE(vec.resize(8, []() { return 42; }).has_value());
    EXPECT_EQ(vec.size(), 8u);

    int calls = 0;
    auto factory = [&calls]()
    {
        ++calls;
        return 99;
    };

    ASSERT_TRUE(vec.resize(8, factory).has_value());
    ASSERT_TRUE(vec.resize(3, factory).has_value());
    ASSERT_TRUE(vec.resize(0, factory).has_value());

    EXPECT_EQ(vec.size(), 8u);
    EXPECT_EQ(calls, 0);
    for (std::size_t i = 0; i < 8; ++i)
    {
        EXPECT_EQ(vec[i], 42);
    }
}

TEST(ConcurrentVectorTest, PointerStabilityAcrossResizes)
{
    ConcurrentVector<int> vec;
    ASSERT_TRUE(vec.resize(1, []() { return 7; }).has_value());
    int *first_ptr = &vec[0];

    ASSERT_TRUE(vec.resize(4, []() { return 11; }).has_value());
    int *fourth_ptr = &vec[3];

    ASSERT_TRUE(vec.resize(64, []() { return 13; }).has_value());
    ASSERT_TRUE(vec.resize(1024, []() { return 17; }).has_value());

    EXPECT_EQ(&vec[0], first_ptr);
    EXPECT_EQ(*first_ptr, 7);
    EXPECT_EQ(&vec[3], fourth_ptr);
    EXPECT_EQ(*fourth_ptr, 11);
}

TEST(ConcurrentVectorTest, NonTrivialDestruction)
{
    LifetimeTracker::Reset();
    {
        ConcurrentVector<LifetimeTracker> vec;
        int next = 1;
        ASSERT_TRUE(vec.resize(12, [&next]() { return LifetimeTracker{next++}; }).has_value());
        EXPECT_EQ(vec.size(), 12u);
        EXPECT_EQ(LifetimeTracker::live_count.load(), 12);
    }
    EXPECT_EQ(LifetimeTracker::live_count.load(), 0);
    EXPECT_EQ(LifetimeTracker::ctor_count.load(), LifetimeTracker::dtor_count.load());
}

TEST(ConcurrentVectorTest, MoveConstructorTransfersOwnership)
{
    ConcurrentVector<int> src;
    int next = 0;
    ASSERT_TRUE(src.resize(16, [&next]() { return next++; }).has_value());
    int *elem_ptr = &src[5];

    ConcurrentVector<int> dst(std::move(src));
    EXPECT_EQ(src.size(), 0u);
    EXPECT_EQ(dst.size(), 16u);
    EXPECT_EQ(&dst[5], elem_ptr);
    for (std::size_t i = 0; i < 16; ++i)
    {
        EXPECT_EQ(dst[i], static_cast<int>(i));
    }
}

TEST(ConcurrentVectorTest, ConcurrentResizeStressTest)
{
    constexpr int kNumThreads = 8;
    constexpr std::uint32_t kMaxSize = 512;

    ConcurrentVector<std::atomic<int>> vec;
    std::vector<std::thread> threads;
    threads.reserve(kNumThreads);

    for (int t = 0; t < kNumThreads; ++t)
    {
        threads.emplace_back([&vec, t]() {
            const std::uint32_t target =
                static_cast<std::uint32_t>((t + 1) * (kMaxSize / kNumThreads));

            ResizeUntilAtLeast(vec, target, []() { return std::atomic<int>{0}; });

            // Also push all the way to kMaxSize with contention.
            ResizeUntilAtLeast(vec, kMaxSize, []() { return std::atomic<int>{0}; });

            for (std::uint32_t i = 0; i < target; ++i)
            {
                vec[i].fetch_add(1, std::memory_order_relaxed);
            }
        });
    }

    for (auto &th : threads)
    {
        th.join();
    }

    EXPECT_EQ(vec.size(), kMaxSize);
}

} // namespace
} // namespace ave::mem
