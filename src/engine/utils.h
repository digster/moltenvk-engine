#pragma once

// ==============================================================================
// Utility Functions and Macros
// ==============================================================================
// Shared helpers used across all engine modules.
//
// Key contents:
//   - VK_CHECK(): Macro that wraps every Vulkan call with error checking.
//     Vulkan functions return VkResult codes. Without checking these, errors
//     silently corrupt state and cause mysterious crashes later. VK_CHECK
//     converts failures to readable exceptions immediately.
//
//   - readFile(): Reads binary files (SPIR-V compiled shaders) into memory.
//     Vulkan consumes shaders as raw byte arrays, not file paths.
// ==============================================================================

#include <vulkan/vulkan.h>

#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>

// --- VK_CHECK Macro ---
// Usage: VK_CHECK(vkCreateInstance(&createInfo, nullptr, &instance));
//
// If the Vulkan call returns anything other than VK_SUCCESS, this throws
// a std::runtime_error with the function name, file, line, and error code.
// This is the single most important debugging helper in a Vulkan application.
//
// Why a macro and not a function? Macros capture __FILE__ and __LINE__
// from the call site, which is essential for locating the failing call.
#define VK_CHECK(result)                                                       \
    do {                                                                        \
        VkResult _vk_result = (result);                                         \
        if (_vk_result != VK_SUCCESS) {                                         \
            throw std::runtime_error(                                           \
                std::string("Vulkan error at ") + __FILE__ + ":" +             \
                std::to_string(__LINE__) + " — " +                             \
                vkResultToString(_vk_result));                                  \
        }                                                                       \
    } while (0)

namespace engine {

// Converts a VkResult code to a human-readable string.
// Vulkan has dozens of result codes; we cover the most common ones.
const char* vkResultToString(VkResult result);

// Reads an entire binary file into a byte vector.
// Used primarily for loading compiled SPIR-V shader files (.spv).
//
// Why std::vector<char>? Vulkan's shader module creation expects a pointer
// to uint32_t-aligned data. std::vector<char> from ifstream gives us the raw
// bytes, and we cast the pointer when passing to Vulkan.
std::vector<char> readFile(const std::string& filepath);

} // namespace engine
