/**
 * Control flow:
 * - Assersions
 * - Debug only code evaluation
 */

#pragma once

#include "Log.hpp"

#include <cstdlib>
#include <format>
#include <source_location>
#include <string>
#include <utility>

/**
 * Only evaluates expression if in debug. Useful for debug logging.
 */
#ifndef NDEBUG
#define AVE_IN_DEBUG(X) X
#else
#define AVE_IN_DEBUG(X)
#endif

#define AVE_ASSERT(COND, ...)                                                                      \
    ave::core::Assert(COND, #COND, std::source_location::current() __VA_OPT__(, ) __VA_ARGS__)
#define AVE_ASSERT_EQ(A, B, ...)                                                                   \
    ave::core::AssertEq(A, B, #A, #B, std::source_location::current() __VA_OPT__(, ) __VA_ARGS__)
#define AVE_ASSERT_NEQ(A, B, ...)                                                                  \
    ave::core::AssertNeq(A, B, #A, #B, std::source_location::current() __VA_OPT__(, ) __VA_ARGS__)

#define AVE_ASSERT_DEBUG(COND, ...) AVE_IN_DEBUG(AVE_ASSERT(COND __VA_OPT__(, ) __VA_ARGS__))
#define AVE_ASSERT_EQ_DEBUG(A, B, ...) AVE_IN_DEBUG(AVE_ASSERT_EQ(A, B __VA_OPT__(, ) __VA_ARGS__))
#define AVE_ASSERT_NEQ_DEBUG(A, B, ...)                                                            \
    AVE_IN_DEBUG(AVE_ASSERT_NEQ(A, B __VA_OPT__(, ) __VA_ARGS__))

namespace ave::core
{
template <typename... Args>
[[noreturn]] inline void Abort(
    std::source_location loc,
    std::format_string<Args...> fmt = "",
    Args &&...args
)
{
    Log(loc).Fatal(fmt, args...);
    std::abort();
}

template <typename... Args>
inline void Assert(
    bool condition,
    const char *conditionStr,
    std::source_location loc,
    std::format_string<Args...> fmt = "",
    Args &&...args
)
{
    if (!condition)
    {
        const std::string msg = std::format(
            "Assertion failed({}): {}", conditionStr, std::format(fmt, std::forward<Args>(args)...)
        );
        Abort(loc, "{}", msg);
    }
}

namespace
{
template <typename T>
std::string ToDebugString(const T &value)
{
    if constexpr (requires(const T &t) { std::format("{}", t); })
        return std::format("{}", value);
    else
        return "<unprintable>";
}

} // namespace

template <typename L, typename R, typename... Args>
inline void AssertEq(
    const L &lhs,
    const R &rhs,
    const char *lhsStr,
    const char *rhsStr,
    std::source_location loc,
    std::format_string<Args...> fmt = "",
    Args &&...args
)
{
    if (lhs != rhs)
    {
        const std::string msg = std::format(
            "Assertion failed({} == {} : {} == {}): {}",
            lhsStr,
            rhsStr,
            ToDebugString(lhs),
            ToDebugString(rhs),
            std::format(fmt, std::forward<Args>(args)...)
        );
        Abort(loc, "{}", msg);
    }
}

template <typename L, typename R, typename... Args>
inline void AssertNeq(
    const L &lhs,
    const R &rhs,
    const char *lhsStr,
    const char *rhsStr,
    std::source_location loc,
    std::format_string<Args...> fmt = "",
    Args &&...args
)
{
    if (lhs == rhs)
    {
        const std::string msg = std::format(
            "Assertion failed({} != {} : {} != {}): {}",
            lhsStr,
            rhsStr,
            ToDebugString(lhs),
            ToDebugString(rhs),
            std::format(fmt, std::forward<Args>(args)...)
        );
        Abort(loc, "{}", msg);
    }
}

} // namespace ave::core
