// ==============================================================================
// Test: Shader Loading
// ==============================================================================
// Smoke test that verifies compiled SPIR-V shaders can be loaded and have
// valid headers.
//
// SPIR-V files start with a magic number: 0x07230203
// This confirms the shader was compiled correctly by glslc.
//
// Run with: ctest --test-dir build --output-on-failure -R ShaderLoad
// ==============================================================================

#include "engine/utils.h"

#include <cassert>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <string>

// SPIR-V magic number (first 4 bytes of any valid .spv file)
static constexpr uint32_t SPIRV_MAGIC = 0x07230203;

void testShader(const std::string& path, const std::string& name) {
    std::cout << "  Loading " << name << "..." << std::endl;

    auto code = engine::readFile(path);

    // Must have at least 4 bytes for the magic number
    assert(code.size() >= 4 && "Shader file is too small");

    // Must be a multiple of 4 bytes (SPIR-V uses uint32_t words)
    assert(code.size() % 4 == 0 && "Shader file size is not 4-byte aligned");

    // Check magic number
    uint32_t magic = *reinterpret_cast<const uint32_t*>(code.data());
    assert(magic == SPIRV_MAGIC && "Invalid SPIR-V magic number");

    std::cout << "    Size: " << code.size() << " bytes, magic: 0x"
              << std::hex << magic << std::dec << " OK" << std::endl;
}

int main(int argc, char* argv[]) {
    std::cout << "Testing shader loading..." << std::endl;

    // Shader directory is passed as first argument by CTest
    std::string shaderDir = (argc > 1) ? argv[1] : "build/shaders";

    testShader(shaderDir + "/triangle.vert.spv", "vertex shader");
    testShader(shaderDir + "/triangle.frag.spv", "fragment shader");

    std::cout << "  All shader tests PASSED." << std::endl;

    return EXIT_SUCCESS;
}
