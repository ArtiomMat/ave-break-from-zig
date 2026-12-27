#pragma once

namespace ave::core
{
/**
 * A trick to pass string literals via templates
 */
template <std::size_t N> struct FixedString
{
    char value[N]{};

    // Implicit so can just use string literals.
    constexpr FixedString(const char (&str)[N])
    {
        std::copy_n(str, N, value);
    }
};
} // namespace ave::core
