#pragma once

#include "ave/core/ControlFlow.hpp"
#include "ave/mem/AtomicTuple.hpp"

#include <atomic>
#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <memory>
#include <type_traits>
#include <utility>

namespace ave::mem
{
/**
 * Thread safe, lock-free subset of `std::vector`.
 *
 * Guarantees pointer stability as long as it remains alive.
 * Elements are only as thread safe as `T` and your practices allow.
 */
template <typename T, std::size_t kDirectorySize = 32, typename Allocator = std::allocator<T>>
    requires(kDirectorySize <= 32)
class ConcurrentVector
{
  public:
    using value_type = T;
    using size_type = std::size_t;
    using difference_type = std::ptrdiff_t;
    using allocator_type = Allocator;

    ConcurrentVector() : m_blocks(nullptr), m_sizeAndReserve(0, 0)
    {}

    ~ConcurrentVector()
    {
        const auto size = this->size();
        if constexpr (!std::is_trivially_destructible_v<value_type>)
        {
            for (size_type i = 0; i < size; ++i)
            {
                const auto block_i = BlockIndexFor(i);
                const auto relative_i = RelativeIndex(i);
                auto *block = m_blocks[block_i].load(std::memory_order_relaxed);
                std::destroy_at(&block[relative_i]);
            }
        }

        for (size_type bi = 0; bi < BlocksNeededFor(size); ++bi)
        {
            const auto block_size = BlockSize(bi);
            m_allocator.deallocate(m_blocks[bi].load(std::memory_order_relaxed), block_size);
        }
    }

    // TODO: Add cloning
    ConcurrentVector(const ConcurrentVector &) = delete;
    ConcurrentVector &operator=(const ConcurrentVector &) = delete;

    ConcurrentVector(ConcurrentVector &&other)
        : m_sizeAndReserve(other.m_sizeAndReserve.exchange(0, 0, std::memory_order::seq_cst)),
          m_allocator(std::move(other.m_allocator))
    {
        auto [size, reserved] = m_sizeAndReserve.load(std::memory_order_relaxed);

        for (size_type i = 0; i < size; ++i)
            m_blocks[i].store(other.m_blocks[i].exchange(nullptr));
    }

    size_type capacity() const
    {
        return CapacityFor(size());
    }

    size_type size() const
    {
        return std::get<0>(m_sizeAndReserve.load(std::memory_order::acquire));
    }

    /**
     * Upon success resizes to `newSize`, capacity will become at least `newSize`.
     * Uses some stuff for something.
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
    constexpr std::expected<void, size_type> resize(
        std::uint32_t wantSize,
        F &&make_element = []() { return value_type{}; }
    )
        requires std::same_as<std::invoke_result_t<F>, value_type>
    {
        auto [oldSize, oldReserve] = m_sizeAndReserve.load(std::memory_order_acquire);
        if (wantSize <= oldSize)
            return {}; // Already big enough
        if (oldSize != oldReserve)
            return std::unexpected(oldSize); // Thread reserved

        const auto wantBlocksNum = BlocksNeededFor(wantSize);
        const auto oldBlocksNum = BlocksNeededFor(oldSize);

        for (size_type bi = oldBlocksNum; bi < wantBlocksNum; ++bi)
        {
            const size_type blockSize = BlockSize(bi);
            value_type *block = m_allocator.allocate(blockSize);
            AVE_ASSERT_DEBUG(block, "Allocation of block succeeded");

            value_type *oldBlock = nullptr;
            const bool success = m_blocks[bi].compare_exchange_strong(
                oldBlock, block, std::memory_order_acq_rel, std::memory_order_acquire
            );
            if (!success)
            {
                m_allocator.deallocate(block, blockSize);

                // If the current capacity happens to be oldSize then the winning thread
                // still didn't finish, we know for sure though that it already
                // allocated oldSize + blockSize. Otherwise, the thread has finished
                // already while we were busy allocating, so just return that.
                auto [winnerSize, winnerReserve] = m_sizeAndReserve.load(std::memory_order_acquire);
                winnerSize = winnerSize == oldSize ? oldSize + blockSize : winnerSize;

                if (winnerSize >= wantSize)
                    return {}; // Winner satisfied our needs for sure
                else
                    return std::unexpected(winnerSize);
            }
        }

        // Update only reserve so that no one can override us
        bool success = m_sizeAndReserve.compare_exchange_strong(
            oldSize,
            oldReserve,
            oldSize,
            wantSize,
            std::memory_order_acq_rel,
            std::memory_order_acquire
        );
        if (!success)
            return std::unexpected(oldSize);

        for (size_type i = oldSize; i < wantSize; ++i)
        {
            const auto block_i = BlockIndexFor(i);
            const auto relative_i = RelativeIndex(i);
            auto *block = m_blocks[block_i].load(std::memory_order_relaxed);
            AVE_ASSERT_DEBUG(block, "Block is a valid pointer");

            ::new (static_cast<void*>(&block[relative_i])) T(make_element());
        }

        // Update size and reserve
        success = m_sizeAndReserve.compare_exchange_strong(
            oldSize,
            wantSize,
            wantSize,
            wantSize,
            std::memory_order_acq_rel,
            std::memory_order_acquire
        );
        if (!success)
            return std::unexpected(oldSize);

        return {};
    }

    template <typename Self>
    decltype(auto) operator[](this Self &&self, size_type i)
    {
        std::atomic_thread_fence(std::memory_order_acquire);
        return std::forward_like<Self>(
            self.m_blocks[BlockIndexFor(i)].load(std::memory_order_acquire)[RelativeIndex(i)]
        );
    }

  private:
    std::atomic<value_type *> m_blocks[kDirectorySize];
    /**
     * Size is the amount of initialized elements.
     * Reserve is the amount of allocated(not necessarily usable) elements.
     */
    AtomicTuple<uint32_t, uint32_t> m_sizeAndReserve;
    Allocator m_allocator;

    /**
     * Returns index of the block in which `i` resides.
     */
    static constexpr size_type BlockIndexFor(size_type i)
    {
        return std::bit_width(i);
    }

    /**
     * Returns how many blocks are needed for `n` elements.
     */
    static constexpr size_type BlocksNeededFor(size_type n)
    {
        if (n == 0)
            return 0;
        return BlockIndexFor(n - 1) + 1;
    }

    static constexpr size_type BlockSize(size_type blockIndex)
    {
        return 1 << blockIndex;
    }

    /**
     * Given an absolute index `i` returns the index on the block it is on.
     */
    static constexpr size_type RelativeIndex(size_type i)
    {
        const auto m = i + 1;
        return m - std::bit_floor(m);
    }
};
} // namespace ave::mem
