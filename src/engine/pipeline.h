#pragma once

// ==============================================================================
// Render Pass + Graphics Pipeline
// ==============================================================================
// The graphics pipeline is the heart of Vulkan rendering. It defines the
// entire journey of your data from vertices to pixels on screen.
//
// RENDER PASS:
//   A render pass describes the structure of a rendering operation:
//   - What images (attachments) are used (color, depth, stencil)
//   - How they are loaded at the start (clear, preserve, don't care)
//   - How they are stored at the end (store, don't care)
//   - What subpasses exist (we use just one for the hello triangle)
//
//   Think of it as a "recipe" — it describes the steps but doesn't execute them.
//
// GRAPHICS PIPELINE:
//   The pipeline is a massive, pre-compiled state object that tells the GPU
//   exactly how to process vertices and produce pixels. It includes:
//
//   ┌─────────────────────────────────────────────────────────────┐
//   │                    GRAPHICS PIPELINE                        │
//   │                                                             │
//   │  Vertex Input ──> Input Assembly ──> VERTEX SHADER          │
//   │                                          │                  │
//   │  Viewport/Scissor ──> Rasterization ──> FRAGMENT SHADER     │
//   │                                          │                  │
//   │  Color Blending ──> Framebuffer Output                      │
//   │                                                             │
//   │  Stages in CAPS are programmable (shaders you write)        │
//   │  Stages in lowercase are fixed-function (you configure)     │
//   └─────────────────────────────────────────────────────────────┘
//
//   Vulkan pipelines are immutable once created. If you want different settings
//   (e.g., wireframe mode), you create a separate pipeline. This design allows
//   the GPU driver to heavily optimize each pipeline at creation time.
//
// SHADER MODULES:
//   GLSL source code is compiled to SPIR-V binary format offline (by glslc).
//   At runtime, we load the .spv binary and wrap it in a VkShaderModule.
//   The shader module is only needed during pipeline creation and can be
//   destroyed immediately after.
// ==============================================================================

#include <vulkan/vulkan.h>

#include <vector>

namespace engine {

// Creates a VkShaderModule from compiled SPIR-V bytecode.
// The caller is responsible for destroying it with vkDestroyShaderModule().
// Typically destroyed immediately after pipeline creation.
VkShaderModule createShaderModule(VkDevice device,
                                   const std::vector<char>& code);

// Creates a render pass that describes how we render to the swapchain images.
// For the hello triangle:
//   - 1 color attachment (the swapchain image)
//   - Load: clear to a background color
//   - Store: keep the rendered result
//   - 1 subpass that writes to the color attachment
VkRenderPass createRenderPass(VkDevice device, VkFormat swapchainFormat);

// Creates the full graphics pipeline and its layout.
// This is the largest creation function in the codebase. Each parameter
// of the pipeline is a separate struct that configures one stage.
//
// Parameters:
//   device          - logical device
//   renderPass      - the render pass this pipeline will be used with
//   swapchainExtent - viewport/scissor dimensions
//   pipelineLayout  - [out] the pipeline layout handle
//
// Returns:
//   The VkPipeline handle. Caller destroys with vkDestroyPipeline().
VkPipeline createGraphicsPipeline(VkDevice device,
                                    VkRenderPass renderPass,
                                    VkExtent2D swapchainExtent,
                                    VkPipelineLayout& pipelineLayout);

} // namespace engine
