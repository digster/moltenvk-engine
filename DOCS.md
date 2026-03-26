# MoltenVK Hello Triangle — Learning Guide

This is a companion guide to the codebase. It explains every major concept you need to understand to follow the code, organized by topic. Each section references specific source files and line numbers.

---

## Chapter 1: Why Vulkan?

### The Problem with OpenGL

OpenGL (1992–present) is a "stateful" API. There is a global state machine that you modify with function calls like `glEnable(GL_DEPTH_TEST)` or `glBindTexture(...)`. The driver has to track all this hidden state and figure out what GPU commands to issue.

This design has two problems:
1. **Performance**: The driver does massive amounts of work behind the scenes (sorting draw calls, managing memory, compiling shaders at runtime). You can't predict or control it.
2. **Threading**: The global state machine is inherently single-threaded.

### Vulkan's Philosophy

Vulkan (2016–present) takes the opposite approach: **you control everything explicitly**. There is no hidden state. You:
- Create every object yourself (instance, device, swapchain, pipeline, etc.)
- Manage GPU memory yourself
- Record commands into buffers and submit them to queues
- Handle synchronization between CPU and GPU yourself

This means more code, but also:
- Predictable performance (no driver magic)
- Multi-threaded command recording
- Closer to how the GPU actually works

### MoltenVK: Vulkan on macOS

Apple does not support Vulkan natively — they have their own API called Metal. MoltenVK is a translation layer that intercepts Vulkan API calls and converts them to Metal calls. It's not a full Vulkan implementation (some features are missing), which is why it's called a "portability" driver.

**Reference**: `src/engine/instance.cpp` — see the portability extension setup.

---

## Chapter 2: The Big Picture

Before we look at any code, here is the complete journey from "nothing" to "triangle on screen":

```
┌──────────────┐     ┌──────────────┐     ┌──────────────┐
│  1. Instance  │────>│  2. Surface   │────>│ 3. Phys.Dev  │
│  (Vulkan      │     │  (OS window   │     │  (Pick GPU)  │
│   connection) │     │   connection) │     │              │
└──────────────┘     └──────────────┘     └──────┬───────┘
                                                  │
                                                  ▼
┌──────────────┐     ┌──────────────┐     ┌──────────────┐
│ 6. Pipeline   │<────│ 5. Render    │<────│ 4. Logical   │
│  (How to draw │     │    Pass       │     │    Device     │
│   pixels)     │     │  (What to     │     │  (GPU        │
│               │     │   render to)  │     │   interface) │
└──────┬───────┘     └──────────────┘     └──────────────┘
       │
       ▼
┌──────────────┐     ┌──────────────┐     ┌──────────────┐
│ 7. Swapchain  │────>│ 8. Command   │────>│ 9. Draw!     │
│  (Image       │     │    Buffers    │     │  (Submit to  │
│   buffering)  │     │  (GPU to-do   │     │   GPU queue) │
│               │     │   list)       │     │              │
└──────────────┘     └──────────────┘     └──────────────┘
```

Each box is a Vulkan object that depends on the previous ones. This is why Vulkan code is long — there are genuine dependencies that must be set up before you can draw anything.

**Reference**: `src/engine/engine.cpp:init()` — calls all these creation steps in order.

---

## Chapter 3: Instance and Validation Layers

### What is a VkInstance?

The VkInstance is the root of everything. It represents your application's connection to the Vulkan runtime. You create it once at startup.

When creating an instance, you specify:
- **Application info**: Your app's name, version, and which Vulkan API version you need
- **Extensions**: Optional features to enable (like surface support, debug utilities)
- **Validation layers**: Middleware that checks your Vulkan usage for errors

### Extensions: Vulkan's Plugin System

Vulkan's base API is minimal. Most features are opt-in "extensions". On macOS, we need:

