#include "ave/mem/Pool.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <limits>
#include <memory>
#include <memory_resource>
#include <utility>
#include <vector>

namespace ave::mem
{
namespace
{

struct Tracked
{
    inline static int live = 0;
    inline static int constructions = 0;
    inline static int destructions = 0;

    int value = 0;

    explicit Tracked(int v = 0) : value(v)
    {
        ++live;
        ++constructions;
    }

    Tracked(const Tracked &other) : value(other.value)
    {
        ++live;
        ++constructions;
    }

    Tracked(Tracked &&other) noexcept : value(other.value)
    {
        other.value = -1;
        ++live;
        ++constructions;
    }

    Tracked &operator=(const Tracked &) = default;
    Tracked &operator=(Tracked &&) noexcept = default;

    ~Tracked()
    {
        --live;
        ++destructions;
    }

    static void Reset()
    {
        live = 0;
        constructions = 0;
        destructions = 0;
    }
};

struct Pair
{
    int first;
    int second;
};

struct OverAligned
{
    alignas(64) std::uint64_t data = 0;
};

struct AllocatorStats
{
    int allocations = 0;
    int deallocations = 0;
    int live = 0;
    std::size_t allocated_elements = 0;
};

template <typename T>
class TrackingAllocator
{
  public:
    using value_type = T;

    AllocatorStats *stats = nullptr;

    TrackingAllocator() = default;

    explicit TrackingAllocator(AllocatorStats &stats) : stats(&stats)
    {}

    template <typename U>
    TrackingAllocator(const TrackingAllocator<U> &other) noexcept : stats(other.stats)
    {}

    T *allocate(std::size_t n)
    {
        ++stats->allocations;
        ++stats->live;
        stats->allocated_elements += n;
        return std::allocator<T>{}.allocate(n);
    }

    void deallocate(T *p, std::size_t n) noexcept
    {
        ++stats->deallocations;
        --stats->live;
        std::allocator<T>{}.deallocate(p, n);
    }

    template <typename U>
    bool operator==(const TrackingAllocator<U> &other) const
    {
        return stats == other.stats;
    }
};

class CountingMemoryResource : public std::pmr::memory_resource
{
  public:
    int allocations = 0;
    int deallocations = 0;
    int live = 0;

  private:
    void *do_allocate(std::size_t bytes, std::size_t alignment) override
    {
        ++allocations;
        ++live;
        return std::pmr::new_delete_resource()->allocate(bytes, alignment);
    }

    void do_deallocate(void *p, std::size_t bytes, std::size_t alignment) override
    {
        ++deallocations;
        --live;
        std::pmr::new_delete_resource()->deallocate(p, bytes, alignment);
    }

