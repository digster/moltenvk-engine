// ==============================================================================
// Triangle Fragment Shader
// ==============================================================================
// This is a GLSL fragment shader. It runs once per PIXEL (fragment) that the
// triangle covers, in parallel on the GPU. Its job is to determine the COLOR
// of each pixel.
//
// FRAGMENT SHADER'S JOB:
//   After the vertex shader positions the triangle's vertices, the GPU
//   "rasterizes" the triangle — it figures out which pixels on screen the
//   triangle covers. For each of those pixels, the fragment shader runs to
//   determine the final color.
//
// INTERPOLATION:
//   The 'fragColor' input was set per-vertex in the vertex shader, but
//   the fragment shader runs per-pixel. The GPU automatically interpolates
//   (blends) the vertex colors based on how close each pixel is to each
//   vertex. This is called "barycentric interpolation" and is why we see
//   a smooth gradient across the triangle.
//
//   Example: a pixel exactly halfway between the red (top) and green
//   (bottom-right) vertices will have fragColor = (0.5, 0.5, 0.0) — yellow!
//
// OUTPUT:
//   outColor is the final RGBA color written to the framebuffer (the image
//   that will be displayed on screen). We add alpha = 1.0 (fully opaque).
// ==============================================================================

#version 450

// --- Input from Vertex Shader ---
// Must match the 'out' declaration in the vertex shader (same location).
// The value has been interpolated across the triangle surface by the GPU.
layout(location = 0) in vec3 fragColor;

// --- Output Color ---
// layout(location = 0) targets the first (and only) color attachment
// in our render pass. This is the swapchain image we are rendering to.
layout(location = 0) out vec4 outColor;

void main() {
    // Output the interpolated color with full opacity.
    // vec4(r, g, b, a) — alpha 1.0 means fully opaque.
    outColor = vec4(fragColor, 1.0);
}
