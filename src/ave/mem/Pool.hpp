#pragma once

#include "ave/mem/BitSet.hpp"

#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace ave::mem
{
class VoidPool
{
  public:
    struct Handle
    {
        std::uint32_t bit;
        std::uint32_t gen;
    };

    std::size_t Capacity();

    Handle Acquire();

    /**
     * Calls `resizeHook(old size, new size)` if `Acquire()` had to resize to
     * acquire the handle. `old size` can be considered the free index.
     */
    template <typename F>
    Handle Acquire(F &&reserveHook)
        requires std::invocable<F, std::size_t, std::size_t>
    {
        const auto oldCapacity = Capacity();
        const Handle handle = VoidPool::Acquire();
        const auto newCapacity = Capacity();
        if (oldCapacity != newCapacity)
            reserveHook(oldCapacity, newCapacity);

        return handle;
    }

    bool Get(Handle handle);

    bool Release(Handle handle);

  protected:
    std::optional<std::uint32_t> AcquireBit() const;
    /**
     * Returns old capacity (which is also the first available index/bit).
     */
    std::size_t ReserveMore();

    /**
     * Each bit says if that index is free to acquire.
     */
    DynamicBitSet<> m_freeBitSet;
    std::vector<std::uint32_t> m_gens;
};

template <typename T = void>
class Pool : private VoidPool
{
  public:
    using VoidPool::Handle;

    Pool() : m_slots(std::make_unique_for_overwrite<Slot[]>(0))
    {}

    ~Pool() noexcept
    {
        const auto capacity = Capacity();
        for (std::size_t i = 0; i < capacity; ++i)
        {
            if (m_freeBitSet[i])
                continue;
            m_slots[i].Destroy();
        }
    }

    std::size_t Capacity()
    {
        return VoidPool::Capacity();
    }

    /**
     * Unlike `std::vector` currently you cannot refrence the pool here, it may UB.
     */
    template <typename... Args>
    Handle Acquire(Args &&...args)
    {
        const Handle handle = VoidPool::Acquire([&, this](auto oldCapacity, auto newCapacity) {
            auto slots = std::make_unique_for_overwrite<Slot[]>(newCapacity);

            for (std::size_t i = 0; i < oldCapacity; ++i)
            {
                if (m_freeBitSet[i])
                    continue;
                slots[i].ConstructAndDestroy(m_slots[i]);
            }

            m_slots = std::move(slots);
        });

        m_slots[handle.bit].Construct(std::forward<Args>(args)...);

        return handle;
    }

    T *Get(Handle handle)
    {
        if (VoidPool::Get(handle))
            return m_slots[handle.bit].Raw();
        return nullptr;
    }

    bool Release(Handle handle)
    {
        if (VoidPool::Release(handle))
        {
            m_slots[handle.bit].Destroy();
            return true;
        }
        return false;
    }

  private:
    struct Slot
    {
        alignas(T) std::byte buffer[sizeof(T)];

        Slot() = default;
        ~Slot() = default;

        Slot(const Slot &) = delete;
        Slot &operator=(const Slot &) = delete;
        Slot(Slot &&) = delete;
        Slot &operator=(Slot &&) = delete;

        template <typename... Args>
        void Construct(Args &&...args)
        {
            std::construct_at(reinterpret_cast<T *>(buffer), std::forward<Args>(args)...);
        }

        void ConstructAndDestroy(Slot &other)
        {
            Construct(std::move(*other.Raw()));
            other.Destroy();
        }

        void Destroy() noexcept
        {
            std::destroy_at(Raw());
        }

        T *Raw() noexcept
        {
            return std::launder(reinterpret_cast<T *>(buffer));
        }
    };

    std::unique_ptr<Slot[]> m_slots;
};

template <>
class Pool<void> : public VoidPool
{
  public:
    using VoidPool::Acquire;
    using VoidPool::Capacity;
    using VoidPool::Get;
    using VoidPool::Handle;
    using VoidPool::Release;
};

} // namespace ave::mem
