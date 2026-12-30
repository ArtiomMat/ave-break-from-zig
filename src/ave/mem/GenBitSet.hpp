#pragma once

#include "BitSet.hpp"

namespace ave::mem
{
struct GenBit
{
    /** Index of the bit */
    std::uint32_t i;
    /** Generation of the bit */
    std::uint32_t g;
};

template <std::integral Block = std::size_t, typename Allocator = std::allocator<Block>>
class GenBitSet
{
  public:
    using value_type = Block;
    using allocator_type = Allocator;
    using traits = std::allocator_traits<Allocator>;

    GenBitSet() noexcept(noexcept(Allocator())) = default;

    explicit GenBitSet(const Allocator &alloc) noexcept // : m_bitset(alloc)
    {}

    std::optional<GenBit> Acquire();
    bool Release(GenBit);

  public:
  private:
    // DynamicBitSet<Block, Allocator> m_bitset;
};
} // namespace ave::mem
