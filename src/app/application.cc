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
#include "simulation/presets.h"

int RunApplication() {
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

  program.Use();

  UpdateProjection(window, state);
  glUniform1i(state.render_context.use_instancing_loc, 0);
  glUniform1f(program.Uniform("glow_brightness_multiplier"),
             render_config::kGlowBrightnessMultiplier);

  glfwSetCursorPosCallback(window, MouseMoveCallback);
  glfwSetScrollCallback(window, ScrollCallback);
  glfwSetKeyCallback(window, KeyCallback);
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

  SphereRenderer sphere_renderer;
  GridRenderer grid_renderer;
  TrailRenderer trail_renderer;

  std::cout << "Loaded bodies: " << state.simulation.bodies.size()
            << std::endl;

  RunMainLoop(window, state, program, grid_renderer, trail_renderer,
              sphere_renderer);

  glfwTerminate();
  return 0;
}