| Extension | Why |
|-----------|-----|
| `VK_KHR_surface` | Required for rendering to a window |
| `VK_EXT_metal_surface` | macOS-specific surface type (GLFW handles this) |
| `VK_KHR_portability_enumeration` | **Critical**: Without this, MoltenVK GPUs are invisible |
| `VK_EXT_debug_utils` | Receives validation error messages |

### Validation Layers

In production, Vulkan does almost zero error checking (for performance). During development, you enable the `VK_LAYER_KHRONOS_validation` layer, which:
- Checks every API call for correct usage
- Detects memory leaks (unreleased objects)
- Catches synchronization issues
- Reports performance warnings

**Always develop with validation layers enabled.** The error messages are incredibly detailed and are your primary debugging tool.

### The pNext Chain

Vulkan structs have a `pNext` field that lets you chain additional structs together. This is Vulkan's extensibility mechanism — instead of adding new function parameters, new data is attached via `pNext`. In our code, we chain the debug messenger create info into the instance create info so validation catches errors during instance creation itself.

**Reference**: `src/engine/instance.cpp` — entire file.

---

## Chapter 4: Devices and Queues

### Physical Device vs Logical Device

- **Physical device** (`VkPhysicalDevice`): The actual GPU hardware. You enumerate available GPUs and pick one. You query its properties (name, limits, features) but never "create" it.

- **Logical device** (`VkDevice`): Your application's private connection to the physical device. This is the object used for all subsequent Vulkan operations. Multiple applications can each have their own logical device for the same GPU.

Think of it like: the physical device is the hardware, the logical device is your login session.

### Queue Families

GPUs organize work into **queue families**. Each family supports certain types of operations:

```
Queue Family 0: [Graphics] [Compute] [Transfer] [Present]
Queue Family 1: [Transfer only]
```

On Apple Silicon GPUs, there is typically one queue family that supports everything. But the Vulkan spec allows them to be separate, so we check explicitly.

We need:
- **Graphics queue**: For drawing commands
- **Present queue**: For displaying images on screen

We request one queue from each family. If they're the same family (common), we get the same queue for both.

### Portability Subset

MoltenVK reports `VK_KHR_portability_subset` to indicate which Vulkan features it *cannot* support through Metal. We **must** enable this extension on macOS or device creation fails.

**Reference**: `src/engine/device.cpp` — see `findQueueFamilies()`, `pickPhysicalDevice()`, `createLogicalDevice()`.

---

## Chapter 5: The Swapchain

### What Is a Swapchain?

The swapchain manages a set of images that cycle between being rendered to and being displayed. While one image is shown on screen, the GPU renders to another.

```
┌─────────┐    ┌─────────┐    ┌─────────┐
│ Image 0  │    │ Image 1  │    │ Image 2  │
│ (display)│<──>│ (render) │<──>│ (ready)  │
└─────────┘    └─────────┘    └─────────┘
       ▲              │
       │              ▼
    Monitor       GPU renders
    shows it      next frame
```

### Three Decisions

When creating a swapchain, you make three choices:

**1. Surface Format** — Pixel format of the images
- We prefer `B8G8R8A8_SRGB`: 8 bits per channel, sRGB color space
- sRGB provides correct gamma for human vision (brighter values get more precision)

**2. Present Mode** — How frames reach the display
- **FIFO** (VSync): Frames queue up for display at monitor refresh rate. Smooth, adds latency.
- **MAILBOX**: Like FIFO, but a new frame replaces any waiting frame. Low latency, no tearing.
- **IMMEDIATE**: Frames display instantly. Lowest latency, may tear.

**3. Extent** — Resolution of the images
- Usually matches the window size. On Retina displays, the pixel resolution may be 2x the window's "point" size. GLFW's `GetFramebufferSize` gives us the actual pixel count.

### Image Views

A `VkImage` is a raw resource. A `VkImageView` describes how to access it — format, which layers to use, which mip levels, etc. We create one view per swapchain image.

**Reference**: `src/engine/swapchain.cpp` — see the `chooseSwap*` helper functions.

---

## Chapter 6: The Graphics Pipeline

