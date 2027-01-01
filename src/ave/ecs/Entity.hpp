#pragma once

#include "ave/mem/Pool.hpp"

namespace ave::ecs
{
struct Entity
{
    mem::Pool<>::Handle genBit;
};
} // namespace ave::ecs
