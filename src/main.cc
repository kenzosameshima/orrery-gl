// 3D N-body Gravitational Simulation
//
// A high-performance physics simulation implementing gravitational dynamics with
// advanced rendering techniques and numerical integration methods.
//
// ==============================================================================
// FEATURES
// ==============================================================================
//
// Physics Simulation:
//   - N-body gravitational dynamics with two solver modes:
//     * Pairwise (direct): O(n²) exact computation for few-body systems
//     * Barnes-Hut: O(n log n) approximate solver using octree spatial decomposition
//   - Velocity Verlet integration for second-order accuracy and energy conservation
//   - Adaptive timestep control based on:
//     * Maximum acceleration (prevents integration errors)
//     * Orbital period estimation (maintains orbit accuracy)
//   - Gravitational softening to prevent numerical singularities at close encounters
//   - Inelastic collision handling with energy dissipation
//   - Conservation monitoring (energy and momentum tracking)
//
// Rendering:
//   - GPU-accelerated instanced rendering (single draw call for all bodies)
//   - Sphere mesh generation with configurable tessellation
//   - Orbital trail visualization with age-based transparency fading
//   - Ray-traced infinite background grid with gravitational lensing distortion
//   - Camera tracking mode (follow individual bodies)
//   - Smooth depth blending and transparency
//
// Controls:
//   - W/A/S/D/Space/Shift: Camera movement
//   - Mouse: Look around
//   - Scroll: Fast camera movement
//   - K: Pause/Resume simulation
//   - T: Toggle orbital trails
//   - N: Toggle adaptive timestep
//   - M: Toggle conservation monitoring (prints every 100 frames)
//   - F: Cycle camera focus (free → body 0 → body 1 → ... → free)
//   - B: Toggle solver (Pairwise → Barnes-Hut)
//   - [ / ]: Decrease/increase Barnes-Hut theta parameter
//   - V: Toggle VSync
//   - Q: Quit
//
// ==============================================================================
// ARCHITECTURE
// ==============================================================================
//
// The code is organized into the following major components:
//
// 1. OpenGL RAII Wrappers (lines ~60-280)
//    - Shader, Program, VAO, VBO, FullscreenQuad
//    - Automatic resource management with move semantics
//
// 2. Configuration Namespaces (lines ~290-335)
//    - physics_config: Physical constants and simulation parameters
//    - camera_config: Camera movement and interaction settings
//    - render_config: Rendering quality and visual parameters
//
// 3. Core Data Structures (lines ~340-520)
//    - Body: Physical body state (position, velocity, mass, trails)
//    - Camera: View state and focus tracking
//    - SimulationState: Global simulation flags and body collection
//    - Input handling structures
//
// 4. Renderer Classes (lines ~590-815)
//    - TrailRenderer: Draws orbital trails with age-based fading
//    - SphereRenderer: Instanced rendering of celestial bodies
//    - GridRenderer: Gravitationally distorted background grid
//
// 5. PhysicsEngine (lines ~816-1298)
//    - Main physics simulation orchestrator
//    - Pairwise and Barnes-Hut acceleration computation
//    - Octree construction and traversal
//    - Collision detection and response
//    - Energy/momentum conservation analysis
//
// 6. Application State and Control Flow (lines ~1299+)
//    - Input handling and camera control
//    - Main rendering loop
//    - Window management
//    - Initialization and cleanup
//
// ==============================================================================

#include <GL/glew.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <deque>
#include <iostream>
#include <limits>
#include <utility>
#include <vector>

namespace {

constexpr char kVertexShaderSource[] = R"glsl(#version 330 core
layout(location=0) in vec3 aPos;
layout(location=1) in vec4 aColor;
layout(location=2) in mat4 instanceModel;
layout(location=6) in vec4 instanceColor;
uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;
uniform bool use_instancing;
out vec4 vertexColor;
void main() {
  mat4 transform = use_instancing ? instanceModel : model;
  gl_Position = projection * view * transform * vec4(aPos, 1.0);
  vertexColor = use_instancing ? instanceColor : aColor;
}
)glsl";

constexpr char kFragmentShaderSource[] = R"glsl(#version 330 core
in vec4 vertexColor;
out vec4 FragColor;
void main() {
  FragColor = vertexColor;
}
)glsl";

/**
 * @brief RAII wrapper for OpenGL shader object.
 *
 * Automatically compiles the shader and cleans up on destruction.
 * Supports move semantics but not copy.
 */
class Shader {
 public:
  Shader() = default;

  /**
   * @brief Creates and compiles a shader of the given type from source code.
   * @param type GL_VERTEX_SHADER or GL_FRAGMENT_SHADER, etc.
   * @param source Null-terminated GLSL source code
   */
  explicit Shader(GLenum type, const char* source) {
    id_ = glCreateShader(type);
    glShaderSource(id_, 1, &source, nullptr);
    glCompileShader(id_);

    GLint success = GL_FALSE;
    glGetShaderiv(id_, GL_COMPILE_STATUS, &success);
    if (!success) {
      char info_log[512] = {};
      glGetShaderInfoLog(id_, sizeof(info_log), nullptr, info_log);
      std::cerr << "Shader compilation failed: " << info_log << std::endl;
      glDeleteShader(id_);
      id_ = 0;
    }
  }

  Shader(const Shader&) = delete;
  Shader& operator=(const Shader&) = delete;

  Shader(Shader&& other) noexcept : id_(std::exchange(other.id_, 0)) {}

  Shader& operator=(Shader&& other) noexcept {
    if (this != &other) {
      if (id_ != 0) {
        glDeleteShader(id_);
      }
      id_ = std::exchange(other.id_, 0);
    }
    return *this;
  }

  ~Shader() {
    if (id_ != 0) {
      glDeleteShader(id_);
    }
  }

  [[nodiscard]] GLuint Id() const { return id_; }
  [[nodiscard]] bool IsValid() const { return id_ != 0; }

 private:
  GLuint id_ = 0;
};

/**
 * @brief RAII wrapper for complete OpenGL shader program.
 *
 * Links vertex + fragment shaders and provides uniform location lookup.
 */
class Program {
 public:
  Program() = default;

  /**
   * @brief Builds and links a shader program from vertex and fragment sources.
   * @param vertex_source GLSL vertex shader source
   * @param fragment_source GLSL fragment shader source
   */
  Program(const char* vertex_source, const char* fragment_source) {
    Shader vertex_shader(GL_VERTEX_SHADER, vertex_source);
    Shader fragment_shader(GL_FRAGMENT_SHADER, fragment_source);
    if (!vertex_shader.IsValid() || !fragment_shader.IsValid()) {
      return;
    }

    id_ = glCreateProgram();
    glAttachShader(id_, vertex_shader.Id());
    glAttachShader(id_, fragment_shader.Id());
    glLinkProgram(id_);

    GLint success = GL_FALSE;
    glGetProgramiv(id_, GL_LINK_STATUS, &success);
    if (!success) {
      char info_log[512] = {};
      glGetProgramInfoLog(id_, sizeof(info_log), nullptr, info_log);
      std::cerr << "Shader program linking failed: " << info_log << std::endl;
      glDeleteProgram(id_);
      id_ = 0;
    }
  }

  Program(const Program&) = delete;
  Program& operator=(const Program&) = delete;

  Program(Program&& other) noexcept : id_(std::exchange(other.id_, 0)) {}

  Program& operator=(Program&& other) noexcept {
    if (this != &other) {
      if (id_ != 0) {
        glDeleteProgram(id_);
      }
      id_ = std::exchange(other.id_, 0);
    }
    return *this;
  }

  ~Program() {
    if (id_ != 0) {
      glDeleteProgram(id_);
    }
  }

  void Use() const {
    if (id_ != 0) {
      glUseProgram(id_);
    }
  }

  [[nodiscard]] GLint Uniform(const char* name) const {
    return glGetUniformLocation(id_, name);
  }
  [[nodiscard]] bool IsValid() const { return id_ != 0; }

 private:
  GLuint id_ = 0;
};

/**
 * @brief RAII wrapper for OpenGL Vertex Array Object (VAO).
 */
class VAO {
 public:
  VAO() { glGenVertexArrays(1, &id_); }

  VAO(const VAO&) = delete;
  VAO& operator=(const VAO&) = delete;

  VAO(VAO&& other) noexcept : id_(std::exchange(other.id_, 0)) {}

  VAO& operator=(VAO&& other) noexcept {
    if (this != &other) {
      if (id_ != 0) {
        glDeleteVertexArrays(1, &id_);
      }
      id_ = std::exchange(other.id_, 0);
    }
    return *this;
  }

  ~VAO() {
    if (id_ != 0) {
      glDeleteVertexArrays(1, &id_);
    }
  }

  void Bind() const { glBindVertexArray(id_); }
  void Unbind() const { glBindVertexArray(0); }

 private:
  GLuint id_ = 0;
};

/**
 * @brief RAII wrapper for OpenGL Vertex Buffer Object (VBO / ARRAY_BUFFER).
 */
class VBO {
 public:
  VBO() { glGenBuffers(1, &id_); }

  VBO(const VBO&) = delete;
  VBO& operator=(const VBO&) = delete;

  VBO(VBO&& other) noexcept : id_(std::exchange(other.id_, 0)) {}

  VBO& operator=(VBO&& other) noexcept {
    if (this != &other) {
      if (id_ != 0) {
        glDeleteBuffers(1, &id_);
      }
      id_ = std::exchange(other.id_, 0);
    }
    return *this;
  }

  ~VBO() {
    if (id_ != 0) {
      glDeleteBuffers(1, &id_);
    }
  }

  void Bind() const { glBindBuffer(GL_ARRAY_BUFFER, id_); }
  void Unbind() const { glBindBuffer(GL_ARRAY_BUFFER, 0); }

 private:
  GLuint id_ = 0;
};

/**
 * @brief Simple screen-space quad used for full-screen post-process effects
 *        (currently only the ray-traced gravitational grid).
 */
class FullscreenQuad {
 public:
  FullscreenQuad() {
    std::vector<float> vertices = {
      -1.0f, -1.0f,
       1.0f, -1.0f,
      -1.0f,  1.0f,
       1.0f, -1.0f,
       1.0f,  1.0f,
      -1.0f,  1.0f
    };
    vao_.Bind();
    vbo_.Bind();
    glBufferData(
        GL_ARRAY_BUFFER,
        static_cast<GLsizeiptr>(vertices.size() * sizeof(float)),
        vertices.data(),
        GL_STATIC_DRAW);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), nullptr);
    glEnableVertexAttribArray(0);
    vao_.Unbind();
  }

  void Draw() const {
    vao_.Bind();
    glDrawArrays(GL_TRIANGLES, 0, 6);
    vao_.Unbind();
  }

 private:
  VAO vao_;
  VBO vbo_;
};


// ------------------------------------------------------------------------------
// Configuration constants — grouped by domain
// ------------------------------------------------------------------------------

/**
 * @brief Physics simulation parameters and physical constants.
 *
 * This namespace contains all constants related to gravitational physics,
 * numerical integration, and collision handling. Units are SI unless otherwise
 * specified.
 */
namespace physics_config {
  // Fundamental physical constants
  constexpr double kGravitationalConstant = 6.674184e-11;  // G in m^3/(kg^-1s^-2)
  constexpr double kSpeedOfLightMps = 299792458.0;        // c in m/s
  constexpr double kGravityScale = 1.0;  // Multiplier for artistic control
  constexpr double kEffectiveGravitationalConstant = kGravitationalConstant * kGravityScale;

  // Unit conversion
  constexpr double kMetersPerWorldUnit = 100000.0;  // 1 world unit = 100 km
  constexpr double kRadiusRenderScale = 100000.0;   // Scaling factor for visual sphere size

  // Collision handling
  constexpr double kCollisionVelocityScale = -0.2;  // Inelastic collision coefficient

  // Interactive body creation
  constexpr double kMassGrowthPerSecond = 1.0;  // Mass multiplier per second when holding RMB

  // Time integration parameters
  constexpr double kPhysicsTimeScale = 5000.0;       // Simulation speed multiplier
  constexpr double kMaxDeltaTime = 0.1;              // Maximum timestep (seconds, real-time)
  constexpr double kMaxSubstepTime = 50.0;           // Maximum substep (seconds, simulation-time)
  constexpr double kAdaptiveTimestepSafety = 0.1;    // Safety factor for adaptive timestep
  constexpr double kOrbitalPeriodDtFraction = 0.02;  // Timestep fraction of orbital period

