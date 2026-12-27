#pragma once

#include "Error.hpp"

#include <expected>
#include <memory>
#include <vulkan/vulkan.hpp>
#include <vulkan/vulkan_raii.hpp>

namespace ave::hawk
{
class Gpu
{
  public:
    std::expected<Gpu, Error> Create() noexcept;

  private:
    vk::raii::Context m_context;
    vk::raii::Instance m_instance;
    vk::raii::SurfaceKHR m_surface;
    vk::raii::SwapchainKHR m_device;
};
} // namespace ave::hawk
