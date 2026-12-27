#pragma once

namespace ave::hawk
{
enum class Error
{
    /**
     * Some fatal error happened.
     */
    Fatal,
    /**
     * Some operation wasn't supported.
     */
    Unsupported,
    /**
     * Device was lost.
     */
    DeviceLost,
};
} // namespace ave::hawk