  // Numerical stability
  constexpr double kGravitationalSoftening = 1e-5;  // Softening length in meters (prevents singularities)
  constexpr double kBarnesHutMinDistance = 1e-6;    // Minimum distance for Barnes-Hut computation
}  // namespace physics_config

/**
 * @brief Camera movement and interaction settings.
 */
namespace camera_config {
  constexpr float kMoveSpeed = 1000.0f;             // WASD movement speed (world units/sec)
  constexpr float kScrollMoveSpeed = 50000.0f;      // Mouse wheel movement speed
  constexpr float kMouseSensitivity = 0.1f;         // Mouse look sensitivity
  constexpr double kObjectPlacementStep = 0.5;      // Arrow key placement step size
  constexpr float kFocusOffset = 5000.0f;           // Distance behind body when tracking
}  // namespace camera_config

/**
 * @brief Rendering quality and visual effect parameters.
 */
namespace render_config {
  // Projection and viewing
  constexpr float kGridProjectionFarPlane = 750000.0f;  // Far clipping plane distance

  // Grid distortion effect (gravitational lensing visualization)
  constexpr float kGridDisplacementScale = 10.0f;      // Schwarzschild radius displacement strength
  constexpr float kGridVerticalCompression = 15.0f;    // Y-axis compression for visual effect
  constexpr float kGridVerticalOffset = 3000.0f;       // Vertical offset of grid plane
  constexpr float kGridYAxisFactor = 0.3f;             // Y-axis extent relative to XZ
  constexpr int kGridPlaneYPosition = 3;               // Grid position in Y-plane steps
  constexpr double kGridUpdateThreshold = 0.1;         // Minimum body movement to trigger grid update

  // Sphere tessellation (higher = smoother spheres, slower rendering)
  constexpr int kSphereStacks = 10;   // Latitude divisions
  constexpr int kSphereSectors = 10;  // Longitude divisions

  // Orbital trail configuration
  constexpr size_t kMaxTrailLength = 28000;         // Maximum trail points per body
  constexpr double kTrailMinSampleInterval = 0.01;  // Minimum time between trail samples
  constexpr double kTrailMinDistance = 1.0;         // Minimum distance to add trail point
}  // namespace render_config


// ------------------------------------------------------------------------------
// Core Data Structures
// ------------------------------------------------------------------------------

/**
 * @brief Perspective projection parameters.
 *
 * Encapsulates the camera's viewing frustum configuration and provides
 * convenient matrix generation for the projection transformation.
 */
struct Projection {
  float fov_degrees = 45.0f;  // Field of view (vertical angle)
  float aspect = 800.0f / 600.0f;  // Width/height ratio
  float near_plane = 0.1f;  // Near clipping plane
  float far_plane = render_config::kGridProjectionFarPlane;  // Far clipping plane

  // Computes the projection matrix using GLM perspective function
  glm::mat4 Matrix() const {
    return glm::perspective(glm::radians(fov_degrees), aspect, near_plane, far_plane);
  }
};

/**
 * @brief Window state for fullscreen toggle persistence.
 *
 * Stores windowed mode geometry so we can restore it when exiting fullscreen.
 */
struct WindowState {
  bool fullscreen = false;
  int window_x = 0;
  int window_y = 0;
  int window_width = 800;
  int window_height = 600;
};

/**
 * @brief Frame timing state for delta time computation.
 */
struct Timing {
  double delta_time = 0.0;  // Time since last frame (seconds)
  double last_frame = 0.0;  // Timestamp of previous frame
};

/**
 * @brief Input intent parsed from keyboard/mouse state.
 *
 * Separates raw input polling from action interpretation. This struct
 * represents the player's intent derived from hardware state, making
 * the action handling code cleaner and more testable.
 */
struct InputIntent {
  // Camera movement
  bool forward = false;
  bool backward = false;
  bool left = false;
  bool right = false;
  bool up = false;
  bool down = false;

  // Simulation control
  bool toggle_pause = false;
  bool quit = false;

  // Feature toggles (edge-triggered)
  bool toggle_trails = false;
  bool toggle_adaptive_timestep = false;
  bool toggle_monitoring = false;
  bool cycle_focus = false;

  // Physics parameter adjustment
  bool decrease_theta = false;
  bool increase_theta = false;
  bool toggle_solver = false;
  bool toggle_vsync = false;
};

/**
 * @brief Tracks previous keyboard state for edge-triggered actions.
 *
 * Prevents key repeat from triggering toggle actions multiple times.
 * Each bool stores whether the key was pressed in the previous frame.
 */
struct InputState {
  bool k_key_was_pressed = false;
  bool t_key_was_pressed = false;
  bool n_key_was_pressed = false;
  bool m_key_was_pressed = false;
  bool f_key_was_pressed = false;
  bool left_bracket_was_pressed = false;
  bool right_bracket_was_pressed = false;
  bool b_key_was_pressed = false;
  bool v_key_was_pressed = false;
};

/**
 * @brief Camera state for 3D viewing and tracking.
 *
 * Supports both free-flying camera and body-tracking modes. When
 * focused_body_index >= 0, the camera follows that body while
 * maintaining user-controlled orientation.
 */
struct Camera {
  glm::vec3 position = glm::vec3(0.0f, 1000.0f, 5000.0f);
  glm::vec3 front = glm::vec3(0.0f, 0.0f, -1.0f);  // View direction
  glm::vec3 up = glm::vec3(0.0f, 1.0f, 0.0f);

  // Mouse state for look-around
  float last_x = 400.0f;
  float last_y = 300.0f;
  float yaw = -90.0f;   // Horizontal rotation (degrees)
  float pitch = 0.0f;   // Vertical rotation (degrees)

  /// Index of body to follow, or -1 for free camera
  int focused_body_index = -1;
};

/**
 * @brief Physical body in the N-body simulation.
 *
 * Represents a celestial body (planet, moon, star, or particle) with
 * full dynamical state. Each body maintains its own orbital trail
 * history with adaptive sampling to reduce memory usage.
 *
 * The radius is computed from mass and density using spherical volume,
 * then scaled down for rendering. This provides realistic relative sizes
 * while keeping bodies visible at astronomical distances.
 */
struct Body {
  // Kinematic state (world units, not SI)
  glm::dvec3 position = glm::dvec3(0.0);
  glm::dvec3 velocity = glm::dvec3(0.0);
  glm::dvec3 acceleration = glm::dvec3(0.0);

  // Physical properties
  double mass = 0.0;          // Kilograms
  double density = 3344.0;    // kg/m^3 (Moon's average density by default)
  double radius = 0.0;        // World units (computed from mass and density)

  // Visual properties
  glm::vec4 color = glm::vec4(1.0f, 0.0f, 0.0f, 1.0f);  // RGBA

  // Orbital trail visualization
  std::deque<glm::vec3> trail_positions;  // History of positions
  std::deque<float> trail_ages;           // Age of each point (0.0 = new, 1.0 = old)
  double trail_time_since_last_sample = 0.0;

  // State flags
  bool initializing = false;
  bool launched = false;
  bool target = false;        // (Reserved for future use)

  Body(glm::dvec3 initial_position,
       glm::dvec3 initial_velocity,
       double initial_mass,
       double initial_density = 3344.0)
      : position(initial_position),
        velocity(initial_velocity),
        mass(initial_mass),
        density(initial_density) {
    RecomputeRadius();
  }

  /**
   * @brief Computes visual radius from mass and density.
   *
   * Uses spherical volume formula: V = (4/3)pi*r^3
   * Solves for r: r = cbrt((3*m)/(4*pi))
   * Then scales down by kRadiusRenderScale for rendering.
   */
  void RecomputeRadius() {
    const double volume = (3.0 * mass / density) / (4.0 * glm::pi<double>());
    radius = std::cbrt(volume) / physics_config::kRadiusRenderScale;
  }

  /**
   * @brief Updates orbital trail history with adaptive sampling.
   *
   * Adds new points to the trail only if sufficient time has passed
   * and the body has moved far enough. This prevents trail congestion
   * during slow motion and reduces memory usage.
   *
   * Existing trail points age gradually, and the oldest points are
   * removed when the trail exceeds the maximum length.
   *
   * @param delta_time Simulation time elapsed since last update
   */
  void UpdateTrail(double delta_time) {
    if (initializing) {
      return;
    }

    trail_time_since_last_sample += delta_time;
    const glm::vec3 current_position(
        static_cast<float>(position.x),
        static_cast<float>(position.y),
        static_cast<float>(position.z));

    // Skip if not enough time has passed or not moved far enough
    if (!trail_positions.empty()) {
      const glm::vec3 delta = current_position - trail_positions.back();
      const double distance_squared = static_cast<double>(glm::dot(delta, delta));
      const double min_distance_squared =
          render_config::kTrailMinDistance * render_config::kTrailMinDistance;
      if (trail_time_since_last_sample < render_config::kTrailMinSampleInterval &&
          distance_squared < min_distance_squared) {
        return;
      }
    }

    // Add new trail point
    trail_positions.push_back(current_position);
    trail_ages.push_back(0.0f);  // New point starts at age 0
    trail_time_since_last_sample = 0.0;

    // Age existing trail points progressively
    for (float& age : trail_ages) {
      age = std::min(1.0f, age + (1.0f / static_cast<float>(render_config::kMaxTrailLength)));
    }

    // Remove oldest points if trail exceeds max length
    if (trail_positions.size() > render_config::kMaxTrailLength) {
      trail_positions.pop_front();
      trail_ages.pop_front();
    }
  }
};

/**
 * @brief Global simulation state and runtime flags.
 */
struct SimulationState {
  std::vector<Body> bodies;  // All bodies in the simulation

  // Runtime control flags
  bool running = true;
  bool paused = false;
  bool trails_enabled = true;
  bool adaptive_timestep_enabled = true;
  bool conservation_monitoring_enabled = false;
  bool vsync_enabled = true;

  int frame_counter = 0;  // For periodic monitoring output
};

/**
 * @brief Energy and momentum conservation metrics.
 *
 * Used for validation and debugging of the physics integration.
 * Total energy and momentum should remain constant in an isolated system.
 */
struct ConservationMetrics {
  double kinetic_energy = 0.0;      // 1/2 * mv^2 summed over all bodies
  double potential_energy = 0.0;    // -GMm/r summed over all pairs
  double total_energy = 0.0;        // KE + PE
  glm::dvec3 total_momentum = glm::dvec3(0.0);  // mv summed over all bodies
};

/**
 * @brief Cached OpenGL uniform locations for efficient rendering.
 *
 * Retrieved once during initialization and reused every frame to avoid
 * repeated string lookups in the shader program.
 */
struct RenderContext {
  // Standard shader uniforms (for body and trail rendering)
  GLint model_loc = -1;
  GLint view_loc = -1;
  GLint projection_loc = -1;
  GLint use_instancing_loc = -1;

  // Grid shader uniforms (for ray-traced background)
  GLint inv_projection_loc = -1;
  GLint inv_view_loc = -1;
  GLint camera_pos_loc = -1;
  GLint grid_size_minor_loc = -1;
  GLint grid_size_major_loc = -1;
  GLint grid_fade_factor_loc = -1;
  GLint object_count_loc = -1;
  GLint object_positions_loc = -1;
  GLint object_masses_loc = -1;
};

/**
 * @brief GLSL shaders for ray-traced background grid.
 *
 * Implements a fullscreen quad ray-marching technique that renders an
 * infinite XZ grid plane with perspective-correct positioning. The grid
 * is distorted based on the Schwarzschild radius of nearby massive bodies,
 * creating a gravitational lensing visualization.
 *
 * The fragment shader:
 * 1. Reconstructs world-space ray from screen coordinates
 * 2. Ray-plane intersection at y=0
 * 3. Applies gravitational displacement based on body masses
 * 4. Draws grid lines with distance-based fading
 * 5. Supports minor and major grid lines for scale reference
 */
namespace ray_traced_grid_shaders {
constexpr const char* kVertexShaderSource = R"glsl(
#version 330 core
layout(location = 0) in vec2 aPos;
out vec2 uv;
void main() {
  uv = aPos;
  gl_Position = vec4(aPos, 0.0, 1.0);
}
)glsl";

