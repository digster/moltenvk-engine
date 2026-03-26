#pragma once

// ==============================================================================
// Physical Device + Logical Device + Queues
// ==============================================================================
// After creating a Vulkan instance, you need to select a GPU (physical device)
// and create a logical device to interface with it.
//
// PHYSICAL DEVICE vs LOGICAL DEVICE:
//   - Physical device: The actual GPU hardware. You query it for properties
//     (name, limits, supported features) but you don't "create" it.
//   - Logical device: Your application's connection to the physical device.
//     It is the object you use for all subsequent Vulkan operations (creating
//     buffers, pipelines, command pools, etc.). Multiple applications can each
//     have their own logical device for the same physical GPU.
//
// QUEUE FAMILIES:
//   GPUs organize their work into "queue families". Each family supports
//   certain operations:
//     - Graphics: rendering commands (what we need for drawing)
//     - Compute: general-purpose GPU computation
//     - Transfer: memory copy operations
//     - Present: displaying rendered images on screen
//
//   We need a queue family that supports both Graphics and Present operations.
//   On Apple Silicon GPUs, all queue families typically support both, but we
//   check explicitly for correctness.
//
// MOLTENVK PORTABILITY SUBSET:
//   MoltenVK cannot implement every Vulkan feature because Metal has different
//   capabilities. The VK_KHR_portability_subset extension advertises which
//   features are NOT available. We MUST enable this extension on macOS or
//   device creation will fail.
// ==============================================================================

#include <vulkan/vulkan.h>

#include <optional>
#include <vector>

namespace engine {

// Stores the queue family indices we need for our application.
// We use std::optional because a valid queue family index could be 0,
// so we need a way to distinguish "not found yet" from "found at index 0".
struct QueueFamilyIndices {
    std::optional<uint32_t> graphicsFamily;  // Can execute draw commands
    std::optional<uint32_t> presentFamily;   // Can present to a surface

    // Returns true when we have found all required queue families
    bool isComplete() const {
        return graphicsFamily.has_value() && presentFamily.has_value();
    }
};

// Finds queue families that support the operations we need.
// Iterates over all queue families of the device and records which ones
// support graphics and presentation.
QueueFamilyIndices findQueueFamilies(VkPhysicalDevice device,
                                     VkSurfaceKHR surface);

// Selects the best available GPU.
// On macOS with Apple Silicon, there is typically one GPU (the integrated
// Apple GPU). The function checks each GPU for:
//   1. Required queue family support (graphics + present)
//   2. Required device extensions (swapchain + portability subset)
//   3. Adequate swapchain support (at least one format and present mode)
VkPhysicalDevice pickPhysicalDevice(VkInstance instance,
                                    VkSurfaceKHR surface);

// Creates a logical device and retrieves queue handles.
// The logical device is configured with:
//   - Queue(s) for graphics and presentation
//   - Required device extensions
//   - No special features (we add them as we need them in later lessons)
//
// Out parameters:
//   graphicsQueue - handle to the graphics/present queue
//   presentQueue  - handle to the present queue (may be same as graphics)
VkDevice createLogicalDevice(VkPhysicalDevice physicalDevice,
                             QueueFamilyIndices indices,
                             VkQueue& graphicsQueue,
                             VkQueue& presentQueue);

} // namespace engine