### The Pipeline Stages

The graphics pipeline defines the complete transformation from vertices to pixels:

```
VERTEX INPUT ──> INPUT ASSEMBLY ──> VERTEX SHADER* ──> RASTERIZATION
                                                             │
                                                             ▼
FRAMEBUFFER <── COLOR BLENDING <── FRAGMENT SHADER* <── PER-FRAGMENT OPS

* = programmable (your shader code)
Everything else = fixed-function (you configure parameters)
```

Each stage is configured via a struct in the pipeline creation. Here's what each does:

| Stage | What It Does | Our Config |
|-------|-------------|-----------|
| Vertex Input | Describes vertex data format | Empty (hardcoded in shader) |
| Input Assembly | How to group vertices | TRIANGLE_LIST (every 3 = 1 triangle) |
| Vertex Shader | Transforms vertex positions | Outputs clip-space position + color |
| Rasterization | Converts triangles to pixels | FILL mode, back-face culling |
| Fragment Shader | Colors each pixel | Outputs interpolated vertex color |
| Color Blending | Combines with existing pixels | No blending (opaque) |

### Immutability

Vulkan pipelines are **immutable** — once created, they cannot be changed. Want wireframe mode? Create a second pipeline. This design lets the driver pre-compile everything into optimal GPU commands.

However, some state can be **dynamic** (changeable at draw time). We make viewport and scissor dynamic so window resizes don't require a new pipeline.

### Shader Modules

GLSL source code is compiled to SPIR-V binary format by `glslc` at build time. At runtime, we load the `.spv` file and wrap it in a `VkShaderModule`. The module is only needed during pipeline creation and is destroyed immediately after.

**Reference**: `src/engine/pipeline.cpp` — the largest file, but each section is self-contained.

---

## Chapter 7: Shaders — Code on the GPU

### Vertex Shader (`shaders/triangle.vert`)

Runs once per vertex. Takes a vertex position and color, outputs a clip-space position and passes the color to the fragment shader.

```glsl
gl_Position = vec4(positions[gl_VertexIndex], 0.0, 1.0);
fragColor = colors[gl_VertexIndex];
```

**Clip space** coordinates:
- x: -1.0 (left) to +1.0 (right)
- y: -1.0 (top) to +1.0 (bottom) — Vulkan's Y is inverted vs. OpenGL!
- z: 0.0 (near) to 1.0 (far)

`gl_VertexIndex` is a built-in that tells the shader which vertex it's processing (0, 1, or 2).

### Fragment Shader (`shaders/triangle.frag`)

Runs once per pixel that the triangle covers. Receives the interpolated color and outputs the final RGBA color.

```glsl
outColor = vec4(fragColor, 1.0);
```

The GPU **interpolates** (blends) vertex colors across the triangle surface using barycentric interpolation. A pixel at the center of the triangle receives roughly equal amounts of all three vertex colors.

### Compilation

GLSL → SPIR-V compilation happens at build time via `glslc`:
```bash
glslc shaders/triangle.vert -o build/shaders/triangle.vert.spv
```

SPIR-V is a binary intermediate representation. Think of it like compiling C to object code — it's a portable binary that the GPU driver JIT-compiles to its native instruction set.

**Reference**: `shaders/triangle.vert`, `shaders/triangle.frag`

---

## Chapter 8: Drawing a Frame

### The Frame Lifecycle

Every frame follows this exact sequence:

