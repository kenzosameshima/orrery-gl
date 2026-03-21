# Gravity Simulation

A high-performance 3D N-body gravitational physics simulation with real-time GPU-accelerated rendering.

![Status](https://img.shields.io/badge/status-v1.0_alpha-blue)
![C++](https://img.shields.io/badge/C%2B%2B-20-blue)

## Overview

This project implements a real-time gravitational N-body simulation featuring:

- **Advanced Physics Simulation**
  - N-body gravitational dynamics with two solver modes:
    - **Pairwise (Direct)**: O(n²) exact computation for few-body systems
    - **Barnes-Hut**: O(n log n) approximate solver using octree spatial decomposition
  - Velocity Verlet integration for energy conservation
  - Adaptive timestep control for numerical stability
  - Gravitational softening to prevent singularities
  - Inelastic collision handling

- **Real-time Rendering**
  - GPU-accelerated instanced rendering (1 draw call for all bodies)
  - Orbital trail visualization with age-based transparency
  - Ray-traced infinite background grid with gravitational lensing
  - Configurable camera tracking and free-look modes

- **Interactive Controls**
  - Solver mode switching on-the-fly
  - Conservation monitoring (energy & momentum tracking)
  - Adaptive timestep toggling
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

# Run
./build/bin/gravity-sim

# Install
cmake --install build
```

## Usage

### Running the Simulation

```bash
# If built with Makefile
./bin/gravity-sim

# If built with CMake
./build/bin/gravity-sim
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
| **N** | Toggle adaptive timestep |
| **M** | Toggle conservation monitoring (prints every 100 frames) |
| **F** | Cycle camera focus (free → body 0 → body 1 → ... → free) |
| **B** | Toggle solver (Pairwise ↔ Barnes-Hut) |
| **[ / ]** | Decrease/increase Barnes-Hut theta parameter |
| **V** | Toggle VSync |
| **Q** | Quit |

## Project Structure

```
gravity-sim/
├── src/
│   ├── main.cc              # Main application entry point
│   ├── physics/             # Physics engine implementations
│   ├── render/              # Rendering pipeline
│   ├── app/                 # Application state and control flow
│   ├── core/                # Core utilities and abstractions
│   └── simulation/          # Simulation management
├── include/                 # Header files (matching src structure)
├── shaders/                 # GLSL shader sources
├── assets/                  # Game assets (if any)
├── Makefile                 # Build configuration (Makefile)
├── CMakeLists.txt           # Build configuration (CMake)
├── .gitignore               # Git ignore patterns
└── README.md                # This file
```

Note: the current stable implementation is concentrated in `src/main.cc`.
The subdirectories under `src/` and `include/` are scaffolding for ongoing modularization.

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
   - `Body`: Physical body state (position, velocity, mass, trails)
   - `Camera`: View state and focus tracking
   - `SimulationState`: Global simulation flags and body collection

4. **Renderer Classes**
   - `TrailRenderer`: Orbital trails with age-based fading
   - `SphereRenderer`: Instanced rendering of celestial bodies
   - `GridRenderer`: Gravitationally distorted background grid

5. **PhysicsEngine**
   - Main simulation orchestrator
   - Pairwise and Barnes-Hut acceleration computation
   - Octree construction and traversal
   - Collision detection and response
   - Energy/momentum conservation analysis

6. **Application State and Control Flow**
   - Input handling and camera control
   - Main rendering loop
   - Window management
   - Initialization and cleanup

## Physics Notes

### Velocity Verlet Integration
The simulator uses Velocity Verlet integration for stability:
```
x(t+dt) = x(t) + v(t)·dt + ½a(t)·dt²
a(t+dt) = computed from new positions
v(t+dt) = v(t) + ½[a(t) + a(t+dt)]·dt
```

### Barnes-Hut Algorithm
The O(n log n) solver approximates distant groups of bodies:
- Builds octree spatial decomposition
- If (s/d < θ), treats node as point mass
- θ parameter controls accuracy/performance tradeoff

### Adaptive Timestep
Automatically adjusts timestep based on:
- Maximum acceleration (prevents integration errors)
- Orbital period estimation (maintains orbit accuracy)

## Performance Characteristics

- **Pairwise Solver**: O(n²) — suitable for ~100 bodies
- **Barnes-Hut Solver**: O(n log n) — scales to 1000+ bodies
- **Rendering**: Single draw call (GPU instancing) — O(n) constant cost

## Known Limitations

- Most implementation is currently centralized in `src/main.cc`
- Rendering path uses single-precision floats (GLSL/OpenGL pipeline)
- Collision response is simplified (velocity damping, not full rigid body dynamics)
- No persistence (simulations are not saved between sessions)

## Future Improvements

- [ ] Textures
- [ ] Multiple body types with different rendering styles
- [ ] Advanced collision physics (angular momentum, deformation)
- [ ] Extended precision (double) for long-term stability
- [ ] Hierarchical space partitioning optimization
- [ ] GPU-accelerated physics compute shaders

## Compiler Warnings

This project is built with strict compiler flags:
- `-Werror`: All warnings treated as errors
- `-Wall -Wextra -Wpedantic`: Comprehensive warnings
- `-Wstrict-overflow=2 -Wstrict-null-sentinel`: Extra safety

This ensures high code quality and catches potential issues early.

Contributions are welcome! Please:
1. Follow the existing code style
2. Maintain or improve compiler warning levels
3. Add tests for new features
4. Update README for significant changes

## Getting Help

- Check the controls table above
- Review the architecture section above
- Examine shader sources in `shaders/`
- See inline comments in `src/main.cc` for detailed explanations

## Credits

- **Inspiration**: [kavan](https://www.youtube.com/@kevkev-70)
- **Physics**: Borrowed algorithms from classic N-body simulation literature
- **Rendering**: OpenGL + GLFW + GLEW + GLM ecosystem
- **Inspiration**: Barnes & Hut (1986) octree algorithm paper

---

**Version**: 1.0.0
**Last Updated**: March 2026
**Status**: Alpha (active development)