constexpr const char* kFragmentShaderSource = R"glsl(
#version 330 core
in vec2 uv;
out vec4 FragColor;
uniform mat4 invProjection;
uniform mat4 invView;
uniform vec3 cameraPos;
uniform float gridSizeMinor;
uniform float gridSizeMajor;
uniform float gridFadeFactor;
uniform int objectCount;
uniform vec3 objectPositions[8];
uniform float objectMasses[8];

float grid(vec2 coord, float size) {
  vec2 r = abs(fract(coord / size - 0.5) - 0.5) / fwidth(coord / size);
  return 1.0 - min(r.x, r.y);
}

void main() {
  vec4 clip = vec4(uv, -1.0, 1.0);
  vec4 view = invProjection * clip;
  view /= view.w;
  vec3 rayDir = normalize((invView * vec4(view.xyz, 0.0)).xyz);
  float t = -cameraPos.y / rayDir.y;
  if (t < 0.0) discard;
  vec3 worldPos = cameraPos + rayDir * t;

  // Apply gravity-based grid distortion
  vec2 gridDisplacement = vec2(0.0);
  for (int i = 0; i < objectCount; i++) {
    vec3 delta = objectPositions[i] - worldPos;
    float dist = length(delta);
    if (dist > 0.001) {
      vec2 dir = normalize(delta.xz);
      float strength = objectMasses[i] / (dist * dist + 100.0);
      gridDisplacement += dir * strength * 50.0;
    }
  }

  vec2 coord = worldPos.xz + gridDisplacement;
  float minor = grid(coord, gridSizeMinor);
  float major = grid(coord, gridSizeMajor);
  float line = max(minor * 0.6, major);
  float dist = length(worldPos.xz - cameraPos.xz);
  float fade = exp(-dist * gridFadeFactor);
  line *= fade;
  vec3 color = vec3(1.0);
  FragColor = vec4(color, line * 0.8);
}
)glsl";
}  // namespace ray_traced_grid_shaders

// Forward declarations
struct AppState;
GLFWwindow* InitializeGlfw();
glm::vec3 SphericalToCartesian(float radius, float theta, float phi);
std::vector<float> GenerateUnitSphereMesh(int stacks, int sectors);
std::vector<float> CreateGridVertices(float size, int divisions,
                                      const std::vector<Body>& bodies);

// -----------------------------------------------------------------------------
// Renderer Classes
// -----------------------------------------------------------------------------

/**
 * @brief Renders orbital trails with age-based transparency fading.
 *
 * Each body's trail is drawn as a line strip with per-vertex colors.
 * Older trail points fade progressively to show motion history.
 *
 * The renderer maintains persistent GPU buffers that are updated each
 * frame with the current trail data, reducing allocation overhead.
 *
 * Trail alpha: 0.9 (newest) → 0.1 (oldest)
 */
class TrailRenderer {
 public:
  TrailRenderer() {
    vao_.Bind();

    // Position buffer
    position_vbo_.Bind();
    glBufferData(
        GL_ARRAY_BUFFER,
        render_config::kMaxTrailLength * 3 * sizeof(float),
        nullptr,
        GL_DYNAMIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), nullptr);
    glEnableVertexAttribArray(0);

    // Color buffer
    color_vbo_.Bind();
    glBufferData(
        GL_ARRAY_BUFFER,
        render_config::kMaxTrailLength * 4 * sizeof(float),
        nullptr,
        GL_DYNAMIC_DRAW);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, 4 * sizeof(float), nullptr);
    glEnableVertexAttribArray(1);

    vao_.Unbind();

    // Pre-allocate vectors to avoid frame-by-frame reallocation
    trail_positions_data_.reserve(render_config::kMaxTrailLength * 3);
    trail_colors_data_.reserve(render_config::kMaxTrailLength * 4);
  }

  /**
   * @brief Draws orbital trails for all bodies.
   *
   * For each body with at least 2 trail points:
   * 1. Builds position and color vertex data
   * 2. Applies age-based alpha gradient
   * 3. Uploads to GPU via glBufferSubData
   * 4. Draws as GL_LINE_STRIP
   *
   * @param render_context Shader uniform locations
   * @param bodies All simulation bodies
   * @param trails_enabled Global trail visibility toggle
   */
  void DrawTrails(const RenderContext& render_context,
                  const std::vector<Body>& bodies,
                  bool trails_enabled) {
    if (!trails_enabled) {
      return;
    }

    for (const Body& body : bodies) {
      if (body.trail_positions.size() < 2) {
        continue;
      }

      // Clear and rebuild vertex data with age-based colors
      trail_positions_data_.clear();
      trail_colors_data_.clear();

      for (size_t i = 0; i < body.trail_positions.size(); ++i) {
        const glm::vec3& pos = body.trail_positions[i];
        trail_positions_data_.push_back(pos.x);
        trail_positions_data_.push_back(pos.y);
        trail_positions_data_.push_back(pos.z);

        // Age-based transparency: older points fade out
        float age = body.trail_ages[i];  // 0.0 = newest, 1.0 = oldest
        float alpha = 0.1f + (0.8f * (1.0f - age));  // Range: 0.1 to 0.9

        // Color: use body color with age-based alpha
        trail_colors_data_.push_back(body.color.r);
        trail_colors_data_.push_back(body.color.g);
        trail_colors_data_.push_back(body.color.b);
        trail_colors_data_.push_back(alpha);
      }

      // Upload position data
      position_vbo_.Bind();
      glBufferSubData(GL_ARRAY_BUFFER, 0,
                      static_cast<GLsizeiptr>(trail_positions_data_.size() * sizeof(float)),
                      trail_positions_data_.data());

      // Upload color data
      color_vbo_.Bind();
      glBufferSubData(
          GL_ARRAY_BUFFER,
          0,
          static_cast<GLsizeiptr>(trail_colors_data_.size() * sizeof(float)),
          trail_colors_data_.data());

      // Draw trail
      glm::mat4 model = glm::mat4(1.0f);
      glUniformMatrix4fv(render_context.model_loc, 1, GL_FALSE, glm::value_ptr(model));

      vao_.Bind();
      glLineWidth(2.0f);
      glDrawArrays(GL_LINE_STRIP, 0, static_cast<GLsizei>(body.trail_positions.size()));
    }
  }

 private:
  VAO vao_;
  VBO position_vbo_;
  VBO color_vbo_;
  std::vector<float> trail_positions_data_;  // CPU-side buffer for GPU upload
  std::vector<float> trail_colors_data_;
};

/**
 * @brief Renders celestial bodies as spheres using GPU instancing.
 *
 * Instancing allows all bodies to be drawn with a single glDrawArraysInstanced
 * call, which is 50-100× faster than individual draw calls for large N.
 *
 * Each instance receives:
 * - Model matrix (position + scale transform)
 * - Color (RGBA)
 *
 * The sphere mesh is generated once at construction and reused for all bodies.
 * Only the per-instance data changes each frame.
 */
class SphereRenderer {
 public:
  SphereRenderer() {
    vertices_ = GenerateUnitSphereMesh(
        render_config::kSphereStacks,
        render_config::kSphereSectors);
    vertex_float_count_ = vertices_.size();
    vao_.Bind();
    vertex_vbo_.Bind();
    glBufferData(
        GL_ARRAY_BUFFER,
        static_cast<GLsizeiptr>(vertex_float_count_ * sizeof(float)),
        vertices_.data(),
        GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), nullptr);
    glEnableVertexAttribArray(0);
    vao_.Unbind();
  }

  /**
   * @brief Draws all bodies in a single instanced draw call.
   *
   * Performance optimization: instead of looping over bodies and calling
   * glDrawArrays N times, we upload all transforms/colors to instance
   * buffers and call glDrawArraysInstanced once.
   *
   * @param render_context Shader uniform locations
   * @param bodies All simulation bodies
   */
  void DrawBodiesInstanced(const RenderContext& render_context,
                           const std::vector<Body>& bodies) {
    if (bodies.empty()) {
      return;
    }

    // Build instance data (model matrices and colors)
    instance_models_.clear();
    instance_colors_.clear();
    instance_models_.reserve(bodies.size());
    instance_colors_.reserve(bodies.size());

    for (const Body& body : bodies) {
      glm::mat4 model = glm::mat4(1.0f);

      model = glm::translate(
          model,
          glm::vec3(static_cast<float>(body.position.x),
                    static_cast<float>(body.position.y),
                    static_cast<float>(body.position.z)));

      model = glm::scale(model, glm::vec3(static_cast<float>(body.radius)));

      instance_models_.push_back(model);
      instance_colors_.push_back(body.color);
    }

    // Enable instancing in shader
    glUniform1i(render_context.use_instancing_loc, 1);

    vao_.Bind();

    // Upload instance model matrices (mat4 uses 4 consecutive attribute locations)
    instance_vbo_.Bind();
    glBufferData(
        GL_ARRAY_BUFFER,
        static_cast<GLsizeiptr>(instance_models_.size() * sizeof(glm::mat4)),
        instance_models_.data(),
        GL_DYNAMIC_DRAW);
    for (int i = 0; i < 4; ++i) {
      const GLuint attrib_index = static_cast<GLuint>(2 + i);

      glEnableVertexAttribArray(attrib_index);

      glVertexAttribPointer(
          attrib_index,
          4,
          GL_FLOAT,
          GL_FALSE,
          sizeof(glm::mat4),
          reinterpret_cast<void*>(static_cast<size_t>(i) * sizeof(glm::vec4)));
      glVertexAttribDivisor(attrib_index, 1);  // Advance per instance, not per vertex
    }

    // Upload instance colors
    instance_color_vbo_.Bind();
    glBufferData(
        GL_ARRAY_BUFFER,
        static_cast<GLsizeiptr>(instance_colors_.size() * sizeof(glm::vec4)),
        instance_colors_.data(), GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(6);
    glVertexAttribPointer(6, 4, GL_FLOAT, GL_FALSE, sizeof(glm::vec4), nullptr);
    glVertexAttribDivisor(6, 1);

    // Single instanced draw call for all bodies
    glDrawArraysInstanced(
        GL_TRIANGLES,
        0,
        static_cast<GLsizei>(vertex_float_count_ / 3),
        static_cast<GLsizei>(bodies.size()));

    // Reset instance divisors
    for (int i = 0; i < 4; ++i) {
      glVertexAttribDivisor(static_cast<GLuint>(2 + i), 0);
    }
    glVertexAttribDivisor(6, 0);
    glUniform1i(render_context.use_instancing_loc, 0);
  }

 private:
  VAO vao_;
  VBO vertex_vbo_;         // Unit sphere mesh (static)
  VBO instance_vbo_;       // Per-instance model matrices (dynamic)
  VBO instance_color_vbo_; // Per-instance colors (dynamic)
  size_t vertex_float_count_ = 0;
  std::vector<float> vertices_;
  std::vector<glm::mat4> instance_models_;
  std::vector<glm::vec4> instance_colors_;
};

/**
 * @brief Renders a gravitationally distorted background grid.
 *
 * The grid is regenerated when bodies move significantly (distance >
 * kGridUpdateThreshold), visualizing Schwarzschild radius effects.
 *
 * Grid vertex positions are displaced vertically based on their distance
 * to massive bodies, creating a "gravity well" visualization similar to
 * the rubber sheet analogy in general relativity.
 *
 * Note: This is a CPU-based grid (not the ray-traced grid). It provides
 * a reference frame for spatial orientation.
 */
