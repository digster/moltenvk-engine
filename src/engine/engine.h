#pragma once

// ==============================================================================
// Engine — Top-Level Orchestration
// ==============================================================================
// The Engine class owns all Vulkan resources and orchestrates the application
// lifecycle:
//
//   1. init()     — Create all Vulkan objects in dependency order
//   2. mainLoop() — Poll window events and draw frames until the window closes
//   3. cleanup()  — Destroy all resources in REVERSE creation order
//
// WHY REVERSE DESTRUCTION ORDER MATTERS:
//   Vulkan objects form a dependency tree. A pipeline depends on the render
//   pass, which depends on the device, which depends on the instance. If you
//   destroy a parent before its children, you get undefined behavior (usually
//   a crash or validation error). Always destroy in reverse order.
//
// MEMBER VARIABLES:
//   Every Vulkan handle is stored as a member variable so cleanup() can
//   destroy them. Vulkan handles are opaque pointers (VkInstance, VkDevice,
//   etc.) — they don't own memory in the C++ sense, so no RAII here.
//   We manage lifetime explicitly.
// ==============================================================================

#define GLFW_INCLUDE_VULKAN
#include <GLFW/glfw3.h>

#include "engine/renderer.h"

#include <vector>

namespace engine {

class Engine {
public:
    // Entry point: initializes everything, runs the render loop, cleans up.
    void run();

private:
    // --- Lifecycle Methods ---
    void init();       // Create all Vulkan objects
    void mainLoop();   // Render loop
    void cleanup();    // Destroy all objects (reverse order!)

    // --- Drawing ---
    // Called once per frame from mainLoop(). Handles acquiring a swapchain
    // image, recording/submitting commands, and presenting the result.
    void drawFrame();

    // --- Window ---
    GLFWwindow* window_ = nullptr;
    static constexpr uint32_t WIDTH = 800;
    static constexpr uint32_t HEIGHT = 600;

    // --- Vulkan Core Objects ---
    // Listed in creation order (destruction is reverse)
    VkInstance instance_ = VK_NULL_HANDLE;
    VkDebugUtilsMessengerEXT debugMessenger_ = VK_NULL_HANDLE;
    VkSurfaceKHR surface_ = VK_NULL_HANDLE;
    VkPhysicalDevice physicalDevice_ = VK_NULL_HANDLE;  // Not destroyed (owned by instance)
    VkDevice device_ = VK_NULL_HANDLE;

    // --- Queues ---
    // Queue handles are retrieved from the device, not created/destroyed.
    VkQueue graphicsQueue_ = VK_NULL_HANDLE;
    VkQueue presentQueue_ = VK_NULL_HANDLE;

    // --- Swapchain ---
    VkSwapchainKHR swapchain_ = VK_NULL_HANDLE;
    std::vector<VkImage> swapchainImages_;        // Owned by swapchain
    VkFormat swapchainFormat_;
    VkExtent2D swapchainExtent_;
    std::vector<VkImageView> swapchainImageViews_;

    // --- Pipeline ---
    VkRenderPass renderPass_ = VK_NULL_HANDLE;
    VkPipelineLayout pipelineLayout_ = VK_NULL_HANDLE;
    VkPipeline graphicsPipeline_ = VK_NULL_HANDLE;

    // --- Rendering ---
    std::vector<VkFramebuffer> framebuffers_;
    VkCommandPool commandPool_ = VK_NULL_HANDLE;
    std::vector<VkCommandBuffer> commandBuffers_;

    // --- Synchronization ---
    // We create one set of sync objects per swapchain image (not per
    // MAX_FRAMES_IN_FLIGHT). This avoids the common semaphore reuse bug where
    // a renderFinished semaphore is still held by the presentation engine
    // when we try to signal it again. By matching sync objects 1:1 with
    // swapchain images, each semaphore is only reused when its image cycles
    // back, which is guaranteed safe.
    std::vector<FrameSyncObjects> syncObjects_;
    uint32_t currentFrame_ = 0;  // Cycles through 0..swapchainImageCount-1

    // --- Validation ---
    // Enabled in debug builds, disabled in release for performance
#ifdef NDEBUG
    static constexpr bool enableValidation_ = false;
#else
    static constexpr bool enableValidation_ = true;
#endif
};

} // namespace engine
