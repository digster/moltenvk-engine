# MoltenVK Engine

A learning-focused Vulkan graphics engine for macOS, using MoltenVK to translate Vulkan API calls to Apple's Metal API. This project starts with the classic "Hello Triangle" and will progressively build toward a 3D engine.

## What You'll See

A colored triangle rendered using the Vulkan graphics pipeline, running on macOS through MoltenVK:

- Red vertex (top), Green vertex (bottom-right), Blue vertex (bottom-left)
- Smooth color interpolation across the triangle surface
- Dark gray background

## Prerequisites

- macOS with Apple Silicon (M1/M2/M3/M4)
- Xcode Command Line Tools (`xcode-select --install`)
- Homebrew (`brew.sh`)

## Setup

### Install Dependencies

```bash
brew install cmake vulkan-headers vulkan-loader vulkan-validationlayers \
             molten-vk glfw glm shaderc
```

### Build

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build
```

### Run

The Vulkan loader needs environment variables to find MoltenVK and validation layers:

```bash
# Option 1: Use the helper script
./run.sh

# Option 2: Set env vars manually
export VK_ICD_FILENAMES=/opt/homebrew/etc/vulkan/icd.d/MoltenVK_icd.json
export VK_LAYER_PATH=/opt/homebrew/share/vulkan/explicit_layer.d
./build/moltenvk-engine
```

### Run Tests

```bash
export VK_ICD_FILENAMES=/opt/homebrew/etc/vulkan/icd.d/MoltenVK_icd.json
export VK_LAYER_PATH=/opt/homebrew/share/vulkan/explicit_layer.d
ctest --test-dir build --output-on-failure
```

## Project Structure

```
src/engine/
  instance.cpp    Vulkan instance + debug messenger (MoltenVK portability)
  device.cpp      GPU selection + logical device + queue creation
  swapchain.cpp   Swapchain (frame buffering) + image views
  pipeline.cpp    Render pass + graphics pipeline (shaders + fixed-function)
  renderer.cpp    Framebuffers, command buffers, synchronization, draw calls
  engine.cpp      Top-level orchestration (init, render loop, cleanup)
  utils.cpp       VK_CHECK macro, SPIR-V file loading

shaders/
  triangle.vert   Vertex shader (GLSL) — positions + colors hardcoded
  triangle.frag   Fragment shader (GLSL) — outputs interpolated color
```

## Learning Resources

- **`DOCS.md`** — Companion learning guide that walks through every concept in the codebase
- **`ARCHITECTURE.md`** — System architecture and data flow diagrams
- Every source file is heavily commented explaining the "why" behind each Vulkan call

## Technology Stack

| Component | Purpose |
|-----------|---------|
| Vulkan 1.0 | Graphics API |
| MoltenVK 1.4 | Vulkan-to-Metal translation layer |
| GLFW 3.4 | Window creation and input |
| GLM 1.0 | Mathematics (vectors, matrices) — for future use |
| CMake 3.20+ | Build system |
| glslc (shaderc) | GLSL-to-SPIR-V shader compiler |

## License

MIT License — see [LICENSE](LICENSE)
