#pragma once

#include "Error.hpp"

#include <expected>
#include <vulkan/vulkan.h>

namespace ave::hawk
{
class Gpu
{
  public:
    std::expected<Gpu, Error> Create() noexcept;

  private:
    VkInstance m_instance;
    VkSurfaceKHR m_surface;
    VkSwapchainKHR m_device;
};
} // namespace ave::hawk
