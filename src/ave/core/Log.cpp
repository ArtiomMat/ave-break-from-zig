#include "Log.hpp"

#include <print>

namespace ave::core
{
void LogHandler(log_::Packet&& packet)
{
  const char* color = "\033[0m";  // default color
  switch (packet.level) {
  case LogLevel::Fatal:
    color = "\033[5;31mFatal\033[0m\033[31m";
    break;  // dark red
  case LogLevel::Error:
    color = "\033[91mError";
    break;  // bright red
  case LogLevel::Warn:
    color = "\033[93mWarn";
    break;  // bright yellow
  case LogLevel::Info:
    color = "\033[94mInfo";
    break;  // bright blue
  case LogLevel::Debug:
    color = "\033[95mDebug";
    break;  // bright magenta
  }

  if (packet.scope.length() == 0) {
    std::println("{}: {}\033[0m", color, packet.message);
  } else {
    std::println("{}({}): {}\033[0m", color, packet.scope, packet.message);
  }
}
}  // namespace ave::core
