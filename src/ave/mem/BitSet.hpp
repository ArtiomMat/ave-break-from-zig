#pragma once

#include "Common.hpp"

#include <concepts>
#include <cstddef>
#include <iterator>
#include <memory>
#include <span>
#include <vector>

namespace ave::mem
{
template <std::integral Block = std::size_t, typename Allocator = std::allocator<Block>>
class DynamicBitSet
{
  public:
    using value_type = Block;
    using allocator_type = Allocator;
    using traits = std::allocator_traits<Allocator>;

    /**
     * Allows access into multiple
     */
    template <std::size_t N>
    class BasicIterator;

    template <std::size_t N = 8>
    BasicIterator<N> begin() const
    {
        return BasicIterator<N>(m_blocks, false);
    }

    template <std::size_t N = 8>
    BasicIterator<N> end() const
    {
        return BasicIterator<N>::EndFor(m_sizeInBits);
    }

    DynamicBitSet() noexcept(noexcept(Allocator())) : m_sizeInBits(0), m_blocks()
    {}

    explicit DynamicBitSet(const Allocator &alloc) noexcept : m_sizeInBits(0), m_blocks(alloc)
    {}

    /**
     * Does not do bounds checking.
     *
     * For a safer alternative prefer `ResizeAndSet()`.
     */
    constexpr void insert(std::size_t index, bool value) noexcept
    {
        const Block mask = (Block(1) << (index % kBitSize<Block>));
        if (value)
        {
            m_blocks[index / kBitSize<Block>] |= mask;
        }
        else
        {
            m_blocks[index / kBitSize<Block>] &= ~mask;
        }
    }

    /**
     * If `index` is `true` we check bounds and resize exactly to `index+1`
     * if necessary. The padding bits are set to `false`.
     *
     * If `index` is `false` then out of bounds is a no-op(intended).
     */
    constexpr void insert_resizing(std::size_t index, bool value) noexcept
    {
        if (size() <= index)
        {
            if (value)
                resize(index + 1, false); // Resize so it fits.
            else
                return; // No-op.
        }

        insert(index, value);
    }

    bool contains(std::size_t index) const noexcept
    {
        if (index >= m_sizeInBits)
        {
            return false;
        }

        return Block(1) & (m_blocks[index / kBitSize<Block>] >> (index % kBitSize<Block>));
    }

    /**
     * Returns the state of the bit.
     * If the bit is out of bounds always returns `false`.
     */
    bool operator[](std::size_t index) const noexcept
    {
        return contains(index);
    }

    void resize(std::size_t size, bool one)
    {
        const auto blocksSize = (size + kBitSize<Block> - 1) / kBitSize<Block>; // div_ceil
        m_blocks.resize(blocksSize, one ? Block(~0) : Block(0));
        m_sizeInBits = size;
    }

    std::size_t size() const noexcept
    {
        return m_sizeInBits;
    }

  private:
    std::size_t m_sizeInBits;
    std::vector<Block, Allocator> m_blocks;
};

template <std::integral Block, typename Allocator>
template <std::size_t N>
class DynamicBitSet<Block, Allocator>::BasicIterator
{
  public:
    using iterator_concept = std::forward_iterator_tag;
    using value_type = std::size_t;
    using difference_type = std::ptrdiff_t;

    BasicIterator(std::span<const Block> span, bool flip) noexcept
        : m_blocks(span), m_bit(0), m_flip(flip)
    {
        FindBit<false>();
    }

    static BasicIterator EndFor(std::size_t bits)
    {
        BasicIterator last({}, false);
        last.m_bit = bits;
        return last;
    }

    std::size_t operator*() const
    {
        return m_bit;
    }

    BasicIterator &operator++()
    {
        FindBit<true>();
        return *this;
    }

    BasicIterator operator++(int)
    {
        auto tmp = *this;
        ++*this;
        return tmp;
    }

    bool operator!=(const BasicIterator &b) const
    {
        return m_bit < b.m_bit;
    }

  private:
    std::span<const Block> m_blocks;
    std::size_t m_bit;
    bool m_flip;

    template <bool kIncrementBeforeStarting>
    void FindBit()
    {
        if (kIncrementBeforeStarting)
            ++m_bit;

        while (!ShouldStop() && SkipCurrentBit())
        {
            m_bit += 1;

            while (!ShouldStop() && OnStartOfBlock() && SkipCurrentBlock())
            {
                m_bit += kBitSize<Block>;
            }
        }

        // In case we overflowed put it back to the end() condition
        m_bit = std::min(m_bit, m_blocks.size() * kBitSize<Block>);
    }

    bool ShouldStop() const
    {
        return m_bit >= m_blocks.size() * kBitSize<Block>;
    }

    bool CurrentBit() const
    {
        return 1 & (CurrentBlock() >> (m_bit % kBitSize<Block>));
    }

    std::size_t CurrentBlock() const
    {
        return m_blocks[m_bit / kBitSize<Block>];
    }

    bool SkipCurrentBit()
    {
        return m_flip ? CurrentBit() : !CurrentBit();
    }

    bool SkipCurrentBlock() const
    {
        return m_flip ? CurrentBlock() == Block(~0) : CurrentBlock() == Block(0);
    }

    bool OnStartOfBlock()
    {
        return m_bit % kBitSize<Block> == 0;
    }
};
} // namespace ave::mem
