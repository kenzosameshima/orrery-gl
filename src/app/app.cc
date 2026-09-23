#include "app/app.h"

#include <algorithm>
#include <cmath>
#include <iostream>

#include <GL/glew.h>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "physics/physics_config.h"
#include "render/render_config.h"

namespace {

glm::dvec3 WorldUpMeters() {
  return glm::dvec3(0.0, 1.0, 0.0);
}

double TimeScaleForPreset(int preset) {
  constexpr double kDaySeconds = 86400.0;
  switch (preset) {
    case 1:
      return 3600.0;
    case 2:
      return kDaySeconds;
    case 3:
      return 10.0 * kDaySeconds;
    case 4:
      return 30.0 * kDaySeconds;
    case 5:
      return 100.0 * kDaySeconds;
    default:
      return physics_config::kPhysicsTimeScale;
  }
}

int NextFocusableIndex(const SimulationState& simulation,
                       int current_index,
                       bool planets_only) {
  const int body_count = static_cast<int>(simulation.bodies.size());
  if (body_count <= 0) {
    return -1;
  }

  for (int offset = 1; offset <= body_count; ++offset) {
    const int candidate = (current_index + offset + body_count) % body_count;
    if (!planets_only) {
      return candidate;
    }
    if (static_cast<size_t>(candidate) < simulation.body_metadata.size() &&
        simulation.body_metadata[static_cast<size_t>(candidate)].is_planet) {
      return candidate;
    }
  }

  return -1;
}

void UpdateOrbitCamera(Camera& camera) {
  constexpr glm::vec3 kWorldUp(0.0f, 1.0f, 0.0f);

  glm::vec3 front;
  front.x =
      std::cos(glm::radians(camera.yaw)) * std::cos(glm::radians(camera.pitch));
  front.y = std::sin(glm::radians(camera.pitch));
  front.z =
      std::sin(glm::radians(camera.yaw)) * std::cos(glm::radians(camera.pitch));
  camera.front = glm::normalize(front);

  const glm::vec3 right = glm::normalize(glm::cross(camera.front, kWorldUp));
  camera.up = glm::normalize(glm::cross(right, camera.front));
  camera.position =
      camera.orbit_target_m - glm::dvec3(camera.front) * camera.orbit_distance_m;
}

}  // namespace

void UpdateProjection(GLFWwindow* window, AppState& state) {
  int width, height;
  glfwGetFramebufferSize(window, &width, &height);
  if (height == 0) {
    height = 1;
  }
  glViewport(0, 0, width, height);
  state.projection.aspect =
      static_cast<float>(width) / static_cast<float>(height);
  if (state.render_context.projection_loc >= 0) {
    const glm::mat4 projection = state.projection.Matrix();
    glUniformMatrix4fv(state.render_context.projection_loc, 1, GL_FALSE,
                       glm::value_ptr(projection));
  }
}

void ToggleFullscreen(GLFWwindow* window, AppState& state) {
  if (!state.window_state.fullscreen) {
    glfwGetWindowPos(window, &state.window_state.window_x,
                     &state.window_state.window_y);
    glfwGetWindowSize(window, &state.window_state.window_width,
                      &state.window_state.window_height);
    GLFWmonitor* monitor = glfwGetPrimaryMonitor();
    const GLFWvidmode* mode = glfwGetVideoMode(monitor);
    glfwSetWindowMonitor(window, monitor, 0, 0, mode->width, mode->height,
                         mode->refreshRate);
    state.window_state.fullscreen = true;
  } else {
    glfwSetWindowMonitor(window, nullptr, state.window_state.window_x,
                         state.window_state.window_y,
                         state.window_state.window_width,
                         state.window_state.window_height, 0);
    state.window_state.fullscreen = false;
  }
  UpdateProjection(window, state);
}

void OnFramebufferResize(GLFWwindow* window, int width, int height) {
  (void)width;
  (void)height;
  AppState* state = static_cast<AppState*>(glfwGetWindowUserPointer(window));
  if (state != nullptr) {
    UpdateProjection(window, *state);
  }
}