```
 CPU                                    GPU
  │                                      │
  ├─ WaitForFence (block until           │
  │    GPU finishes previous frame)      │
  │                                      │
  ├─ AcquireNextImage ──────────────────>│ (signals imageAvailable semaphore)
  │                                      │
  ├─ ResetCommandBuffer                  │
  ├─ RecordCommands:                     │
  │    BeginRenderPass                   │
  │    BindPipeline                      │
  │    SetViewport/Scissor               │
  │    Draw(3 vertices)                  │
  │    EndRenderPass                     │
  │                                      │
  ├─ QueueSubmit ───────────────────────>│ (waits imageAvailable,
  │                                      │  signals renderFinished,
  │                                      │  signals inFlightFence)
  │                                      │
  │                                      ├─ Execute vertex shader (×3)
  │                                      ├─ Rasterize triangle
  │                                      ├─ Execute fragment shader (per pixel)
  │                                      │
  ├─ QueuePresent ──────────────────────>│ (waits renderFinished,
  │                                      │  displays image on screen)
  │                                      │
  ├─ Advance currentFrame                │
  │                                      │
```

### Synchronization Primitives

| Primitive | Scope | Purpose |
|-----------|-------|---------|
| **Semaphore** | GPU ↔ GPU | "Don't present until rendering is done" |
| **Fence** | CPU ↔ GPU | "Don't start a new frame until the GPU finishes the old one" |

We create one set per swapchain image (3 sets for 3 images):
- `imageAvailableSemaphore`: Swapchain signals when an image is ready to render to
- `renderFinishedSemaphore`: GPU signals when rendering is complete (present waits on this)
- `inFlightFence`: CPU waits before reusing this frame slot's resources

The fences start **signaled** so the very first frame doesn't block forever (there's no previous frame to complete).

**Reference**: `src/engine/renderer.cpp` — `recordCommandBuffer()`, `createSyncObjects()`. `src/engine/engine.cpp` — `drawFrame()`.

---

## Chapter 9: Render Pass

### What Is a Render Pass?

A render pass is a blueprint for a rendering operation. It describes:
- **Attachments**: The images used (color, depth, stencil)
- **Subpasses**: The rendering steps
- **Dependencies**: Synchronization between subpasses

For the hello triangle, we have:
- 1 color attachment (the swapchain image)
- 1 subpass that writes to it
- 1 dependency that synchronizes with the previous frame

### Load and Store Operations

At the start of a render pass, each attachment has a **load operation**:
- `CLEAR`: Fill with a specified color (we use dark gray: 0.1, 0.1, 0.1)
- `LOAD`: Preserve existing contents
- `DONT_CARE`: Contents are undefined (fastest)

At the end, each attachment has a **store operation**:
- `STORE`: Keep the result (we want to present it!)
- `DONT_CARE`: Contents become undefined

### Image Layout Transitions

Vulkan images have "layouts" that control how their memory is arranged for optimal access patterns. The render pass automatically transitions:
- `UNDEFINED` → `COLOR_ATTACHMENT_OPTIMAL` (for rendering)
- `COLOR_ATTACHMENT_OPTIMAL` → `PRESENT_SRC_KHR` (for display)

**Reference**: `src/engine/pipeline.cpp` — `createRenderPass()`.

---

## Chapter 10: Cleanup and Destruction Order

Vulkan objects must be destroyed in **reverse creation order**. If you destroy a parent while children still reference it, you get undefined behavior.

Our cleanup order (in `engine.cpp:cleanup()`):

```
Created first                          Destroyed last
─────────────────────────────────────────────────────
Instance                           ──> Destroyed last
  Debug Messenger                  ──> Before Instance
  Surface                          ──> Before Instance
  Physical Device                  ──> Not destroyed (owned by Instance)
    Logical Device                 ──> Before Instance
      Queues                       ──> Not destroyed (owned by Device)
      Sync Objects                 ──> Before Device
      Command Pool                 ──> Before Device (frees command buffers)
      Framebuffers                 ──> Before Device
      Pipeline + Layout            ──> Before Device
      Render Pass                  ──> Before Device
      Image Views                  ──> Before Device
      Swapchain                    ──> Before Device
─────────────────────────────────────────────────────
```

**Reference**: `src/engine/engine.cpp` — `cleanup()`.

---

## Glossary

