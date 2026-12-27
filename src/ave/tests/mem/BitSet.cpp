#include <ave/mem/BitSet.hpp>
#include <cstddef>
#include <cstdint>
#include <gtest/gtest.h>
#include <vector>

namespace ave::mem
{
namespace
{
template <typename Set> std::vector<std::size_t> Collect(Set &set)
{
    std::vector<std::size_t> bits;
    for (std::size_t bit : set)
    {
        bits.push_back(bit);
    }
    return bits;
}

using Indices = std::vector<std::size_t>;
} // namespace

// ---------------------------------------------------------------------------
// Non-typed tests (default Block = std::size_t)
// ---------------------------------------------------------------------------

TEST(mem_DynamicBitSet, DefaultConstructedIsEmpty)
{
    DynamicBitSet<> set{}; // `{}` zero-initializes m_sizeInBits

    EXPECT_EQ(set.Size(), 0u);
    EXPECT_FALSE(set.Get(0));
    EXPECT_FALSE(set.Get(12345));
    EXPECT_TRUE(Collect(set).empty());
}

TEST(mem_DynamicBitSet, ResizeSetsExactSizeAndZeroFills)
{
    DynamicBitSet<> set{};

    set.Resize(10, false);
    EXPECT_EQ(set.Size(), 10u);
    for (std::size_t i = 0; i < 10; ++i)
    {
        EXPECT_FALSE(set.Get(i)) << "bit " << i;
    }
    EXPECT_TRUE(Collect(set).empty());
}

TEST(mem_DynamicBitSet, ResizeWithOneFillsEveryBitInRange)
{
    DynamicBitSet<> set{};

    set.Resize(70, true); // crosses a 64-bit block boundary
    EXPECT_EQ(set.Size(), 70u);
    for (std::size_t i = 0; i < 70; ++i)
    {
        EXPECT_TRUE(set.Get(i)) << "bit " << i;
    }

    // Padding bits of the last block must not leak into iteration.
    const auto bits = Collect(set);
    ASSERT_EQ(bits.size(), 70u);
    for (std::size_t i = 0; i < bits.size(); ++i)
    {
        EXPECT_EQ(bits[i], i);
    }
}

TEST(mem_DynamicBitSet, SetAndClearWithinBounds)
{
    DynamicBitSet<> set{};
    set.Resize(100, false);

    for (std::size_t i : {0u, 1u, 63u, 64u, 65u, 99u})
    {
        set.Set(i, true);
    }
    EXPECT_EQ(Collect(set), (Indices{0, 1, 63, 64, 65, 99}));

    // Setting an already-set bit is idempotent.
    set.Set(63, true);
    EXPECT_TRUE(set.Get(63));

    // Clearing leaves neighbours alone.
    set.Set(64, false);
    EXPECT_FALSE(set.Get(64));
    EXPECT_TRUE(set.Get(63));
    EXPECT_TRUE(set.Get(65));

    // Clearing an already-clear bit is idempotent.
    set.Set(64, false);
    EXPECT_FALSE(set.Get(64));

    EXPECT_EQ(Collect(set), (Indices{0, 1, 63, 65, 99}));
    EXPECT_EQ(set.Size(), 100u); // Set never changes the size
}

TEST(mem_DynamicBitSet, ResizeAndSetTrueGrowsToExactlyIndexPlusOne)
{
    DynamicBitSet<> set{};

    set.ResizeAndSet(0, true);
    EXPECT_EQ(set.Size(), 1u);

    set.ResizeAndSet(63, true);
    EXPECT_EQ(set.Size(), 64u);

    set.ResizeAndSet(64, true);
    EXPECT_EQ(set.Size(), 65u);

    set.ResizeAndSet(200, true);
    EXPECT_EQ(set.Size(), 201u);

    EXPECT_EQ(Collect(set), (Indices{0, 63, 64, 200}));
}

TEST(mem_DynamicBitSet, ResizeAndSetTrueInBoundsDoesNotChangeSize)
{
    DynamicBitSet<> set{};
    set.Resize(50, false);

    set.ResizeAndSet(10, true);
    EXPECT_EQ(set.Size(), 50u);
    EXPECT_TRUE(set.Get(10));
}

TEST(mem_DynamicBitSet, ResizeAndSetFalseOutOfBoundsIsNoOp)
{
    DynamicBitSet<> set{};

    set.ResizeAndSet(500, false);
    EXPECT_EQ(set.Size(), 0u);

    set.ResizeAndSet(5, true);
    ASSERT_EQ(set.Size(), 6u);

    set.ResizeAndSet(500, false);
    EXPECT_EQ(set.Size(), 6u);
    EXPECT_EQ(Collect(set), (Indices{5}));
}

TEST(mem_DynamicBitSet, ResizeAndSetFalseInBoundsClearsBit)
{
    DynamicBitSet<> set{};
    set.ResizeAndSet(20, true);

    set.ResizeAndSet(20, false);
    EXPECT_FALSE(set.Get(20));
    EXPECT_EQ(set.Size(), 21u);
    EXPECT_TRUE(Collect(set).empty());
}

TEST(mem_DynamicBitSet, GetFarOutOfBoundsIsFalse)
{
    DynamicBitSet<> set{};
    set.Resize(8, true);

    EXPECT_FALSE(set.Get(1000));
    EXPECT_FALSE(set.Get(std::size_t(-1)));
}

TEST(mem_DynamicBitSet, GrowingPreservesExistingBitsAndFillsNewBlocks)
{
    DynamicBitSet<std::uint8_t> set{};
    set.Resize(8, false);
    set.Set(2, true);

    set.Resize(24, true); // two brand-new blocks filled with ones
    EXPECT_EQ(set.Size(), 24u);

    EXPECT_TRUE(set.Get(2));
    EXPECT_FALSE(set.Get(0));
    EXPECT_FALSE(set.Get(7));
    for (std::size_t i = 8; i < 24; ++i)
    {
        EXPECT_TRUE(set.Get(i)) << "bit " << i;
    }
}

TEST(mem_DynamicBitSet, DereferenceAndPostIncrement)
{
    DynamicBitSet<> set{};
    set.ResizeAndSet(7, true);
    set.ResizeAndSet(90, true);

    auto it = set.begin();
    EXPECT_EQ(*it, 7u);

    auto old = it++;
    EXPECT_EQ(*old, 7u);
    EXPECT_EQ(*it, 90u);

    ++it;
    EXPECT_FALSE(it != set.end());
}

TEST(mem_DynamicBitSet, SparseBitsSkipEmptyBlocks)
{
    DynamicBitSet<> set{};
    set.ResizeAndSet(1, true);
    set.ResizeAndSet(10'000, true); // ~155 empty blocks in between
    set.ResizeAndSet(10'001, true);

    EXPECT_EQ(set.Size(), 10'002u);
    EXPECT_EQ(Collect(set), (Indices{1, 10'000, 10'001}));
}

TEST(mem_DynamicBitSet, IterationOverFullBlocksYieldsEveryIndex)
{
    DynamicBitSet<> set{};
    set.Resize(192, true); // exactly three full 64-bit blocks

    const auto bits = Collect(set);
    ASSERT_EQ(bits.size(), 192u);
    for (std::size_t i = 0; i < bits.size(); ++i)
    {
        EXPECT_EQ(bits[i], i);
    }
}

// ---------------------------------------------------------------------------
// Typed tests: behaviour must be identical regardless of block width
// ---------------------------------------------------------------------------

template <typename T> class mem_DynamicBitSetTyped : public ::testing::Test
{
};

using BlockTypes = ::testing::Types<std::uint8_t, std::uint16_t, std::uint32_t, std::uint64_t>;
TYPED_TEST_SUITE(mem_DynamicBitSetTyped, BlockTypes);

TYPED_TEST(mem_DynamicBitSetTyped, EverySingleBitRoundTrips)
{
    constexpr std::size_t kBits = sizeof(TypeParam) * 8;
    constexpr std::size_t kTotal = 3 * kBits + 5;

    for (std::size_t i = 0; i < kTotal; ++i)
    {
        DynamicBitSet<TypeParam> set{};
        set.ResizeAndSet(i, true);

        ASSERT_EQ(set.Size(), i + 1) << "index " << i;
        ASSERT_TRUE(set.Get(i)) << "index " << i;
        ASSERT_EQ(Collect(set), (Indices{i})) << "index " << i;
    }
}

TYPED_TEST(mem_DynamicBitSetTyped, BitsAroundBlockBoundaries)
{
    constexpr std::size_t kBits = sizeof(TypeParam) * 8;

    DynamicBitSet<TypeParam> set{};
    const Indices expected{0, kBits - 1, kBits, kBits + 1, 3 * kBits - 1, 5 * kBits + 2};
    for (std::size_t i : expected)
    {
        set.ResizeAndSet(i, true);
    }

    EXPECT_EQ(set.Size(), 5 * kBits + 3);
    EXPECT_EQ(Collect(set), expected);

    for (std::size_t i = 0; i < set.Size(); ++i)
    {
        const bool shouldBeSet = std::find(expected.begin(), expected.end(), i) != expected.end();
        EXPECT_EQ(set.Get(i), shouldBeSet) << "bit " << i;
    }
}

TYPED_TEST(mem_DynamicBitSetTyped, AllOnesWithPartialLastBlockIteratesOnlyInRange)
{
    constexpr std::size_t kBits = sizeof(TypeParam) * 8;
    constexpr std::size_t kTotal = 2 * kBits + 3;

    DynamicBitSet<TypeParam> set{};
    set.Resize(kTotal, true);

    const auto bits = Collect(set);
    ASSERT_EQ(bits.size(), kTotal);
    for (std::size_t i = 0; i < kTotal; ++i)
    {
        EXPECT_EQ(bits[i], i);
    }
}

TYPED_TEST(mem_DynamicBitSetTyped, ClearingEverythingLeavesEmptyIteration)
{
    constexpr std::size_t kBits = sizeof(TypeParam) * 8;

    DynamicBitSet<TypeParam> set{};
    set.Resize(4 * kBits, false);
    for (std::size_t i = 0; i < set.Size(); i += 3)
    {
        set.Set(i, true);
    }
    for (std::size_t i = 0; i < set.Size(); ++i)
    {
        set.Set(i, false);
    }

    EXPECT_TRUE(Collect(set).empty());
}
} // namespace ave::mem
