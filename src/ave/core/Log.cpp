#include "Log.hpp"

#include <print>

namespace ave::core {
void Log::Write(LogLevel level, std::string_view str) {
  const char *color = "\033[0m"; // default color
  switch (level) {
  case LogLevel::Fatal:
    color = "\033[38;2;139;0;0mF ";
    break; // dark red
  case LogLevel::Error:
    color = "\033[91mE ";
    break; // bright red
  case LogLevel::Warn:
    color = "\033[93mW ";
    break; // bright yellow
  case LogLevel::Info:
    color = "\033[94mI ";
    break; // bright blue
  case LogLevel::Debug:
    color = "\033[95mD ";
    break; // bright magenta
  }
  std::println("{}{}:{}: {}\033[0m", color, m_loc.path, m_loc.line, str);
}
} // namespace ave::core
