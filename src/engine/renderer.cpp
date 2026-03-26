// ==============================================================================
// Renderer — Implementation
// ==============================================================================

#include "engine/renderer.h"
#include "engine/utils.h"

#include <iostream>

namespace engine {

// ==============================================================================
// Create Framebuffers
// ==============================================================================
// A framebuffer is the concrete instantiation of a render pass — it says
// "for this render pass, use THIS specific image as the color attachment."
//
// Since we have multiple swapchain images (e.g., 3 for triple buffering),
// we need one framebuffer per image. When drawing a frame, we select the
// framebuffer that corresponds to the acquired swapchain image.
std::vector<VkFramebuffer> createFramebuffers(
    VkDevice device,
    VkRenderPass renderPass,
    const std::vector<VkImageView>& imageViews,
    VkExtent2D extent)
{
    std::vector<VkFramebuffer> framebuffers(imageViews.size());

    for (size_t i = 0; i < imageViews.size(); i++) {
        // The attachments array maps to the render pass attachment indices.
        // We have 1 attachment (color), so this array has 1 element.
        VkImageView attachments[] = { imageViews[i] };

        VkFramebufferCreateInfo framebufferInfo{};
        framebufferInfo.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
        framebufferInfo.renderPass = renderPass;
        framebufferInfo.attachmentCount = 1;
        framebufferInfo.pAttachments = attachments;
        framebufferInfo.width = extent.width;
        framebufferInfo.height = extent.height;
        framebufferInfo.layers = 1;  // Not a layered framebuffer

        VK_CHECK(vkCreateFramebuffer(device, &framebufferInfo, nullptr,
                                      &framebuffers[i]));
    }

    std::cout << "[Engine] Created " << framebuffers.size() << " framebuffers"
              << std::endl;

    return framebuffers;
}

// ==============================================================================
// Create Command Pool
// ==============================================================================
// Command pools manage the memory for command buffers. You create a pool for
// a specific queue family, then allocate command buffers from it.
//
// VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT:
//   Allows individual command buffers to be reset and re-recorded.
//   Without this, you would need to reset the entire pool at once.
//   We need this because we re-record each frame's command buffer every frame.
VkCommandPool createCommandPool(VkDevice device, uint32_t graphicsFamily) {
    VkCommandPoolCreateInfo poolInfo{};
    poolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    poolInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    poolInfo.queueFamilyIndex = graphicsFamily;

    VkCommandPool commandPool;
    VK_CHECK(vkCreateCommandPool(device, &poolInfo, nullptr, &commandPool));

    std::cout << "[Engine] Command pool created" << std::endl;

    return commandPool;
}

// ==============================================================================
// Create Command Buffers
// ==============================================================================
// Allocates command buffers from the pool. We need one per frame in flight
// so that we can record the next frame while the previous is still executing.
//
// PRIMARY vs SECONDARY command buffers:
//   PRIMARY: Can be submitted directly to a queue. This is what we use.
//   SECONDARY: Cannot be submitted directly; instead, they are "called" from
//              a primary buffer. Used for multi-threaded recording.
std::vector<VkCommandBuffer> createCommandBuffers(VkDevice device,
                                                    VkCommandPool commandPool,
                                                    uint32_t count) {
    std::vector<VkCommandBuffer> commandBuffers(count);

    VkCommandBufferAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    allocInfo.commandPool = commandPool;
    allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    allocInfo.commandBufferCount = count;

    VK_CHECK(vkAllocateCommandBuffers(device, &allocInfo,
                                       commandBuffers.data()));

    std::cout << "[Engine] Allocated " << count << " command buffers"
              << std::endl;

    return commandBuffers;
}

// ==============================================================================
// Record Command Buffer
// ==============================================================================
// This is where the actual DRAWING happens! We record a sequence of commands
// that the GPU will execute:
//
//   1. Begin command buffer recording
//   2. Begin the render pass (binds the framebuffer, sets clear color)
//   3. Bind the graphics pipeline
//   4. Set the viewport and scissor (dynamic state)
//   5. Draw! (3 vertices = 1 triangle)
//   6. End the render pass
//   7. End command buffer recording
//
// After recording, these commands don't execute yet — they wait until we
// submit the command buffer to a queue.
void recordCommandBuffer(VkCommandBuffer commandBuffer,
                          VkRenderPass renderPass,
                          VkFramebuffer framebuffer,
                          VkPipeline graphicsPipeline,
                          VkExtent2D extent) {
    // --- Begin recording ---
    VkCommandBufferBeginInfo beginInfo{};
    beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    // No special flags. ONE_TIME_SUBMIT_BIT would be used if this buffer
    // is recorded and submitted only once, which is an optimization hint.
    beginInfo.flags = 0;

    VK_CHECK(vkBeginCommandBuffer(commandBuffer, &beginInfo));

    // --- Begin render pass ---
    VkRenderPassBeginInfo renderPassInfo{};
    renderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    renderPassInfo.renderPass = renderPass;
    renderPassInfo.framebuffer = framebuffer;

    // Render area: the region of the framebuffer to render to
    renderPassInfo.renderArea.offset = {0, 0};
    renderPassInfo.renderArea.extent = extent;

    // Clear color: dark gray background.
    // This is used by the LOAD_OP_CLEAR we specified in the render pass.
    // RGBA format: {R, G, B, A}
    VkClearValue clearColor = {{{0.1f, 0.1f, 0.1f, 1.0f}}};
    renderPassInfo.clearValueCount = 1;
    renderPassInfo.pClearValues = &clearColor;

    // CONTENTS_INLINE means all commands are recorded directly in this primary
    // command buffer (not in secondary buffers).
    vkCmdBeginRenderPass(commandBuffer, &renderPassInfo,
                          VK_SUBPASS_CONTENTS_INLINE);

    // --- Bind the graphics pipeline ---
    // This activates our pipeline with all its shaders and state.
    vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
                       graphicsPipeline);

