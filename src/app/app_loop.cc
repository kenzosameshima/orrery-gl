#include "app/app_loop.h"

#include <iostream>
#include <vector>

#include <GL/glew.h>
#include <GLFW/glfw3.h>
#include <glm/gtc/type_ptr.hpp>

#include "app/app.h"
#include "app/diagnostics.h"
#include "physics/physics_config.h"
#include "stb_image_write.h"

namespace {

glm::dvec3 StarPosition(const SimulationState& simulation) {
  for (size_t i = 0; i < simulation.bodies.size(); ++i) {
    if (simulation.body_metadata[i].is_star) {
      return simulation.bodies[i].position;
    }
  }
  return glm::dvec3(0.0);
}

void SaveScreenshot(GLFWwindow* window, const std::string& path) {
  int width = 0;
  int height = 0;
  glfwGetFramebufferSize(window, &width, &height);
  std::vector<unsigned char> pixels(static_cast<size_t>(width) *
                                    static_cast<size_t>(height) * 3U);
  glPixelStorei(GL_PACK_ALIGNMENT, 1);
  glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());
  stbi_flip_vertically_on_write(1);
  if (stbi_write_png(path.c_str(), width, height, 3, pixels.data(),
                     width * 3) == 0) {
    std::cerr << "Could not write " << path << std::endl;
  }
}

}  // namespace

void RunMainLoop(GLFWwindow* window,
                 AppState& state,
                 Program& program,
                 GridRenderer& grid_renderer,
                 TrailRenderer& trail_renderer,
                 SphereRenderer& sphere_renderer,
                 const std::string& screenshot_path) {
  int frames_rendered = 0;
  while (!glfwWindowShouldClose(window) && state.simulation.running) {
    const double current_frame = glfwGetTime();
    state.timing.delta_time = current_frame - state.timing.last_frame;
    state.timing.last_frame = current_frame;

    if (state.timing.delta_time > physics_config::kMaxDeltaTime) {
      state.timing.delta_time = physics_config::kMaxDeltaTime;
    }

    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    program.Use();
    glUniform1i(state.render_context.use_instancing_loc, 0);

    const InputIntent intent = GatherInputIntent(window, state);
    ApplyInputIntent(window, intent, state);
    const double simulated_delta_time =
        state.physics_engine.Step(state.simulation.bodies,
                                  state.simulation.paused,
                                  state.timing.delta_time);
    UpdateBodyTrails(state.simulation, simulated_delta_time);
    // After the bodies move, so a focused body stays centered.
    UpdateCameraView(state);

    MaybePrintConservationMetrics(state);

    const glm::vec3 light_position =
        state.render_transform.PositionRelativeToCamera(
            StarPosition(state.simulation), state.camera.position);
    glUniform3fv(state.render_context.light_position_loc, 1,
                 glm::value_ptr(light_position));

    if (state.simulation.grid_enabled) {
      grid_renderer.Update(state.simulation.bodies, state.camera.position,
                           state.render_transform);
      grid_renderer.Draw(state.render_context);
    }

    trail_renderer.DrawTrails(state.render_context,
                              state.simulation.bodies,
                              state.simulation.body_visuals,
                              state.simulation.trails_enabled,
                              state.camera.position,
                              state.render_transform);

    sphere_renderer.DrawBodiesInstanced(state.render_context,
                                        state.simulation.bodies,
                                        state.simulation.body_visuals,
                                        state.camera.position,
                                        state.render_transform);

    // The first frames may predate the window reaching its final size.
    if (!screenshot_path.empty() && ++frames_rendered == 5) {
      SaveScreenshot(window, screenshot_path);
      return;
    }

    glfwSwapBuffers(window);
    glfwPollEvents();
  }
}
