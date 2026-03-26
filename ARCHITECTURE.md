# Architecture

## Overview

This is a Vulkan-based graphics engine for macOS that uses MoltenVK to translate Vulkan API calls to Apple's Metal API. The codebase is organized into 6 modules, each covering one conceptual area of the Vulkan graphics pipeline.

## Module Dependency Graph

```
main.cpp
  └── Engine (engine.h/cpp)
        ├── Instance (instance.h/cpp)     [Vulkan connection]
        ├── Device (device.h/cpp)         [GPU selection]
        ├── Swapchain (swapchain.h/cpp)   [Frame buffering]
        ├── Pipeline (pipeline.h/cpp)     [How to render]
        ├── Renderer (renderer.h/cpp)     [Actual rendering]
        └── Utils (utils.h/cpp)           [Shared helpers]
```

## Vulkan Object Dependency Chain

Objects are created in this order (and destroyed in reverse):

```
VkInstance
  ├── VkDebugUtilsMessengerEXT
  ├── VkSurfaceKHR (via GLFW)
  └── VkPhysicalDevice (enumerated, not created)
        └── VkDevice (logical device)
              ├── VkQueue (graphics + present)
              ├── VkSwapchainKHR
              │     └── VkImage[] (owned by swapchain)
              │           └── VkImageView[]
              ├── VkRenderPass
              │     └── VkPipeline + VkPipelineLayout
              ├── VkFramebuffer[] (one per swapchain image)
              ├── VkCommandPool
              │     └── VkCommandBuffer[]
              └── Sync Objects (semaphores + fences)
```

## Data Flow Per Frame

```
1. CPU: vkWaitForFences()          — Wait for previous frame to finish
2. CPU: vkAcquireNextImageKHR()    — Get next swapchain image index
3. CPU: vkResetCommandBuffer()     — Clear previous commands
4. CPU: Record commands:
         vkCmdBeginRenderPass()    — Bind framebuffer, clear screen
         vkCmdBindPipeline()       — Activate shaders + state
         vkCmdSetViewport/Scissor  — Set rendering region
         vkCmdDraw(3 vertices)     — Issue the draw call
         vkCmdEndRenderPass()
5. CPU: vkQueueSubmit()            — Send commands to GPU
6. GPU: Execute commands            — Vertex shader → Rasterizer → Fragment shader
7. CPU: vkQueuePresentKHR()        — Display the rendered image
```

## macOS/MoltenVK Specifics

MoltenVK is a Vulkan "portability" driver that translates Vulkan calls to Metal:

- **VK_KHR_portability_enumeration**: Must be enabled at instance creation with `VK_INSTANCE_CREATE_ENUMERATE_PORTABILITY_BIT_KHR`, or the Vulkan loader won't enumerate MoltenVK GPUs.
- **VK_KHR_portability_subset**: Must be enabled at device creation. Advertises which Vulkan features are unavailable through Metal.
- **Environment variables**: `VK_ICD_FILENAMES` and `VK_LAYER_PATH` must point to MoltenVK's ICD JSON and validation layer manifests respectively.

## Build System

CMake handles:
- Finding Vulkan, GLFW, and GLM via `find_package()`
- Compiling GLSL shaders to SPIR-V via `add_custom_command()` running `glslc`
- Building the main executable and test targets

Shader compilation is automatic — change a `.vert` or `.frag` file and `cmake --build build` recompiles it.

## Key Files

| File | Lines | Purpose |
|------|-------|---------|
| `src/engine/engine.cpp` | Orchestration | Init sequence, render loop, cleanup (reverse order) |
| `src/engine/instance.cpp` | Instance | MoltenVK portability, validation layers, debug messenger |
| `src/engine/device.cpp` | Device | GPU selection, queue families, portability subset |
| `src/engine/swapchain.cpp` | Swapchain | Format/present mode selection, image views |
| `src/engine/pipeline.cpp` | Pipeline | Render pass, all fixed-function stages, shader loading |
| `src/engine/renderer.cpp` | Renderer | Framebuffers, command recording, sync, draw calls |
| `src/engine/utils.cpp` | Utils | VK_CHECK macro, SPIR-V file reader |

## Synchronization Model

With 3 swapchain images, we use 3 sets of sync objects (1:1 mapping):

```
Frame slot 0: [fence_0] [semaphore_acquire_0] [semaphore_render_0]
Frame slot 1: [fence_1] [semaphore_acquire_1] [semaphore_render_1]
Frame slot 2: [fence_2] [semaphore_acquire_2] [semaphore_render_2]
```

- **Fences** (CPU-GPU): CPU waits on fence before reusing that frame slot
- **Acquire semaphore** (GPU-GPU): Signals when swapchain image is available
- **Render semaphore** (GPU-GPU): Signals when rendering is done (present waits on this)
