// ==============================================================================
// Vulkan Instance + Debug Messenger — Implementation
// ==============================================================================
// This file is your first real contact with the Vulkan API. Every Vulkan
// function follows the same pattern:
//
//   1. Fill out a "create info" struct describing what you want
//   2. Call the vkCreate___() function
//   3. Check the VkResult return code
//
// This "fill struct, call function, check result" pattern repeats hundreds
// of times in a Vulkan application. Once you recognize it, Vulkan code
// becomes much easier to read.
// ==============================================================================

#include "engine/instance.h"
#include "engine/utils.h"

// GLFW_INCLUDE_VULKAN makes GLFW include vulkan.h for us and provides
// glfwGetRequiredInstanceExtensions() which returns the extensions needed
// for GLFW to create a window surface on this platform.
#define GLFW_INCLUDE_VULKAN
#include <GLFW/glfw3.h>

#include <cstring>
#include <iostream>
#include <vector>

namespace engine {

// --- Constants ---

// The validation layer name. This is the standard Khronos all-in-one layer
// that checks for API usage errors, memory issues, threading violations, etc.
static const char* VALIDATION_LAYER_NAME = "VK_LAYER_KHRONOS_validation";

// ==============================================================================
// Debug Callback
// ==============================================================================
// This function is called by the validation layers whenever they detect an
// issue. The signature is dictated by the Vulkan spec (VKAPI_ATTR, VKAPI_CALL).
//
// Parameters:
//   messageSeverity - how serious the message is (VERBOSE/INFO/WARNING/ERROR)
//   messageType     - what kind of issue (general/validation/performance)
//   pCallbackData   - the actual message text and related objects
//   pUserData       - custom data pointer (we don't use it)
//
// Returns:
//   VK_FALSE - tells Vulkan to NOT abort the call that triggered this message.
//   Returning VK_TRUE would abort the Vulkan call (useful for testing).
static VKAPI_ATTR VkBool32 VKAPI_CALL debugCallback(
    VkDebugUtilsMessageSeverityFlagBitsEXT messageSeverity,
    VkDebugUtilsMessageTypeFlagsEXT messageType,
    const VkDebugUtilsMessengerCallbackDataEXT* pCallbackData,
    void* pUserData)
{
    // Color-code by severity for readability in terminal
    const char* severity = "???";
    if (messageSeverity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT) {
        severity = "ERROR";
    } else if (messageSeverity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT) {
        severity = "WARNING";
    } else if (messageSeverity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_INFO_BIT_EXT) {
        severity = "INFO";
    } else {
        severity = "VERBOSE";
    }

    std::cerr << "[Vulkan " << severity << "] " << pCallbackData->pMessage
              << std::endl;

    return VK_FALSE;
}

// ==============================================================================
// Helper: Populate Debug Messenger Create Info
// ==============================================================================
// Extracted into a helper because we use this struct in TWO places:
//   1. When creating the debug messenger after instance creation
//   2. Chained into pNext of VkInstanceCreateInfo to catch errors DURING
//      instance creation itself (a clever Vulkan pattern)
static void populateDebugMessengerCreateInfo(
    VkDebugUtilsMessengerCreateInfoEXT& createInfo)
{
    createInfo = {};
    createInfo.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT;

    // Which severity levels to receive
    // We skip VERBOSE (too noisy) and INFO (mostly informational)
    createInfo.messageSeverity =
        VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT |
        VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;

    // Which message types to receive
    createInfo.messageType =
        VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT |
        VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
        VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;

    // Our callback function
    createInfo.pfnUserCallback = debugCallback;
    createInfo.pUserData = nullptr;
}

// ==============================================================================
// Check Validation Layer Support
// ==============================================================================
bool checkValidationLayerSupport() {
    // Ask Vulkan how many layers are available
    uint32_t layerCount = 0;
    vkEnumerateInstanceLayerProperties(&layerCount, nullptr);

    // Retrieve the layer details
    std::vector<VkLayerProperties> availableLayers(layerCount);
    vkEnumerateInstanceLayerProperties(&layerCount, availableLayers.data());

    // Search for our required validation layer
    for (const auto& layerProperties : availableLayers) {
        if (strcmp(VALIDATION_LAYER_NAME, layerProperties.layerName) == 0) {
            return true;
        }
    }

    return false;
}

// ==============================================================================
// Create Vulkan Instance
// ==============================================================================
VkInstance createInstance(bool enableValidation) {
    // --- Step 1: Check validation layer support ---
    if (enableValidation && !checkValidationLayerSupport()) {
        std::cerr << "[WARNING] Validation layers requested but not available. "
                  << "Install with: brew install vulkan-validationlayers"
                  << std::endl;
        enableValidation = false;
    }

    // --- Step 2: Application Info ---
    // This struct tells the Vulkan driver about our application.
    // The driver can use this info for optimizations (e.g., if it knows
    // your engine, it might enable specific workarounds).
    VkApplicationInfo appInfo{};
    appInfo.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;  // All Vulkan structs start with sType
    appInfo.pApplicationName = "MoltenVK Hello Triangle";
    appInfo.applicationVersion = VK_MAKE_VERSION(0, 1, 0);
    appInfo.pEngineName = "MoltenVK Engine";
    appInfo.engineVersion = VK_MAKE_VERSION(0, 1, 0);
    // VK_API_VERSION_1_0 is the safest choice for MoltenVK compatibility.
    // MoltenVK supports up to Vulkan 1.2 features, but 1.0 covers everything
    // we need for the hello triangle.
    appInfo.apiVersion = VK_API_VERSION_1_0;

    // --- Step 3: Gather Required Extensions ---
    // Extensions are Vulkan's plugin system. The base API is minimal;
    // features like window surfaces, debug utils, etc. are all extensions.

    // GLFW tells us which extensions it needs for window surface creation.
    // On macOS, this includes VK_MVK_macos_surface or VK_EXT_metal_surface.
    uint32_t glfwExtensionCount = 0;
    const char** glfwExtensions = glfwGetRequiredInstanceExtensions(&glfwExtensionCount);

    // Start with GLFW's extensions and add our own
    std::vector<const char*> extensions(glfwExtensions,
                                        glfwExtensions + glfwExtensionCount);

    // --- macOS/MoltenVK: Portability Enumeration ---
    // This is the CRITICAL extension for macOS. Without it, the Vulkan loader
    // will not enumerate MoltenVK as a physical device, and you get 0 GPUs.
    // This is the #1 "Vulkan doesn't work on Mac" issue.
    extensions.push_back(VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME);

    // Required by the portability subset extension on the device side
    extensions.push_back(VK_KHR_GET_PHYSICAL_DEVICE_PROPERTIES_2_EXTENSION_NAME);

    // Debug utils extension - allows us to set up the debug messenger
    if (enableValidation) {
        extensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
    }

    // --- Step 4: Instance Create Info ---
    VkInstanceCreateInfo createInfo{};
    createInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    createInfo.pApplicationInfo = &appInfo;

    // --- macOS/MoltenVK: Portability Flag ---
    // This flag tells the Vulkan loader to include "portability" drivers
    // (like MoltenVK) when enumerating physical devices. Without this flag,
    // only fully-conformant Vulkan drivers are returned.
    createInfo.flags |= VK_INSTANCE_CREATE_ENUMERATE_PORTABILITY_BIT_KHR;

    // Set our extensions
    createInfo.enabledExtensionCount = static_cast<uint32_t>(extensions.size());
    createInfo.ppEnabledExtensionNames = extensions.data();

    // --- Step 5: Validation Layers ---
    // The pNext chain is Vulkan's extensibility mechanism. By chaining a
    // debug messenger create info into the instance create info, we can
    // catch validation errors that occur DURING instance creation itself.
    VkDebugUtilsMessengerCreateInfoEXT debugCreateInfo{};

    if (enableValidation) {
        createInfo.enabledLayerCount = 1;
        createInfo.ppEnabledLayerNames = &VALIDATION_LAYER_NAME;

        // Chain debug messenger into pNext so it catches instance creation errors
        populateDebugMessengerCreateInfo(debugCreateInfo);
        createInfo.pNext = &debugCreateInfo;
    } else {
        createInfo.enabledLayerCount = 0;
        createInfo.pNext = nullptr;
    }

    // --- Step 6: Create the Instance ---
    VkInstance instance;
    VK_CHECK(vkCreateInstance(&createInfo, nullptr, &instance));

    std::cout << "[Engine] Vulkan instance created successfully" << std::endl;

    // Print which extensions we enabled (useful for debugging)
    std::cout << "[Engine] Enabled " << extensions.size()
              << " instance extensions:" << std::endl;
    for (const auto& ext : extensions) {
        std::cout << "  - " << ext << std::endl;
    }

    return instance;
}

// ==============================================================================
// Create Debug Messenger
// ==============================================================================
VkDebugUtilsMessengerEXT createDebugMessenger(VkInstance instance) {
    VkDebugUtilsMessengerCreateInfoEXT createInfo{};
    populateDebugMessengerCreateInfo(createInfo);

    // vkCreateDebugUtilsMessengerEXT is an extension function, so it is not
    // directly available in the Vulkan loader. We must look it up manually
    // using vkGetInstanceProcAddr(). This is how ALL extension functions work
    // in Vulkan — you request a function pointer by name.
    auto func = reinterpret_cast<PFN_vkCreateDebugUtilsMessengerEXT>(
        vkGetInstanceProcAddr(instance, "vkCreateDebugUtilsMessengerEXT"));

    if (func == nullptr) {
        throw std::runtime_error(
            "Failed to load vkCreateDebugUtilsMessengerEXT. "
            "Are validation layers installed?");
    }

    VkDebugUtilsMessengerEXT debugMessenger;
    VK_CHECK(func(instance, &createInfo, nullptr, &debugMessenger));

    std::cout << "[Engine] Debug messenger created (validation active)"
              << std::endl;

    return debugMessenger;
}

// ==============================================================================
// Destroy Debug Messenger
// ==============================================================================
void destroyDebugMessenger(VkInstance instance,
                           VkDebugUtilsMessengerEXT debugMessenger) {
    // Same pattern as creation: load the extension function pointer, then call it
    auto func = reinterpret_cast<PFN_vkDestroyDebugUtilsMessengerEXT>(
        vkGetInstanceProcAddr(instance, "vkDestroyDebugUtilsMessengerEXT"));

    if (func != nullptr) {
        func(instance, debugMessenger, nullptr);
    }
}

} // namespace engine
