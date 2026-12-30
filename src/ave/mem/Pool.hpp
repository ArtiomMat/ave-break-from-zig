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
template <typename T = void>
class Pool
{
  public:
    struct Handle
    {
        std::uint32_t bit;
        std::uint32_t gen;
    };

    Pool() : m_slots(std::make_unique_for_overwrite<Slot[]>(0)), m_freeBitSet(), m_gens()
    {}

    std::size_t Capacity()
    {
        return m_slots.size();
    }

    Handle Acquire(T &&object)
    {
        std::size_t bit;
        if (!FindBit())
            bit = DoubleSize();

        std::uint32_t gen = m_gens[bit];

        m_slots[bit].Construct(std::move(object));

        return Handle{bit, gen};
    }

    /**
     *
     */
    T* Get(Handle handle)
    {
        std::size_t bit;
        if (!FindBit())
            bit = DoubleSize();

        std::uint32_t gen = m_gens[bit];

        m_slots[bit].Construct(std::move(object));

        return Handle{bit, gen};
    }

    bool Release(Handle)
    {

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

    std::optional<std::size_t> FindBit() const
    {
        for (std::size_t bit : m_freeBitSet)
        {
            return bit;
        }
        return std::nullopt;
    }

    /**
     * Returns old size(which is also the first available index).
     */
    std::size_t DoubleSize()
    {
        const std::size_t oldSize = m_freeBitSet.size();
        const std::size_t newSize = std::max(oldSize, std::size_t(4));
        AVE_ASSERT_DEBUG(newSize < UINT32_MAX, "uint32_t is the index type");

        auto slots = std::make_unique_for_overwrite<Slot[]>(newSize);
        for (std::size_t i = 0; i < oldSize; ++i)
        {
            if (m_freeBitSet[i])
                continue;
            slots[i].StealAndDestroy(m_slots[i]);
        }
        m_slots = slots;

        m_gens.resize(newSize, 0);
        m_freeBitSet.resize(newSize, true);

        return oldSize;
    }

    std::unique_ptr<Slot[]> m_slots;
    DynamicBitSet<> m_freeBitSet;
    std::vector<std::uint32_t> m_gens;
};

} // namespace ave::mem
