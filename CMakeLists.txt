# ==============================================================================
# MoltenVK Engine - CMake Build Configuration
# ==============================================================================
# This is the build system for our Vulkan learning project.
# CMake generates platform-specific build files (Makefiles, Xcode projects, etc.)
# from this single configuration file.
#
# Usage:
#   cmake -B build -DCMAKE_BUILD_TYPE=Debug   # Configure (generates build files)
#   cmake --build build                        # Build (compiles everything)
# ==============================================================================

cmake_minimum_required(VERSION 3.20)
project(moltenvk-engine VERSION 0.1.0 LANGUAGES CXX)

# --- C++ Standard ---
# C++17 gives us std::optional (used for queue family indices),
# std::filesystem, and structured bindings.
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Generate compile_commands.json for IDE support (clangd, VS Code, etc.)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# --- Find Dependencies ---
# These find_package calls locate libraries installed via Homebrew.
# CMake searches standard paths including /opt/homebrew on Apple Silicon.

# Vulkan: The graphics API. find_package uses the VulkanConfig.cmake
# installed by the vulkan-loader package.
find_package(Vulkan REQUIRED)

# GLFW: Window creation and input handling library.
# We use it because Vulkan does not create windows -- it only renders to them.
find_package(glfw3 3.3 REQUIRED)

# GLM: Mathematics library for graphics (vectors, matrices, transformations).
# Not used yet in the hello triangle, but included for future use.
find_package(glm REQUIRED)

# --- Source Files ---
# GLOB_RECURSE finds all .cpp files under src/ automatically.
# For a learning project this is convenient; production projects often
# list files explicitly for better build system reliability.
file(GLOB_RECURSE ENGINE_SOURCES "src/*.cpp")

# --- Executable ---
add_executable(${PROJECT_NAME} ${ENGINE_SOURCES})

# Include paths: so we can write #include "engine/instance.h" etc.
target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_SOURCE_DIR}/src
)

# Link libraries: Vulkan loader + GLFW + GLM
target_link_libraries(${PROJECT_NAME} PRIVATE
    Vulkan::Vulkan
    glfw
    glm::glm
)

# --- macOS-Specific: MoltenVK Portability ---
# On macOS, Vulkan runs through MoltenVK (a Vulkan-to-Metal translation layer).
# We define a preprocessor macro so our code can conditionally enable
# macOS-specific extensions like VK_KHR_portability_enumeration.
if(APPLE)
    target_compile_definitions(${PROJECT_NAME} PRIVATE VK_ENABLE_BETA_EXTENSIONS)
endif()

# --- Shader Compilation ---
# GLSL shaders (.vert, .frag) must be compiled to SPIR-V (.spv) before
# Vulkan can use them. glslc (from shaderc) does this compilation.
#
# This section creates a custom build target that automatically compiles
# shaders whenever they change, similar to how .cpp files are recompiled.

# Find the glslc shader compiler
find_program(GLSLC glslc HINTS /opt/homebrew/bin)
if(NOT GLSLC)
    message(FATAL_ERROR "glslc not found! Install with: brew install shaderc")
endif()

# Create output directory for compiled shaders
file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/shaders")

# Find all shader source files
file(GLOB SHADER_SOURCES
    "${CMAKE_SOURCE_DIR}/shaders/*.vert"
    "${CMAKE_SOURCE_DIR}/shaders/*.frag"
)

# For each shader, add a custom command to compile it
set(SHADER_OUTPUTS "")
foreach(SHADER_SOURCE ${SHADER_SOURCES})
    get_filename_component(SHADER_NAME ${SHADER_SOURCE} NAME)
    set(SHADER_OUTPUT "${CMAKE_BINARY_DIR}/shaders/${SHADER_NAME}.spv")

    add_custom_command(
        OUTPUT ${SHADER_OUTPUT}
        COMMAND ${GLSLC} ${SHADER_SOURCE} -o ${SHADER_OUTPUT}
        DEPENDS ${SHADER_SOURCE}
        COMMENT "Compiling shader: ${SHADER_NAME} -> ${SHADER_NAME}.spv"
    )

    list(APPEND SHADER_OUTPUTS ${SHADER_OUTPUT})
endforeach()

# Create a target that depends on all compiled shaders
if(SHADER_OUTPUTS)
    add_custom_target(shaders ALL DEPENDS ${SHADER_OUTPUTS})
    add_dependencies(${PROJECT_NAME} shaders)
endif()

# --- Tests ---
enable_testing()
add_subdirectory(tests)
