# Rendering and Shape Lab

## Overview
This project is an interactive 2D rendering and geometry testbed. Create and move shapes, switch drawing modes, inspect sprite rendering variants, and see approximate edge intersections and containment in real time.

## Features
- Rectangles, lines, circles, ellipses, rounded rectangles, points, triangles, polygons, quadratic and cubic Bezier curves, Catmull-Rom curves, and sprites.
- Per-shape wire, opaque fill, alpha, texture, and texture-alpha rendering modes.
- A generated checker/gradient texture, including texture fills clipped to closed shapes.
- Reusable bounds, hit-testing, point containment, intersections, scanline spans, and SIMD-backed fill routines in `Shape2D.h` (`/home/codeleaded/System/Static/Library/Shape2D.h`).
- Twelve sprite rendering paths: native-size, resized, sub-sprite, and resized sub-sprite, each with opaque, alpha, and alpha-tinted variants.
- Drag handles or whole shapes; collision markers include sampled boundary crossings and shapes contained within other shapes.

## Controls
- `1`-`9`, `0`: create rectangle, line, circle, Bezier, triangle, ellipse, rounded rectangle, polygon, sprite, or point.
- `Q`, `W`: create cubic Bezier or Catmull-Rom curve.
- `F`: cycle the default render mode, or the selected shape's mode.
- `R`: cycle polygon/triangle rendering implementations for new or selected shapes.
- `C`: cycle color; `T`: toggle texture fills; `Y`: switch between the two built-in textures.
- `V`: cycle sprite rendering variants; `Backspace`/`Delete`: remove the selected shape.
- Left-click a handle to move it, or drag inside a shape to move the whole shape. Use the mouse wheel to zoom and middle-drag to pan.

## Project Structure
```
Gui_Shapes_Intersection/
├── build/              # .exe files produced by Main.c
├── src/
│   └── Main.c          # Interactive rendering and geometry testbed
├── Makefile.linux      # Linux Build configuration
├── Makefile.windows    # Windows Build configuration
├── Makefile.wine       # Wine Build configuration
├── Makefile.web        # Emscripten Build configuration
├── README.md           # This file
├── LICENCE
└── .gitignore
```

`Main.c` keeps the demo-specific shape model, controls, and rendering dispatch. The
geometry and generic scanline-fill implementation is in the reusable
`Shape2D.h` library header, which uses the existing `Intrinsics.h` memory
operations for solid, alpha, and texture spans.

### Prerequisites
- C/C++ Compiler and Debugger (GCC, Clang)
- Make utility
- Standard development tools
- Libraries needed in specific projects (X11 for GUI)

## Build & Run
To build and run the project:

### Linux
```bash
cd Gui_Shapes_Intersection/
make -f Makefile.linux all
./build/Main
```

### Windows
```bash
cd Gui_Shapes_Intersection/
make -f Makefile.windows all
build\Main.exe
```

### Wine (Cross Compile for Windows)
```bash
cd Gui_Shapes_Intersection/
make -f Makefile.wine all
wine build/Main.exe
```

### WebAssembly (Emscripten)
```bash
cd Gui_Shapes_Intersection/
make -f Makefile.web all
emrun --no_browser --port 8080 build/index.html
```

For clean rebuild:
```bash
make -f Makefile.linux clean
make -f Makefile.linux all
```

For debug:
```bash
make -f Makefile.linux do
```

This README provides a clear guide on how to build and run the project across different platforms, ensuring that all necessary components are included for each environment.