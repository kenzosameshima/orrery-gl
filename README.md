# Orrery-GL

A high-performance 3D N-body gravitational physics simulation with real-time GPU-accelerated rendering.

![Status](https://img.shields.io/badge/status-v1.0_alpha-blue)
![C++](https://img.shields.io/badge/C%2B%2B-20-blue)

## Overview

This project implements a real-time gravitational N-body simulation featuring:

- **Advanced Physics Simulation**
  - Direct pairwise N-body gravitational dynamics for the built-in 31-body
    Solar System (Sun through Neptune, with major moons)
  - Leapfrog (kick-drift-kick) integration for energy conservation
  - Fixed timestep control for reproducible orbital evolution
  - Gravitational softening to prevent singularities
  - Inelastic collision handling

- **Real-time Rendering**
  - GPU-accelerated instanced rendering (1 draw call for all bodies)
  - Per-fragment lighting on celestial bodies, with an emissive glow pass
    for stars
  - Orbital trail visualization with age-based transparency
  - Background grid with gravitational (Flamm's paraboloid) distortion
  - Configurable camera tracking and free-look modes

- **Interactive Controls**
  - Conservation monitoring (energy & momentum tracking)
  - Fixed timestep reporting
  - Pause/resume and VSync toggling

## Requirements

### System Requirements
- **GPU**: OpenGL 3.3+ support

### Build Dependencies
```bash
# Debian/Ubuntu
sudo apt-get install libglfw3-dev libglew-dev libglm-dev

# macOS (via Homebrew)
brew install glfw glew glm

# Arch Linux
sudo pacman -S glfw-x11 glew glm
```

## Building

### Option 1: Using Makefile (Recommended for Linux/macOS)

```bash
# Default build (optimized)
make

# Build with debugging symbols
make debug

# Build with maximum optimizations
make release

# Build and run
make run

# Build and run physics tests
make test

# Install to /usr/local/bin/
make install

# Parallel builds (use all cores)
make -j
```

### Option 2: Using CMake

```bash
# Configure and build
cmake -B build
cmake --build build --parallel

# Run tests
ctest --test-dir build --output-on-failure

# Run
./build/bin/orrery-gl

# Install
cmake --install build
```

## Usage

### Running the Simulation

```bash
# If built with Makefile
./bin/orrery-gl

# If built with CMake
./build/bin/orrery-gl
```

### Controls

| Key | Action |
|-----|--------|
| **W/A/S/D** | Move camera forward/left/backward/right |
| **Space/Shift** | Move camera up/down |
| **Mouse** | Look around |
| **Scroll** | Zoom in/out (fast camera movement) |
| **K** | Pause/Resume simulation |
| **T** | Toggle orbital trails |
| **N** | Print fixed timestep configuration |
| **M** | Toggle conservation monitoring (prints every 100 frames) |
| **F** | Cycle camera focus (free → body 0 → body 1 → ... → free) |
| **V** | Toggle VSync |
| **Q** | Quit |

## Project Structure

```
orrery-gl/
├── src/
│   ├── main.cc               # Application entry point
│   ├── app/                  # Window, input, camera, main loop
│   ├── physics/               # Body, PhysicsEngine, integration, collisions
│   ├── render/                 # RAII GL wrappers, mesh generation, renderers
│   └── simulation/             # Solar system preset, orbital mechanics
├── include/                    # Mirrors src/, one header per module
├── tests/                      # physics_tests unit tests (ctest)
├── Makefile                    # Build configuration (Makefile)
├── CMakeLists.txt              # Build configuration (CMake)
├── .gitignore                  # Git ignore patterns
└── README.md                   # This file
```

Physics, rendering, and application/input handling each live in their own
module under `src/`/`include/` (see Architecture below); `src/main.cc` is
just the entry point that calls into `app/`.

## Architecture

The codebase is organized into six major components:

1. **OpenGL RAII Wrappers** (Shader, Program, VAO, VBO)
   - Automatic resource management with move semantics
   - Zero-overhead abstractions

2. **Configuration Namespaces**
   - `physics_config`: Physical constants and simulation parameters
   - `camera_config`: Camera movement and interaction settings
   - `render_config`: Rendering quality and visual parameters

3. **Core Data Structures**
   - `Body`: Physical body state (position, velocity, mass, radius)
   - `Camera`: View state and focus tracking
   - `SimulationState`: Global simulation flags and body collection

4. **Renderer Classes**
   - `TrailRenderer`: Orbital trails with age-based fading
   - `SphereRenderer`: Instanced rendering of celestial bodies
   - `GridRenderer`: Gravitationally distorted background grid

5. **PhysicsEngine**
   - Main simulation orchestrator
   - Direct pairwise acceleration computation
   - Collision detection and response
   - Energy/momentum conservation analysis

6. **Application State and Control Flow**
   - Input handling and camera control
   - Main rendering loop
   - Window management
   - Initialization and cleanup

## Physics Notes

### Leapfrog Integration
The simulator uses fixed-step kick-drift-kick leapfrog integration:
```
v(t+dt/2) = v(t) + ½a(t)·dt
x(t+dt) = x(t) + v(t+dt/2)·dt
a(t+dt) = computed from new positions
v(t+dt) = v(t+dt/2) + ½a(t+dt)·dt
```

### Fixed Timestep
Physics time is accumulated and advanced in fixed-size simulation steps for
reproducible orbital evolution across variable render frame times.

## Performance Characteristics

- **Pairwise Solver**: O(n²) — suitable for the current 31-body scope
- **Rendering**: Single draw call (GPU instancing) — O(n) constant cost

## Known Limitations

- Rendering path uses single-precision floats (GLSL/OpenGL pipeline)
- Collision response is a perfectly inelastic merge (mass/momentum-weighted
  averaging), not full rigid-body dynamics (no restitution, fragmentation,
  or angular momentum)
- No persistence (simulations are not saved between sessions)

## Future Improvements

- [ ] Textures
- [ ] Multiple body types with different rendering styles
- [ ] Advanced collision physics (angular momentum, deformation)
- [ ] Double-precision rendering pipeline (physics is already double; only
      the GLSL/vertex data path is single-precision float)
- [ ] Hierarchical space partitioning optimization if the simulation scope grows
- [ ] GPU-accelerated physics compute shaders

## Compiler Warnings

This project is built with strict compiler flags (identical in both the
Makefile and CMakeLists.txt):
```
-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow
-Wformat=2 -Wcast-align -Wmissing-declarations -Wold-style-cast
-Woverloaded-virtual -Wnon-virtual-dtor -Wstrict-null-sentinel
-Wstrict-overflow=2 -Wundef -Werror
```

This ensures high code quality and catches potential issues early.

Contributions are welcome! Please:
1. Follow the existing code style
2. Maintain or improve compiler warning levels
3. Add tests for new features
4. Update README for significant changes

## Getting Help

- Check the controls table above
- Review the architecture section above
- Examine shader sources in `src/render/shader_program.cc` (inline GLSL)
- See inline comments throughout `src/` and `include/` for implementation
  details

## Credits

- **Inspiration**: [kavan](https://www.youtube.com/@kevkev-70)
- **Physics**: Borrowed algorithms from classic N-body simulation literature
- **Rendering**: OpenGL + GLFW + GLEW + GLM ecosystem

## License

MIT — see [LICENSE](LICENSE).

---

**Version**: 1.0.0
**Last Updated**: September 2026
**Status**: Alpha (active development)
