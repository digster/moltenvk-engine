// ==============================================================================
// Engine — Implementation
// ==============================================================================
// This file ties everything together. It calls the creation functions from
// each module in the correct order, runs the render loop, and cleans up.
//
// THE VULKAN INITIALIZATION CHAIN:
//   Each step depends on the previous one:
//
//   Instance ──> Surface ──> Physical Device ──> Logical Device
//       │                                            │
//       └── Debug Messenger                          │
//                                                    ▼
//                               Swapchain ──> Image Views
//                                    │
//                                    ▼
//                              Render Pass ──> Graphics Pipeline
//                                    │
//                                    ▼
//                              Framebuffers ──> Command Pool ──> Command Buffers
//                                                                     │
//                                                                     ▼
//                                                              Sync Objects
//
//   This is why Vulkan feels verbose — there are genuine dependencies between
//   all these objects, and Vulkan makes them explicit rather than hiding them.
// ==============================================================================

#include "engine/engine.h"
#include "engine/device.h"
#include "engine/instance.h"
#include "engine/pipeline.h"
#include "engine/renderer.h"
#include "engine/swapchain.h"
#include "engine/utils.h"

#include <iostream>
#include <stdexcept>

namespace engine {

// ==============================================================================
// Run
// ==============================================================================
void Engine::run() {
    init();
    mainLoop();
    cleanup();
}

// ==============================================================================
// Initialize All Vulkan Objects
// ==============================================================================
void Engine::init() {
    std::cout << "========================================" << std::endl;
    std::cout << " MoltenVK Hello Triangle Engine v0.1.0" << std::endl;
    std::cout << "========================================" << std::endl;

    // --- Step 1: GLFW Window ---
    // GLFW must be initialized before creating a Vulkan instance because
    // glfwGetRequiredInstanceExtensions() (called during instance creation)
    // requires GLFW to be initialized first.
    glfwInit();
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);  // Don't create an OpenGL context
    glfwWindowHint(GLFW_RESIZABLE, GLFW_FALSE);      // Disable resize (requires swapchain recreation)

    window_ = glfwCreateWindow(WIDTH, HEIGHT, "MoltenVK Hello Triangle",
                                nullptr, nullptr);
    if (!window_) {
        throw std::runtime_error("Failed to create GLFW window");
    }
    std::cout << "[Engine] Window created (" << WIDTH << "x" << HEIGHT << ")"
              << std::endl;

    // --- Step 2: Vulkan Instance ---
    // Creates the Vulkan instance with MoltenVK portability extensions
    // and optional validation layers.
    instance_ = createInstance(enableValidation_);

    // --- Step 3: Debug Messenger ---
    // Set up validation layer message routing (only in debug builds)
    if (enableValidation_) {
        debugMessenger_ = createDebugMessenger(instance_);
    }

    // --- Step 4: Window Surface ---
    // The surface is the connection between the Vulkan instance and the
    // GLFW window. GLFW handles the platform-specific surface creation
    // (Metal surface on macOS, Win32 surface on Windows, etc.)
    VK_CHECK(glfwCreateWindowSurface(instance_, window_, nullptr, &surface_));
    std::cout << "[Engine] Window surface created" << std::endl;

    // --- Step 5: Physical Device (GPU) ---
    // Select a suitable GPU that supports everything we need.
    physicalDevice_ = pickPhysicalDevice(instance_, surface_);

    // --- Step 6: Logical Device + Queues ---
    // Create our application's interface to the GPU and get queue handles.
    QueueFamilyIndices queueIndices = findQueueFamilies(physicalDevice_,
                                                         surface_);
    device_ = createLogicalDevice(physicalDevice_, queueIndices,
                                   graphicsQueue_, presentQueue_);

    // --- Step 7: Swapchain ---
    // Create the image chain for double/triple buffering.
    swapchain_ = createSwapchain(device_, physicalDevice_, surface_,
                                  queueIndices.graphicsFamily.value(),
                                  queueIndices.presentFamily.value(),
                                  window_,
                                  swapchainImages_, swapchainFormat_,
                                  swapchainExtent_);

    // --- Step 8: Image Views ---
    // Create views for each swapchain image.
    swapchainImageViews_ = createImageViews(device_, swapchainImages_,
                                             swapchainFormat_);

