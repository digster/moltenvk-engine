#pragma once

// ==============================================================================
// Swapchain + Image Views
// ==============================================================================
// The swapchain is the bridge between Vulkan rendering and what you see on
// screen. It manages a set of images (typically 2-3) that cycle between:
//
//   1. Being rendered to by Vulkan
//   2. Being displayed on the screen
//
// DOUBLE BUFFERING vs TRIPLE BUFFERING:
//   - Double buffering (2 images): While one image is displayed, the GPU
//     renders to the other. Simple, but the GPU may idle waiting for vsync.
//   - Triple buffering (3 images): The GPU can always be rendering to an
//     image, even while one is displayed and another is waiting. This
//     reduces latency at the cost of slightly more memory.
//
// PRESENT MODES (how frames are delivered to the display):
//   - FIFO (VSync): Frames wait in a queue for the next display refresh.
//     No tearing, but may add latency. Always available.
//   - MAILBOX (Triple-buffered VSync): Like FIFO, but if the queue is full,
//     the newest frame replaces the waiting one. Low latency, no tearing.
//   - IMMEDIATE: Frames are displayed instantly. Lowest latency but may tear.
//
// IMAGE VIEWS:
//   VkImage is a raw GPU image resource. To actually use it (as a render
//   target, texture, etc.), you need a VkImageView that describes how to
//   interpret the image data (format, which layers/mip levels to access, etc.).
// ==============================================================================

#include <vulkan/vulkan.h>

#include <vector>

// Forward declare GLFWwindow to avoid including GLFW in the header.
// The actual definition comes from GLFW/glfw3.h in the .cpp file.
struct GLFWwindow;

namespace engine {

// Holds the capabilities of a physical device's swapchain support for a surface.
// We query this to choose optimal settings for our swapchain.
struct SwapchainSupportDetails {
    VkSurfaceCapabilitiesKHR capabilities;           // Min/max images, extent, etc.
    std::vector<VkSurfaceFormatKHR> formats;         // Available color formats
    std::vector<VkPresentModeKHR> presentModes;      // Available presentation modes
};

// Queries what swapchain configurations the device supports for our surface.
SwapchainSupportDetails querySwapchainSupport(VkPhysicalDevice device,
                                               VkSurfaceKHR surface);

// Creates the swapchain with optimal settings for the current system.
// Returns the swapchain handle and populates the out-parameters with
// the actual format and extent chosen (needed by later stages).
//
// Parameters:
//   device         - logical device
//   physicalDevice - for querying swapchain support
//   surface        - the window surface
//   graphicsFamily - graphics queue family index
//   presentFamily  - present queue family index
//   swapchainImages - [out] filled with swapchain image handles
//   swapchainFormat - [out] the chosen image format
//   swapchainExtent - [out] the chosen image dimensions
VkSwapchainKHR createSwapchain(VkDevice device,
                                VkPhysicalDevice physicalDevice,
                                VkSurfaceKHR surface,
                                uint32_t graphicsFamily,
                                uint32_t presentFamily,
                                GLFWwindow* window,
                                std::vector<VkImage>& swapchainImages,
                                VkFormat& swapchainFormat,
                                VkExtent2D& swapchainExtent);

// Creates image views for each swapchain image.
// One image view per swapchain image, all using the same format.
std::vector<VkImageView> createImageViews(VkDevice device,
                                           const std::vector<VkImage>& images,
                                           VkFormat format);

} // namespace engine
