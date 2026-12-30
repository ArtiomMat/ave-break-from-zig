#pragma once

#include "ave/core/ControlFlow.hpp"
#include "ave/mem/BitSet.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>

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

    std::size_t Size()
    {
        return m_freeBitSet.size();
    }

    Handle Acquire()
    {
        std::uint32_t bit;
        if (auto maybeBit = AcquireBit())
            bit = *maybeBit;
        else
            bit = Expand();

        m_freeBitSet.insert(bit, false);

        std::uint32_t gen = m_gens[bit];

        return Handle{bit, gen};
    }

    bool Get(Handle handle)
    {
        return !m_freeBitSet.contains(handle.bit) && m_gens[handle.bit] == handle.gen;
    }

    bool Release(Handle handle)
    {
        if (!Get(handle))
            return false;
        m_freeBitSet.insert(handle.bit, true);
        ++m_gens[handle.bit];
        return true;
    }

  protected:
    std::optional<std::uint32_t> AcquireBit() const
    {
        for (std::size_t bit : m_freeBitSet)
        {
            return static_cast<std::uint32_t>(bit);
        }
        return std::nullopt;
    }

    /**
     * Returns old size(which is also the first available index).
     */
    std::size_t Expand()
    {
        const std::size_t oldSize = m_freeBitSet.size();
        const std::size_t newSize = std::max(oldSize, std::size_t(4));
        AVE_ASSERT_DEBUG(newSize < UINT32_MAX, "uint32_t is the index type");

        m_gens.resize(newSize, 0);
        m_freeBitSet.resize(newSize, true);

        return oldSize;
    }

    DynamicBitSet<> m_freeBitSet;
    std::vector<std::uint32_t> m_gens;
};

template <typename T>
class Pool : public VoidPool
{
  public:
    using VoidPool::Handle;

    Pool() : m_slots(std::make_unique_for_overwrite<Slot[]>(0))
    {}

    std::size_t Size()
    {
        return VoidPool::Size();
    }

    Handle Acquire(T &&object)
    {
        const auto oldSize = Size();
        const Handle handle = VoidPool::Acquire();
        ExpandSlotsIfExpanded(oldSize);

        m_slots[handle.bit].Construct(std::move(object));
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
        return VoidPool::Release(handle);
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

        void Construct(T &&component) noexcept
        {
            std::construct_at(Raw(), std::move(component));
        }

        void Destroy() noexcept
        {
            std::destroy_at(Raw());
        }

        void StealAndDestroy(Slot &other) noexcept
        {
            Construct(std::move(*other.Raw()));
            other.Destroy();
        }

        T *Raw() noexcept
        {
            return reinterpret_cast<T *>(buffer);
        }
    };

    void ExpandSlotsIfExpanded(std::size_t oldSize)
    {
        const auto newSize = Size();
        if (newSize == oldSize)
            return;

        auto slots = std::make_unique_for_overwrite<Slot[]>(newSize);
        for (std::size_t i = 0; i < oldSize; ++i)
        {
            if (m_freeBitSet[i])
                continue;
            slots[i].StealAndDestroy(m_slots[i]);
        }
        m_slots = std::move(slots);
    }

    std::unique_ptr<Slot[]> m_slots;
};

template <>
class Pool<void> : public VoidPool
{
  public:
    using VoidPool::Acquire;
    using VoidPool::Get;
    using VoidPool::Handle;
    using VoidPool::Release;
    using VoidPool::Size;
};

template class Pool<int>;
} // namespace ave::mem