    // --- Set dynamic state: viewport ---
    // The viewport transforms normalized device coordinates to pixel coordinates.
    // minDepth/maxDepth define the depth range in the framebuffer.
    VkViewport viewport{};
    viewport.x = 0.0f;
    viewport.y = 0.0f;
    viewport.width = static_cast<float>(extent.width);
    viewport.height = static_cast<float>(extent.height);
    viewport.minDepth = 0.0f;
    viewport.maxDepth = 1.0f;
    vkCmdSetViewport(commandBuffer, 0, 1, &viewport);

    // --- Set dynamic state: scissor ---
    // The scissor rectangle clips rendering. Anything outside is discarded.
    // We set it to the full extent (no clipping).
    VkRect2D scissor{};
    scissor.offset = {0, 0};
    scissor.extent = extent;
    vkCmdSetScissor(commandBuffer, 0, 1, &scissor);

    // --- THE DRAW CALL ---
    // This is it! The actual command that draws our triangle.
    //   vertexCount:   3 (three vertices = one triangle)
    //   instanceCount: 1 (one copy of the triangle)
    //   firstVertex:   0 (start at vertex index 0)
    //   firstInstance: 0 (start at instance 0)
    //
    // The vertex shader runs 3 times (once per vertex), using gl_VertexIndex
    // (0, 1, 2) to look up positions and colors from its hardcoded arrays.
    vkCmdDraw(commandBuffer, 3, 1, 0, 0);

    // --- End render pass and command buffer ---
    vkCmdEndRenderPass(commandBuffer);
    VK_CHECK(vkEndCommandBuffer(commandBuffer));
}

// ==============================================================================
// Create Synchronization Objects
// ==============================================================================
// We need per-frame sync objects to coordinate CPU and GPU work.
//
// For each frame in flight, we create:
//   - imageAvailableSemaphore: the GPU signals this when it has acquired
//     a swapchain image (so we know we can render to it)
//   - renderFinishedSemaphore: the GPU signals this when rendering is complete
//     (so we know we can present the image)
//   - inFlightFence: the CPU waits on this before reusing the frame's resources
//     (prevents overwriting data the GPU is still using)
//
// The fences start SIGNALED so that the very first frame doesn't wait forever
// (there is no "previous frame" to signal the fence initially).
std::vector<FrameSyncObjects> createSyncObjects(VkDevice device, uint32_t count) {
    std::vector<FrameSyncObjects> syncObjects(count);

    VkSemaphoreCreateInfo semaphoreInfo{};
    semaphoreInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;

    VkFenceCreateInfo fenceInfo{};
    fenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
    // Start signaled so the first frame doesn't block forever
    fenceInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT;

    for (uint32_t i = 0; i < count; i++) {
        VK_CHECK(vkCreateSemaphore(device, &semaphoreInfo, nullptr,
                                    &syncObjects[i].imageAvailableSemaphore));
        VK_CHECK(vkCreateSemaphore(device, &semaphoreInfo, nullptr,
                                    &syncObjects[i].renderFinishedSemaphore));
        VK_CHECK(vkCreateFence(device, &fenceInfo, nullptr,
                                &syncObjects[i].inFlightFence));
    }

    std::cout << "[Engine] Created sync objects for " << count
              << " frames (matched to swapchain image count)" << std::endl;

    return syncObjects;
}

} // namespace engine
