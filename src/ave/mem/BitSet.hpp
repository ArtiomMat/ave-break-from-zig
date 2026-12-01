#include <absl/container/inlined_vector.h>
#include <concepts>
#include <cstddef>
#include <iterator>
#include <memory>
#include <span>
#include <vector>

namespace ave::mem {
template <std::integral Block = std::size_t,
          typename Allocator = std::allocator<Block>>
class DynamicBitSet {
public:
  using value_type = Block;
  using allocator_type = Allocator;
  using traits = std::allocator_traits<Allocator>;

  /**
   * Allows access into multiple
   */
  template <std::size_t N> class BasicIterator;

  template <std::size_t N = 8> BasicIterator<N> begin() {
    return BasicIterator<N>(m_blocks, false);
  }
  template <std::size_t N = 8> BasicIterator<N> end() {
    return BasicIterator<N>::EndFor(m_blocks);
  }

  DynamicBitSet() noexcept(noexcept(Allocator())) = default;
  DynamicBitSet(const Allocator &alloc) noexcept : m_alloc(alloc) {}

  constexpr void Set(std::size_t index, bool value) noexcept {
    const Block mask = (1 << (index % sizeof(Block)));
    if (value) {
      m_blocks[index / (sizeof(Block) * CHAR_BIT)] |= mask;
    } else {
      m_blocks[index / (sizeof(Block) * CHAR_BIT)] &= ~mask;
    }
  }

  bool Get(std::size_t index) const noexcept {
    if (index > m_sizeInBits) {
      return false;
    }

    return 1 & (m_blocks[index / (sizeof(Block) * CHAR_BIT)] >> (index % (sizeof(Block) * CHAR_BIT)));
  }

  void Resize(std::size_t size, bool one) {
    const auto blocksSize =
        (size + (sizeof(Block) * CHAR_BIT) - 1) / (sizeof(Block) * CHAR_BIT); // div_ceil
    m_blocks.resize(blocksSize, one ? Block(~0) : Block(0));
    m_sizeInBits = size;
  }

  std::size_t Size() const noexcept { return m_sizeInBits; }

private:
  Allocator m_alloc;
  std::size_t m_sizeInBits;
  std::vector<Block, Allocator> m_blocks;
};

template <std::integral Block, typename Allocator>
template <std::size_t N>
class DynamicBitSet<Block, Allocator>::BasicIterator {
public:
  using iterator_concept = std::forward_iterator_tag;
  using value_type = std::size_t;
  using difference_type = std::ptrdiff_t;

  BasicIterator(std::span<Block> span, bool flip) noexcept
      : m_blocks(span), m_flip(flip) {}

  static BasicIterator EndFor(std::span<Block> span) {
    BasicIterator last(span, false);
    last.m_bit = span.size() * sizeof(Block);
    return last;
  }

  std::size_t operator*() const { return m_bit; }

  BasicIterator &operator++() {
    while (!ShouldStop() && SkipCurrentBlock()) {
      m_bit += sizeof(Block) * CHAR_BIT;
    }

    while (!ShouldStop() && SkipCurrentBit()) {
      ++m_bit;
    }

    // In case we overflowed put it back to the end() condition
    m_bit = std::max(m_bit, m_blocks.size() * sizeof(Block));

    return *this;
  }

  BasicIterator operator++(int) {
    auto tmp = *this;
    ++*this;
    return tmp;
  }

  bool operator!=(BasicIterator &b) const { return m_bit != b.m_bit; }

private:
  std::span<Block> m_blocks;
  std::size_t m_bit;
  bool m_flip;

  bool ShouldStop() const {
    return m_bit >= m_blocks.size() * sizeof(Block);
  }

  std::size_t CurrentBlock() const { return m_blocks[m_bit / (sizeof(Block) * CHAR_BIT)]; }

  bool CurrentBit() const { return 1 & (CurrentBlock() >> (m_bit / (sizeof(Block) * CHAR_BIT))); }

  bool SkipCurrentBlock() const {
    return m_flip ? CurrentBlock() == Block(~0) : CurrentBlock() == Block(0);
  }

  bool SkipCurrentBit() {
    return CurrentBit() ^ m_flip;
  }
};
} // namespace ave::mem
