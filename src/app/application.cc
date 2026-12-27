#include "app/application.h"

#include <algorithm>
#include <exception>
#include <filesystem>
#include <iostream>
#include <optional>
#include <vector>

#include <GL/glew.h>
#include <GLFW/glfw3.h>

#include "app/benchmark.h"
#include "app/executable_path.h"
#include "app/scene.h"
#include "app/user_interface.h"
#include "app/window.h"
#include "physics/physics_config.h"
#include "render/star_renderer.h"
#include "simulation/catalog.h"
#include "simulation/ephemeris.h"
#include "simulation/sim_clock.h"
#include "stb_image_write.h"

namespace {

constexpr double kInitialDistanceAu = 6.0;
// A stall (such as dragging the window) should not make time jump.
constexpr double kMaximumFrameSeconds = 0.1;

bool SaveScreenshot(GLFWwindow* window, const std::string& path) {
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
    return false;
  }
  return true;
}

OrbitCamera MakeCamera(const Options& options, int body_index) {
  const double radius_m =
      Catalog()[static_cast<size_t>(body_index)].equatorial_radius_m;
  double distance_m =
      kInitialDistanceAu * physics_config::kMetersPerAstronomicalUnit;
  if (options.distance_au) {
    distance_m =
        *options.distance_au * physics_config::kMetersPerAstronomicalUnit;
  } else if (options.distance_radii || body_index > 0) {
    distance_m = options.distance_radii.value_or(5.0) * radius_m;
  }
  OrbitCamera camera(body_index, radius_m, distance_m);
  camera.SetAngles(options.yaw_degrees.value_or(-90.0f),
                   options.pitch_degrees.value_or(-30.0f));
  return camera;
}

int RunLoop(GLFWwindow* window,
            const std::filesystem::path& assets,
            const Options& options,
            int first_body) {
  StarRenderer star_renderer(assets / "textures");
  PlanetRenderer planet_renderer(assets / "textures");
  OrbitRenderer orbit_renderer;
  UserInterface ui(window, assets / "fonts" / "Roboto-Medium.ttf");
  OrbitCamera camera = MakeCamera(options, first_body);
  SimClock clock(options.unix_seconds.value_or(CurrentUnixSeconds()));
  std::optional<Benchmark> benchmark;
  if (options.bench_frames > 0) {
    std::optional<int> arrival_body;
    if (!options.focus.empty()) {
      arrival_body = first_body;
    }
    benchmark.emplace(options.bench_frames, arrival_body, camera);
    if (arrival_body) {
      camera = MakeCamera({}, 0);
    }
  }

  int frames_drawn = 0;
  double last_frame = glfwGetTime();
  while (!glfwWindowShouldClose(window)) {
    glfwPollEvents();
    int width = 0;
    int height = 0;
    glfwGetFramebufferSize(window, &width, &height);
    if (width == 0 || height == 0) {
      if (benchmark) {
        break;
      }
      glfwWaitEventsTimeout(0.1);  // Minimized.
      last_frame = glfwGetTime();
      continue;
    }
    const double now = glfwGetTime();
    const double elapsed =
        benchmark ? Benchmark::kFrameSeconds
                  : std::min(now - last_frame, kMaximumFrameSeconds);
    last_frame = now;
    if (benchmark) {
      benchmark->BeginFrame(camera);
    }

    clock.Advance(elapsed);
    ui.BeginFrame(camera, clock);
    const double time = clock.SecondsSinceJ2000();
    const std::vector<glm::dvec3> positions = ephemeris::Positions(time);
    camera.Update(positions, elapsed);
    const Scene scene =
        BuildScene(positions, time, camera, glm::vec2(width, height),
                   ui.Display());

    glViewport(0, 0, width, height);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    if (ui.Display().stars) {
      star_renderer.Draw(scene.view);
    }
    planet_renderer.Draw(scene.view, scene.planets);
    orbit_renderer.Draw(scene.view, scene.orbits);
    ui.Draw(scene, positions, camera, clock);

    // The first frames may predate the window reaching its final size.
    const bool done =
        benchmark ? benchmark->EndFrame()
                  : !options.screenshot_path.empty() && ++frames_drawn == 5;
    if (done) {
      const GLenum error = glGetError();
      if (error != GL_NO_ERROR) {
        std::cerr << "OpenGL error " << error << std::endl;
        return 1;
      }
      if (benchmark) {
        benchmark->Print(width, height);
      }
      return options.screenshot_path.empty() ||
                     SaveScreenshot(window, options.screenshot_path)
                 ? 0
                 : 1;
    }
    glfwSwapBuffers(window);
  }
  if (benchmark) {
    std::cerr << "The window was closed or minimized before the end."
              << std::endl;
    return 1;
  }
  return 0;
}

}  // namespace

int RunApplication(const Options& options) {
  const int first_body =
      options.focus.empty() ? 0 : FindCatalogBody(options.focus);
  if (first_body < 0) {
    std::cerr << "Unknown body: " << options.focus << std::endl;
    return 1;
  }

  GLFWwindow* window = InitializeGlfw();
  if (window == nullptr) {
    return 1;
  }
  int result = 1;
  try {
    result =
        RunLoop(window, ExecutableDirectory() / "assets", options, first_body);
  } catch (const std::exception& error) {
    std::cerr << error.what() << std::endl;
  }
  glfwTerminate();
  return result;
}
