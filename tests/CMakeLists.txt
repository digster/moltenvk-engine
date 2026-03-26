# ==============================================================================
# Tests CMake Configuration
# ==============================================================================
# Smoke tests to verify the Vulkan environment is working correctly.
# These use simple assert-based testing (no heavy framework needed).
#
# Run tests with: ctest --test-dir build --output-on-failure
# ==============================================================================

# Test 1: Vulkan instance creation
# Verifies that MoltenVK is accessible and a Vulkan instance can be created.
add_executable(test_instance test_instance.cpp)
target_include_directories(test_instance PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(test_instance PRIVATE Vulkan::Vulkan)
if(APPLE)
    target_compile_definitions(test_instance PRIVATE VK_ENABLE_BETA_EXTENSIONS)
endif()
add_test(NAME VulkanInstanceCreation COMMAND test_instance)

# Test 2: Shader loading
# Verifies that compiled SPIR-V shaders can be loaded and have valid headers.
add_executable(test_shader_load test_shader_load.cpp ../src/engine/utils.cpp)
target_include_directories(test_shader_load PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(test_shader_load PRIVATE Vulkan::Vulkan)
# This test needs shaders to be compiled first
if(TARGET shaders)
    add_dependencies(test_shader_load shaders)
endif()
add_test(
    NAME ShaderLoad
    COMMAND test_shader_load "${CMAKE_BINARY_DIR}/shaders"
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
)
