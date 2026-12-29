#pragma once

#include "Common.hpp"
#include "ave/core/ControlFlow.hpp"

#include <atomic>
#include <concepts>
#include <cstddef>
#include <cstring>
#include <tuple>
#include <utility>

namespace ave::mem
{
template <std::integral... Ts>
    requires(sizeof...(Ts) > 0 && (sizeof(Ts) + ...) <= 8)
class AtomicTuple
{
  public:
    template <std::size_t N>
    using GetInner = std::conditional_t<
        N <= 1, std::uint8_t,
        std::conditional_t<
            N <= 2, std::uint16_t, std::conditional_t<N <= 4, std::uint32_t, std::uint64_t>>>;
    using Inner = GetInner<(sizeof(Ts) + ...)>;

    using Tuple = std::tuple<Ts...>;

    AtomicTuple(Ts &&...t)
    {
        AVE_IN_DEBUG(Log().Trace("Made an atomic tuple {}", t...));
        store(std::forward<Ts>(t)..., std::memory_order_relaxed);
    }

    AtomicTuple(std::tuple<Ts...> &&t)
    {
        [&]<std::size_t... I>(std::index_sequence<I...>) {
            store(std::get<I>(t)..., std::memory_order_relaxed);
        }(std::index_sequence_for<Ts...>{});
    }

    constexpr void store(Ts... t, std::memory_order order = std::memory_order_seq_cst)
    {
        m_inner.store(pack(t...), order);
    }

    constexpr std::tuple<Ts...> exchange(
        Ts... t, std::memory_order order = std::memory_order_seq_cst
    )
    {
        return unpack(m_inner.exchange(pack(t...), order));
    }

    constexpr bool compare_exchange_strong(
        std::type_identity_t<Ts &>... old, std::type_identity_t<Ts>... new_,
        std::memory_order success = std::memory_order_seq_cst,
        std::memory_order fail = std::memory_order_seq_cst
    )
    {
        auto packed_old = pack(old...);
        const bool result =
            m_inner.compare_exchange_strong(packed_old, pack(new_...), success, fail);

        if (!result)
        {
            [&]<std::size_t... I>(std::index_sequence<I...>) {
                ((old = std::get<I>(unpack(packed_old))), ...);
            }(std::index_sequence_for<Ts...>{});
        }

        return result;
    }
    constexpr Tuple load(std::memory_order order = std::memory_order_seq_cst) const
    {
        return unpack(m_inner.load(order));
    }

    std::atomic<Inner> m_inner;

  private:
    static Inner pack(Ts... t)
    {
        Inner packed = 0;
        std::size_t offset = 0;

        [&]<std::size_t... I>(std::index_sequence<I...>) {
            (
                [&] {
                    std::memcpy(
                        reinterpret_cast<uint8_t *>(&packed) + offset,
                        reinterpret_cast<uint8_t *>(&t),
                        sizeof(Ts)
                    );
                    offset += sizeof(t);
                }(),
                ...);
        }(std::index_sequence_for<Ts...>{});

        return packed;
    }

    static std::tuple<Ts...> unpack(Inner packed)
    {
        Tuple t{};
        std::size_t offset = 0;

        [&]<std::size_t... I>(std::index_sequence<I...>) {
            (
                [&] {
                    std::memcpy(
                        reinterpret_cast<uint8_t *>(&std::get<I>(t)),
                        reinterpret_cast<uint8_t *>(&packed) + offset,
                        sizeof(Ts)
                    );
                    offset += sizeof(Ts);
                }(),
                ...);
        }(std::index_sequence_for<Ts...>{});

        return t;
    }
};
} // namespace ave::mem