class GridRenderer {
 public:
  GridRenderer() {
    vao_.Bind();
    vbo_.Bind();
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), nullptr);
    glEnableVertexAttribArray(0);
    vao_.Unbind();
    needs_update_ = true;
  }

  /**
   * @brief Updates grid geometry if bodies have moved significantly.
   *
   * Checks if any body has moved more than kGridUpdateThreshold world
   * units. If so, regenerates grid vertices with updated gravitational
   * distortion.
   *
   * @param bodies All simulation bodies
   */
  void Update(const std::vector<Body>& bodies) {
    // Check if bodies have moved significantly
    bool should_update = needs_update_;
    if (!should_update && bodies.size() == last_body_positions_.size()) {
      for (size_t i = 0; i < bodies.size(); ++i) {
        const glm::dvec3 delta = bodies[i].position - last_body_positions_[i];
        if (glm::dot(delta, delta) >
            render_config::kGridUpdateThreshold * render_config::kGridUpdateThreshold) {
          should_update = true;
          break;
        }
      }
    } else {
      should_update = true;
    }

    if (should_update) {
      vertices_ = CreateGridVertices(10000.0f, 50, bodies);
      vbo_.Bind();
      glBufferData(
          GL_ARRAY_BUFFER,
          static_cast<GLsizeiptr>(vertices_.size() * sizeof(float)),
          vertices_.data(),
          GL_DYNAMIC_DRAW);

      last_body_positions_.clear();
      last_body_positions_.reserve(bodies.size());
      for (const Body& body : bodies) {
        last_body_positions_.push_back(body.position);
      }
      needs_update_ = false;
    }
  }

  /**
   * @brief Draws the grid as white lines with transparency.
   */
  void Draw(const RenderContext& render_context) const {
    glm::mat4 model = glm::mat4(1.0f);
    glUniformMatrix4fv(render_context.model_loc, 1, GL_FALSE, glm::value_ptr(model));

    // Set grid color (white with transparency)
    glVertexAttrib4f(1, 1.0f, 1.0f, 1.0f, 0.25f);

    vao_.Bind();
    glPointSize(5.0f);
    glDrawArrays(GL_LINES, 0, static_cast<GLsizei>(vertices_.size() / 3));
    vao_.Unbind();
  }

 private:
  VAO vao_;
  VBO vbo_;
  std::vector<float> vertices_;
  std::vector<glm::dvec3> last_body_positions_;  // For delta detection
  bool needs_update_ = true;
};

// ------------------------------------------------------------------------------
// Physics Engine
// ------------------------------------------------------------------------------

/**
 * @brief N-body gravitational physics engine with multiple solver modes.
 *
 * This class orchestrates the physics simulation, providing two algorithms
 * for computing gravitational accelerations:
 *
 * 1. **Pairwise (Direct) Solver**: O(n²) complexity
 *    - Exactly computes all pairwise interactions
 *    - Best for few-body systems (< ~100 bodies)
 *    - Uses Newton's law of universal gravitation with softening
 *
 * 2. **Barnes-Hut Solver**: O(n log n) complexity
 *    - Approximates distant groups of bodies as single point masses
 *    - Best for many-body systems (hundreds to millions)
 *    - Tunable accuracy via theta parameter (0.1-1.5)
 *    - Uses octree spatial decomposition
 *
 * **Integration Method**: Velocity Verlet
 * - Second-order symplectic integrator
 * - Conserves energy better than Euler or RK methods for oscillatory systems
 * - Algorithm:
 *   1. x(t+dt) = x(t) + v(t)·dt + ½a(t)·dt²
 *   2. Compute a(t+dt) from new positions
 *   3. v(t+dt) = v(t) + ½[a(t) + a(t+dt)]·dt
 *
 * **Adaptive Timestep**:
 * - Computes safe timestep based on maximum acceleration
 * - Also considers orbital periods to maintain orbit accuracy
 * - Subdivides large timesteps into smaller substeps if needed
 *
 * **Collision Handling**:
 * - Simple inelastic collisions with velocity damping
 * - Bodies do not merge (for visualization purposes)
 */
class PhysicsEngine {
 public:
  enum class SolverType { kPairwise, kBarnesHut };

  explicit PhysicsEngine(SolverType solver_type) : solver_type_(solver_type) {}

  /**
   * @brief Sets the Barnes-Hut theta parameter (accuracy threshold).
   *
   * Theta controls the accuracy/performance tradeoff:
   * - Lower theta (e.g., 0.1): More accurate, slower (closer to O(n²))
   * - Higher theta (e.g., 1.5): Less accurate, faster (more approximation)
   * - Typical value: 0.6
   *
   * The Barnes-Hut criterion: if (s/d < theta), treat node as point mass
   * where s = node size, d = distance to node center
   *
   * @param theta Accuracy parameter, clamped to [0.1, 1.5]
   */
  void SetBarnesHutTheta(double theta) {
    barnes_hut_theta_ = std::max(0.1, std::min(1.5, theta));
  }

  double GetBarnesHutTheta() const { return barnes_hut_theta_; }

  void SetSolverType(SolverType type) { solver_type_ = type; }

  SolverType GetSolverType() const { return solver_type_; }

  /**
   * @brief Computes current energy and momentum for conservation analysis.
   *
   * In an isolated system (no external forces), these quantities should
   * remain constant. Drift indicates numerical integration errors.
   *
   * @return Metrics containing kinetic, potential, and total energy plus momentum
   */
  ConservationMetrics ComputeConservationMetrics(const std::vector<Body>& bodies) const {
    ConservationMetrics metrics;

    // Kinetic energy: KE = ½m·v²
    for (const Body& body : bodies) {
      if (body.initializing) continue;
      const double velocity_squared = glm::dot(body.velocity, body.velocity);
      metrics.kinetic_energy += 0.5 * body.mass * velocity_squared;
      metrics.total_momentum += body.velocity * body.mass;
    }

    // Potential energy: PE = S -GMm/r (sum over all pairs)
    for (size_t i = 0; i < bodies.size(); ++i) {
      if (bodies[i].initializing) continue;

      for (size_t j = i + 1; j < bodies.size(); ++j) {
        if (bodies[j].initializing) continue;

        const glm::dvec3 delta = bodies[j].position - bodies[i].position;
        const double distance = glm::length(delta);

        if (distance > std::numeric_limits<double>::epsilon()) {
          const double distance_m =
              distance * physics_config::kMetersPerWorldUnit;

          const double softened_distance_squared =
              distance_m * distance_m +
              physics_config::kGravitationalSoftening *
              physics_config::kGravitationalSoftening;

          const double softened_distance = std::sqrt(softened_distance_squared);

          metrics.potential_energy -=
              (physics_config::kEffectiveGravitationalConstant *
               bodies[i].mass * bodies[j].mass) /
               softened_distance;
        }
      }
    }

    metrics.total_energy = metrics.kinetic_energy + metrics.potential_energy;
    return metrics;
  }

  /**
   * @brief Advances the simulation by one timestep using Velocity Verlet.
   *
   * Main simulation loop that:
   * 1. Computes adaptive timestep (if enabled)
   * 2. Subdivides into substeps if needed for stability
   * 3. Applies Velocity Verlet integration
   * 4. Handles collisions
   * 5. Updates orbital trails
   *
   * @param bodies All bodies to simulate (modified in-place)
   * @param paused If true, no physics update occurs
   * @param delta_time Real-time elapsed since last frame (seconds)
   * @param adaptive_timestep_enabled Whether to use adaptive timestep
   */
  void Step(std::vector<Body>& bodies, bool paused, double delta_time, bool adaptive_timestep_enabled) {
    if (bodies.empty()) {
      return;
    }

    if (paused) {
      return;
    }

    // Initialize accelerations on first step or when body count changes
    if (!accelerations_initialized_ || cached_body_count_ != bodies.size()) {
      std::vector<glm::dvec3> initial_accelerations;
      ComputeAccelerations(bodies, initial_accelerations);
      for (size_t i = 0; i < bodies.size(); ++i) {
        if (!bodies[i].initializing) {
          bodies[i].acceleration = initial_accelerations[i];
        }
      }
      accelerations_initialized_ = true;
      cached_body_count_ = bodies.size();
    }

    // Compute adaptive timestep if enabled
    double dt = delta_time;
    if (adaptive_timestep_enabled) {
      // Safety criterion: dt ≤ 1/v(max acceleration)
      double max_acceleration = 1.0;  // Minimum to prevent division issues
      for (const Body& body : bodies) {
        if (body.initializing) {
          continue;
        }
        max_acceleration = std::max(max_acceleration, glm::length(body.acceleration));
      }

      double acceleration_dt = physics_config::kMaxDeltaTime;
      if (max_acceleration > 0.0) {
        acceleration_dt = physics_config::kAdaptiveTimestepSafety / std::sqrt(max_acceleration);
      }

      // Also consider orbital periods to maintain orbit accuracy
      const double orbital_dt = EstimateOrbitalPeriodDt(bodies);
      dt = std::min(acceleration_dt, orbital_dt);
      dt = std::min(dt, physics_config::kMaxDeltaTime);
    }

    // Apply time scaling and subdivide into substeps if needed for stability
    const double scaled_total_dt = dt * physics_config::kPhysicsTimeScale;
    const size_t substeps = static_cast<size_t>(
        std::max(1.0,
        std::ceil(scaled_total_dt / physics_config::kMaxSubstepTime)));
    const double scaled_dt = scaled_total_dt / static_cast<double>(substeps);
    const double half_dt2 = 0.5 * scaled_dt * scaled_dt;

    std::vector<glm::dvec3> previous_accelerations(bodies.size(), glm::dvec3(0.0));
    std::vector<glm::dvec3> new_accelerations;

    // Velocity Verlet integration loop
    for (size_t substep = 0; substep < substeps; ++substep) {
      // Step 1: Update positions using current velocity and acceleration
      // x(t+dt) = x(t) + v(t)·dt + ½a(t)·dt²
      for (size_t i = 0; i < bodies.size(); ++i) {
        Body& body = bodies[i];
        if (!body.initializing) {
          previous_accelerations[i] = body.acceleration;
          body.position += body.velocity * scaled_dt + body.acceleration * half_dt2;
          body.UpdateTrail(scaled_dt);
        }
        body.RecomputeRadius();
      }

      // Step 2: Compute new accelerations at positions x(t+dt)
      ComputeAccelerations(bodies, new_accelerations);

      // Step 3: Update velocities using average of old and new accelerations
      // v(t+dt) = v(t) + ½[a(t) + a(t+dt)]·dt
      for (size_t i = 0; i < bodies.size(); ++i) {
        Body& body = bodies[i];
        if (body.initializing) {
          continue;
        }
        body.velocity +=
            0.5 * (previous_accelerations[i] + new_accelerations[i]) *
            scaled_dt;
        body.acceleration = new_accelerations[i];
      }

      HandleCollisions(bodies);
    }
  }

 private:
  /**
   * @brief Octree node for Barnes-Hut spatial decomposition.
   *
   * Each node represents a cubic region of space and can be:
   * - A leaf containing 0 or 1 bodies
   * - An internal node with up to 8 children (octants)
   *
   * Internal nodes store the aggregate mass and center of mass
   * of all bodies within their region, allowing distant groups
   * to be approximated as a single point mass.
   */
  struct OctreeNode {
    glm::dvec3 center = glm::dvec3(0.0);  // Center of this cubic region
    double half_size = 0.0;               // Half the side length (radius)
    double mass = 0.0;                    // Total mass in this node's region
    glm::dvec3 center_of_mass = glm::dvec3(0.0);  // Weighted position
    int body_index = -1;                  // Body index if leaf (-1 if internal/empty)
    bool is_leaf = true;
    int children[8] = {-1, -1, -1, -1, -1, -1, -1, -1};  // Indices to child nodes
  };

  /**
   * @brief Computes gravitational accelerations for all bodies.
   *
   * Dispatches to either pairwise or Barnes-Hut solver based on current mode.
   *
   * @param bodies All simulation bodies
   * @param out_accelerations Output vector of accelerations (world units/s²)
   */
  void ComputeAccelerations(
      const std::vector<Body>& bodies,
      std::vector<glm::dvec3>& out_accelerations) const {
    out_accelerations.assign(bodies.size(), glm::dvec3(0.0));

    if (solver_type_ == SolverType::kBarnesHut) {
      ComputeBarnesHutAccelerations(bodies, out_accelerations);
    } else {
        ComputePairwiseAccelerations(bodies, out_accelerations);
    }
  }

  /**
   * @brief Estimates a safe timestep based on orbital dynamics.
   *
   * For each pair of bodies, estimates their mutual orbital period using
   * T = 2π√(r³/μ), where μ = G(m1 + m2), and returns a fraction of the
   * minimum period found. This ensures orbit accuracy even at high speeds.
   *
   * @return Recommended timestep (seconds, real-time)
   */
  static double EstimateOrbitalPeriodDt(const std::vector<Body>& bodies) {
    double min_period_dt = physics_config::kMaxDeltaTime;

    for (size_t i = 0; i < bodies.size(); ++i) {
      if (bodies[i].initializing) {
        continue;
      }
      for (size_t j = i + 1; j < bodies.size(); ++j) {
        if (bodies[j].initializing) {
          continue;
        }

        const glm::dvec3 delta = bodies[j].position - bodies[i].position;
        const double distance = glm::length(delta);
        if (distance <= 1e-9) {
          continue;
        }

        const double r_meters = distance * physics_config::kMetersPerWorldUnit;
        const double mu = physics_config::kEffectiveGravitationalConstant *
            (bodies[i].mass + bodies[j].mass);
        if (mu <= 0.0) {
          continue;
        }

        // Kepler's third law: T = 2π√(r³/μ)
        const double period = 2.0 * glm::pi<double>() *
                              std::sqrt((r_meters * r_meters * r_meters) / mu);
        min_period_dt = std::min(
            min_period_dt, period * physics_config::kOrbitalPeriodDtFraction);
      }
    }

    return min_period_dt;
  }