    bool do_is_equal(const std::pmr::memory_resource &other) const noexcept override
    {
        return this == &other;
    }
};

TEST(VoidPoolTest, DefaultConstructedIsEmpty)
{
    Pool<void> pool;

    EXPECT_EQ(pool.Capacity(), 0u);
    EXPECT_FALSE(pool.Get(VoidPool::Handle{0, 0}));
    EXPECT_FALSE(pool.Release(VoidPool::Handle{0, 0}));
    EXPECT_EQ(pool.Capacity(), 0u);
}

TEST(VoidPoolTest, AcquireGrowsCapacityInPowersOfTwo)
{
    Pool<void> pool;

    auto h0 = pool.Acquire();
    EXPECT_EQ(pool.Capacity(), 4u);
    EXPECT_EQ(h0.bit, 0u);
    EXPECT_EQ(h0.gen, 0u);

    auto h1 = pool.Acquire();
    auto h2 = pool.Acquire();
    auto h3 = pool.Acquire();
    EXPECT_EQ(pool.Capacity(), 4u);
    EXPECT_EQ(h1.bit, 1u);
    EXPECT_EQ(h2.bit, 2u);
    EXPECT_EQ(h3.bit, 3u);

    auto h4 = pool.Acquire();
    EXPECT_EQ(pool.Capacity(), 8u);
    EXPECT_EQ(h4.bit, 4u);

    EXPECT_TRUE(pool.Get(h0));
    EXPECT_TRUE(pool.Get(h1));
    EXPECT_TRUE(pool.Get(h2));
    EXPECT_TRUE(pool.Get(h3));
    EXPECT_TRUE(pool.Get(h4));
}

TEST(VoidPoolTest, AcquireResizeHookCalledOnlyWhenCapacityChanges)
{
    Pool<void> pool;
    std::vector<std::pair<std::size_t, std::size_t>> hookCalls;

    auto hook = [&hookCalls](std::size_t oldCapacity, std::size_t newCapacity) {
        hookCalls.emplace_back(oldCapacity, newCapacity);
    };

    for (std::uint32_t i = 0; i < 4; ++i)
    {
        auto handle = pool.Acquire(hook);
        EXPECT_EQ(handle.bit, i);
    }
    ASSERT_EQ(hookCalls.size(), 1u);
    EXPECT_EQ(hookCalls[0], std::make_pair(std::size_t(0), std::size_t(4)));

    auto fifth = pool.Acquire(hook);
    EXPECT_EQ(fifth.bit, 4u);
    ASSERT_EQ(hookCalls.size(), 2u);
    EXPECT_EQ(hookCalls[1], std::make_pair(std::size_t(4), std::size_t(8)));

    for (std::uint32_t i = 5; i < 8; ++i)
    {
        auto handle = pool.Acquire(hook);
        EXPECT_EQ(handle.bit, i);
    }
    EXPECT_EQ(hookCalls.size(), 2u);
}

TEST(VoidPoolTest, ReleaseInvalidatesHandleByGeneration)
{
    Pool<void> pool;

    auto handle = pool.Acquire();
    const auto oldGen = handle.gen;

    EXPECT_TRUE(pool.Get(handle));
    EXPECT_TRUE(pool.Release(handle));
    EXPECT_FALSE(pool.Get(handle));
    EXPECT_FALSE(pool.Release(handle));

    auto reused = pool.Acquire();
    EXPECT_EQ(reused.bit, handle.bit);
    EXPECT_EQ(reused.gen, oldGen + 1u);

    EXPECT_FALSE(pool.Get(handle));
    EXPECT_FALSE(pool.Release(handle));
    EXPECT_TRUE(pool.Get(reused));
    EXPECT_TRUE(pool.Release(reused));
}

TEST(VoidPoolTest, ReusesLowestFreeBit)
{
    Pool<void> pool;

    auto h0 = pool.Acquire();
    auto h1 = pool.Acquire();
    auto h2 = pool.Acquire();
    auto h3 = pool.Acquire();

    ASSERT_TRUE(pool.Release(h1));
    ASSERT_TRUE(pool.Release(h3));

    auto reusedFirst = pool.Acquire();
    EXPECT_EQ(reusedFirst.bit, h1.bit);
    EXPECT_EQ(reusedFirst.gen, h1.gen + 1u);

    auto reusedSecond = pool.Acquire();
    EXPECT_EQ(reusedSecond.bit, h3.bit);
    EXPECT_EQ(reusedSecond.gen, h3.gen + 1u);
    EXPECT_EQ(pool.Capacity(), 4u);

    auto grown = pool.Acquire();
    EXPECT_EQ(pool.Capacity(), 8u);
    EXPECT_EQ(grown.bit, 4u);

    EXPECT_TRUE(pool.Get(h0));
    EXPECT_TRUE(pool.Get(h2));
}

TEST(VoidPoolTest, InvalidHandlesAreRejected)
{
    Pool<void> pool;
    auto valid = pool.Acquire();

    constexpr std::uint32_t kMax = std::numeric_limits<std::uint32_t>::max();
    std::vector<VoidPool::Handle> invalidHandles{
        {valid.bit, valid.gen + 1u},
        {kMax, 0},
        {kMax, kMax},
        {static_cast<std::uint32_t>(pool.Capacity()), 0},
        {static_cast<std::uint32_t>(pool.Capacity() + 1000), 7},
    };

    for (const auto &handle : invalidHandles)
    {
        EXPECT_FALSE(pool.Get(handle));
        EXPECT_FALSE(pool.Release(handle));
    }

    // Failed releases must not disturb the existing valid slot.
    EXPECT_TRUE(pool.Get(valid));
    EXPECT_TRUE(pool.Release(valid));
}

TEST(VoidPoolTest, GenerationIncrementsAcrossManyCycles)
{
    Pool<void> pool;
    auto handle = pool.Acquire();
    const auto initialBit = handle.bit;

    for (std::uint32_t expectedGen = 1; expectedGen <= 1000; ++expectedGen)
    {
        auto stale = handle;
        ASSERT_TRUE(pool.Release(handle));
        EXPECT_FALSE(pool.Get(stale));

        handle = pool.Acquire();
        EXPECT_EQ(handle.bit, initialBit);
        EXPECT_EQ(handle.gen, expectedGen);
        EXPECT_TRUE(pool.Get(handle));
    }
}

TEST(PoolTest, DefaultConstructedIsEmpty)
{
    Pool<int> pool;

    EXPECT_EQ(pool.Capacity(), 0u);
    EXPECT_EQ(pool.Get(VoidPool::Handle{0, 0}), nullptr);
    EXPECT_FALSE(pool.Release(VoidPool::Handle{0, 0}));
}

TEST(PoolTest, AcquireForwardsArgumentsAndReleaseDestroys)
{
    Pool<Pair> pool;

    auto handle = pool.Acquire(7, 9);
    Pair *value = pool.Get(handle);
    ASSERT_NE(value, nullptr);
    EXPECT_EQ(value->first, 7);
    EXPECT_EQ(value->second, 9);

    EXPECT_TRUE(pool.Release(handle));
    EXPECT_EQ(pool.Get(handle), nullptr);
    EXPECT_FALSE(pool.Release(handle));
}

TEST(PoolTest, GrowthMoveConstructsLiveObjects)
{
    Tracked::Reset();
    {
        Pool<Tracked> pool;
        std::vector<VoidPool::Handle> handles;

        for (int i = 0; i < 4; ++i)
        {
            handles.push_back(pool.Acquire(i * 10));
        }
        EXPECT_EQ(pool.Capacity(), 4u);
        EXPECT_EQ(Tracked::live, 4);

        // Fifth acquisition forces growth to capacity 8.
        handles.push_back(pool.Acquire(40));
        EXPECT_EQ(pool.Capacity(), 8u);
        EXPECT_EQ(Tracked::live, 5);

        for (int i = 0; i < 5; ++i)
        {
            Tracked *value = pool.Get(handles[static_cast<std::size_t>(i)]);
            ASSERT_NE(value, nullptr);
            EXPECT_EQ(value->value, i * 10);
        }
    }

    EXPECT_EQ(Tracked::live, 0);
    EXPECT_EQ(Tracked::constructions, Tracked::destructions);
}

TEST(PoolTest, GrowthPreservesMoveOnlyObjects)
{
    Pool<std::unique_ptr<int>> pool;
    std::vector<VoidPool::Handle> handles;

    for (int i = 0; i < 4; ++i)
    {
        handles.push_back(pool.Acquire(std::make_unique<int>(i)));
    }

    handles.push_back(pool.Acquire(std::make_unique<int>(4)));
    EXPECT_EQ(pool.Capacity(), 8u);

    for (int i = 0; i < 5; ++i)
    {
        std::unique_ptr<int> *value = pool.Get(handles[static_cast<std::size_t>(i)]);
        ASSERT_NE(value, nullptr);
        ASSERT_NE(*value, nullptr);
        EXPECT_EQ(**value, i);
    }
}

TEST(PoolTest, DestructionDestroysOnlyLiveObjects)
{
    Tracked::Reset();
    {
        Pool<Tracked> pool;
        auto a = pool.Acquire(1);
        auto b = pool.Acquire(2);
        auto c = pool.Acquire(3);
        (void)c;

        EXPECT_EQ(Tracked::live, 3);
        ASSERT_TRUE(pool.Release(b));
        EXPECT_EQ(Tracked::live, 2);
        EXPECT_EQ(Tracked::destructions, 1);

        // Reuse b's slot; the object is live again.
        auto d = pool.Acquire(4);
        (void)d;
        EXPECT_EQ(Tracked::live, 3);
        EXPECT_EQ(Tracked::destructions, 1);

        // Release a, leave c and d live for the pool destructor.
        ASSERT_TRUE(pool.Release(a));
        EXPECT_EQ(Tracked::live, 2);
        EXPECT_EQ(Tracked::destructions, 2);
    }

    EXPECT_EQ(Tracked::live, 0);
    EXPECT_EQ(Tracked::constructions, Tracked::destructions);
}

TEST(PoolTest, StaleHandlesAreRejectedAfterReuse)
{
    Tracked::Reset();
    Pool<Tracked> pool;

    auto oldHandle = pool.Acquire(11);
    ASSERT_TRUE(pool.Release(oldHandle));
    EXPECT_EQ(Tracked::live, 0);

    auto newHandle = pool.Acquire(22);
    EXPECT_EQ(newHandle.bit, oldHandle.bit);
    EXPECT_NE(newHandle.gen, oldHandle.gen);

    EXPECT_EQ(pool.Get(oldHandle), nullptr);
    EXPECT_FALSE(pool.Release(oldHandle));
    EXPECT_EQ(Tracked::live, 1);

    Tracked *value = pool.Get(newHandle);
    ASSERT_NE(value, nullptr);
    EXPECT_EQ(value->value, 22);
}

TEST(PoolTest, InvalidHandlesAreRejectedWithoutCorruption)
{
    Tracked::Reset();
    Pool<Tracked> pool;

    auto valid = pool.Acquire(5);
    constexpr std::uint32_t kMax = std::numeric_limits<std::uint32_t>::max();

    EXPECT_EQ(pool.Get(VoidPool::Handle{kMax, 0}), nullptr);
    EXPECT_FALSE(pool.Release(VoidPool::Handle{kMax, 0}));
    EXPECT_EQ(pool.Get(VoidPool::Handle{0, valid.gen + 1u}), nullptr);
    EXPECT_FALSE(pool.Release(VoidPool::Handle{0, valid.gen + 1u}));

    ASSERT_EQ(Tracked::live, 1);
    Tracked *value = pool.Get(valid);
    ASSERT_NE(value, nullptr);
    EXPECT_EQ(value->value, 5);
}

TEST(PoolTest, OverAlignedObjectsAreProperlyAligned)
{
    Pool<OverAligned> pool;
    std::vector<VoidPool::Handle> handles;

    for (int i = 0; i < 5; ++i)
    {
        handles.push_back(pool.Acquire());
    }

    for (auto handle : handles)
    {
        OverAligned *value = pool.Get(handle);
        ASSERT_NE(value, nullptr);
        EXPECT_EQ(reinterpret_cast<std::uintptr_t>(value) % alignof(OverAligned), 0u);
    }
}

TEST(PoolTest, ReusesReleasedSlotsBeforeGrowing)
{
    Tracked::Reset();
    {
        Pool<Tracked> pool;

        auto h0 = pool.Acquire(10);
        auto h1 = pool.Acquire(20);
        auto h2 = pool.Acquire(30);
        auto h3 = pool.Acquire(40);

        ASSERT_TRUE(pool.Release(h1));
        ASSERT_TRUE(pool.Release(h3));

        auto r1 = pool.Acquire(21);
        auto r3 = pool.Acquire(41);
        EXPECT_EQ(r1.bit, h1.bit);
        EXPECT_EQ(r1.gen, h1.gen + 1u);
        EXPECT_EQ(r3.bit, h3.bit);
        EXPECT_EQ(r3.gen, h3.gen + 1u);
        EXPECT_EQ(pool.Capacity(), 4u);

        EXPECT_EQ(pool.Get(h1), nullptr);
        EXPECT_EQ(pool.Get(h3), nullptr);

        EXPECT_EQ(pool.Get(h0)->value, 10);
        EXPECT_EQ(pool.Get(h2)->value, 30);
        EXPECT_EQ(pool.Get(r1)->value, 21);
        EXPECT_EQ(pool.Get(r3)->value, 41);
    }

    EXPECT_EQ(Tracked::live, 0);
    EXPECT_EQ(Tracked::constructions, Tracked::destructions);
}

TEST(PoolTest, ManyObjectsAcrossMultipleGrowths)
{
    Tracked::Reset();
    constexpr int kCount = 100;
    {
        Pool<Tracked> pool;
        std::vector<VoidPool::Handle> handles;
        handles.reserve(kCount);

        for (int i = 0; i < kCount; ++i)
        {
            handles.push_back(pool.Acquire(i));
        }

        EXPECT_EQ(pool.Capacity(), 128u);
        EXPECT_EQ(Tracked::live, kCount);

        for (int i = 0; i < kCount; ++i)
        {
            Tracked *value = pool.Get(handles[static_cast<std::size_t>(i)]);
            ASSERT_NE(value, nullptr);
            EXPECT_EQ(value->value, i);
        }

        // Release every other slot.
        for (int i = 0; i < kCount; i += 2)
        {
            ASSERT_TRUE(pool.Release(handles[static_cast<std::size_t>(i)]));
        }
        EXPECT_EQ(Tracked::live, kCount / 2);

        // Reacquire the released slots; capacity must not grow.
        for (int i = 0; i < kCount; i += 2)
        {
            auto handle = pool.Acquire(1000 + i);
            EXPECT_EQ(handle.bit, static_cast<std::uint32_t>(i));
            EXPECT_EQ(pool.Capacity(), 128u);
        }

        for (int i = 0; i < kCount; ++i)
        {
            Tracked *value = pool.Get(handles[static_cast<std::size_t>(i)]);
            if (i % 2 == 0)
            {
                EXPECT_EQ(value, nullptr);
            }
            else
            {
                ASSERT_NE(value, nullptr);
                EXPECT_EQ(value->value, i);
            }
        }
    }

    EXPECT_EQ(Tracked::live, 0);
    EXPECT_EQ(Tracked::constructions, Tracked::destructions);
}

TEST(PoolTest, AcceptsStatefulAllocator)
{
    Tracked::Reset();
    AllocatorStats stats;
    {
        Pool<Tracked, TrackingAllocator<Tracked>> pool{TrackingAllocator<Tracked>{stats}};
        EXPECT_EQ(pool.get_allocator().stats, &stats);

        auto first = pool.Acquire(1);
        EXPECT_EQ(pool.Get(first)->value, 1);
        EXPECT_EQ(pool.Capacity(), 4u);
        EXPECT_EQ(stats.allocations, 1);
        EXPECT_EQ(stats.deallocations, 0);
        EXPECT_EQ(stats.live, 1);
        EXPECT_EQ(stats.allocated_elements, 4u);

        for (int i = 1; i < 4; ++i)
        {
            pool.Acquire(i);
        }
        EXPECT_EQ(pool.Capacity(), 4u);
        EXPECT_EQ(stats.allocations, 1);

        pool.Acquire(4);
        EXPECT_EQ(pool.Capacity(), 8u);
        EXPECT_EQ(stats.allocations, 2);
        EXPECT_EQ(stats.deallocations, 1);
        EXPECT_EQ(stats.live, 1);
        EXPECT_EQ(stats.allocated_elements, 12u);
        EXPECT_EQ(Tracked::live, 5);
    }

    EXPECT_EQ(Tracked::live, 0);
    EXPECT_EQ(stats.live, 0);
    EXPECT_EQ(stats.allocations, stats.deallocations);
}

TEST(PoolTest, AcceptsPmrAllocator)
{
    CountingMemoryResource resource;
    {
        Pool<int, std::pmr::polymorphic_allocator<int>> pool{
            std::pmr::polymorphic_allocator<int>{&resource}
        };

        for (int i = 0; i < 5; ++i)
        {
            auto handle = pool.Acquire(i);
            ASSERT_NE(pool.Get(handle), nullptr);
            EXPECT_EQ(*pool.Get(handle), i);
        }

        EXPECT_EQ(pool.Capacity(), 8u);
        EXPECT_EQ(resource.allocations, 2);
        EXPECT_EQ(resource.live, 1);
    }

    EXPECT_EQ(resource.live, 0);
    EXPECT_EQ(resource.allocations, resource.deallocations);
}

} // namespace
} // namespace ave::mem
