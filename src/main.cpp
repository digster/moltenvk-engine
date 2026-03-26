// ==============================================================================
// MoltenVK Engine - Entry Point
// ==============================================================================
// This is where the application starts. The structure is simple:
//
//   1. Create the Engine object
//   2. Call engine.run() which handles everything:
//      - Initialize GLFW window
//      - Initialize all Vulkan objects
//      - Enter the render loop (draw frames until window closes)
//      - Clean up all resources
//   3. Catch and report any errors
//
// All the interesting Vulkan code lives in the src/engine/ directory.
// See DOCS.md for a guided walkthrough of the entire codebase.
// ==============================================================================

#include "engine/engine.h"

#include <cstdlib>
#include <iostream>

int main() {
    engine::Engine app;

    try {
        app.run();
    } catch (const std::exception& e) {
        // Any Vulkan error (via VK_CHECK) or other exception ends up here.
        // In a real application you might log to a file; for learning,
        // stderr is fine.
        std::cerr << "[FATAL] " << e.what() << std::endl;
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}
