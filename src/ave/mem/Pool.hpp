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

    std::size_t Size();
    Handle Acquire();
    bool Get(Handle handle);
    bool Release(Handle handle);

  protected:
    std::optional<std::uint32_t> AcquireBit() const;
    std::size_t Expand();

    DynamicBitSet<> m_freeBitSet;
    std::vector<std::uint32_t> m_gens;
};

template <typename T = void>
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

} // namespace ave::mem