  /**
   * @brief Direct O(n²) pairwise gravity computation.
   *
   * Computes all n(n-1)/2 pairwise interactions exactly using Newton's
   * law of universal gravitation:
   *
   *   F = G * m1 * m2/r^2
   *   a1 = F/m1 = G * m2/r^2  (in direction of m2)
   *
   * Uses gravitational softening (e) to prevent singularities:
   *   F = G * m1 * m2/(r^2 + e^2)
   *
   * Exploits Newton's third law to avoid redundant calculations.
   *
   * @param bodies All simulation bodies
   * @param out_accelerations Output vector of accelerations
   */
  static void ComputePairwiseAccelerations(
      const std::vector<Body>& bodies,
      std::vector<glm::dvec3>& out_accelerations) {

    // Compute forces (avoid double-counting by using j = i+1)
    for (size_t i = 0; i < bodies.size(); ++i) {
      const Body& body_i = bodies[i];
      if (body_i.initializing) {
        continue;
      }

      for (size_t j = i + 1; j < bodies.size(); ++j) {
        const Body& body_j = bodies[j];
        if (body_j.initializing) {
          continue;
        }

        const glm::dvec3 direction = body_j.position - body_i.position;
        const double distance_squared = glm::dot(direction, direction);
        if (distance_squared <= std::numeric_limits<double>::epsilon()) {
          continue;
        }

        const double distance = std::sqrt(distance_squared);
        const glm::dvec3 direction_normalized = direction / distance;
        const double distance_m = distance * physics_config::kMetersPerWorldUnit;

        // Apply gravitational softening to prevent singularities
        const double softened_distance_squared = distance_m * distance_m +
            physics_config::kGravitationalSoftening *
            physics_config::kGravitationalSoftening;
        const double force = (
            physics_config::kEffectiveGravitationalConstant *
            body_i.mass * body_j.mass) /
            softened_distance_squared;

        // Newton's third law: equal and opposite forces
        const double acceleration_i_mps2 = force / body_i.mass;
        const double acceleration_j_mps2 = force / body_j.mass;
        const glm::dvec3 acceleration_i =
            direction_normalized * (acceleration_i_mps2 /
            physics_config::kMetersPerWorldUnit);
        const glm::dvec3 acceleration_j =
            -direction_normalized * (acceleration_j_mps2 /
            physics_config::kMetersPerWorldUnit);

        out_accelerations[i] += acceleration_i;
        out_accelerations[j] += acceleration_j;
      }
    }
  }

  /**
   * @brief Barnes-Hut O(n log n) approximate gravity computation.
   *
   * Algorithm overview:
   * 1. Build octree spatial decomposition of all bodies
   * 2. Compute mass and center-of-mass for each node
   * 3. For each body, traverse tree and:
   *    - If node is far enough (s/d < θ), treat as point mass
   *    - Otherwise, recurse into children
   *
   * This reduces the number of force calculations from O(n²) to O(n log n)
   * at the cost of some accuracy (controlled by theta parameter).
   *
   * @param bodies All simulation bodies
   * @param out_accelerations Output vector of accelerations
   */
  void ComputeBarnesHutAccelerations(
      const std::vector<Body>& bodies,
      std::vector<glm::dvec3>& out_accelerations) const {
    // Filter out bodies being placed
    std::vector<size_t> active_indices;
    active_indices.reserve(bodies.size());
    for (size_t i = 0; i < bodies.size(); ++i) {
      if (!bodies[i].initializing) {
        active_indices.push_back(i);
      }
    }

    if (active_indices.empty()) {
      return;
    }

    // Compute bounding box of all active bodies
    glm::dvec3 min_bounds = bodies[active_indices[0]].position;
    glm::dvec3 max_bounds = bodies[active_indices[0]].position;
    for (size_t index : active_indices) {
      min_bounds = glm::min(min_bounds, bodies[index].position);
      max_bounds = glm::max(max_bounds, bodies[index].position);
    }

    // Create root node slightly larger than bounding box
    const glm::dvec3 extent = max_bounds - min_bounds;
    const double max_extent = std::max(extent.x, std::max(extent.y, extent.z));
    const double root_half_size = std::max(max_extent * 0.5 + 1.0, 1.0);
    const glm::dvec3 root_center = (min_bounds + max_bounds) * 0.5;

    // Build octree
    std::vector<OctreeNode> nodes;
    nodes.reserve(active_indices.size() * 8);  // Heuristic allocation
    nodes.push_back(OctreeNode{});
    nodes[0].center = root_center;
    nodes[0].half_size = root_half_size;

    for (size_t body_index : active_indices) {
      InsertBody(nodes, 0, static_cast<int>(body_index), bodies, 0);
    }
    ComputeMassDistribution(nodes, 0, bodies);

    // Compute accelerations from Barnes-Hut tree
    for (size_t i = 0; i < bodies.size(); ++i) {
      const Body& body = bodies[i];
      if (body.initializing) {
        continue;
      }

      out_accelerations[i] = ComputeBarnesHutAcceleration(nodes, 0, static_cast<int>(i), bodies);
    }
  }

  /**
   * @brief Recursively inserts a body into the octree.
   *
   * Octree construction rules:
   * - Empty leaf → place body here
   * - Occupied leaf → split into 8 children, redistribute both bodies
   * - Internal node → recurse into appropriate octant
   *
   * Octant indexing (bitwise):
   * - Bit 0: x >= center.x
   * - Bit 1: y >= center.y
   * - Bit 2: z >= center.z
   *
   * @param nodes Octree node list (grows during construction)
   * @param node_index Current node being inserted into
   * @param body_index Body to insert
   * @param bodies All simulation bodies
   * @param depth Recursion depth (limited to prevent infinite subdivision)
   */
  void InsertBody(
      std::vector<OctreeNode>& nodes,
      int node_index, int body_index,
      const std::vector<Body>& bodies,
      int depth) const {
    constexpr int kMaxDepth = 16;         // Prevent stack overflow
    constexpr double kMinNodeSize = 1e-3;  // Prevent excessive subdivision
    const size_t node_i = static_cast<size_t>(node_index);

    if (nodes[node_i].is_leaf && nodes[node_i].body_index == -1) {
      // Empty leaf: place body here
      nodes[node_i].body_index = body_index;
      return;
    }

    if (depth >= kMaxDepth || nodes[node_i].half_size <= kMinNodeSize) {
      // Leaf full but cannot subdivide further
      return;
    }

    if (nodes[node_i].is_leaf) {
      // Occupied leaf: split and redistribute
      const int existing_body_index = nodes[node_i].body_index;
      nodes[node_i].body_index = -1;
      nodes[node_i].is_leaf = false;
      const int existing_octant =
          GetOctant(
            nodes[node_i].center,
            bodies[static_cast<size_t>(existing_body_index)].position);
      int existing_child_index = nodes[node_i].children[existing_octant];
      if (existing_child_index == -1) {
        existing_child_index =
            CreateChildNode(nodes, nodes[node_i], existing_octant);
        nodes[node_i].children[existing_octant] = existing_child_index;
      }
      InsertBody(nodes, existing_child_index, existing_body_index, bodies, depth + 1);
    }

    // Internal node: recurse into appropriate child
    const int octant =
        GetOctant(nodes[node_i].center,
                  bodies[static_cast<size_t>(body_index)].position);

    int child_index = nodes[node_i].children[octant];
    if (child_index == -1) {
      child_index = CreateChildNode(nodes, nodes[node_i], octant);
      nodes[node_i].children[octant] = child_index;
    }
    InsertBody(nodes, child_index, body_index, bodies, depth + 1);
  }

  /**
   * @brief Creates a new child node in the specified octant.
   *
   * Child nodes have half the size of their parent and are offset
   * by ±half_size inalf_size in each dimension according to the octant index.
   *
   * @param nodes Octree node list (appends new node)
   * @param parent Parent node
   * @param octant Octant index (0-7)
   * @return Index of newly created child node
   */
  int CreateChildNode(
      std::vector<OctreeNode>& nodes,
      const OctreeNode& parent,
      int octant) const {
    OctreeNode child;
    child.half_size = parent.half_size * 0.5;
    child.center = parent.center;
    child.center.x += (octant & 1) ? child.half_size : -child.half_size;
    child.center.y += (octant & 2) ? child.half_size : -child.half_size;
    child.center.z += (octant & 4) ? child.half_size : -child.half_size;

    nodes.push_back(child);
    return static_cast<int>(nodes.size() - 1);
  }

  /**
   * @brief Determines which octant a point falls into relative to a center.
   *
   * Returns a 3-bit integer where each bit represents a dimension:
   * - Bit 0 (1): point.x >= center.x
   * - Bit 1 (2): point.y >= center.y
   * - Bit 2 (4): point.z >= center.z
   *
   * Examples:
   * - Octant 0 (000): x<0, y<0, z<0 (----)
   * - Octant 7 (111): x>0, y>0, z>0 (++++)
   *
   * @return Octant index (0-7)
   */
  static int GetOctant(const glm::dvec3& center, const glm::dvec3& point) {
    int octant = 0;
    if (point.x >= center.x) {
      octant |= 1;
    }
    if (point.y >= center.y) {
      octant |= 2;
    }
    if (point.z >= center.z) {
      octant |= 4;
    }
    return octant;
  }

  /**
   * @brief Recursively computes mass and center-of-mass for all nodes.
   *
   * Post-order traversal:
   * 1. Recursively process all children
   * 2. Aggregate child masses and centers-of-mass
   * 3. Compute weighted average: COM = S(m_i × r_i) / Sm_i
   *
   * Leaf nodes simply copy their body's mass and position.
   *
   * @param nodes Octree node list
   * @param node_index Current node
   * @param bodies All simulation bodies
   */
  void ComputeMassDistribution(
      std::vector<OctreeNode>& nodes,
      int node_index,
      const std::vector<Body>& bodies) const {
    OctreeNode& node = nodes[static_cast<size_t>(node_index)];

    if (node.is_leaf) {
      if (node.body_index == -1) {
        node.mass = 0.0;
        node.center_of_mass = node.center;
        return;
      }

      const Body& body = bodies[static_cast<size_t>(node.body_index)];
      node.mass = body.mass;
      node.center_of_mass = body.position;
      return;
    }

    // Internal node: aggregate children
    node.mass = 0.0;
    node.center_of_mass = glm::dvec3(0.0);
    for (int child_index : node.children) {
      if (child_index == -1) {
        continue;
      }
      ComputeMassDistribution(nodes, child_index, bodies);
      const OctreeNode& child = nodes[static_cast<size_t>(child_index)];
      node.mass += child.mass;
      node.center_of_mass += child.center_of_mass * child.mass;
    }
    if (node.mass > 0.0) {
      node.center_of_mass /= node.mass;  // Weighted average
    } else {
      node.center_of_mass = node.center;
    }
  }

