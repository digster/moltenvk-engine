#!/bin/bash
# Helper script to run the engine with the correct environment variables.
# MoltenVK on macOS requires these so the Vulkan loader can find:
#   1. The MoltenVK ICD (Vulkan-to-Metal translation layer)
#   2. The Khronos validation layers (debug error checking)

set -e

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"

export VK_ICD_FILENAMES=/opt/homebrew/etc/vulkan/icd.d/MoltenVK_icd.json
export VK_LAYER_PATH=/opt/homebrew/share/vulkan/explicit_layer.d

# Verify the ICD file exists
if [ ! -f "$VK_ICD_FILENAMES" ]; then
    echo "ERROR: MoltenVK ICD not found at $VK_ICD_FILENAMES"
    echo "Install with: brew install molten-vk"
    exit 1
fi

# Run from project root so shader paths resolve correctly
cd "$SCRIPT_DIR"
exec ./build/moltenvk-engine "$@"
