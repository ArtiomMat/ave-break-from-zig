#pragma once

#include "FixedString.hpp"

#include <format>
#include <source_location>
#include <string_view>

namespace ave::core
{
enum class LogLevel
{
    Fatal = 10,
    Error = 20,
    Warn = 30,
    Info = 40,
    Debug = 50,
    Trace = 60,
};

namespace log_
{

struct Packet
{
#ifndef NDEBUG
    std::source_location loc;
#else
    [[no_unique_address]] std::monostate loc;
#endif
    std::string_view scope;
    LogLevel level;
    /** Can be temporary. */
    std::string_view message;
};
} // namespace log_

// Helper macro that is #undef-ed later.
#define MAKE_FUNCTION(LEVEL_NAME)                                                                  \
    template <typename... Args>                                                                    \
    constexpr void LEVEL_NAME(std::format_string<Args...> fmt, Args &&...args) const               \
    {                                                                                              \
        if (kLogLevelFilter && LogLevel::LEVEL_NAME > *kLogLevelFilter)                            \
            return;                                                                                \
        return LogHandler(log_::Packet{m_loc, kScopeName.value, LogLevel::LEVEL_NAME,              \
                                       std::format(fmt, std::forward<Args>(args)...)});            \
    }

void LogHandler(log_::Packet &&packet);

constexpr std::optional<LogLevel> kLogLevelFilter = std::nullopt;

template <FixedString kScopeName>
class ScopedLog
{
  public:
#ifndef NDEBUG
    constexpr ScopedLog(std::source_location loc = std::source_location::current()) : m_loc(loc)
    {
    }
#else
    constexpr ScopedLog([[maybe_unused]] std::source_location loc = std::source_location::current()) : m_loc()
    {
    }
#endif
    // Pinned to its scope intentionally.
    ScopedLog(const ScopedLog &) = delete;
    ScopedLog &operator=(const ScopedLog &) = delete;
    ScopedLog(ScopedLog &&) = delete;
    ScopedLog &operator=(ScopedLog &&) = delete;

    MAKE_FUNCTION(Trace);
    MAKE_FUNCTION(Debug);
    MAKE_FUNCTION(Info);
    MAKE_FUNCTION(Warn);
    MAKE_FUNCTION(Error);
    MAKE_FUNCTION(Fatal);

  private:
#ifndef NDEBUG
    std::source_location m_loc;
#else
    [[no_unique_address]] std::monostate m_loc;
#endif
};

#undef MAKE_FUNCTION

using Log = ScopedLog<"core">;

} // namespace ave::core
