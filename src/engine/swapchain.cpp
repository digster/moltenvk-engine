// ==============================================================================
// Swapchain + Image Views — Implementation
// ==============================================================================

#include "engine/swapchain.h"
#include "engine/utils.h"

#define GLFW_INCLUDE_VULKAN
#include <GLFW/glfw3.h>

#include <algorithm>
#include <iostream>
#include <limits>

namespace engine {

// ==============================================================================
// Query Swapchain Support
// ==============================================================================
// Before creating a swapchain, we need to know what the GPU+surface combination
// supports. This is a three-part query:
//   1. Surface capabilities (min/max image count, extent, transforms)
//   2. Surface formats (pixel format + color space combinations)
//   3. Present modes (how frames are delivered to the display)
SwapchainSupportDetails querySwapchainSupport(VkPhysicalDevice device,
                                               VkSurfaceKHR surface) {
    SwapchainSupportDetails details;

    // 1. Capabilities: tells us the valid ranges for swapchain configuration
    vkGetPhysicalDeviceSurfaceCapabilitiesKHR(device, surface,
                                               &details.capabilities);

    // 2. Formats: what pixel format + color space combinations are available
    uint32_t formatCount = 0;
    vkGetPhysicalDeviceSurfaceFormatsKHR(device, surface, &formatCount,
                                          nullptr);
    if (formatCount > 0) {
        details.formats.resize(formatCount);
        vkGetPhysicalDeviceSurfaceFormatsKHR(device, surface, &formatCount,
                                              details.formats.data());
    }

    // 3. Present modes: how frames are delivered to the display
    uint32_t presentModeCount = 0;
    vkGetPhysicalDeviceSurfacePresentModesKHR(device, surface,
                                               &presentModeCount, nullptr);
    if (presentModeCount > 0) {
        details.presentModes.resize(presentModeCount);
        vkGetPhysicalDeviceSurfacePresentModesKHR(device, surface,
                                                    &presentModeCount,
                                                    details.presentModes.data());
    }

    return details;
}

// ==============================================================================
// Helper: Choose Surface Format
// ==============================================================================
// The surface format determines the pixel format of the swapchain images.
// We prefer B8G8R8A8_SRGB (32-bit color, sRGB color space) because:
//   - 8 bits per channel is standard for display
//   - SRGB provides correct gamma for human vision (brighter values get more
//     precision, matching how our eyes perceive light)
//   - B8G8R8A8 byte order is widely supported
static VkSurfaceFormatKHR chooseSwapSurfaceFormat(
    const std::vector<VkSurfaceFormatKHR>& availableFormats)
{
    for (const auto& format : availableFormats) {
        if (format.format == VK_FORMAT_B8G8R8A8_SRGB &&
            format.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
            return format;
        }
    }

    // Fallback: just use whatever is first. On MoltenVK, BGRA8_UNORM is common.
    std::cout << "[Engine] Preferred format (B8G8R8A8_SRGB) not available, "
              << "using first available format" << std::endl;
    return availableFormats[0];
}

// ==============================================================================
// Helper: Choose Present Mode
// ==============================================================================
// Present mode controls how rendered frames are delivered to the display.
//
//   FIFO (VSync):
//     ┌──────┐   ┌──────┐   ┌──────┐
//     │Frame1│──>│Frame2│──>│Frame3│──> display at vsync intervals
//     └──────┘   └──────┘   └──────┘
//     Guaranteed available. Smooth, but adds latency.
//
//   MAILBOX (Triple-buffered):
//     ┌──────┐
//     │Frame1│──> display immediately when vsync arrives
//     └──────┘
//     If a new frame arrives before vsync, it REPLACES the waiting frame.
//     Lower latency than FIFO, still no tearing.
//
//   IMMEDIATE:
//     ┌──────┐──> display RIGHT NOW
//     └──────┘
//     No waiting. Lowest latency but may cause screen tearing.
//
static VkPresentModeKHR chooseSwapPresentMode(
    const std::vector<VkPresentModeKHR>& availablePresentModes)
{
    // Prefer MAILBOX for low-latency, tear-free rendering
    for (const auto& mode : availablePresentModes) {
        if (mode == VK_PRESENT_MODE_MAILBOX_KHR) {
            std::cout << "[Engine] Present mode: MAILBOX (triple-buffered vsync)"
                      << std::endl;
            return mode;
        }
    }

    // FIFO is always available per the Vulkan spec
    std::cout << "[Engine] Present mode: FIFO (vsync)" << std::endl;
    return VK_PRESENT_MODE_FIFO_KHR;
}

// ==============================================================================
// Helper: Choose Swap Extent (Image Resolution)
// ==============================================================================
// The swap extent is the resolution of the swapchain images (in pixels).
// Usually this matches the window size, but on high-DPI displays (Retina),
// the pixel resolution may differ from the window's "point" size.
static VkExtent2D chooseSwapExtent(
    const VkSurfaceCapabilitiesKHR& capabilities,
    GLFWwindow* window)
{
    // If currentExtent is not the special "undefined" value, the window manager
    // has already determined the extent for us. Use it directly.
    if (capabilities.currentExtent.width !=
        std::numeric_limits<uint32_t>::max()) {
        return capabilities.currentExtent;
    }

    // Otherwise (e.g., Wayland), we need to query the framebuffer size ourselves.
    // GLFW's GetFramebufferSize returns pixels (not points), which is what we need.
    int width, height;
    glfwGetFramebufferSize(window, &width, &height);

    VkExtent2D actualExtent = {
        static_cast<uint32_t>(width),
        static_cast<uint32_t>(height)
    };

    // Clamp to the min/max extent supported by the surface
    actualExtent.width = std::clamp(actualExtent.width,
                                     capabilities.minImageExtent.width,
                                     capabilities.maxImageExtent.width);
    actualExtent.height = std::clamp(actualExtent.height,
                                      capabilities.minImageExtent.height,
                                      capabilities.maxImageExtent.height);

    return actualExtent;
}

// ==============================================================================
// Create Swapchain
// ==============================================================================
VkSwapchainKHR createSwapchain(VkDevice device,
                                VkPhysicalDevice physicalDevice,
                                VkSurfaceKHR surface,
                                uint32_t graphicsFamily,
                                uint32_t presentFamily,
                                GLFWwindow* window,
                                std::vector<VkImage>& swapchainImages,
                                VkFormat& swapchainFormat,
                                VkExtent2D& swapchainExtent) {
    // --- Query what the device supports ---
    SwapchainSupportDetails support =
        querySwapchainSupport(physicalDevice, surface);

    // --- Choose optimal settings ---
    VkSurfaceFormatKHR surfaceFormat = chooseSwapSurfaceFormat(support.formats);
    VkPresentModeKHR presentMode = chooseSwapPresentMode(support.presentModes);
    VkExtent2D extent = chooseSwapExtent(support.capabilities, window);

    // --- Choose image count ---
    // Request one more than minimum for better pipelining.
    // The driver may give us more images than requested.
    uint32_t imageCount = support.capabilities.minImageCount + 1;

    // maxImageCount == 0 means "no limit"
    if (support.capabilities.maxImageCount > 0 &&
        imageCount > support.capabilities.maxImageCount) {
        imageCount = support.capabilities.maxImageCount;
    }

    // --- Fill the create info ---
    VkSwapchainCreateInfoKHR createInfo{};
    createInfo.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
    createInfo.surface = surface;
    createInfo.minImageCount = imageCount;
    createInfo.imageFormat = surfaceFormat.format;
    createInfo.imageColorSpace = surfaceFormat.colorSpace;
    createInfo.imageExtent = extent;
    createInfo.imageArrayLayers = 1;  // 1 unless doing stereoscopic 3D (VR)
    // COLOR_ATTACHMENT_BIT = we render directly to these images
    createInfo.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;

    // --- Image sharing mode ---
    // If graphics and present queues are different families, images must be
    // shared between them. CONCURRENT is simpler but slightly less performant.
    // EXCLUSIVE requires explicit ownership transfers (not worth the complexity
    // for a learning project).
    uint32_t queueFamilyIndices[] = {graphicsFamily, presentFamily};

    if (graphicsFamily != presentFamily) {
        createInfo.imageSharingMode = VK_SHARING_MODE_CONCURRENT;
        createInfo.queueFamilyIndexCount = 2;
        createInfo.pQueueFamilyIndices = queueFamilyIndices;
    } else {
        // Same queue family for both: no sharing needed (most common on Apple GPUs)
        createInfo.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
        createInfo.queueFamilyIndexCount = 0;
        createInfo.pQueueFamilyIndices = nullptr;
    }

    // No pre-transform (rotation/flip) - use the surface's current transform
    createInfo.preTransform = support.capabilities.currentTransform;

    // Don't blend with other windows in the window system
    createInfo.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;

    createInfo.presentMode = presentMode;

    // Clipped = don't render pixels obscured by other windows (optimization)
    createInfo.clipped = VK_TRUE;

    // oldSwapchain: used when recreating the swapchain (e.g., window resize).
    // VK_NULL_HANDLE for the first creation.
    createInfo.oldSwapchain = VK_NULL_HANDLE;

    // --- Create the swapchain ---
    VkSwapchainKHR swapchain;
    VK_CHECK(vkCreateSwapchainKHR(device, &createInfo, nullptr, &swapchain));

    // --- Retrieve swapchain images ---
    // The swapchain creates and owns these images. We just get handles to them.
    // Note: the actual count may differ from our requested minImageCount.
    vkGetSwapchainImagesKHR(device, swapchain, &imageCount, nullptr);
    swapchainImages.resize(imageCount);
    vkGetSwapchainImagesKHR(device, swapchain, &imageCount,
                             swapchainImages.data());

    // Store the format and extent for use by other parts of the engine
    swapchainFormat = surfaceFormat.format;
    swapchainExtent = extent;

    std::cout << "[Engine] Swapchain created: " << extent.width << "x"
              << extent.height << ", " << imageCount << " images" << std::endl;

    return swapchain;
}

// ==============================================================================
// Create Image Views
// ==============================================================================
// An image view describes how to access a VkImage. Even though swapchain
// images are simple 2D color images, Vulkan requires the explicit description
// because images can have multiple layers (cubemaps, arrays), mip levels,
// and different formats.
std::vector<VkImageView> createImageViews(VkDevice device,
                                           const std::vector<VkImage>& images,
                                           VkFormat format) {
    std::vector<VkImageView> imageViews(images.size());

    for (size_t i = 0; i < images.size(); i++) {
        VkImageViewCreateInfo createInfo{};
        createInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        createInfo.image = images[i];

        // Treat it as a 2D image (not 1D, 3D, cube, or array)
        createInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
        createInfo.format = format;

        // Component swizzle: remap color channels. IDENTITY = no remapping.
        createInfo.components.r = VK_COMPONENT_SWIZZLE_IDENTITY;
        createInfo.components.g = VK_COMPONENT_SWIZZLE_IDENTITY;
        createInfo.components.b = VK_COMPONENT_SWIZZLE_IDENTITY;
        createInfo.components.a = VK_COMPONENT_SWIZZLE_IDENTITY;

        // Subresource range: which part of the image to view
        createInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        createInfo.subresourceRange.baseMipLevel = 0;    // Start at mip level 0
        createInfo.subresourceRange.levelCount = 1;      // Only 1 mip level
        createInfo.subresourceRange.baseArrayLayer = 0;  // First (and only) layer
        createInfo.subresourceRange.layerCount = 1;      // Only 1 layer

        VK_CHECK(vkCreateImageView(device, &createInfo, nullptr,
                                    &imageViews[i]));
    }

    std::cout << "[Engine] Created " << imageViews.size() << " image views"
              << std::endl;

    return imageViews;
}

} // namespace engine