    // --- Step 9: Render Pass ---
    // Define how rendering operations use the swapchain images.
    renderPass_ = createRenderPass(device_, swapchainFormat_);

    // --- Step 10: Graphics Pipeline ---
    // Create the pipeline with all shader and fixed-function state.
    graphicsPipeline_ = createGraphicsPipeline(device_, renderPass_,
                                                swapchainExtent_,
                                                pipelineLayout_);

    // --- Step 11: Framebuffers ---
    // Bind each swapchain image view to the render pass.
    framebuffers_ = createFramebuffers(device_, renderPass_,
                                        swapchainImageViews_,
                                        swapchainExtent_);

    // --- Step 12: Command Pool + Buffers ---
    // One command buffer per swapchain image (so each image has a dedicated buffer)
    commandPool_ = createCommandPool(device_,
                                      queueIndices.graphicsFamily.value());
    commandBuffers_ = createCommandBuffers(
        device_, commandPool_,
        static_cast<uint32_t>(swapchainImages_.size()));

    // --- Step 13: Sync Objects ---
    // One set of sync objects per swapchain image. This avoids the semaphore
    // reuse validation error that occurs when MAX_FRAMES_IN_FLIGHT < image count.
    syncObjects_ = createSyncObjects(device_,
                                      static_cast<uint32_t>(swapchainImages_.size()));

    std::cout << "========================================" << std::endl;
    std::cout << " Initialization complete! Entering render loop..." << std::endl;
    std::cout << "========================================" << std::endl;
}

// ==============================================================================
// Main Loop
// ==============================================================================
// The render loop runs until the user closes the window. Each iteration:
//   1. Poll OS events (keyboard, mouse, window close)
//   2. Draw a frame
void Engine::mainLoop() {
    while (!glfwWindowShouldClose(window_)) {
        glfwPollEvents();
        drawFrame();
    }

    // Wait for the GPU to finish all work before starting cleanup.
    // Without this, we might destroy resources the GPU is still using.
    vkDeviceWaitIdle(device_);
}

// ==============================================================================
// Draw Frame
// ==============================================================================
// This is the per-frame rendering logic. It follows a strict sequence:
//
//   1. Wait for the previous use of this frame slot to finish (fence)
//   2. Acquire the next swapchain image (may block until one is available)
//   3. Reset and re-record the command buffer for this frame
//   4. Submit the command buffer to the GPU (with sync objects)
//   5. Present the rendered image to the screen
//   6. Advance to the next frame slot
//
// The sync objects ensure that:
//   - We don't render to an image before it's available
//   - We don't present before rendering is complete
//   - We don't overwrite a frame's resources before the GPU is done with them
void Engine::drawFrame() {
    auto& sync = syncObjects_[currentFrame_];

    // --- Step 1: Wait for this frame slot's previous work to complete ---
    // The fence was signaled when the GPU finished the previous frame that
    // used this slot. UINT64_MAX = wait forever (no timeout).
    vkWaitForFences(device_, 1, &sync.inFlightFence, VK_TRUE, UINT64_MAX);

    // --- Step 2: Acquire next swapchain image ---
    // This gets the index of the next available image in the swapchain.
    // The imageAvailableSemaphore will be signaled when the image is ready.
    uint32_t imageIndex;
    vkAcquireNextImageKHR(device_, swapchain_, UINT64_MAX,
                           sync.imageAvailableSemaphore, VK_NULL_HANDLE,
                           &imageIndex);

    // Reset the fence just before submit (after wait, before GPU work)
    vkResetFences(device_, 1, &sync.inFlightFence);

    // --- Step 3: Record commands ---
    // Reset the command buffer (clear previous commands) and record new ones.
    vkResetCommandBuffer(commandBuffers_[currentFrame_], 0);
    recordCommandBuffer(commandBuffers_[currentFrame_],
                         renderPass_,
                         framebuffers_[imageIndex],
                         graphicsPipeline_,
                         swapchainExtent_);

    // --- Step 4: Submit to GPU ---
    VkSubmitInfo submitInfo{};
    submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;

    // Wait for the swapchain image to be available before rendering.
    // Specifically, wait at the color attachment output stage — the pipeline
    // can execute vertex shading while waiting, but must pause before
    // writing to the color attachment.
    VkSemaphore waitSemaphores[] = {sync.imageAvailableSemaphore};
    VkPipelineStageFlags waitStages[] = {
        VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT
    };
    submitInfo.waitSemaphoreCount = 1;
    submitInfo.pWaitSemaphores = waitSemaphores;
    submitInfo.pWaitDstStageMask = waitStages;

    // The command buffer to execute
    submitInfo.commandBufferCount = 1;
    submitInfo.pCommandBuffers = &commandBuffers_[currentFrame_];

    // Signal the renderFinishedSemaphore when rendering is complete.
    // The present operation will wait on this.
    VkSemaphore signalSemaphores[] = {sync.renderFinishedSemaphore};
    submitInfo.signalSemaphoreCount = 1;
    submitInfo.pSignalSemaphores = signalSemaphores;

    // Submit! The fence will be signaled when ALL submitted work completes.
    VK_CHECK(vkQueueSubmit(graphicsQueue_, 1, &submitInfo,
                            sync.inFlightFence));

    // --- Step 5: Present the rendered image ---
    VkPresentInfoKHR presentInfo{};
    presentInfo.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;

    // Wait for rendering to finish before presenting
    presentInfo.waitSemaphoreCount = 1;
    presentInfo.pWaitSemaphores = signalSemaphores;

    // Which swapchain and image to present
    VkSwapchainKHR swapchains[] = {swapchain_};
    presentInfo.swapchainCount = 1;
    presentInfo.pSwapchains = swapchains;
    presentInfo.pImageIndices = &imageIndex;

    vkQueuePresentKHR(presentQueue_, &presentInfo);

    // --- Step 6: Advance frame index ---
    // Cycle through all swapchain images (0, 1, 2, 0, 1, 2, ...)
    currentFrame_ = (currentFrame_ + 1) % syncObjects_.size();
}

