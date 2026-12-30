#pragma once

#include <cstddef>
#include <functional>

namespace ave::core
{
struct TypeId
{
    std::uintptr_t inner = 0;

    constexpr TypeId() noexcept = default;

    constexpr explicit TypeId(std::uintptr_t v) noexcept : inner(v)
    {}

    template <typename T>
    static TypeId Of() noexcept
    {
        return Impl<std::remove_cvref_t<T>>();
    }

    constexpr bool operator==(const TypeId &) const = default;

  private:
    template <typename T>
    static TypeId Impl() noexcept
    {
        static char phantom; // non-const: can't be folded by ICF
        return TypeId(reinterpret_cast<std::uintptr_t>(&phantom));
    }
};
} // namespace ave::core

namespace std
{
template <>
struct hash<ave::core::TypeId>
{
    std::size_t operator()(const ave::core::TypeId &type_id) const noexcept
    {
        return std::hash<std::size_t>{}(type_id.inner);
    }
};
} // namespace std
