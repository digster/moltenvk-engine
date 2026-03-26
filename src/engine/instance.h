#pragma once

// ==============================================================================
// Vulkan Instance + Debug Messenger
// ==============================================================================
// The Vulkan Instance is the very first Vulkan object you create. It represents
// your application's connection to the Vulkan library. Think of it as the
// "handshake" between your app and the GPU driver.
//
// WHAT IS AN INSTANCE?
//   In OpenGL, there is hidden global state managed for you. Vulkan has none of
//   that. The instance is the explicit root object that everything else hangs off
//   of. You tell it:
//     - Who you are (app name, version)
//     - What Vulkan version you need
//     - What extensions you want (extra features beyond the base API)
//     - What validation layers to enable (debug error checking)
//
// WHAT IS A DEBUG MESSENGER?
//   Vulkan is designed for maximum performance, so by default it does almost no
//   error checking. The Khronos validation layers are an optional middleware that
//   intercepts every Vulkan call and checks for errors. The debug messenger is
//   how those error messages get routed to your application (we print them to
//   stderr). You should ALWAYS enable validation during development.
//
// WHY MOLTENVK NEEDS SPECIAL EXTENSIONS:
//   MoltenVK is not a native Vulkan driver; it translates Vulkan calls to Apple's
//   Metal API. Because of this, it cannot support 100% of the Vulkan spec and is
//   classified as a "portability" driver. To see MoltenVK GPUs, you must:
//     1. Enable the VK_KHR_portability_enumeration extension
//     2. Set the VK_INSTANCE_CREATE_ENUMERATE_PORTABILITY_BIT_KHR flag
//   Without these, vkEnumeratePhysicalDevices returns 0 devices on macOS.
// ==============================================================================

#include <vulkan/vulkan.h>

#include <vector>

namespace engine {

// --- Instance Creation ---
// Creates a VkInstance with all required extensions for macOS/MoltenVK
// and optional validation layer support.
//
// Parameters:
//   enableValidation - if true, enables the Khronos validation layers
//
// Returns:
//   A valid VkInstance handle. The caller is responsible for destroying it
//   with vkDestroyInstance() during cleanup.
VkInstance createInstance(bool enableValidation);

// --- Debug Messenger ---
// Sets up the validation layer message callback.
// Must be called AFTER createInstance() and only if validation is enabled.
//
// The debug messenger intercepts validation messages and routes them to our
// debugCallback function, which prints them to stderr.
//
// Note: vkCreateDebugUtilsMessengerEXT is an extension function, so it is
// not loaded by default. We must look it up via vkGetInstanceProcAddr().
VkDebugUtilsMessengerEXT createDebugMessenger(VkInstance instance);

// Destroys the debug messenger. Must be called BEFORE vkDestroyInstance().
// Also uses vkGetInstanceProcAddr() to load the destroy function.
void destroyDebugMessenger(VkInstance instance,
                           VkDebugUtilsMessengerEXT debugMessenger);

// Checks if the Khronos validation layer is available on this system.
// Returns false if the vulkan-validationlayers package is not installed.
bool checkValidationLayerSupport();

} // namespace engine