| Term | Meaning |
|------|---------|
| **Attachment** | An image used by a render pass (color, depth, stencil) |
| **Clip space** | Coordinate system after vertex shader: x,y in [-1,1], z in [0,1] |
| **Command buffer** | A recorded list of GPU commands, submitted to a queue for execution |
| **Extension** | An optional Vulkan feature you opt into at creation time |
| **Fence** | CPU-GPU synchronization: the CPU can wait for GPU work to complete |
| **Framebuffer** | Binds specific image views to a render pass's attachment slots |
| **GLSL** | OpenGL Shading Language — the source language for GPU shaders |
| **ICD** | Installable Client Driver — the driver that implements Vulkan (MoltenVK) |
| **Image view** | Describes how to interpret a VkImage (format, layers, mip levels) |
| **Instance** | The application's connection to the Vulkan library |
| **Logical device** | Your application's interface to a physical GPU |
| **MoltenVK** | A Vulkan-to-Metal translation layer for macOS/iOS |
| **Physical device** | The actual GPU hardware |
| **Pipeline** | Pre-compiled state object defining how vertices become pixels |
| **Pipeline layout** | Describes shader resource bindings (uniforms, textures) |
| **pNext chain** | Vulkan's extensibility: structs linked via `pNext` pointers |
| **Present mode** | How rendered frames are delivered to the display (FIFO, MAILBOX, etc.) |
| **Queue** | A GPU work submission channel (graphics, compute, transfer) |
| **Queue family** | A group of queues with the same capabilities |
| **Rasterization** | Converting triangles to pixels (fragments) |
| **Render pass** | Blueprint for a rendering operation (attachments, subpasses) |
| **Semaphore** | GPU-GPU synchronization: one operation signals, another waits |
| **SPIR-V** | Standard Portable Intermediate Representation — compiled shader binary |
| **Subpass** | One rendering step within a render pass |
| **Surface** | Connection between a Vulkan instance and an OS window |
| **Swapchain** | Set of images that cycle between rendering and display |
| **Validation layers** | Debug middleware that checks Vulkan API usage for errors |
| **VkResult** | Return code from Vulkan functions (VK_SUCCESS or an error) |

---

## Troubleshooting

### "Failed to find GPUs with Vulkan support" / 0 physical devices

**Cause**: Missing MoltenVK portability enumeration.

**Fix**: Ensure you:
1. Enable `VK_KHR_portability_enumeration` extension
2. Set `VK_INSTANCE_CREATE_ENUMERATE_PORTABILITY_BIT_KHR` flag
3. Set `VK_ICD_FILENAMES` environment variable

### "VK_ERROR_INCOMPATIBLE_DRIVER"

**Cause**: Vulkan loader can't find MoltenVK.

**Fix**: Set `VK_ICD_FILENAMES=/opt/homebrew/etc/vulkan/icd.d/MoltenVK_icd.json`

### Validation layer not found

**Cause**: `vulkan-validationlayers` not installed or `VK_LAYER_PATH` not set.

**Fix**: `brew install vulkan-validationlayers` and set `VK_LAYER_PATH=/opt/homebrew/share/vulkan/explicit_layer.d`

### Black window (no triangle)

**Causes**:
- Shaders not compiled (check `build/shaders/` for `.spv` files)
- Wrong clear color alpha (should be 1.0, not 0.0)
- Vertex winding order doesn't match cull mode

---

## Next Steps

### 1. Vertex Buffers
Move the hardcoded triangle vertices from the shader to GPU memory (`VkBuffer`). This teaches memory allocation, buffer creation, and vertex input descriptions.

### 2. Uniform Buffers + MVP Matrix
Add model/view/projection matrices to transform 3D objects. This teaches descriptor sets, descriptor pools, and push constants.

### 3. Textures
Load an image file and apply it to geometry. This teaches image creation, samplers, and combined image samplers.

### 4. Depth Buffering
Add a depth attachment so objects behind other objects are hidden correctly.

### 5. Window Resize
Handle window resize by recreating the swapchain and all dependent objects.

### 6. 3D Mesh Loading
Load OBJ or glTF files and render real 3D models.
