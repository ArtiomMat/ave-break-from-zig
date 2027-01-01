#include "Pool.hpp"
#include "ave/core/ControlFlow.hpp"

#include <algorithm>

namespace ave::mem
{
std::size_t VoidPool::Capacity()
{
    return m_freeBitSet.size();
}

VoidPool::Handle VoidPool::Acquire()
{
    std::uint32_t bit;
    if (auto maybeBit = AcquireBit())
        bit = *maybeBit;
    else
        bit = ReserveMore();

    std::uint32_t gen = m_gens[bit];

    m_freeBitSet.insert(bit, false);

    return Handle{bit, gen};
}

bool VoidPool::Get(Handle handle)
{
    return handle.bit < Capacity() && !m_freeBitSet.contains(handle.bit) &&
           m_gens[handle.bit] == handle.gen;
}

bool VoidPool::Release(Handle handle)
{
    if (!Get(handle))
        return false;
    m_freeBitSet.insert(handle.bit, true);
    ++m_gens[handle.bit];
    return true;
}

std::optional<std::uint32_t> VoidPool::AcquireBit() const
{
    for (std::size_t bit : m_freeBitSet)
    {
        return static_cast<std::uint32_t>(bit);
    }
    return std::nullopt;
}

std::size_t VoidPool::ReserveMore()
{
    const std::size_t oldSize = m_freeBitSet.size();
    const std::size_t newSize = std::max(oldSize * 2, std::size_t(4));
    AVE_ASSERT_DEBUG(newSize < UINT32_MAX, "uint32_t is the index type");

    m_gens.resize(newSize, 0);
    m_freeBitSet.resize(newSize, true);

    return oldSize;
}
} // namespace ave::mem