InputIntent GatherInputIntent(GLFWwindow* window, AppState& state) {
  InputIntent intent;

  intent.forward = glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS;
  intent.backward = glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS;
  intent.left = glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS;
  intent.right = glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS;
  intent.up = glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS;
  intent.down = glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS;

  const bool k_key_is_pressed = glfwGetKey(window, GLFW_KEY_K) == GLFW_PRESS;
  intent.toggle_pause =
      k_key_is_pressed && !state.input_state.k_key_was_pressed;
  state.input_state.k_key_was_pressed = k_key_is_pressed;

  intent.quit = glfwGetKey(window, GLFW_KEY_Q) == GLFW_PRESS;

  const bool t_key_is_pressed = glfwGetKey(window, GLFW_KEY_T) == GLFW_PRESS;
  intent.toggle_trails =
      t_key_is_pressed && !state.input_state.t_key_was_pressed;
  state.input_state.t_key_was_pressed = t_key_is_pressed;

  const bool n_key_is_pressed = glfwGetKey(window, GLFW_KEY_N) == GLFW_PRESS;
  intent.report_fixed_timestep =
      n_key_is_pressed && !state.input_state.n_key_was_pressed;
  state.input_state.n_key_was_pressed = n_key_is_pressed;

  const bool m_key_is_pressed = glfwGetKey(window, GLFW_KEY_M) == GLFW_PRESS;
  intent.toggle_monitoring =
      m_key_is_pressed && !state.input_state.m_key_was_pressed;
  state.input_state.m_key_was_pressed = m_key_is_pressed;

  const bool f_key_is_pressed = glfwGetKey(window, GLFW_KEY_F) == GLFW_PRESS;
  const bool shift_pressed =
      glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS ||
      glfwGetKey(window, GLFW_KEY_RIGHT_SHIFT) == GLFW_PRESS;
  intent.cycle_focus = f_key_is_pressed && !shift_pressed &&
                       !state.input_state.f_key_was_pressed;
  intent.cycle_planet_focus = f_key_is_pressed && shift_pressed &&
                              !state.input_state.f_key_was_pressed;
  state.input_state.f_key_was_pressed = f_key_is_pressed;

  const bool v_key_is_pressed = glfwGetKey(window, GLFW_KEY_V) == GLFW_PRESS;
  intent.toggle_vsync =
      v_key_is_pressed && !state.input_state.v_key_was_pressed;
  state.input_state.v_key_was_pressed = v_key_is_pressed;

  constexpr int kNumberKeys[5] = {GLFW_KEY_1, GLFW_KEY_2, GLFW_KEY_3,
                                  GLFW_KEY_4, GLFW_KEY_5};
  for (size_t i = 0; i < 5; ++i) {
    const bool number_key_is_pressed =
        glfwGetKey(window, kNumberKeys[i]) == GLFW_PRESS;
    if (number_key_is_pressed &&
        !state.input_state.number_key_was_pressed[i]) {
      intent.time_scale_preset = static_cast<int>(i) + 1;
    }
    state.input_state.number_key_was_pressed[i] = number_key_is_pressed;
  }

  return intent;
}

