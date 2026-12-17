---

FlyttGui

A ~100 KB, ultra-fast Immediate/Retained hybrid C++23 GUI engine featuring 100% software rendering with optional GPU acceleration.


✨ Why FlyttGui?

FlyttGui combines the zero-boilerplate data flow of Immediate Mode with the clean initialization and state lifecycle of Retained Mode—without bloated dependencies, hash-table lookups, or command-buffer overhead.

⚡ Performance & Rendering

• 🪶 Tiny & Fast (~100 KB of C++23): Compiles in milliseconds. Easy to read, audit, and hack on.
• 🚀 Ultra-Quick embedded SSSE3 Software Rasterizer (FlCanvas): Dependency-free, pure integer (int) rasterizer powered by SSE instructions. Achieves 1,000+ FPS out of the box with native support for alpha blending, rounded corners, stb_truetype / FreeType fonts, and color emojis.
• 🎨 Direct High-Level Rendering: UI primitives (text, images, rectangles, lines) are sent directly to the backend during Z-order traversal with no intermediate draw-command buffers—eliminating text copying and keeping backend implementations trivial.
• 🔌 Two-Tier Pluggable Backends: Clean separation between Windowing and Rendering layers, allowing custom GPU backends. Official support includes Win32 Native Window, SDL3 Window, FlCanvas Renderer, and their combinations.
• 🔋 Single-Frame Event-Based Rendering: Renders strictly on demand (0% idle CPU usage), backed by a built-in frame scheduler/redrawer for smooth animations and timed updates.
• ⏱️ Native Timer API: Built-in timer support integrated directly into the backend API (supported across all official backends).

📐 Layout & Coordinate System

• 📏 Pure high-level Float Engine with Smart Pixel Snapping: Handles fractional UI scaling accurately while applying built-in pixel snapping directly inside FlCanvas—leaving custom backends full freedom over rounding strategies.
• 🧭 Area + Cursor Layout Philosophy: Intuitive immediate-mode positioning paired with full freedom to build arbitrary layouts by manually placing area regions.
• 📍 Strictly Absolute Coordinates: No recursive local-to-global transforms—enabling O(1) hit-testing, direct scissor clipping, and instant popup anchoring.
• ↔️ Bi-Directional Cursor Flow: Supports both left-to-right (LTR) and right-to-left (RTL) cursor-based placement inside any area region.
• 🛠️ Custom-Widget Friendly: Designed from the ground up to make custom widgets effortless via a rich set of area_* and canvas_* flow and drawing primitives.

🏗️ Hybrid Architecture & State

• 🪟 Physical & Logical Windows: Map logical UI windows to native OS windows either 1:1 (single native window per UI window) or N:1 (multi-window docking/sub-windows inside a single viewport).
• 🧹 OOP Virtual Windows: C++ OOP window system with automatic, deterministic resource cleanup the moment a window closes.
• ⚙️ Clean Retained Initialization: Configure window and widget settings once during creation inside the on_create virtual method.
• 📦 Zero Hash-Storage: No internal hash tables or string-ID lookups. Widget states live cleanly inside their owning window, while application data stays in a single place on the user side.
• 🎯 Deterministic Focus System: Built-in focus management with support for scheduled top-most windows.

🎛️ Widgets & Components

• 📊 Decoupled Tables, Scrolling & Clippers: Independent, transparent building blocks for tables, scroll regions, and clippers that keep the core architecture simple.
• 🧩 Essential Built-in Widgets: Ready-to-use tables, buttons, text labels, single-line and multi-line text inputs (with basic syntax highlighting), sliders, separators, checkboxes, and tabs.
---

## ⚡ Quick Start

```cpp
class MainWindow : public flgui::BaseWnd {
    void on_create() override {
        set_fullscreen_no_decor(); // bind to system window size, hide caption and border
    }

    void draw() override {
        flgui::request_frame_delay_ms(100); // request minimum 10 FPS for live FPS counter
        flgui::text_format("fps: {}", flgui::get_ctx()->fps);
        flgui::separator();
        flgui::text("Hello world!");
    }
};

// ... initialize context, backend, viewport, font ...

flgui::wnd_create_new<MainWindow>();
flgui::backend_main_cycle();
```

---

🛠️ Integration & Building

FlyttGui is designed to be dropped directly into your existing codebase with zero external build-system friction:
1. Add Core Files: Add flgui/ to your include paths and compile all .cpp files from the flgui/ directory.
2. Add Backends: Compile only the .cpp files from backends/ that match your chosen windowing and rendering stack (e.g., Win32 + FlCanvas, or SDL3 + FlCanvas).
3. Compiler Requirements:
	• A C++23-compliant compiler (MSVC, GCC, or Clang).
	• SSE2 & SSSE3 support enabled (<emmintrin.h>, <tmmintrin.h>):
		• MSVC: Enabled out of the box on x64 (pass /arch:SSE2 when targeting 32-bit x86).
		• GCC / Clang: Pass -mssse3 (which implies SSE2).

---

## 🎯 Ideal Use Cases

* **System & Developer Tools:** File managers, archivers, profilers, log viewers, installers, and configurators.
* **Game Engines & Editors & Settings & Game Menu:** Lightweight in-game debug overlays or standalone level/asset tools with predictable frame budgets.
* **Web Development (via SDL3):** Compile to WebAssembly (Emscripten) using the **SDL3** backend to run native C++ desktop-grade UIs directly in the browser without HTML/CSS/JS bloat.
* **Embedded / Low-Spec Environments:** Machines without dedicated GPUs, virtual machines, or remote desktop sessions using software rendering.

---

💎 Built with FlyttGui

* **FlyttManager** — A fast, cross-platform file manager built primarily with Linux in mind (featuring a custom VFS engine with archive support, scripting and direct OS syscalls).

---

## 😢 The Sad Note (Caveats)

* **TODO hell** Many important features is just not implemented yet. Including: popaps, resizing, table headers, 2-pass (meassure + drawing) rendering, many usefull widgets and so on...
* **Alpha version**. Bugs expected and must be fixed.
* **Requires C++23:** Built unapologetically on modern C++23 features (`std::string_view`, templates, OOP, modern standard utilities). Legacy compilers need not apply.
* **C++ Only (No Language Bindings):** Because the architecture relies heavily on C++23 idioms, RAII virtual windows, and direct user-side data references rather than a flat C ABI, **bindings for Python, C#, Rust, or Lua are unlikely to ever exist**. This is a pure C++ native tool.


