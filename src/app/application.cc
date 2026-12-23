#include "app/application.h"

#include <iostream>

#include <GL/glew.h>
#include <GLFW/glfw3.h>

#include "app/app.h"
#include "app/app_loop.h"
#include "app/window.h"
#include "render/grid_renderer.h"
#include "render/render_config.h"
#include "render/shader_program.h"
#include "render/sphere_renderer.h"
#include "render/trail_renderer.h"
#include "app/presets.h"

namespace {

bool ApplyStartupView(const Options& options, AppState& state) {
  if (!options.focus.empty()) {
    int index = -1;
    for (size_t i = 0; i < state.simulation.body_metadata.size(); ++i) {
      if (state.simulation.body_metadata[i].name == options.focus) {
        index = static_cast<int>(i);
      }
    }
    if (index < 0) {
      std::cerr << "Unknown body: " << options.focus << std::endl;
      return false;
    }
    FocusOnBody(state, index);
    if (options.distance_radii) {
      state.camera.orbit_distance_m =
          *options.distance_radii *
          state.simulation.bodies[static_cast<size_t>(index)].physical_radius_m;
    }
  }
  if (options.distance_au) {
    state.camera.orbit_distance_m =
        *options.distance_au * physics_config::kMetersPerAstronomicalUnit;
  }
  state.camera.yaw = options.yaw_degrees.value_or(state.camera.yaw);
  state.camera.pitch = options.pitch_degrees.value_or(state.camera.pitch);
  return true;
}

}  // namespace

int RunApplication(const Options& options) {
  GLFWwindow* window = InitializeGlfw();
  if (window == nullptr) {
    return -1;
  }

  AppState state;
  glfwSetWindowUserPointer(window, &state);

  Program program = CreateDefaultProgram();
  if (!program.IsValid()) {
    glfwTerminate();
    return -1;
  }
  state.render_context.model_loc = program.Uniform("model");
  state.render_context.view_loc = program.Uniform("view");
  state.render_context.projection_loc = program.Uniform("projection");
  state.render_context.use_instancing_loc = program.Uniform("use_instancing");

  state.render_context.light_position_loc = program.Uniform("light_position");

  program.Use();

  UpdateProjection(window, state);
  glUniform1i(state.render_context.use_instancing_loc, 0);
  glUniform1f(program.Uniform("far_plane"), state.projection.far_plane);
  glUniform1f(program.Uniform("glow_brightness_multiplier"),
             render_config::kGlowBrightnessMultiplier);

  glfwSetCursorPosCallback(window, MouseMoveCallback);
  glfwSetScrollCallback(window, ScrollCallback);
  glfwSetFramebufferSizeCallback(window, OnFramebufferResize);
  glfwSetWindowFocusCallback(window, WindowFocusCallback);
  glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
  if (glfwRawMouseMotionSupported()) {
    glfwSetInputMode(window, GLFW_RAW_MOUSE_MOTION, GLFW_TRUE);
  } else {
    std::cerr << "Raw mouse motion is not supported on this platform; "
                 "camera look sensitivity may feel inconsistent due to "
                 "OS-level pointer acceleration."
              << std::endl;
  }

  LoadInnerSolarSystemPreset(state);
  if (!ApplyStartupView(options, state)) {
    glfwTerminate();
    return -1;
  }

  SphereRenderer sphere_renderer;
  GridRenderer grid_renderer;
  TrailRenderer trail_renderer;

  std::cout << "Loaded bodies: " << state.simulation.bodies.size()
            << std::endl;

  RunMainLoop(window, state, program, grid_renderer, trail_renderer,
              sphere_renderer, options.screenshot_path);

  glfwTerminate();
  return 0;
}
