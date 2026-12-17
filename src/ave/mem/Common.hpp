#pragma once

#include <climits>

namespace ave::mem
{
template <typename T>
constexpr std::size_t kBitSize = sizeof(T) * CHAR_BIT;
}
