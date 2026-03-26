#pragma once

// ==============================================================================
// Renderer — Framebuffers, Command Buffers, Synchronization, Drawing
// ==============================================================================
// This module handles the actual rendering: recording GPU commands and
// managing the frame-by-frame drawing loop.
//
// FRAMEBUFFERS:
//   A framebuffer binds specific image views to a render pass's attachment
//   slots. Since the render pass is a "blueprint" and the swapchain has
//   multiple images, we need one framebuffer per swapchain image.
//
// COMMAND BUFFERS:
//   Vulkan does not have direct draw calls. Instead, you RECORD commands
//   into a command buffer (like a to-do list for the GPU), then SUBMIT
//   that buffer to a queue for execution. This design allows:
//     - Recording commands on multiple CPU threads
//     - Reusing command buffers across frames
//     - Batching work for efficient GPU utilization
//
// SYNCHRONIZATION:
//   The CPU and GPU run in parallel. Without synchronization, the CPU might
//   overwrite data the GPU is still reading, or present an image before
//   rendering is complete. Vulkan provides two sync primitives:
//
//   Semaphores (GPU-GPU sync):
//     Signal one operation is done before another begins.
//     Example: "Don't present until rendering is complete."
//
//   Fences (CPU-GPU sync):
//     The CPU can wait for a GPU operation to complete.
//     Example: "Don't start recording frame N+2 until frame N is done."
//
// FRAMES IN FLIGHT:
//   We use 2 frames in flight — while the GPU renders frame N, the CPU
//   prepares frame N+1. This keeps both CPU and GPU busy.
//
//   Frame timeline:
//     CPU: [record F0][record F1][wait F0][record F2][wait F1]...
//     GPU:            [render F0]         [render F1]         ...
// ==============================================================================

#include <vulkan/vulkan.h>

#include <vector>

namespace engine {

// Maximum number of frames that can be in-flight simultaneously.
// 2 = while GPU renders one frame, CPU prepares the next.
// Higher values use more memory but keep the GPU busier.
constexpr int MAX_FRAMES_IN_FLIGHT = 2;

// Creates one framebuffer per swapchain image view.
// Each framebuffer connects an image view to the render pass.
std::vector<VkFramebuffer> createFramebuffers(
    VkDevice device,
    VkRenderPass renderPass,
    const std::vector<VkImageView>& imageViews,
    VkExtent2D extent);

// Creates a command pool for the graphics queue family.
// Command pools are the memory allocator for command buffers.
// The RESET_COMMAND_BUFFER_BIT flag allows individual buffers to be re-recorded.
VkCommandPool createCommandPool(VkDevice device, uint32_t graphicsFamily);

// Allocates command buffers from the pool (one per frame in flight).
std::vector<VkCommandBuffer> createCommandBuffers(
    VkDevice device,
    VkCommandPool commandPool,
    uint32_t count);

// Records drawing commands into a command buffer for a specific frame.
// This is where the actual draw call lives!
void recordCommandBuffer(VkCommandBuffer commandBuffer,
                          VkRenderPass renderPass,
                          VkFramebuffer framebuffer,
                          VkPipeline graphicsPipeline,
                          VkExtent2D extent);

// Per-frame synchronization objects
struct FrameSyncObjects {
    VkSemaphore imageAvailableSemaphore;  // GPU signals when swapchain image is ready
    VkSemaphore renderFinishedSemaphore;  // GPU signals when rendering is done
    VkFence inFlightFence;                // CPU waits on this before reusing the frame
};

// Creates sync objects — one set per swapchain image.
// Using per-image sync objects avoids semaphore reuse issues when the
// swapchain image count exceeds MAX_FRAMES_IN_FLIGHT.
std::vector<FrameSyncObjects> createSyncObjects(VkDevice device, uint32_t count);

} // namespace engine