void ApplyInputIntent(GLFWwindow* window,
                      const InputIntent& intent,
                      AppState& state) {
  const double pan_speed =
      state.timing.delta_time * state.camera.orbit_distance_m *
      camera_config::kOrbitPanDistancePerSecond;
  const glm::vec3 right =
      glm::normalize(glm::cross(state.camera.front, state.camera.up));
  const glm::dvec3 right_m = glm::dvec3(right);
  const glm::dvec3 camera_up_m = glm::dvec3(state.camera.up);
  const glm::dvec3 up_m = WorldUpMeters();

  if (intent.forward) {
    state.camera.focused_body_index = -1;
    state.camera.orbit_target_m += pan_speed * camera_up_m;
  }
  if (intent.backward) {
    state.camera.focused_body_index = -1;
    state.camera.orbit_target_m -= pan_speed * camera_up_m;
  }
  if (intent.left) {
    state.camera.focused_body_index = -1;
    state.camera.orbit_target_m -= pan_speed * right_m;
  }
  if (intent.right) {
    state.camera.focused_body_index = -1;
    state.camera.orbit_target_m += pan_speed * right_m;
  }
  if (intent.up) {
    state.camera.focused_body_index = -1;
    state.camera.orbit_target_m += pan_speed * up_m;
  }
  if (intent.down) {
    state.camera.focused_body_index = -1;
    state.camera.orbit_target_m -= pan_speed * up_m;
  }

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

  if (intent.toggle_trails) {
    state.simulation.trails_enabled = !state.simulation.trails_enabled;
  }
  if (intent.report_fixed_timestep) {
    std::cout << "Fixed timestep: "
              << physics_config::kFixedPhysicsStepSeconds
              << " simulated seconds per integration step" << std::endl;
  }
  if (intent.toggle_monitoring) {
    state.simulation.conservation_monitoring_enabled =
        !state.simulation.conservation_monitoring_enabled;
    std::cout << "Conservation monitoring: "
              << (state.simulation.conservation_monitoring_enabled ? "enabled"
                                                                   : "disabled")
              << std::endl;
  }
  if (intent.cycle_focus) {
    state.camera.focused_body_index =
        NextFocusableIndex(state.simulation, state.camera.focused_body_index,
                           false);
    if (state.camera.focused_body_index >= 0) {
      state.camera.orbit_target_m =
          state.simulation.bodies[static_cast<size_t>(
              state.camera.focused_body_index)]
              .position;
    }
  }
  if (intent.cycle_planet_focus) {
    state.camera.focused_body_index =
        NextFocusableIndex(state.simulation, state.camera.focused_body_index,
                           true);
    if (state.camera.focused_body_index >= 0) {
      const size_t focus_index =
          static_cast<size_t>(state.camera.focused_body_index);
      state.camera.orbit_target_m = state.simulation.bodies[focus_index].position;
    }
  }
  if (intent.time_scale_preset > 0) {
    state.physics_engine.SetTimeScale(
        TimeScaleForPreset(intent.time_scale_preset));
    std::cout << "Time scale: " << state.physics_engine.GetTimeScale()
              << " simulated seconds per real second" << std::endl;
  }

  if (intent.toggle_vsync) {
    state.simulation.vsync_enabled = !state.simulation.vsync_enabled;
    glfwSwapInterval(state.simulation.vsync_enabled ? 1 : 0);
    std::cout << "VSync: "
              << (state.simulation.vsync_enabled ? "enabled" : "disabled")
              << std::endl;
  }
}

void UpdateCameraView(AppState& state) {
  if (state.camera.focused_body_index >= 0 &&
      state.camera.focused_body_index <
          static_cast<int>(state.simulation.bodies.size())) {
    const Body& focused_body = state.simulation.bodies[static_cast<size_t>(
        state.camera.focused_body_index)];
    state.camera.orbit_target_m = focused_body.position;
  }
  UpdateOrbitCamera(state.camera);

  const glm::vec3 camera_position(0.0f);
  const glm::mat4 view =
      glm::lookAt(camera_position, camera_position + state.camera.front,
                  state.camera.up);
  glUniformMatrix4fv(state.render_context.view_loc, 1, GL_FALSE,
                     glm::value_ptr(view));
}

void KeyCallback(GLFWwindow* window, int key, int scancode, int action, int mods) {
  (void)scancode;
  AppState* state = static_cast<AppState*>(glfwGetWindowUserPointer(window));
  if (state == nullptr) {
    return;
  }

  if (state->simulation.bodies.empty() ||
      !state->simulation.bodies.back().initializing) {
    return;
  }

  if (!(action == GLFW_PRESS || action == GLFW_REPEAT)) {
    return;
  }

  const bool shift_pressed = (mods & GLFW_MOD_SHIFT) != 0;
  Body& body = state->simulation.bodies.back();

  if (key == GLFW_KEY_UP) {
    if (shift_pressed) {
      body.position.y += camera_config::kObjectPlacementStepMeters;
    } else {
      body.position.z += camera_config::kObjectPlacementStepMeters;
    }
  }
  if (key == GLFW_KEY_DOWN) {
    if (shift_pressed) {
      body.position.y -= camera_config::kObjectPlacementStepMeters;
    } else {
      body.position.z -= camera_config::kObjectPlacementStepMeters;
    }
  }
  if (key == GLFW_KEY_RIGHT) {
    body.position.x += camera_config::kObjectPlacementStepMeters;
  }
  if (key == GLFW_KEY_LEFT) {
    body.position.x -= camera_config::kObjectPlacementStepMeters;
  }
}

