// ==============================================================================
// Physical Device + Logical Device + Queues — Implementation
// ==============================================================================

#include "engine/device.h"
#include "engine/utils.h"

#include <cstring>
#include <iostream>
#include <set>
#include <string>
#include <vector>

namespace engine {

// --- Required Device Extensions ---
// These are the extensions that the physical device MUST support.
//
// VK_KHR_SWAPCHAIN_EXTENSION_NAME ("VK_KHR_swapchain"):
//   The swapchain is the mechanism for presenting rendered images to the
//   screen. Without it, Vulkan can only render to off-screen buffers.
//
// Note: VK_KHR_portability_subset is handled conditionally below because
// it only exists on MoltenVK devices and is not present on native Vulkan
// implementations. We add it dynamically if the device reports it.
static const std::vector<const char*> requiredDeviceExtensions = {
    VK_KHR_SWAPCHAIN_EXTENSION_NAME
};

// ==============================================================================
// Find Queue Families
// ==============================================================================
// Iterates over all queue families of the given device and finds ones that
// support the operations we need (graphics rendering and presentation).
QueueFamilyIndices findQueueFamilies(VkPhysicalDevice device,
                                     VkSurfaceKHR surface) {
    QueueFamilyIndices indices;

    // Query how many queue families the device has
    uint32_t queueFamilyCount = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(device, &queueFamilyCount,
                                              nullptr);

    // Retrieve the properties of each queue family
    std::vector<VkQueueFamilyProperties> queueFamilies(queueFamilyCount);
    vkGetPhysicalDeviceQueueFamilyProperties(device, &queueFamilyCount,
                                              queueFamilies.data());

    // Check each queue family for the capabilities we need
    for (uint32_t i = 0; i < queueFamilyCount; i++) {
        // Check for graphics support
        // VK_QUEUE_GRAPHICS_BIT means this family can execute drawing commands
        if (queueFamilies[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) {
            indices.graphicsFamily = i;
        }

        // Check for presentation support
        // A queue family may support graphics but not presentation (rare, but
        // the spec allows it). We must check explicitly.
        VkBool32 presentSupport = false;
        vkGetPhysicalDeviceSurfaceSupportKHR(device, i, surface,
                                              &presentSupport);
        if (presentSupport) {
            indices.presentFamily = i;
        }

        // Early exit once we have everything we need
        if (indices.isComplete()) {
            break;
        }
    }

    return indices;
}

// ==============================================================================
// Helper: Check Device Extension Support
// ==============================================================================
// Verifies that a physical device supports all our required extensions.
// Returns the full list of extensions to enable (including portability subset
// if available on this device).
static bool checkDeviceExtensionSupport(
    VkPhysicalDevice device,
    std::vector<const char*>& extensionsToEnable)
{
    // Query available extensions
    uint32_t extensionCount = 0;
    vkEnumerateDeviceExtensionProperties(device, nullptr, &extensionCount,
                                          nullptr);

    std::vector<VkExtensionProperties> availableExtensions(extensionCount);
    vkEnumerateDeviceExtensionProperties(device, nullptr, &extensionCount,
                                          availableExtensions.data());

    // Start with our required extensions
    extensionsToEnable = requiredDeviceExtensions;

    // Check if all required extensions are available
    std::set<std::string> requiredSet(requiredDeviceExtensions.begin(),
                                       requiredDeviceExtensions.end());

    bool hasPortabilitySubset = false;
    for (const auto& ext : availableExtensions) {
        requiredSet.erase(ext.extensionName);

        // --- macOS/MoltenVK: Portability Subset ---
        // If the device advertises VK_KHR_portability_subset, we MUST enable it.
        // This extension declares which Vulkan features are NOT available through
        // Metal translation. Failing to enable it will cause device creation to fail.
        if (strcmp(ext.extensionName, "VK_KHR_portability_subset") == 0) {
            hasPortabilitySubset = true;
        }
    }

    if (hasPortabilitySubset) {
        extensionsToEnable.push_back("VK_KHR_portability_subset");
    }

    // If requiredSet is empty, all required extensions are supported
    return requiredSet.empty();
}

// ==============================================================================
// Helper: Check Swapchain Support
// ==============================================================================
// A device may support the swapchain extension but still not be usable if it
// has no supported surface formats or present modes for our window surface.
static bool checkSwapchainAdequacy(VkPhysicalDevice device,
                                   VkSurfaceKHR surface) {
    // Check for at least one surface format
    uint32_t formatCount = 0;
    vkGetPhysicalDeviceSurfaceFormatsKHR(device, surface, &formatCount,
                                          nullptr);

    // Check for at least one present mode
    uint32_t presentModeCount = 0;
    vkGetPhysicalDeviceSurfacePresentModesKHR(device, surface,
                                               &presentModeCount, nullptr);

    return formatCount > 0 && presentModeCount > 0;
}

// ==============================================================================
// Pick Physical Device (GPU Selection)
// ==============================================================================
VkPhysicalDevice pickPhysicalDevice(VkInstance instance,
                                    VkSurfaceKHR surface) {
    // --- Step 1: Enumerate all GPUs ---
    uint32_t deviceCount = 0;
    vkEnumeratePhysicalDevices(instance, &deviceCount, nullptr);

    if (deviceCount == 0) {
        throw std::runtime_error(
            "No GPUs with Vulkan support found! "
            "On macOS, ensure VK_KHR_portability_enumeration is enabled.");
    }

    std::vector<VkPhysicalDevice> devices(deviceCount);
    vkEnumeratePhysicalDevices(instance, &deviceCount, devices.data());

    std::cout << "[Engine] Found " << deviceCount << " GPU(s):" << std::endl;

    // --- Step 2: Evaluate each GPU ---
    VkPhysicalDevice selectedDevice = VK_NULL_HANDLE;

    for (const auto& device : devices) {
        // Get device properties (name, type, limits, etc.)
        VkPhysicalDeviceProperties props;
        vkGetPhysicalDeviceProperties(device, &props);

        std::cout << "  - " << props.deviceName
                  << " (Vulkan " << VK_VERSION_MAJOR(props.apiVersion) << "."
                  << VK_VERSION_MINOR(props.apiVersion) << "."
                  << VK_VERSION_PATCH(props.apiVersion) << ")" << std::endl;

        // Check queue family support
        QueueFamilyIndices indices = findQueueFamilies(device, surface);
        if (!indices.isComplete()) {
            std::cout << "    -> Skipped: missing required queue families"
                      << std::endl;
            continue;
        }

        // Check device extension support
        std::vector<const char*> extensionsToEnable;
        if (!checkDeviceExtensionSupport(device, extensionsToEnable)) {
            std::cout << "    -> Skipped: missing required extensions"
                      << std::endl;
            continue;
        }

        // Check swapchain adequacy
        if (!checkSwapchainAdequacy(device, surface)) {
            std::cout << "    -> Skipped: inadequate swapchain support"
                      << std::endl;
            continue;
        }

        // This device is suitable!
        selectedDevice = device;
        std::cout << "    -> Selected!" << std::endl;
        break;
    }

    if (selectedDevice == VK_NULL_HANDLE) {
        throw std::runtime_error("Failed to find a suitable GPU!");
    }

    return selectedDevice;
}

// ==============================================================================
// Create Logical Device
// ==============================================================================
// The logical device is your application's private interface to the GPU.
// Other applications have their own logical devices, providing isolation.
VkDevice createLogicalDevice(VkPhysicalDevice physicalDevice,
                             QueueFamilyIndices indices,
                             VkQueue& graphicsQueue,
                             VkQueue& presentQueue) {
    // --- Step 1: Queue Create Infos ---
    // We need to tell Vulkan which queue families we want queues from.
    // If graphics and present are the same family (common on Apple GPUs),
    // we only create one queue. If different, we need one from each family.
    std::vector<VkDeviceQueueCreateInfo> queueCreateInfos;

    // Use a set to avoid duplicates (graphics and present may be same family)
    std::set<uint32_t> uniqueQueueFamilies = {
        indices.graphicsFamily.value(),
        indices.presentFamily.value()
    };

    // Queue priority: 1.0 = highest priority. Vulkan requires this even for
    // a single queue. With multiple queues, priorities affect scheduling.
    float queuePriority = 1.0f;

    for (uint32_t queueFamily : uniqueQueueFamilies) {
        VkDeviceQueueCreateInfo queueCreateInfo{};
        queueCreateInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
        queueCreateInfo.queueFamilyIndex = queueFamily;
        queueCreateInfo.queueCount = 1;  // We only need one queue per family
        queueCreateInfo.pQueuePriorities = &queuePriority;
        queueCreateInfos.push_back(queueCreateInfo);
    }

    // --- Step 2: Device Features ---
    // Specify which GPU features we want to enable.
    // For the hello triangle, we don't need any special features.
    // As we add texturing, geometry shaders, etc., we would enable them here.
    VkPhysicalDeviceFeatures deviceFeatures{};

    // --- Step 3: Gather Device Extensions ---
    // Same approach as instance extensions, but for the device level
    std::vector<const char*> deviceExtensions;
    checkDeviceExtensionSupport(physicalDevice, deviceExtensions);

    // --- Step 4: Device Create Info ---
    VkDeviceCreateInfo createInfo{};
    createInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    createInfo.queueCreateInfoCount =
        static_cast<uint32_t>(queueCreateInfos.size());
    createInfo.pQueueCreateInfos = queueCreateInfos.data();
    createInfo.pEnabledFeatures = &deviceFeatures;
    createInfo.enabledExtensionCount =
        static_cast<uint32_t>(deviceExtensions.size());
    createInfo.ppEnabledExtensionNames = deviceExtensions.data();

    // Note: Device-level validation layers are deprecated in modern Vulkan.
    // Validation is handled entirely at the instance level now.
    createInfo.enabledLayerCount = 0;

    // --- Step 5: Create the Device ---
    VkDevice device;
    VK_CHECK(vkCreateDevice(physicalDevice, &createInfo, nullptr, &device));

    // --- Step 6: Retrieve Queue Handles ---
    // After creating the device, we can get handles to the queues we requested.
    // The 0 is the queue index within the family (we only requested 1 queue).
    vkGetDeviceQueue(device, indices.graphicsFamily.value(), 0, &graphicsQueue);
    vkGetDeviceQueue(device, indices.presentFamily.value(), 0, &presentQueue);

    std::cout << "[Engine] Logical device created" << std::endl;
    std::cout << "[Engine] Enabled " << deviceExtensions.size()
              << " device extensions:" << std::endl;
    for (const auto& ext : deviceExtensions) {
        std::cout << "  - " << ext << std::endl;
    }

    return device;
}

} // namespace engine