  /**
   * @brief Recursively computes acceleration on a body using Barnes-Hut approximation.
   *
   * Barnes-Hut criterion: if (s/d < θ), treat node as point mass
   * - s = node size (side length)
   * - d = distance from body to node center-of-mass
   * - θ = accuracy parameter (default 0.6)
   *
   * Algorithm:
   * 1. If node is far enough, compute force from node's aggregate mass
   * 2. If node is a leaf containing another body, compute exact force
   * 3. Otherwise, recurse into all children and sum forces
   *
   * @param nodes Octree node list
   * @param node_index Current node
   * @param body_index Index of body whose acceleration we're computing
   * @param bodies All simulation bodies
   * @return Acceleration vector (world units/s²)
   */
  glm::dvec3 ComputeBarnesHutAcceleration(
      const std::vector<OctreeNode>& nodes,
      int node_index, int body_index,
      const std::vector<Body>& bodies) const {
    const OctreeNode& node = nodes[static_cast<size_t>(node_index)];
    if (node.mass <= 0.0) {
      return glm::dvec3(0.0);
    }

    const Body& body = bodies[static_cast<size_t>(body_index)];

    if (node.is_leaf) {
      if (node.body_index == -1 || node.body_index == body_index) {
        // Empty or self-interaction
        return glm::dvec3(0.0);
      }
      const double leaf_distance = glm::length(node.center_of_mass - body.position);
      if (leaf_distance < physics_config::kBarnesHutMinDistance) {
        return glm::dvec3(0.0);
      }
      return AccelerationFromPointMass(body, node.center_of_mass, node.mass);
    }

    // Check Barnes-Hut criterion
    const glm::dvec3 to_center = node.center_of_mass - body.position;
    const double distance = glm::length(to_center);
    if (distance < physics_config::kBarnesHutMinDistance) {
      return glm::dvec3(0.0);
    }

    const double node_size = node.half_size * 2.0;
    const double s_d = node_size / (distance + 1e-10);  // Avoid division by zero
    if (s_d < barnes_hut_theta_) {
      // Node is far enough: approximate as point mass
      return AccelerationFromPointMass(body, node.center_of_mass, node.mass);
    }

    // Node is too close: recurse into children
    glm::dvec3 total_acceleration(0.0);
    for (int child_index : node.children) {
      if (child_index == -1) {
        continue;
      }
      total_acceleration +=
          ComputeBarnesHutAcceleration(nodes, child_index, body_index, bodies);
    }
    return total_acceleration;
  }

  /**
   * @brief Computes acceleration from a point mass source.
   *
   * Newton's law with softening:
   *   a = G·M / (r² + ε²)
   *
   * @param body Body being accelerated
   * @param source_position Position of mass source
   * @param source_mass Mass of source (kg)
   * @return Acceleration vector (world units/s²)
   */
  static glm::dvec3 AccelerationFromPointMass(
      const Body& body,
      const glm::dvec3& source_position,
      double source_mass) {
    const glm::dvec3 direction = source_position - body.position;
    const double distance_squared = glm::dot(direction, direction);
    if (distance_squared <= 1e-12) {
      return glm::dvec3(0.0);
    }

    const double distance = std::sqrt(distance_squared);
    const glm::dvec3 direction_normalized = direction / distance;
    const double distance_m = distance * physics_config::kMetersPerWorldUnit;

    // Apply gravitational softening to prevent singularities
    const double softened_distance_squared =
        distance_m * distance_m + physics_config::kGravitationalSoftening *
        physics_config::kGravitationalSoftening;
    const double force =
        (physics_config::kEffectiveGravitationalConstant * body.mass *
         source_mass) / softened_distance_squared;
    const double acceleration_mps2 = force / body.mass;
    return direction_normalized *
        (acceleration_mps2 / physics_config::kMetersPerWorldUnit);
  }

  /**
   * @brief Handles inelastic collisions between bodies.
   *
   * Simple collision response: when two bodies' spheres overlap,
   * scale their velocities by kCollisionVelocityScale (typically negative
   * to reverse direction with energy loss).
   *
   * Note: This is a visualization aid, not a physically accurate merger.
   * Bodies do not combine or conserve momentum perfectly.
   */
  void HandleCollisions(std::vector<Body>& bodies) const {
    // Collision detection using squared distances to avoid sqrt
    for (size_t i = 0; i < bodies.size(); ++i) {
      if (bodies[i].initializing) {
        continue;
      }
      for (size_t j = i + 1; j < bodies.size(); ++j) {
        if (bodies[j].initializing) {
          continue;
        }

        const glm::dvec3 delta = bodies[j].position - bodies[i].position;
        const double distance_squared = glm::dot(delta, delta);
        const double radii_sum = bodies[i].radius + bodies[j].radius;
        const double radii_sum_squared = radii_sum * radii_sum;

        if (distance_squared < radii_sum_squared) {
          // Simple inelastic collision response
          bodies[i].velocity *= physics_config::kCollisionVelocityScale;
          bodies[j].velocity *= physics_config::kCollisionVelocityScale;
        }
      }
    }
  }

  SolverType solver_type_ = SolverType::kBarnesHut;
  double barnes_hut_theta_ = 0.6;
  bool accelerations_initialized_ = false;
  size_t cached_body_count_ = 0;
};

// ------------------------------------------------------------------------------
// Application State Aggregation
// ------------------------------------------------------------------------------

/**
 * @brief Central application state aggregating all subsystems.
 *
 * This struct serves as the single source of truth for the entire application,
 * containing camera state, simulation state, physics engine, and rendering context.
 * It's stored in the GLFW window user pointer for access from callbacks.
 */
struct AppState {
  Camera camera;
  SimulationState simulation;
  RenderContext render_context;
  PhysicsEngine physics_engine = PhysicsEngine(PhysicsEngine::SolverType::kBarnesHut);
  Timing timing;
  InputState input_state;
  Projection projection;
  WindowState window_state;
  double initial_mass = 5.0 * std::pow(10.0, 20.0) / 5.0;  // Default mass for new bodies
};

// ------------------------------------------------------------------------------
// Window and Viewport Management
// ------------------------------------------------------------------------------

/**
 * @brief Updates projection matrix when window size changes.
 */
void UpdateProjection(GLFWwindow* window, AppState& state) {
  int width, height;
  glfwGetFramebufferSize(window, &width, &height);
  glViewport(0, 0, width, height);
  state.projection.aspect = static_cast<float>(width) / static_cast<float>(height);
}

/**
 * @brief Toggles between windowed and fullscreen mode.
 *
 * Saves windowed position/size so it can be restored when exiting fullscreen.
 */
[[maybe_unused]] void ToggleFullscreen(GLFWwindow* window, AppState& state) {
  if (!state.window_state.fullscreen) {
    // Entering fullscreen: save window geometry
    glfwGetWindowPos(window, &state.window_state.window_x, &state.window_state.window_y);
    glfwGetWindowSize(window, &state.window_state.window_width, &state.window_state.window_height);
    GLFWmonitor* monitor = glfwGetPrimaryMonitor();
    const GLFWvidmode* mode = glfwGetVideoMode(monitor);
    glfwSetWindowMonitor(window, monitor, 0, 0, mode->width, mode->height, mode->refreshRate);
    state.window_state.fullscreen = true;
  } else {
    // Exiting fullscreen: restore window geometry
    glfwSetWindowMonitor(window, nullptr,
               state.window_state.window_x,
               state.window_state.window_y,
               state.window_state.window_width,
               state.window_state.window_height, 0);
    state.window_state.fullscreen = false;
  }
  UpdateProjection(window, state);
}

/**
 * @brief GLFW callback for framebuffer resize events.
 */
void OnFramebufferResize(GLFWwindow* window, int width, int height) {
  (void)width;
  (void)height;
  AppState* state = static_cast<AppState*>(glfwGetWindowUserPointer(window));
  if (state) {
    UpdateProjection(window, *state);
  }
}

// ------------------------------------------------------------------------------
// Input Handling
// ------------------------------------------------------------------------------

/**
 * @brief Polls hardware input state and constructs intent struct.
 *
 * Separates raw input from action interpretation. Edge-triggered actions
 * (toggles) are detected by comparing current state with previous frame.
 *
 * @return InputIntent describing player's desired actions this frame
 */
InputIntent GatherInputIntent(GLFWwindow* window, AppState& state) {
  InputIntent intent;

  // Camera movement (level-triggered, can hold)
  intent.forward = glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS;
  intent.backward = glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS;
  intent.left = glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS;
  intent.right = glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS;
  intent.up = glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS;
  intent.down = glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS;

  const bool k_key_is_pressed = glfwGetKey(window, GLFW_KEY_K) == GLFW_PRESS;
  intent.toggle_pause = k_key_is_pressed && !state.input_state.k_key_was_pressed;
  state.input_state.k_key_was_pressed = k_key_is_pressed;

  intent.quit = glfwGetKey(window, GLFW_KEY_Q) == GLFW_PRESS;

  // Edge-triggered toggles: fire only on press, not hold
  const bool t_key_is_pressed = glfwGetKey(window, GLFW_KEY_T) == GLFW_PRESS;
  intent.toggle_trails = t_key_is_pressed && !state.input_state.t_key_was_pressed;
  state.input_state.t_key_was_pressed = t_key_is_pressed;

  const bool n_key_is_pressed = glfwGetKey(window, GLFW_KEY_N) == GLFW_PRESS;
  intent.toggle_adaptive_timestep = n_key_is_pressed && !state.input_state.n_key_was_pressed;
  state.input_state.n_key_was_pressed = n_key_is_pressed;

  const bool m_key_is_pressed = glfwGetKey(window, GLFW_KEY_M) == GLFW_PRESS;
  intent.toggle_monitoring = m_key_is_pressed && !state.input_state.m_key_was_pressed;
  state.input_state.m_key_was_pressed = m_key_is_pressed;

  const bool f_key_is_pressed = glfwGetKey(window, GLFW_KEY_F) == GLFW_PRESS;
  intent.cycle_focus = f_key_is_pressed && !state.input_state.f_key_was_pressed;
  state.input_state.f_key_was_pressed = f_key_is_pressed;

  const bool left_bracket_is_pressed = glfwGetKey(window, GLFW_KEY_LEFT_BRACKET) == GLFW_PRESS;
  intent.decrease_theta = left_bracket_is_pressed && !state.input_state.left_bracket_was_pressed;
  state.input_state.left_bracket_was_pressed = left_bracket_is_pressed;

  const bool right_bracket_is_pressed = glfwGetKey(window, GLFW_KEY_RIGHT_BRACKET) == GLFW_PRESS;
  intent.increase_theta = right_bracket_is_pressed && !state.input_state.right_bracket_was_pressed;
  state.input_state.right_bracket_was_pressed = right_bracket_is_pressed;

  const bool b_key_is_pressed = glfwGetKey(window, GLFW_KEY_B) == GLFW_PRESS;
  intent.toggle_solver = b_key_is_pressed && !state.input_state.b_key_was_pressed;
  state.input_state.b_key_was_pressed = b_key_is_pressed;

  const bool v_key_is_pressed = glfwGetKey(window, GLFW_KEY_V) == GLFW_PRESS;
  intent.toggle_vsync = v_key_is_pressed && !state.input_state.v_key_was_pressed;
  state.input_state.v_key_was_pressed = v_key_is_pressed;

  return intent;
}

/**
 * @brief Applies input intent to modify application state.
 *
 * Translates InputIntent struct into concrete state mutations:
 * camera movement, simulation control, physics parameter adjustment, etc.
 */
void ApplyInputIntent(GLFWwindow* window, const InputIntent& intent, AppState& state) {
  const float camera_speed = static_cast<float>(state.timing.delta_time) * camera_config::kMoveSpeed;
  const glm::vec3 right = glm::normalize(glm::cross(state.camera.front, state.camera.up));

  // Camera movement
  if (intent.forward) {
    state.camera.position += camera_speed * state.camera.front;
  }
  if (intent.backward) {
    state.camera.position -= camera_speed * state.camera.front;
  }
  if (intent.left) {
    state.camera.position -= camera_speed * right;
  }
  if (intent.right) {
    state.camera.position += camera_speed * right;
  }
  if (intent.up) {
    state.camera.position += camera_speed * state.camera.up;
  }
  if (intent.down) {
    state.camera.position -= camera_speed * state.camera.up;
  }

  // Simulation control
  if (intent.toggle_pause) {
    state.simulation.paused = !state.simulation.paused;
    std::cout << "Simulation: "
              << (state.simulation.paused ? "paused" : "running")
              << std::endl;
  }

  if (intent.quit) {
    state.simulation.running = false;
    glfwSetWindowShouldClose(window, GLFW_TRUE);
  }

  // Feature toggles
  if (intent.toggle_trails) {
    state.simulation.trails_enabled = !state.simulation.trails_enabled;
  }
  if (intent.toggle_adaptive_timestep) {
    state.simulation.adaptive_timestep_enabled = !state.simulation.adaptive_timestep_enabled;
    std::cout << "Adaptive timestep: "
        << (state.simulation.adaptive_timestep_enabled ? "enabled" : "disabled")
            << std::endl;
  }
  if (intent.toggle_monitoring) {
    state.simulation.conservation_monitoring_enabled =
        !state.simulation.conservation_monitoring_enabled;
    std::cout << "Conservation monitoring: "
        << (state.simulation.conservation_monitoring_enabled ? "enabled" : "disabled")
            << std::endl;
  }
  if (intent.cycle_focus) {
    const int focused_limit = static_cast<int>(state.simulation.bodies.size()) - 1;
    if (state.camera.focused_body_index >= focused_limit) {
      state.camera.focused_body_index = -1;  // Wrap to free camera
    } else {
      ++state.camera.focused_body_index;
    }
  }

  // Physics parameter adjustment
  if (intent.decrease_theta) {
    state.physics_engine.SetBarnesHutTheta(state.physics_engine.GetBarnesHutTheta() - 0.1);
    std::cout << "Barnes-Hut theta: " << state.physics_engine.GetBarnesHutTheta() << std::endl;
  }
  if (intent.increase_theta) {
    state.physics_engine.SetBarnesHutTheta(state.physics_engine.GetBarnesHutTheta() + 0.1);
    std::cout << "Barnes-Hut theta: " << state.physics_engine.GetBarnesHutTheta() << std::endl;
  }
  if (intent.toggle_solver) {
    if (state.physics_engine.GetSolverType() == PhysicsEngine::SolverType::kBarnesHut) {
      state.physics_engine.SetSolverType(PhysicsEngine::SolverType::kPairwise);
      std::cout << "Solver: Pairwise (O(n^2) - exact)" << std::endl;
    } else {
      state.physics_engine.SetSolverType(PhysicsEngine::SolverType::kBarnesHut);
      std::cout << "Solver: Barnes-Hut (O(n log n) - approximate, theta="
          << state.physics_engine.GetBarnesHutTheta() << ")" << std::endl;
    }
  }
  if (intent.toggle_vsync) {
    state.simulation.vsync_enabled = !state.simulation.vsync_enabled;
    glfwSwapInterval(state.simulation.vsync_enabled ? 1 : 0);
    std::cout << "VSync: "
              << (state.simulation.vsync_enabled ? "enabled" : "disabled")
              << std::endl;
  }

}

