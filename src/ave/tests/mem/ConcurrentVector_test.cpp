#include "ave/mem/ConcurrentVector.hpp"

#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <memory>
#include <mutex>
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

struct BlockingAllocatorState
{
    std::mutex mutex;
    std::condition_variable cv;
    int allocate_calls = 0;
    int pause_at_call = -1;
    bool reached_pause = false;
    bool release_pause = false;
    int live_allocations = 0;
};

template <typename T>
class BlockingAllocator
{
  public:
    using value_type = T;

    inline static BlockingAllocatorState *state = nullptr;

    BlockingAllocator() = default;

    template <typename U>
    BlockingAllocator(const BlockingAllocator<U> &) noexcept
    {}

    T *allocate(std::size_t n)
    {
        if (state != nullptr)
        {
            auto *s = state;
            std::unique_lock lock(s->mutex);
            const int call_index = s->allocate_calls++;
            ++s->live_allocations;
            if (call_index == s->pause_at_call)
            {
                s->reached_pause = true;
                s->cv.notify_all();
                s->cv.wait(lock, [s] { return s->release_pause; });
            }
        }
        return std::allocator<T>{}.allocate(n);
    }

    void deallocate(T *p, std::size_t n) noexcept
    {
        if (state != nullptr)
        {
            std::lock_guard lock(state->mutex);
            --state->live_allocations;
        }
        std::allocator<T>{}.deallocate(p, n);
    }
};

struct AllocatorStateScope
{
    BlockingAllocatorState *previous;

    explicit AllocatorStateScope(BlockingAllocatorState *state)
        : previous(BlockingAllocator<int>::state)
    {
        BlockingAllocator<int>::state = state;
    }

    ~AllocatorStateScope()
    {
        BlockingAllocator<int>::state = previous;
    }
};

struct PausedThreadGuard
{
    BlockingAllocatorState &state;
    std::thread &thread;
    bool joined = false;

    void ReleaseAndJoin()
    {
        if (joined)
        {
            return;
        }
        {
            std::lock_guard lock(state.mutex);
            state.release_pause = true;
        }
        state.cv.notify_all();
        if (thread.joinable())
        {
            thread.join();
        }
        joined = true;
    }

    ~PausedThreadGuard()
    {
        ReleaseAndJoin();
    }
};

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

TEST(ConcurrentVectorTest, MoveConstructorWithMoreElementsThanDirectorySize)
{
    ConcurrentVector<int> src;
    int next = 0;
    constexpr std::uint32_t kCount = 33; // just over the default kDirectorySize
    ASSERT_TRUE(src.resize(kCount, [&next]() { return next++; }).has_value());

    ConcurrentVector<int> dst(std::move(src));
    EXPECT_EQ(src.size(), 0u);
    EXPECT_EQ(dst.size(), kCount);
    if (dst.size() == kCount)
    {
        for (std::size_t i = 0; i < kCount; ++i)
        {
            EXPECT_EQ(dst[i], static_cast<int>(i));
        }
    }
}

TEST(ConcurrentVectorTest, ConcurrentResizeLoserDoesNotLeakOrCorruptState)
{
    BlockingAllocatorState state;
    AllocatorStateScope state_scope(&state);
    {
        ConcurrentVector<int, 32, BlockingAllocator<int>> vec;
        ASSERT_TRUE(vec.resize(3, [] { return 0; }).has_value());
        ASSERT_EQ(state.allocate_calls, 3);

        // Thread A wants 9, requiring blocks 3 and 4. Pause A while allocating
        // block 4, after block 3 has been installed but before A reserves.
        state.pause_at_call = 4;
        std::expected<void, std::size_t> a_result;
        std::thread a([&vec, &a_result] {
            a_result = vec.resize(9, [] { return 1; });
        });
        PausedThreadGuard a_guard{state, a};

        bool reached_pause = false;
        {
            std::unique_lock lock(state.mutex);
            reached_pause = state.cv.wait_for(
                lock, std::chrono::seconds(5), [&state] { return state.reached_pause; }
            );
        }
        if (!reached_pause)
        {
            a_guard.ReleaseAndJoin();
            ADD_FAILURE() << "Thread A never paused during block allocation";
            return;
        }

        // Thread B grows to 4, which fits in the already allocated blocks.
        const auto b_result = vec.resize(4, [] { return 2; });
        const auto size_after_b = vec.size();
        const bool has_element_3 = size_after_b > 3;
        const int element_3 = has_element_3 ? vec[3] : -1;

        a_guard.ReleaseAndJoin();

        EXPECT_TRUE(b_result.has_value());
        EXPECT_EQ(size_after_b, 4u);
        if (has_element_3)
        {
            EXPECT_EQ(element_3, 2);
        }
        EXPECT_FALSE(a_result.has_value());
        EXPECT_EQ(vec.size(), 4u);

        // The blocks installed by A must not poison later resizes or be leaked.
        auto c_result = vec.resize(5, [] { return 3; });
        EXPECT_TRUE(c_result.has_value());
        EXPECT_EQ(vec.size(), 5u);
        if (vec.size() >= 5)
        {
            EXPECT_EQ(vec[4], 3);
        }
    }
    EXPECT_EQ(state.live_allocations, 0);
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