void MouseMoveCallback(GLFWwindow* window, double xpos, double ypos) {
  AppState* state = static_cast<AppState*>(glfwGetWindowUserPointer(window));
  if (state == nullptr) {
    return;
  }

  if (!state->camera.mouse_initialized) {
    state->camera.last_x = static_cast<float>(xpos);
    state->camera.last_y = static_cast<float>(ypos);
    state->camera.mouse_initialized = true;
    return;
  }

  float x_offset = static_cast<float>(xpos) - state->camera.last_x;
  float y_offset = state->camera.last_y - static_cast<float>(ypos);
  state->camera.last_x = static_cast<float>(xpos);
  state->camera.last_y = static_cast<float>(ypos);

  x_offset *= camera_config::kMouseSensitivity;
  y_offset *= camera_config::kMouseSensitivity;

  state->camera.yaw += x_offset;
  state->camera.pitch += y_offset;
  state->camera.pitch = glm::clamp(state->camera.pitch, -85.0f, 85.0f);
}

void WindowFocusCallback(GLFWwindow* window, int focused) {
  AppState* state = static_cast<AppState*>(glfwGetWindowUserPointer(window));
  if (state == nullptr) {
    return;
  }

  if (focused == GLFW_TRUE) {
    // Regaining focus re-captures the disabled cursor at a new OS position;
    // without this, the next MouseMoveCallback would diff against stale
    // last_x/last_y and snap the camera by a huge, spurious amount.
    state->camera.mouse_initialized = false;
  }
}

void ScrollCallback(GLFWwindow* window, double xoffset, double yoffset) {
  (void)xoffset;
  AppState* state = static_cast<AppState*>(glfwGetWindowUserPointer(window));
  if (state == nullptr) {
    return;
  }

  if (yoffset > 0.0) {
    state->camera.orbit_distance_m =
        std::max(camera_config::kMinimumOrbitDistanceMeters,
                 state->camera.orbit_distance_m * 0.88);
  } else if (yoffset < 0.0) {
    state->camera.orbit_distance_m *= 1.12;
  }
}

void EnsureBodyVisuals(SimulationState& simulation) {
  simulation.body_visuals.resize(simulation.bodies.size());
}

void UpdateBodyTrails(SimulationState& simulation, double simulated_delta_time) {
  if (simulated_delta_time <= 0.0) {
    return;
  }

  EnsureBodyVisuals(simulation);

  for (size_t i = 0; i < simulation.bodies.size(); ++i) {
    const Body& body = simulation.bodies[i];
    BodyVisualState& visual = simulation.body_visuals[i];
    if (body.initializing || !visual.trail_enabled ||
        visual.max_trail_length == 0) {
      continue;
    }

    visual.trail_time_since_last_sample += simulated_delta_time;
    const glm::dvec3 current_position = body.position;

    if (!visual.trail_positions_m.empty()) {
      const glm::dvec3 delta =
          current_position - visual.trail_positions_m.back();
      const double distance_squared = glm::dot(delta, delta);
      const double min_distance_squared =
          physics_config::kMetersPerAstronomicalUnit *
          physics_config::kMetersPerAstronomicalUnit * 1e-10;
      if (visual.trail_time_since_last_sample <
              render_config::kTrailMinSampleInterval &&
          distance_squared < min_distance_squared) {
        continue;
      }
    }

    visual.trail_positions_m.push_back(current_position);
    visual.trail_ages.push_back(0.0f);
    visual.trail_time_since_last_sample = 0.0;

    for (float& age : visual.trail_ages) {
      age = std::min(
          1.0f,
          age + (1.0f / static_cast<float>(visual.max_trail_length)));
    }

    while (visual.trail_positions_m.size() > visual.max_trail_length) {
      visual.trail_positions_m.pop_front();
      visual.trail_ages.pop_front();
    }
  }
}

void ConvertToBarycentricFrame(std::vector<Body>& bodies) {
  double total_mass = 0.0;
  glm::dvec3 center_of_mass(0.0);
  glm::dvec3 total_momentum(0.0);

  for (const Body& body : bodies) {
    if (body.initializing) {
      continue;
    }
    total_mass += body.mass;
    center_of_mass += body.position * body.mass;
    total_momentum += body.velocity * body.mass;
  }

  if (total_mass <= 0.0) {
    return;
  }

  center_of_mass /= total_mass;
  const glm::dvec3 barycentric_velocity = total_momentum / total_mass;

  for (Body& body : bodies) {
    if (body.initializing) {
      continue;
    }
    body.position -= center_of_mass;
    body.velocity -= barycentric_velocity;
  }
}