/**
 * @brief Updates view matrix and uploads to GPU.
 *
 * If camera is tracking a body, positions camera relative to that body
 * while maintaining user-controlled orientation.
 */
void UpdateCameraView(const AppState& state) {
  glm::vec3 camera_position = state.camera.position;

  // Body tracking mode
  if (state.camera.focused_body_index >= 0 &&
    state.camera.focused_body_index < static_cast<int>(state.simulation.bodies.size())) {
    const Body& focused_body =
        state.simulation.bodies[static_cast<size_t>(state.camera.focused_body_index)];
    const glm::vec3 body_pos = glm::vec3(focused_body.position);

    // Position camera behind and above the body
    const glm::vec3 offset =
        -state.camera.front * camera_config::kFocusOffset +
            state.camera.up * (camera_config::kFocusOffset * 0.3f);
    camera_position = body_pos + offset;
  }

  glm::mat4 view = glm::lookAt(
      camera_position,
      camera_position + state.camera.front,
      state.camera.up);
  glUniformMatrix4fv(state.render_context.view_loc, 1, GL_FALSE, glm::value_ptr(view));
}

// ------------------------------------------------------------------------------
// GLFW Callbacks
// ------------------------------------------------------------------------------

/**
 * @brief Keyboard callback for arrow key body placement.
 *
 * When a body is being created (initializing), arrow keys move it in space.
 * Shift modifier toggles between XZ plane and Y-axis movement.
 */
void KeyCallback(GLFWwindow* window, int key, int scancode, int action, int mods) {
  (void)scancode;
  AppState* state = static_cast<AppState*>(glfwGetWindowUserPointer(window));
  if (state == nullptr) {
    return;
  }

  if (state->simulation.bodies.empty() || !state->simulation.bodies.back().initializing) {
    return;
  }

  if (!(action == GLFW_PRESS || action == GLFW_REPEAT)) {
    return;
  }

  const bool shift_pressed = (mods & GLFW_MOD_SHIFT) != 0;
  Body& body = state->simulation.bodies.back();

  if (key == GLFW_KEY_UP) {
    if (shift_pressed) {
      body.position.y += camera_config::kObjectPlacementStep;
    } else {
      body.position.z += camera_config::kObjectPlacementStep;
    }
  }
  if (key == GLFW_KEY_DOWN) {
    if (shift_pressed) {
      body.position.y -= camera_config::kObjectPlacementStep;
    } else {
      body.position.z -= camera_config::kObjectPlacementStep;
    }
  }
  if (key == GLFW_KEY_RIGHT) {
    body.position.x += camera_config::kObjectPlacementStep;
  }
  if (key == GLFW_KEY_LEFT) {
    body.position.x -= camera_config::kObjectPlacementStep;
  }
}

/**
 * @brief Mouse movement callback for first-person look-around control.
 *
 * Converts mouse delta to yaw/pitch rotations, then recomputes camera
 * front vector. Pitch is clamped to +/-89 degrees to prevent gimbal lock.
 */
void MouseMoveCallback(GLFWwindow* window, double xpos, double ypos) {
  AppState* state = static_cast<AppState*>(glfwGetWindowUserPointer(window));
  if (state == nullptr) {
    return;
  }

  float xoffset = static_cast<float>(xpos) - state->camera.last_x;
  float yoffset = state->camera.last_y - static_cast<float>(ypos);
  state->camera.last_x = static_cast<float>(xpos);
  state->camera.last_y = static_cast<float>(ypos);

  xoffset *= camera_config::kMouseSensitivity;
  yoffset *= camera_config::kMouseSensitivity;

  state->camera.yaw += xoffset;
  state->camera.pitch += yoffset;
  state->camera.pitch = glm::clamp(state->camera.pitch, -89.0f, 89.0f);

  // Recompute camera front vector from Euler angles.
  glm::vec3 front;
  front.x = std::cos(glm::radians(state->camera.yaw)) *
            std::cos(glm::radians(state->camera.pitch));
  front.y = std::sin(glm::radians(state->camera.pitch));
  front.z = std::sin(glm::radians(state->camera.yaw)) *
            std::cos(glm::radians(state->camera.pitch));
  state->camera.front = glm::normalize(front);
}

/**
 * @brief Mouse scroll callback for fast camera movement.
 *
 * Scroll up: Move forward in look direction
 * Scroll down: Move backward in look direction
 * Speed is much higher than WASD for quick navigation.
 */
void ScrollCallback(GLFWwindow* window, double xoffset, double yoffset) {
  (void)xoffset;
  AppState* state = static_cast<AppState*>(glfwGetWindowUserPointer(window));
  if (state == nullptr) {
    return;
  }

  const float camera_speed = static_cast<float>(state->timing.delta_time) * camera_config::kScrollMoveSpeed;
  if (yoffset > 0.0) {
    state->camera.position += camera_speed * state->camera.front;
  } else if (yoffset < 0.0) {
    state->camera.position -= camera_speed * state->camera.front;
  }
}

}  // namespace

// ------------------------------------------------------------------------------
// Main Entry Point
// ------------------------------------------------------------------------------

/**
 * @brief Application entry point and main rendering loop.
 *
 * Initialization sequence:
 * 1. Initialize GLFW, GLEW, OpenGL state
 * 2. Create and link shader programs
 * 3. Set up input callbacks
 * 4. Initialize Earth-Moon system with elliptical orbit
 * 5. Create renderer instances
 *
 * Main loop:
 * 1. Compute delta time and cap if necessary
 * 2. Gather and apply input
 * 3. Step physics simulation
 * 4. Update camera view matrix
 * 5. Render grid, trails, and bodies
 * 6. Swap buffers and poll events
 * 7. Optional: Print conservation metrics every 100 frames
 *
 * @return Exit code (0 = success, -1 = initialization failure)
 */
int main() {
  GLFWwindow* window = InitializeGlfw();
  if (window == nullptr) {
    return -1;
  }

  AppState state;
  glfwSetWindowUserPointer(window, &state);

  Program program(kVertexShaderSource, kFragmentShaderSource);
  if (!program.IsValid()) {
    glfwTerminate();
    return -1;
  }
  state.render_context.model_loc = program.Uniform("model");
  state.render_context.view_loc = program.Uniform("view");
  state.render_context.projection_loc = program.Uniform("projection");
  state.render_context.use_instancing_loc = program.Uniform("use_instancing");

  program.Use();

  UpdateProjection(window, state);
  const glm::mat4 projection = state.projection.Matrix();
  glUniformMatrix4fv(state.render_context.projection_loc, 1, GL_FALSE,
                                         glm::value_ptr(projection));
  glUniform1i(state.render_context.use_instancing_loc, 0);

  glfwSetCursorPosCallback(window, MouseMoveCallback);
  glfwSetScrollCallback(window, ScrollCallback);
  glfwSetKeyCallback(window, KeyCallback);
  glfwSetFramebufferSizeCallback(window, OnFramebufferResize);
  glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);

  // Earth-Moon initial state tuned for elliptical orbit (target e ~= 0.55).
  // Start at apogee with tangential velocity from vis-viva equation.
  constexpr double kMoonMass = 7.34767309e22;
  constexpr double kEarthMass = 5.97219e24;
  constexpr double kTargetEccentricity = 0.55;
  constexpr double kSemiMajorAxisWorld = 3000.0;  // 300,000 km at 100 km/world-unit

  const double apogee_world = kSemiMajorAxisWorld * (1.0 + kTargetEccentricity);
  const double apogee_meters = apogee_world * physics_config::kMetersPerWorldUnit;
  const double semi_major_meters = kSemiMajorAxisWorld * physics_config::kMetersPerWorldUnit;
  const double mu = physics_config::kEffectiveGravitationalConstant * (kEarthMass + kMoonMass);
  const double moon_speed_mps =
      std::sqrt(mu * ((2.0 / apogee_meters) - (1.0 / semi_major_meters)));
  const double moon_speed_world = moon_speed_mps / physics_config::kMetersPerWorldUnit;
  const double earth_speed_world = moon_speed_world * (kMoonMass / kEarthMass);

  state.simulation.bodies = {
    Body(glm::dvec3(apogee_world, 0.0, 0.0), glm::dvec3(0.0, 0.0, moon_speed_world),
        kMoonMass, 3344.0),
    Body(glm::dvec3(0.0, 0.0, 0.0), glm::dvec3(0.0, 0.0, -earth_speed_world),
        kEarthMass, 5515.0),
  };

  state.simulation.bodies[0].color = glm::vec4(1.0f, 1.0f, 1.0f, 1.0f);
  state.simulation.bodies[1].color = glm::vec4(0.0f, 0.4f, 1.0f, 1.0f);

  SphereRenderer sphere_renderer;
  GridRenderer grid_renderer;
  TrailRenderer trail_renderer;

  // Create ray-traced grid renderer
  Program grid_program(ray_traced_grid_shaders::kVertexShaderSource, ray_traced_grid_shaders::kFragmentShaderSource);
  if (!grid_program.IsValid()) {
    glfwTerminate();
    return -1;
  }
  FullscreenQuad grid_quad;

  // Get grid uniform locations
  state.render_context.inv_projection_loc = grid_program.Uniform("invProjection");
  state.render_context.inv_view_loc = grid_program.Uniform("invView");
  state.render_context.camera_pos_loc = grid_program.Uniform("cameraPos");
  state.render_context.grid_size_minor_loc = grid_program.Uniform("gridSizeMinor");
  state.render_context.grid_size_major_loc = grid_program.Uniform("gridSizeMajor");
  state.render_context.grid_fade_factor_loc = grid_program.Uniform("gridFadeFactor");
  state.render_context.object_count_loc = grid_program.Uniform("objectCount");
  state.render_context.object_positions_loc = grid_program.Uniform("objectPositions");
  state.render_context.object_masses_loc = grid_program.Uniform("objectMasses");

  std::cout << "Earth radius: " << state.simulation.bodies[1].radius << std::endl;
  std::cout << "Moon radius: " << state.simulation.bodies[0].radius << std::endl;

  while (!glfwWindowShouldClose(window) && state.simulation.running) {
    const double current_frame = glfwGetTime();
    state.timing.delta_time = current_frame - state.timing.last_frame;
    state.timing.last_frame = current_frame;

    // Clamp delta_time to prevent physics instability on frame spikes
    if (state.timing.delta_time > physics_config::kMaxDeltaTime) {
      state.timing.delta_time = physics_config::kMaxDeltaTime;
    }

    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    program.Use();
    glUniform1i(state.render_context.use_instancing_loc, 0);

    const InputIntent intent = GatherInputIntent(window, state);
    ApplyInputIntent(window, intent, state);
    UpdateCameraView(state);
    state.physics_engine.Step(state.simulation.bodies,
                              state.simulation.paused,
                              state.timing.delta_time,
                              state.simulation.adaptive_timestep_enabled);

    // Periodic conservation monitoring
    if (state.simulation.conservation_monitoring_enabled) {
      if (state.simulation.frame_counter >= 99) {  // Print every 100 frames
        ConservationMetrics metrics = state.physics_engine.ComputeConservationMetrics(state.simulation.bodies);
        const unsigned int frame_sample =
            static_cast<unsigned int>(state.simulation.frame_counter) + 1U;
        std::cout << "\n=== Conservation Metrics (Frame " << frame_sample << ") ===" << std::endl;
        const double physical_potential_energy =
            metrics.potential_energy / physics_config::kGravityScale;
        const double physical_total_energy =
            metrics.kinetic_energy + physical_potential_energy;
        std::cout << "KE: " << metrics.kinetic_energy << std::endl;
        std::cout << "PE (physical-G equivalent): " << physical_potential_energy << std::endl;
        std::cout << "Total Energy (physical-G equivalent): " << physical_total_energy << std::endl;
        std::cout << "PE (sim scaled): " << metrics.potential_energy << std::endl;
        std::cout << "Total Energy (sim scaled): " << metrics.total_energy << std::endl;
        std::cout << "Momentum: [" << metrics.total_momentum.x << ", "
            << metrics.total_momentum.y << ", " << metrics.total_momentum.z << "]" << std::endl;
        state.simulation.frame_counter = 0;
      } else {
        ++state.simulation.frame_counter;
      }
    }

    grid_renderer.Update(state.simulation.bodies);
    grid_renderer.Draw(state.render_context);

    trail_renderer.DrawTrails(state.render_context, state.simulation.bodies, state.simulation.trails_enabled);

    sphere_renderer.DrawBodiesInstanced(state.render_context, state.simulation.bodies);

    glfwSwapBuffers(window);
    glfwPollEvents();
  }

  glfwTerminate();
  return 0;
}

