#ifndef ORRERY_GL_INCLUDE_APP_USER_INTERFACE_H_
#define ORRERY_GL_INCLUDE_APP_USER_INTERFACE_H_

#include <array>
#include <filesystem>
#include <vector>

#include <GL/glew.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>

#include "app/scene.h"
#include "simulation/sim_clock.h"
#include "view/orbit_camera.h"
#include "view/screen_layout.h"

struct ImFont;

// Panels, labels and mouse/keyboard control, built on Dear ImGui.
class UserInterface {
 public:
  UserInterface(GLFWwindow* window, const std::filesystem::path& font_path);
  ~UserInterface();
  UserInterface(const UserInterface&) = delete;
  UserInterface& operator=(const UserInterface&) = delete;

  // Applies input that affects the frame about to be drawn.
  void BeginFrame(OrbitCamera& camera, SimClock& clock);

  // Draws labels and panels over the finished scene. Clicks take effect on the
  // next frame.
  void Draw(const Scene& scene,
            const std::vector<glm::dvec3>& positions_m,
            OrbitCamera& camera,
            SimClock& clock);

  [[nodiscard]] const DisplayOptions& Display() const;

 private:
  // Names, plus a dot for bodies too small to make out.
  void DrawLabels(const Scene& scene, int focused_body) const;
  void DrawBodyList(OrbitCamera& camera);
  void DrawBodyDetails(const std::vector<glm::dvec3>& positions_m,
                       int focused_body);
  void DrawTimeBar(SimClock& clock);
  // Ends the current panel and keeps labels from being drawn under it.
  void EndPanel();

  GLFWwindow* window_;
  DisplayOptions display_;
  ImFont* title_font_ = nullptr;
  // Where this frame's panels are, in framebuffer pixels.
  std::vector<ScreenBox> panels_;
  std::array<char, 32> search_{};
  std::array<char, 32> date_{};
  bool date_invalid_ = false;
  bool visible_ = true;
  float drag_distance_ = 0.0f;
};

void Focus(OrbitCamera& camera, int body_index);

#endif  // ORRERY_GL_INCLUDE_APP_USER_INTERFACE_H_