// ==============================================================================
// Cleanup — Destroy Everything in Reverse Order
// ==============================================================================
// The destruction order MUST be the reverse of creation order.
// Destroying a parent object while children still reference it causes
// undefined behavior (validation layers will catch this as an error).
//
// General rules:
//   - Wait for GPU idle first
//   - Destroy children before parents
//   - VkPhysicalDevice is NOT destroyed (it is owned by the instance)
//   - VkQueue is NOT destroyed (it is owned by the device)
//   - VkSwapchainImage handles are NOT destroyed (owned by the swapchain)
//   - Command buffers are freed when the command pool is destroyed
void Engine::cleanup() {
    std::cout << "[Engine] Cleaning up..." << std::endl;

    // --- Sync objects ---
    for (auto& sync : syncObjects_) {
        vkDestroySemaphore(device_, sync.renderFinishedSemaphore, nullptr);
        vkDestroySemaphore(device_, sync.imageAvailableSemaphore, nullptr);
        vkDestroyFence(device_, sync.inFlightFence, nullptr);
    }

    // --- Command pool (automatically frees all allocated command buffers) ---
    vkDestroyCommandPool(device_, commandPool_, nullptr);

    // --- Framebuffers ---
    for (auto framebuffer : framebuffers_) {
        vkDestroyFramebuffer(device_, framebuffer, nullptr);
    }

    // --- Pipeline ---
    vkDestroyPipeline(device_, graphicsPipeline_, nullptr);
    vkDestroyPipelineLayout(device_, pipelineLayout_, nullptr);

    // --- Render pass ---
    vkDestroyRenderPass(device_, renderPass_, nullptr);

    // --- Image views ---
    for (auto imageView : swapchainImageViews_) {
        vkDestroyImageView(device_, imageView, nullptr);
    }

    // --- Swapchain ---
    vkDestroySwapchainKHR(device_, swapchain_, nullptr);

    // --- Logical device ---
    vkDestroyDevice(device_, nullptr);

    // --- Debug messenger (before instance) ---
    if (enableValidation_) {
        destroyDebugMessenger(instance_, debugMessenger_);
    }

    // --- Surface ---
    vkDestroySurfaceKHR(instance_, surface_, nullptr);

    // --- Instance (last Vulkan object to destroy) ---
    vkDestroyInstance(instance_, nullptr);

    // --- GLFW ---
    glfwDestroyWindow(window_);
    glfwTerminate();

    std::cout << "[Engine] Cleanup complete" << std::endl;
}

} // namespace engine
