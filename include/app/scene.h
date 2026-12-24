#ifndef ORRERY_GL_INCLUDE_APP_SCENE_H_
#define ORRERY_GL_INCLUDE_APP_SCENE_H_

#include <vector>

#include <glm/glm.hpp>

#include "render/frame_view.h"
#include "render/orbit_renderer.h"
#include "render/planet_renderer.h"
#include "view/orbit_camera.h"
#include "view/screen_layout.h"

struct DisplayOptions {
  bool orbits = true;
  bool labels = true;
  bool stars = true;
};

// Everything needed to draw one instant from one viewpoint.
struct Scene {
  FrameView view;
  std::vector<PlanetDrawItem> planets;
  std::vector<OrbitDrawItem> orbits;
  std::vector<ScreenBody> screen_bodies;
};

[[nodiscard]] Scene BuildScene(const std::vector<glm::dvec3>& positions_m,
                               double seconds_since_j2000,
                               const OrbitCamera& camera,
                               glm::vec2 viewport_pixels,
                               const DisplayOptions& display);

#endif  // ORRERY_GL_INCLUDE_APP_SCENE_H_
