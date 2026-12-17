#pragma once

#include "Common.hpp"

#include <atomic>
#include <concepts>
#include <cstddef>
#include <expected>
#include <memory>
#include <utility>

namespace ave::mem
{
/**
 * Thread safe, lock-free subset of `std::vector`.
 *
 * Guarantees pointer stability as long as it remains alive.
 * Elements are only as thread safe as `T` and your practices allow.
 */
template <typename T, std::size_t kDirectorySize, typename Allocator = std::allocator<T>>
class ConcurrentVector
{
  static_assert(kDirectorySize <= 32, "You don't need more than ~4GB");

public:
  ConcurrentVector()
    : m_blocks(nullptr)
    , m_sizeAndCapacity(0)
  {
  }

  ~ConcurrentVector()
  {
  }

  // TODO: Add cloning
  ConcurrentVector(const ConcurrentVector&) = delete;
  ConcurrentVector& operator=(const ConcurrentVector&) = delete;

  ConcurrentVector(ConcurrentVector&& other)
    : m_allocator(std::move(other.m_allocator))
    , m_blocks(std::exchange(other.m_blocks, nullptr))
    , m_sizeAndCapacity(other.m_sizeAndCapacity.exchange(0, std::memory_order::seq_cst))
  {
  }

  std::size_t capacity() const
  {
    return CapacityFor(size());
  }

  std::size_t size() const
  {
    return m_sizeAndCapacity.load(std::memory_order::acquire);
  }

  /**
   * Reserves at least `newSize`.
   *
   * `newSize` of less than or equal to current `size()` is a no-op.
   *
   * If this thread fails(another thread already called reserve) then
   * a capacity is returned that is *smaller or equal* to the winning
   * thread's. Sometimes we can't know for sure.
   * A pattern for ensuring at least `newSize` is reserved is to loop
   * `reserve()` until it succeeds.
   *
   * Contention on this can lead to degraded performance on losing threads.
   */
  template <typename F>
  constexpr std::expected<void, std::size_t> reserve(std::size_t newCapacity, F&& f)
    requires std::same_as<std::invoke_result_t<F>, T>
  {
    const auto oldCapacity = capacity();
    if (newCapacity <= oldCapacity) {
      return {};
    }

    const auto newBlocksNum = BlocksNeededFor(newCapacity);
    const auto oldBlocksNum = BlocksNeededFor(oldCapacity);

    for (std::size_t bi = oldBlocksNum; bi < newBlocksNum; ++bi) {
      const std::size_t blockSize = BlockSize(bi);
      T* block = m_allocator.allocate(blockSize);
      const bool success = m_blocks[bi].compare_exchange_strong(
        block, nullptr, std::memory_order_acq_rel, std::memory_order_acquire
      );

      if (!success) {
        m_allocator.deallocate(block, blockSize);

        // If the current capacity happens to be oldSize then the winning thread
        // still didn't finish, we know for sure though that it already
        // allocated oldSize + blockSize. Otherwise, the thread has finished
        // already while we were busy allocating, so just return that.
        auto winnerCapacity = capacity();
        winnerCapacity = winnerCapacity == oldCapacity ? oldCapacity + blockSize : winnerCapacity;

        if (winnerCapacity >= newCapacity)
          return {};  // Winner satisfied our needs for sure
        else
          return std::unexpected(winnerCapacity);
      }
    }

    std::atomic_thread_fence(std::memory_order_release);

    return {};
  }

private:
  /**
   * Returns how much capacity we need for `n` elements.
   */
  static constexpr std::size_t CapacityFor(std::size_t n)
  {
    if (n == 0)
      return 0;
    return BlockIndexFor(n - 1);
  }

  /**
   * Returns index of the block in which `i` resides.s
   */
  static constexpr std::size_t BlockIndexFor(std::size_t i)
  {
    return (kBitSize<T> - 1) - std::countl_zero(i);
  }

  static constexpr std::size_t BlocksNeededFor(std::size_t n)
  {
    if (n == 0)
      return 0;
    return BlockIndexFor(n - 1);
  }

  static constexpr std::size_t BlockSize(std::size_t blockIndex)
  {
    return 1 << blockIndex;
  }

  std::atomic<T*> m_blocks[kDirectorySize];
  std::atomic_size_t m_sizeAndCapacity;
  Allocator m_allocator;
};
}  // namespace ave::mem