// ------------------------------------------------------------------------------
// Utility Functions
// ------------------------------------------------------------------------------

namespace {

/**
 * @brief Initializes GLFW, creates window, initializes GLEW and OpenGL state.
 *
 * Sets up:
 * - GLFW library initialization
 * - Window creation (800×600, windowed mode)
 * - OpenGL context creation
 * - GLEW extension loading
 * - Depth testing and alpha blending
 *
 * @return GLFW window pointer, or nullptr on failure
 */
GLFWwindow* InitializeGlfw() {
  if (!glfwInit()) {
    std::cerr << "Failed to initialize GLFW." << std::endl;
    return nullptr;
  }

  GLFWwindow* window = glfwCreateWindow(800, 600, "3D_TEST", nullptr, nullptr);
  if (window == nullptr) {
    std::cerr << "Failed to create GLFW window." << std::endl;
    glfwTerminate();
    return nullptr;
  }

  glfwMakeContextCurrent(window);
  glfwSwapInterval(1);  // Start with VSync enabled by default.

  glewExperimental = GL_TRUE;
  if (glewInit() != GLEW_OK) {
    std::cerr << "Failed to initialize GLEW." << std::endl;
    glfwTerminate();
    return nullptr;
  }

  glEnable(GL_DEPTH_TEST);
  glViewport(0, 0, 800, 600);
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  return window;
}

/**
 * @brief Converts spherical coordinates to Cartesian coordinates.
 *
 * Uses physics/math convention (not ISO):
 * - theta: polar angle from +Y axis (0 = north pole, pi = south pole)
 * - phi: azimuthal angle in XZ plane (0 = +X axis, pi/2 = +Z axis)
 *
 * Conversion formulas:
 *   x = r * sin(θ) * cos(φ)
 *   y = r * cos(θ)
 *   z = r * sin(θ) * sin(φ)
 *
 * @param radius Distance from origin
 * @param theta Polar angle (radians)
 * @param phi Azimuthal angle (radians)
 * @return 3D Cartesian position
 */
glm::vec3 SphericalToCartesian(float radius, float theta, float phi) {
  const float x = radius * std::sin(theta) * std::cos(phi);
  const float y = radius * std::cos(theta);
  const float z = radius * std::sin(theta) * std::sin(phi);
  return glm::vec3(x, y, z);
}

/**
 * @brief Generates a unit sphere triangle mesh using spherical tessellation.
 *
 * Creates a UV sphere by:
 * 1. Dividing the sphere into stacks (latitude rings) and sectors (longitude slices)
 * 2. For each quad formed by adjacent latitude/longitude lines, emit 2 triangles
 * 3. Vertices are computed using spherical->Cartesian conversion
 *
 * The mesh has (stacks+1) × sectors quads, each split into 2 triangles.
 * Total triangles: stacks × sectors × 2
 * Total vertices: stacks × sectors × 6 (no index buffer, raw triangles)
 *
 * Note: Has degenerate triangles at poles (all vertices of a triangle collapse
 * to a single point). This is acceptable for low-poly visualization spheres.
 *
 * @param stacks Number of horizontal subdivisions (latitude)
 * @param sectors Number of vertical subdivisions (longitude)
 * @return Flat array of vertex positions [x, y, z, x, y, z, ...]
 */
std::vector<float> GenerateUnitSphereMesh(int stacks, int sectors) {
  std::vector<float> vertices;
  if (stacks <= 0 || sectors <= 0) {
    return vertices;
  }

  const size_t vertices_per_quad = 6;  // 2 triangles × 3 vertices
  vertices.reserve((static_cast<size_t>(stacks) + 1U) * static_cast<size_t>(sectors) *
                     vertices_per_quad * 3);
  const size_t stacks_count = static_cast<size_t>(stacks);
  const size_t sectors_count = static_cast<size_t>(sectors);
  const float stacks_f = static_cast<float>(stacks);
  const float sectors_f = static_cast<float>(sectors);

  for (size_t i = 0; i <= stacks_count; ++i) {
    const float theta1 = (static_cast<float>(i) / stacks_f) * glm::pi<float>();
    const float theta2 =
        ((static_cast<float>(i) + 1.0f) / stacks_f) * glm::pi<float>();

    for (size_t j = 0; j < sectors_count; ++j) {
      const float phi1 = (static_cast<float>(j) / sectors_f) * 2.0f * glm::pi<float>();
      const float phi2 = ((static_cast<float>(j) + 1.0f) / sectors_f) *
          2.0f * glm::pi<float>();

      // Compute 4 corners of this quad
      const glm::vec3 v1 = SphericalToCartesian(1.0f, theta1, phi1);
      const glm::vec3 v2 = SphericalToCartesian(1.0f, theta1, phi2);
      const glm::vec3 v3 = SphericalToCartesian(1.0f, theta2, phi1);
      const glm::vec3 v4 = SphericalToCartesian(1.0f, theta2, phi2);

      // Triangle 1: v1 -> v2 -> v3
      vertices.insert(vertices.end(), {v1.x, v1.y, v1.z});
      vertices.insert(vertices.end(), {v2.x, v2.y, v2.z});
      vertices.insert(vertices.end(), {v3.x, v3.y, v3.z});

      // Triangle 2: v2 -> v4 -> v3
      vertices.insert(vertices.end(), {v2.x, v2.y, v2.z});
      vertices.insert(vertices.end(), {v4.x, v4.y, v4.z});
      vertices.insert(vertices.end(), {v3.x, v3.y, v3.z});
    }
  }

  return vertices;
}

/**
 * @brief Creates a grid mesh with gravitational distortion.
 *
 * Generates a fixed-size grid of lines in the XZ plane, then applies
 * vertical displacement based on the Schwarzschild radius of nearby bodies.
 * This visualizes spacetime curvature as a "rubber sheet" or "embedding diagram".
 *
 * Algorithm:
 * 1. Generate flat grid of horizontal and vertical line segments
 * 2. For each vertex, compute distance to all massive bodies
 * 3. If within the body's Schwarzschild radius region:
 *    z_displacement = 2√(r_s(r - r_s)) × scale_factor
 *    where r_s = 2GM/c² (Schwarzschild radius)
 * 4. Apply displacement in +Y direction (downward into "well")
 * 5. Scale and offset for visual effect
 *
 * The Schwarzschild radius formula ensures displacement -> 0 as r -> r_s
 * (event horizon) and as r -> infinity (far from body).
 *
 * @param size Grid physical size (world units)
 * @param divisions Number of grid cells per axis
 * @param bodies All simulation bodies (for gravitational distortion)
 * @return Flat array of line segment endpoints [x, y, z, x, y, z, ...]
 */
std::vector<float> CreateGridVertices(float size, int divisions,
                                      const std::vector<Body>& bodies) {
  std::vector<float> vertices;
  if (divisions <= 0) {
    return vertices;
  }

  const float step = size / static_cast<float>(divisions);
  const float half_size = size / 2.0f;
  const size_t divisions_count = static_cast<size_t>(divisions);

  const size_t axis_segment_count = (divisions_count + 1U) * divisions_count * 2;
  vertices.reserve(axis_segment_count * 2 * 3);  // 2 axes × 3 floats per vertex

  // Generate horizontal (X-axis) lines
  for (int y_step = render_config::kGridPlaneYPosition;
       y_step <= render_config::kGridPlaneYPosition; ++y_step) {
    const float y =
        -half_size * render_config::kGridYAxisFactor +
            static_cast<float>(y_step) * step;
    for (size_t z_step = 0; z_step <= divisions_count; ++z_step) {
      const float z = -half_size + static_cast<float>(z_step) * step;
      for (size_t x_step = 0; x_step < divisions_count; ++x_step) {
        const float x_start = -half_size + static_cast<float>(x_step) * step;
        const float x_end = x_start + step;

        // Emit line segment: start point -> end point
        vertices.push_back(x_start);
        vertices.push_back(y);
        vertices.push_back(z);
        vertices.push_back(x_end);
        vertices.push_back(y);
        vertices.push_back(z);
      }
    }
  }

  // Generate vertical (Z-axis) lines
  for (size_t x_step = 0; x_step <= divisions_count; ++x_step) {
    const float x = -half_size + static_cast<float>(x_step) * step;
    for (int y_step = render_config::kGridPlaneYPosition;
         y_step <= render_config::kGridPlaneYPosition; ++y_step) {
      const float y = -half_size * render_config::kGridYAxisFactor +
          static_cast<float>(y_step) * step;
      for (size_t z_step = 0; z_step < divisions_count; ++z_step) {
        const float z_start = -half_size + static_cast<float>(z_step) * step;
        const float z_end = z_start + step;

        vertices.push_back(x);
        vertices.push_back(y);
        vertices.push_back(z_start);
        vertices.push_back(x);
        vertices.push_back(y);
        vertices.push_back(z_end);
      }
    }
  }

  // Apply gravitational distortion to all vertices
  for (size_t i = 0; i < vertices.size(); i += 3) {
    glm::dvec3 vertex_position(vertices[i], vertices[i + 1], vertices[i + 2]);
    glm::dvec3 total_displacement(0.0);

    for (const Body& body : bodies) {
      const glm::dvec3 to_object = body.position - vertex_position;
      const double distance = glm::length(to_object);
      if (distance <= 0.0) {
        continue;
      }

      const double distance_m = distance * physics_config::kMetersPerWorldUnit;

      // Compute Schwarzschild radius: r_s = 2GM/c²
      const double schwarzschild_radius =
          (2.0 * physics_config::kGravitationalConstant * body.mass) /
          (physics_config::kSpeedOfLightMps * physics_config::kSpeedOfLightMps);
      if (distance_m <= schwarzschild_radius) {
        continue;  // Inside event horizon (shouldn't happen in practice)
      }

      // Displacement formula from general relativity embedding diagram
      // z = 2√(r_s(r - r_s)) for a mass point on a 2D surface
      const double z =
          2.0 * std::sqrt(schwarzschild_radius *
          (distance_m - schwarzschild_radius)) *
          render_config::kGridDisplacementScale;
      total_displacement += glm::dvec3(0.0, z, 0.0);
    }

    vertex_position += total_displacement;

    // Apply vertical compression and offset for visual effect
    vertices[i + 1] = static_cast<float>(vertex_position.y / render_config::kGridVerticalCompression -
                                             render_config::kGridVerticalOffset);
  }

  return vertices;
}

}  // namespace

