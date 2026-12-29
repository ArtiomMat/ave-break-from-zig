#pragma once

#include "ave/core/Log.hpp"

#include <climits>

namespace ave::mem
{
using Log = ave::core::ScopedLog<"mem">;

template <typename T> constexpr std::size_t kBitSize = sizeof(T) * CHAR_BIT;
}
