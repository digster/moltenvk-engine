#!/bin/bash
# Manual shader compilation script.
# CMake handles this automatically during build, but this script is useful
# for understanding how GLSL shaders are compiled to SPIR-V.
#
# GLSL (OpenGL Shading Language) is the human-readable shader source code.
# SPIR-V (Standard Portable Intermediate Representation) is the compiled
# binary format that Vulkan consumes. Think of it like .c -> .o compilation.
#
# glslc is Google's GLSL compiler (from the shaderc project).
# It takes .vert (vertex) and .frag (fragment) files and produces .spv files.

set -e

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
SHADER_DIR="$SCRIPT_DIR/shaders"
OUTPUT_DIR="$SCRIPT_DIR/build/shaders"

mkdir -p "$OUTPUT_DIR"

echo "Compiling shaders..."

for shader in "$SHADER_DIR"/*.vert "$SHADER_DIR"/*.frag; do
    if [ -f "$shader" ]; then
        filename=$(basename "$shader")
        echo "  $filename -> $filename.spv"
        glslc "$shader" -o "$OUTPUT_DIR/$filename.spv"
    fi
done

echo "Done. Compiled shaders are in $OUTPUT_DIR/"
