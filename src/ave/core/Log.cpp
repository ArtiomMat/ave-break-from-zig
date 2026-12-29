#include "Log.hpp"

#include <cstdio>
#include <print>

namespace ave::core
{
void LogHandler(log_::Packet &&packet)
{
    FILE *file = stdout;
    const char *color = "\033[0m"; // default color
    switch (packet.level)
    {
    case LogLevel::Fatal:
        file = stderr;
        color = "\033[5;31mFatal\033[0m\033[31m";
        break; // dark red
    case LogLevel::Error:
        file = stderr;
        color = "\033[91mError";
        break; // bright red
    case LogLevel::Warn:
        color = "\033[93mWarn";
        break; // bright yellow
    case LogLevel::Info:
        color = "\033[94mInfo";
        break; // bright blue
    case LogLevel::Debug:
        color = "\033[95mDebug";
        break; // bright magenta
    case LogLevel::Trace:
        color = "\033[90mTrace";
        break; // bright magenta
    }

#ifndef NDEBUG
    if (packet.scope.length() == 0)
        std::println(file, "{}: {}:{}: {}\033[0m", color, packet.loc.file_name(), packet.loc.line(),
                     packet.message);
    else
        std::println(file, "{}({}): {}:{}: {}\033[0m", color, packet.scope, packet.loc.file_name(),
                     packet.loc.line(), packet.message);
#else
    if (packet.scope.length() == 0)
        std::println(file, "{}: {}\033[0m", color, packet.message);
    else
        std::println(file, "{}({}): {}\033[0m", color, packet.scope, packet.message);
#endif
}
} // namespace ave::core
