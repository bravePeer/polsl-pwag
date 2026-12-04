#pragma once
#include <vulkan/vulkan_raii.hpp>
#include <vector>
#include "engine/vulkan_device.hpp"

class Swapchain
{
public:
    explicit Swapchain(WindowProvider& windowProvider, VulkanDevice& vkDevice)
    : windowProvider(windowProvider), vkDevice(vkDevice)
    {
        create();
    }

    ~Swapchain()
    {
        vkDevice.waitIdle();
    }

    bool recreate()
    {
        auto [width, height] = windowProvider.getFramebufferSize();
        if(width == 0 || height == 0)
        {
            return false;
        }

        vkDevice.waitIdle();
        cleanup();
        create();
        return true;
    }

    std::optional<uint32_t> acquire(const vk::raii::Semaphore& semaphore)
    {
        auto [result, imageIndex] = handle.acquireNextImage(UINT64_MAX, semaphore, nullptr);
        if (result == vk::Result::eErrorOutOfDateKHR)
        {
            return std::nullopt;
        }
        if (result != vk::Result::eSuccess && result != vk::Result::eSuboptimalKHR)
        {
            assert(result == vk::Result::eTimeout || result == vk::Result::eNotReady);
            throw std::runtime_error("failed to acquire swap chain image!");
        } 
        return imageIndex;
    }

    bool present(uint32_t imageIndex)
    {
        const vk::PresentInfoKHR presentInfoKHR{
            .waitSemaphoreCount = 1,
            .pWaitSemaphores    = &*renderFinishedSemaphores[imageIndex],
            .swapchainCount     = 1,
            .pSwapchains        = &*handle,
            .pImageIndices      = &imageIndex
        };
        auto result = vkDevice.getQueue().presentKHR(presentInfoKHR);

        if ((result == vk::Result::eSuboptimalKHR) || (result == vk::Result::eErrorOutOfDateKHR) )
        {
            return false;
        }
        else
        {
            // There are no other success codes than eSuccess; on any error code, presentKHR already threw an exception.
            assert(result == vk::Result::eSuccess);
        }

        return true;
    }

    const vk::raii::Semaphore& getRenderFinished(uint32_t imageIndex) const
    {
        return renderFinishedSemaphores[imageIndex];
    }

    vk::Image getImage(uint32_t imageIndex) const
    {
        return images[imageIndex];
    }

    const vk::raii::ImageView& getImageView(uint32_t imageIndex) const
    {
        return imageViews[imageIndex];
    }

    vk::Extent2D getExtent() const
    {
        return extent;
    }

    const vk::Format& getFormat() const
    {
        return surfaceFormat.format;
    }

private:
    WindowProvider& windowProvider;
    VulkanDevice& vkDevice;

    vk::raii::SwapchainKHR handle = nullptr;
    vk::SurfaceFormatKHR   surfaceFormat;
    vk::Extent2D           extent;
    
    std::vector<vk::Image> images;
    std::vector<vk::raii::ImageView> imageViews;
    std::vector<vk::raii::Semaphore> renderFinishedSemaphores;

    void create()
    {
        createHandle();
        createImageViews();
        createRenderFinishedSemaphores();
    }

    void createHandle()
    {
        vk::SurfaceCapabilitiesKHR surfaceCapabilities = vkDevice.getPhysicalDevice().getSurfaceCapabilitiesKHR(*vkDevice.getSurface());
        extent = chooseExtent(surfaceCapabilities);
        uint32_t minImageCount = chooseMinImageCount(surfaceCapabilities);

        std::vector<vk::SurfaceFormatKHR> availableFormats = vkDevice.getPhysicalDevice().getSurfaceFormatsKHR(*vkDevice.getSurface());
        surfaceFormat = chooseSurfaceFormat(availableFormats);

        vk::SwapchainCreateInfoKHR info{
            .surface          = *vkDevice.getSurface(),
            .minImageCount    = minImageCount,
            .imageFormat      = surfaceFormat.format,
            .imageColorSpace  = surfaceFormat.colorSpace,
            .imageExtent      = extent,
            .imageArrayLayers = 1,
            .imageUsage       = vk::ImageUsageFlagBits::eColorAttachment,
            .imageSharingMode = vk::SharingMode::eExclusive,
            .preTransform     = surfaceCapabilities.currentTransform,
            .compositeAlpha   = vk::CompositeAlphaFlagBitsKHR::eOpaque,
            .presentMode      = vk::PresentModeKHR::eFifo,
            .clipped          = true
        };
        handle = vk::raii::SwapchainKHR(vkDevice.getDevice(), info);
        images = handle.getImages();
    }

    void createImageViews()
    {
        assert(imageViews.empty());

        vk::ImageViewCreateInfo imageViewCreateInfo{ 
            .viewType         = vk::ImageViewType::e2D,
            .format           = surfaceFormat.format,
            .subresourceRange = { vk::ImageAspectFlagBits::eColor, 0, 1, 0, 1 }
        };

        for (const auto& image : images)
        {
            imageViewCreateInfo.image = image;
            imageViews.emplace_back(vkDevice.getDevice(), imageViewCreateInfo);
        }
    }

    void createRenderFinishedSemaphores()
    {
        for(size_t i = 0; i < images.size(); i++)
        {
            renderFinishedSemaphores.emplace_back(vkDevice.getDevice(), vk::SemaphoreCreateInfo());
        }
    }

    void cleanup()
    {
        imageViews.clear();
        handle = nullptr;
        renderFinishedSemaphores.clear();
    }

    vk::Extent2D chooseExtent(vk::SurfaceCapabilitiesKHR const &capabilities)
    {
        // currentExtent is only set to the special "undefined" value described above
        // when the window manager lets us choose the extent ourselves; any other value
        // means the vkDevice.getSurface() already dictates a fixed extent that we must use as-is.
        if (capabilities.currentExtent.width != std::numeric_limits<uint32_t>::max())
        {
            return capabilities.currentExtent;
        }

        auto [framebufferWidth, framebufferHeight] = windowProvider.getFramebufferSize();

        return {
            std::clamp<uint32_t>(framebufferWidth, capabilities.minImageExtent.width, capabilities.maxImageExtent.width),
            std::clamp<uint32_t>(framebufferHeight, capabilities.minImageExtent.height, capabilities.maxImageExtent.height)
        };
    }

    vk::SurfaceFormatKHR chooseSurfaceFormat(const std::vector<vk::SurfaceFormatKHR>& availableFormats) {
        const auto formatIt = std::ranges::find_if(
            availableFormats,
            [](const auto &format) { 
                return (format.format == vk::Format::eB8G8R8A8Srgb 
                    && format.colorSpace == vk::ColorSpaceKHR::eSrgbNonlinear); 
            }
        );
        return formatIt != availableFormats.end() ? *formatIt : availableFormats[0];
    }

    uint32_t chooseMinImageCount(vk::SurfaceCapabilitiesKHR const &surfaceCapabilities)
    {
        auto minImageCount = std::max(3u, surfaceCapabilities.minImageCount);
        if ((0 < surfaceCapabilities.maxImageCount) && (surfaceCapabilities.maxImageCount < minImageCount))
        {
            minImageCount = surfaceCapabilities.maxImageCount;
        }
        return minImageCount;
    }
    
};