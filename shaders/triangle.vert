// ==============================================================================
// Triangle Vertex Shader
// ==============================================================================
// This is a GLSL (OpenGL Shading Language) vertex shader. It runs once per
// vertex on the GPU, in parallel. Its job is to determine WHERE each vertex
// appears on screen.
//
// GLSL VERSION:
//   #version 450 targets SPIR-V 1.0, which is the shader binary format that
//   Vulkan consumes. This version is widely supported by MoltenVK.
//
// VERTEX SHADER'S JOB:
//   Transform vertex positions from "model space" (where the artist defined
//   them) to "clip space" (a normalized coordinate system the GPU uses to
//   determine what is visible on screen).
//
//   For this simple example, our vertices are already in clip space:
//     x: -1.0 (left edge) to +1.0 (right edge)
//     y: -1.0 (top edge)  to +1.0 (bottom edge)  [Vulkan's Y is flipped!]
//     z: 0.0  (on the near plane)
//     w: 1.0  (homogeneous coordinate, always 1.0 for basic 2D)
//
// HARDCODED VERTICES:
//   In a real application, vertex data comes from vertex buffers (GPU memory
//   that the CPU fills with mesh data). For this learning example, we hardcode
//   3 vertices directly in the shader to keep things simple. The next lesson
//   will move these to proper vertex buffers.
//
// gl_VertexIndex:
//   A built-in variable that tells the shader which vertex it is currently
//   processing (0, 1, or 2 for a triangle). We use it to index into our arrays.
//
// DATA FLOW:
//   Vertex Shader --> (fragColor) --> Fragment Shader
//   The 'out' variable fragColor is interpolated across the triangle surface
//   before being passed to the fragment shader. This is how we get the smooth
//   color gradient across the triangle.
// ==============================================================================

#version 450

// --- Hardcoded Triangle Vertices ---
// Three vertices forming a triangle centered on screen.
// Coordinates are in clip space: x,y range [-1, +1].
//
//          (0, -0.5) <- top vertex (red)
//            /|
//           / |
//          /  |
//         /   |
//        /____|
// (-0.5, 0.5)  (0.5, 0.5)
// bottom-left   bottom-right
// (green)       (blue)

vec2 positions[3] = vec2[](
    vec2( 0.0, -0.5),   // Top vertex
    vec2( 0.5,  0.5),   // Bottom-right vertex
    vec2(-0.5,  0.5)    // Bottom-left vertex
);

// One color per vertex. The GPU interpolates between these across the triangle,
// creating the classic rainbow gradient effect.
vec3 colors[3] = vec3[](
    vec3(1.0, 0.0, 0.0),  // Red   (top)
    vec3(0.0, 1.0, 0.0),  // Green (bottom-right)
    vec3(0.0, 0.0, 1.0)   // Blue  (bottom-left)
);

// --- Output to Fragment Shader ---
// layout(location = 0) specifies which output slot this uses.
// The fragment shader must read from the same location.
layout(location = 0) out vec3 fragColor;

void main() {
    // gl_Position is a built-in output: the vertex position in clip space.
    // vec4(x, y, z, w) — z=0 puts it on the near plane, w=1 for no perspective.
    gl_Position = vec4(positions[gl_VertexIndex], 0.0, 1.0);

    // Pass the vertex color to the fragment shader.
    // The GPU will automatically interpolate this value across the triangle.
    fragColor = colors[gl_VertexIndex];
}
