#ifndef ORRERY_GL_INCLUDE_APP_APP_STATE_H_
#define ORRERY_GL_INCLUDE_APP_APP_STATE_H_

#include <vector>
#include <string>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "physics/body.h"
#include "physics/physics_engine.h"
#include "render/render_config.h"
#include "render/render_transform.h"
#include "render/render_types.h"

namespace camera_config {

inline constexpr double kMoveSpeedMetersPerSecond = 1.0e9;
inline constexpr double kScrollMoveSpeedMetersPerSecond = 5.0e10;
inline constexpr float kMouseSensitivity = 0.1f;
inline constexpr double kFocusOffsetMeters = 5.0e8;
inline constexpr double kMinimumFocusDistanceMeters = 1.0e7;
inline constexpr double kDefaultOrbitDistanceMeters = 4.5e11;
inline constexpr double kMinimumOrbitDistanceMeters = 1.0e6;
inline constexpr double kMinimumOrbitDistanceRadii = 1.2;
inline constexpr double kFocusDistanceRadii = 6.0;
inline constexpr double kOrbitPanDistancePerSecond = 0.8;

}  // namespace camera_config

struct Projection {
  float fov_degrees = 45.0f;
  float aspect = 800.0f / 600.0f;
  float near_plane = render_config::kNearPlane;
  float far_plane = render_config::kFarPlane;

  [[nodiscard]] glm::mat4 Matrix() const {
    return glm::perspective(glm::radians(fov_degrees), aspect, near_plane,
                            far_plane);
  }
};

struct WindowState {
  bool fullscreen = false;
  int window_x = 0;
  int window_y = 0;
  int window_width = 800;
  int window_height = 600;
};

struct Timing {
  double delta_time = 0.0;
  double last_frame = 0.0;
};

struct InputIntent {
  bool forward = false;
  bool backward = false;
  bool left = false;
  bool right = false;
  bool up = false;
  bool down = false;

  bool toggle_pause = false;
  bool quit = false;

  bool toggle_trails = false;
  bool toggle_grid = false;
  bool report_fixed_timestep = false;
  bool toggle_monitoring = false;
  bool cycle_focus = false;
  bool cycle_planet_focus = false;

  bool toggle_vsync = false;
  int time_scale_preset = 0;
};

struct InputState {
  bool k_key_was_pressed = false;
  bool t_key_was_pressed = false;
  bool g_key_was_pressed = false;
  bool n_key_was_pressed = false;
  bool m_key_was_pressed = false;
  bool f_key_was_pressed = false;
  bool v_key_was_pressed = false;
  bool number_key_was_pressed[5] = {false, false, false, false, false};
};

struct Camera {
  glm::dvec3 position = glm::dvec3(0.0, 0.0, 5.0e8);
  glm::vec3 front = glm::vec3(0.0f, 0.0f, -1.0f);
  glm::vec3 up = glm::vec3(0.0f, 1.0f, 0.0f);

  float last_x = 400.0f;
  float last_y = 300.0f;
  float yaw = -90.0f;
  float pitch = 0.0f;
  bool mouse_initialized = false;

  int focused_body_index = -1;
  double focus_distance_m = camera_config::kFocusOffsetMeters;
  glm::dvec3 orbit_target_m = glm::dvec3(0.0);
  double orbit_distance_m = camera_config::kDefaultOrbitDistanceMeters;
};

struct BodyMetadata {
  std::string name;
  int parent_index = -1;
  bool is_star = false;
  bool is_planet = false;
  bool is_moon = false;
};

struct SimulationState {
  std::vector<Body> bodies;
  std::vector<BodyVisualState> body_visuals;
  std::vector<BodyMetadata> body_metadata;

  bool running = true;
  bool paused = false;
  bool trails_enabled = true;
  bool grid_enabled = false;
  bool conservation_monitoring_enabled = false;
  bool vsync_enabled = true;

  int frame_counter = 0;
};

struct AppState {
  Camera camera;
  SimulationState simulation;
  RenderContext render_context;
  RenderTransform render_transform;
  PhysicsEngine physics_engine;
  Timing timing;
  InputState input_state;
  Projection projection;
  WindowState window_state;
};

#endif  // ORRERY_GL_INCLUDE_APP_APP_STATE_H_
