// ==============================================================================
// Test: Vulkan Instance Creation
// ==============================================================================
// Smoke test that verifies the Vulkan environment is correctly set up:
//   - MoltenVK ICD is findable (VK_ICD_FILENAMES set correctly)
//   - Vulkan loader can create an instance
//   - Portability enumeration works (physical devices are visible)
//
// Run with: ctest --test-dir build --output-on-failure -R VulkanInstance
// ==============================================================================

#include <vulkan/vulkan.h>

#include <cassert>
#include <cstdlib>
#include <iostream>
#include <vector>

int main() {
    std::cout << "Testing Vulkan instance creation..." << std::endl;

    // --- Create a minimal instance with portability support ---
    VkApplicationInfo appInfo{};
    appInfo.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    appInfo.pApplicationName = "InstanceTest";
    appInfo.apiVersion = VK_API_VERSION_1_0;

    // Extensions needed for MoltenVK portability
    std::vector<const char*> extensions = {
        VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME
    };

    VkInstanceCreateInfo createInfo{};
    createInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    createInfo.pApplicationInfo = &appInfo;
    createInfo.enabledExtensionCount = static_cast<uint32_t>(extensions.size());
    createInfo.ppEnabledExtensionNames = extensions.data();
    createInfo.flags |= VK_INSTANCE_CREATE_ENUMERATE_PORTABILITY_BIT_KHR;

    VkInstance instance;
    VkResult result = vkCreateInstance(&createInfo, nullptr, &instance);

    assert(result == VK_SUCCESS && "Failed to create Vulkan instance");
    assert(instance != VK_NULL_HANDLE && "Instance is null");
    std::cout << "  Instance created successfully." << std::endl;

    // --- Verify we can see at least one physical device ---
    uint32_t deviceCount = 0;
    vkEnumeratePhysicalDevices(instance, &deviceCount, nullptr);
    assert(deviceCount > 0 && "No physical devices found (is MoltenVK ICD configured?)");

    std::vector<VkPhysicalDevice> devices(deviceCount);
    vkEnumeratePhysicalDevices(instance, &deviceCount, devices.data());

    for (const auto& device : devices) {
        VkPhysicalDeviceProperties props;
        vkGetPhysicalDeviceProperties(device, &props);
        std::cout << "  Found GPU: " << props.deviceName << std::endl;
    }

    // --- Cleanup ---
    vkDestroyInstance(instance, nullptr);
    std::cout << "  Instance destroyed. Test PASSED." << std::endl;

    return EXIT_SUCCESS;
}
