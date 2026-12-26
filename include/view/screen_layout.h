#ifndef ORRERY_GL_INCLUDE_VIEW_SCREEN_LAYOUT_H_
#define ORRERY_GL_INCLUDE_VIEW_SCREEN_LAYOUT_H_

#include <optional>
#include <span>
#include <vector>

#include <glm/glm.hpp>

// A body as seen on screen. Pixels have their origin at the top left.
struct ScreenBody {
  glm::vec2 center = glm::vec2(0.0f);
  float radius_pixels = 0.0f;
  double distance_m = 0.0;
  // False when off screen, behind the camera or hidden by another body.
  bool visible = false;
};

struct Sphere {
  // Relative to the camera.
  glm::dvec3 center_m;
  double radius_m;
};

[[nodiscard]] std::vector<ScreenBody> ProjectBodies(
    std::span<const Sphere> spheres,
    const glm::mat4& view,
    const glm::mat4& projection,
    glm::vec2 viewport_pixels);

// Bodies smaller than this are drawn as a dot of this radius.
inline constexpr float kMarkerPixels = 3.0f;

// Marks as not visible the moons whose dot would sit on top of their planet,
// except the focused one. `bodies` is indexed like the catalog.
void HideCrowdedMoons(std::span<ScreenBody> bodies, int focused_body);

// The visible body under the cursor, with some slack so dots are clickable.
[[nodiscard]] std::optional<int> PickBody(std::span<const ScreenBody> bodies,
                                          glm::vec2 cursor);

struct LabelRequest {
  int body_index;
  glm::vec2 size;
};

struct Label {
  int body_index;
  glm::vec2 top_left;
};

struct ScreenBox {
  glm::vec2 low;
  glm::vec2 high;
};

// Places labels beside their bodies in the order given, keeping them whole
// inside the viewport and dropping those that would overlap one already placed
// or an obstacle, such as a panel.
[[nodiscard]] std::vector<Label> PlaceLabels(
    std::span<const LabelRequest> requests,
    std::span<const ScreenBody> bodies,
    glm::vec2 viewport_pixels,
    std::span<const ScreenBox> obstacles);

#endif  // ORRERY_GL_INCLUDE_VIEW_SCREEN_LAYOUT_H_
