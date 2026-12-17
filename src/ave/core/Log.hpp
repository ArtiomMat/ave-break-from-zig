#pragma once

#include "FixedString.hpp"

#include <format>
#include <source_location>
#include <string_view>

namespace ave::core
{

/**
 * Private namespace for our shenaingans.
 */
namespace log_
{
enum class Level
{
  Fatal = 10,
  Error = 20,
  Warn = 30,
  Info = 40,
  Debug = 50,
};

struct Packet
{
  std::string_view scope;
  Level level;
  /** Can be temporary. */
  std::string_view message;
};
}  // namespace log_

using LogLevel = log_::Level;

// Helper macro that is #undef-ed later.
#define MAKE_FUNCTION(LEVEL_NAME)                                                                  \
  template <typename... Args>                                                                      \
  void LEVEL_NAME(std::format_string<Args...> fmt, Args&&... args)                                 \
  {                                                                                                \
    if (kLogLevelFilter && LogLevel::LEVEL_NAME > *kLogLevelFilter)                                \
      return;                                                                                      \
    return LogHandler(                                                                             \
      log_::Packet{                                                                                \
        kScopeName.value, LogLevel::LEVEL_NAME, std::format(fmt, std::forward<Args>(args)...)      \
      }                                                                                            \
    );                                                                                             \
  }

void LogHandler(log_::Packet&& packet);

constexpr std::optional<LogLevel> kLogLevelFilter = std::nullopt;

template <FixedString kScopeName>
class ScopedLog
{
public:
  ScopedLog() = default;
  // Pinned to its scope intentionally.
  ScopedLog(const ScopedLog&) = delete;
  ScopedLog& operator=(const ScopedLog&) = delete;
  ScopedLog(ScopedLog&&) = delete;
  ScopedLog& operator=(ScopedLog&&) = delete;

  MAKE_FUNCTION(Debug);
  MAKE_FUNCTION(Info);
  MAKE_FUNCTION(Warn);
  MAKE_FUNCTION(Error);
  MAKE_FUNCTION(Fatal);
};

#undef MAKE_FUNCTION

using Log = ScopedLog<"">;

}  // namespace ave::core
