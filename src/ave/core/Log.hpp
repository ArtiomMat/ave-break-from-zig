#pragma once

#include <format>
#include <source_location>

namespace ave::core {

enum class LogLevel {
  Fatal = 10,
  Error = 20,
  Warn = 30,
  Info = 40,
  Debug = 50,
};

struct SourceLocation {
  size_t line;
  std::string_view path;
  std::string_view function;

  static consteval SourceLocation GetCurrent(
      const std::source_location &loc = std::source_location::current()) {
    std::string_view name = loc.function_name();

    // Strip return type: find last space before the '('
    auto paren = name.find('(');
    auto prefix = name.substr(0, paren);
    auto last_space = prefix.rfind(' ');
    if (last_space != std::string_view::npos)
      prefix = prefix.substr(last_space + 1);

    return SourceLocation{
        .line = loc.line(),
        .path = loc.file_name(),
        .function = prefix,
    };
  }
};

// Helper macro that is #undef-ed later.
#define MAKE_FUNCTION(NAME, LEVEL)                                             \
  template <typename... Args>                                                  \
  void NAME(std::format_string<Args...> fmt, Args &&...args) {                 \
    return Write(LogLevel::LEVEL,                                              \
                 std::format(fmt, std::forward<Args>(args)...));               \
  }

/**
 * Logging entry.
 * Upon construction it captures `std::source_location::current()` on debug
 * builds.
 *
 * From there you can call any of the actual log functions.
 */
class Log {
public:
  Log(SourceLocation loc = SourceLocation::GetCurrent()) : m_loc(loc) {}

  // Pinned to its scope intentionally.
  Log(const Log&) = delete;
  Log& operator=(const Log&) = delete;
  Log(Log&&) = delete;
  Log& operator=(Log&&) = delete;

  MAKE_FUNCTION(Debug, Debug);
  MAKE_FUNCTION(Info, Info);
  MAKE_FUNCTION(Warn, Warn);
  MAKE_FUNCTION(Error, Error);
  MAKE_FUNCTION(Fatal, Fatal);

private:
  void Write(LogLevel level, std::string_view str);

  SourceLocation m_loc;
};

#undef MAKE_FUNCTION

} // namespace ave::core
