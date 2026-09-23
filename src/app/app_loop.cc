#include "app/app_loop.h"

#include <GLFW/glfw3.h>

#include "app/app.h"
#include "app/diagnostics.h"
#include "physics/physics_config.h"

void RunMainLoop(GLFWwindow* window,
                 AppState& state,
                 Program& program,
                 GridRenderer& grid_renderer,
                 TrailRenderer& trail_renderer,
                 SphereRenderer& sphere_renderer) {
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
    UpdateCameraView(state);
    const double simulated_delta_time =
        state.physics_engine.Step(state.simulation.bodies,
                                  state.simulation.paused,
                                  state.timing.delta_time);
    UpdateBodyTrails(state.simulation, simulated_delta_time);

    MaybePrintConservationMetrics(state);

    grid_renderer.Update(state.simulation.bodies, state.camera.position,
                         state.render_transform);
    grid_renderer.Draw(state.render_context);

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

    glfwSwapBuffers(window);
    glfwPollEvents();
  }
}
