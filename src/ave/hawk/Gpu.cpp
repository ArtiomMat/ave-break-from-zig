#include "Gpu.hpp"
#include "vulkan/vulkan.hpp"

#include <expected>
#include <vulkan/vulkan_raii.hpp>

namespace ave::hawk
{
std::expected<Gpu, Error> Gpu::Create() noexcept
{
    vk::InstanceCreateInfo createInfo;

    vk::raii::Context context;

    auto instance = context.createInstance(createInfo);
    if (!instance.has_value())
        return std::unexpected(Error::Fatal);
    instance.operator *();
}
} // namespace ave::hawk
