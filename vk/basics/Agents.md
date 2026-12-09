# hello-triangle project

## Objective

Create a minimal, self-contained C++ application using Vulkan 1.4 (or later) that opens a window and renders two distinct triangle scenes/pairs side-by-side (or clearly separated on screen), demonstrating transparency, depth/draw ordering, and wireframe line rendering.

## Scene & Rendering Requirements

1. **First Pair (Transparent Triangle + Wireframe Letter "F"):**
   * Render a **transparent** triangle (using alpha blending) so that geometry behind it remains completely visible.
   * Render the letter **"F"** positioned to the **right side and behind** this triangle.
   * The letter **"F"** must be rendered in **wireframe style** with **no area and no fill** (using line primitives such as `VK_PRIMITIVE_TOPOLOGY_LINE_LIST` or `VK_PRIMITIVE_TOPOLOGY_LINE_STRIP`).
2. **Second Pair (Opaque Triangle + Wireframe Letter "F"):**
   * Render a second, **opaque** (non-transparent) triangle.
   * Render the same wireframe letter **"F"** (no area, no fill) positioned to the **right side and behind** this opaque triangle, so that the overlapping portion of the letter is occluded by the triangle.

## Basic Technical Requirements

* **Language:** Modern C++ (C++20 or later).
* **Graphics API:** Vulkan 1.4+ (follow the rules in `vk/AGENTS.md` and `cg/AGENTS.md`).
* **Pipelines / States:**
  * Configure appropriate graphics pipelines for opaque filled triangles, alpha-blended transparent triangles, and wireframe/line geometry.
  * Ensure proper depth testing or draw order so the letter "F" is always behind its corresponding triangle.
* **Windowing:** Use a lightweight windowing library (e.g., GLFW or SDL3) compatible with Vulkan surface creation.
* **Shaders:** Provide simple vertex and fragment shaders (GLSL or Slang) compiled to SPIR-V supporting color and alpha values.
* **Validation:** Enable Vulkan validation layers in debug builds for error checking.
* **Build System:** Include a straightforward CMake configuration (`CMakeLists.txt`) to compile the project and its shaders.