#include "view/screen_layout.h"

#include <algorithm>
#include <cmath>

#include "simulation/catalog.h"

namespace {

constexpr float kPickSlackPixels = 10.0f;
constexpr float kMinimumMoonSeparationPixels = 24.0f;
constexpr float kLabelGapPixels = 6.0f;

// Whether another body covers the whole disc, not just its center.
bool IsHidden(std::span<const Sphere> spheres, size_t index) {
  const glm::dvec3 target = spheres[index].center_m;
  const double target_distance = glm::length(target);
  const glm::dvec3 direction = target / target_distance;
  for (size_t i = 0; i < spheres.size(); ++i) {
    if (i == index) {
      continue;
    }
    const double along = glm::dot(spheres[i].center_m, direction);
    if (along <= 0.0 || along >= target_distance) {
      continue;
    }
    // The target's radius, as wide as it looks at that distance.
    const double radius_m =
        spheres[index].radius_m * along / target_distance;
    if (glm::length(spheres[i].center_m - direction * along) + radius_m <
        spheres[i].radius_m) {
      return true;
    }
  }
  return false;
}

}  // namespace

std::vector<ScreenBody> ProjectBodies(std::span<const Sphere> spheres,
                                      const glm::mat4& view,
                                      const glm::mat4& projection,
                                      glm::vec2 viewport_pixels) {
  std::vector<ScreenBody> bodies(spheres.size());
  const glm::dmat3 rotation(view);
  for (size_t i = 0; i < spheres.size(); ++i) {
    ScreenBody& body = bodies[i];
    body.distance_m = glm::length(spheres[i].center_m);
    const glm::dvec3 eye = rotation * spheres[i].center_m;
    if (eye.z >= 0.0) {
      continue;
    }
    const glm::vec2 ndc(
        static_cast<float>(eye.x / -eye.z) * projection[0][0],
        static_cast<float>(eye.y / -eye.z) * projection[1][1]);
    body.center = glm::vec2(0.5f + 0.5f * ndc.x, 0.5f - 0.5f * ndc.y) *
                  viewport_pixels;
    body.radius_pixels = static_cast<float>(spheres[i].radius_m / -eye.z) *
                         projection[1][1] * 0.5f * viewport_pixels.y;
    const glm::vec2 margin(body.radius_pixels);
    const bool on_screen =
        glm::all(glm::greaterThan(body.center + margin, glm::vec2(0.0f))) &&
        glm::all(glm::lessThan(body.center - margin, viewport_pixels));
    body.visible = on_screen && !IsHidden(spheres, i);
  }
  return bodies;
}

void HideCrowdedMoons(std::span<ScreenBody> bodies, int focused_body) {
  const std::vector<CatalogBody>& catalog = Catalog();
  for (size_t i = 0; i < bodies.size(); ++i) {
    if (catalog[i].kind != BodyKind::kMoon ||
        static_cast<int>(i) == focused_body ||
        bodies[i].radius_pixels >= kMarkerPixels) {
      continue;
    }
    const ScreenBody& planet =
        bodies[static_cast<size_t>(catalog[i].parent_index)];
    if (glm::distance(bodies[i].center, planet.center) <
        kMinimumMoonSeparationPixels) {
      bodies[i].visible = false;
    }
  }
}

std::optional<int> PickBody(std::span<const ScreenBody> bodies,
                            glm::vec2 cursor) {
  std::optional<int> best;
  float best_gap = kPickSlackPixels;
  double best_distance = 0.0;
  for (size_t i = 0; i < bodies.size(); ++i) {
    const ScreenBody& body = bodies[i];
    if (!body.visible) {
      continue;
    }
    // Zero anywhere on the disc, so the nearest of overlapping discs wins.
    const float gap = std::max(
        0.0f, glm::distance(body.center, cursor) - body.radius_pixels);
    if (gap < best_gap ||
        (best && gap == best_gap && body.distance_m < best_distance)) {
      best = static_cast<int>(i);
      best_gap = gap;
      best_distance = body.distance_m;
    }
  }
  return best;
}

std::vector<Label> PlaceLabels(std::span<const LabelRequest> requests,
                               std::span<const ScreenBody> bodies,
                               glm::vec2 viewport_pixels,
                               std::span<const ScreenBox> obstacles) {
  std::vector<ScreenBox> taken(obstacles.begin(), obstacles.end());
  std::vector<Label> labels;
  for (const LabelRequest& request : requests) {
    const ScreenBody& body = bodies[static_cast<size_t>(request.body_index)];
    if (!body.visible) {
      continue;
    }
    // Diagonal offset, so the text starts just off the rim of the disc.
    const float offset = body.radius_pixels * 0.71f + kLabelGapPixels;
    glm::vec2 low =
        body.center + glm::vec2(offset, -offset - 0.5f * request.size.y);
    if (low.x + request.size.x > viewport_pixels.x) {
      low.x = body.center.x - offset - request.size.x;
    }
    // Lower bound last, so a label too big for the viewport keeps its start.
    low = glm::max(glm::min(low, viewport_pixels - request.size),
                   glm::vec2(0.0f));
    const ScreenBox box{low, low + request.size};
    const bool overlaps = std::ranges::any_of(taken, [&](const ScreenBox& other) {
      return glm::all(glm::lessThan(box.low, other.high)) &&
             glm::all(glm::lessThan(other.low, box.high));
    });
    if (!overlaps) {
      taken.push_back(box);
      labels.push_back({request.body_index, low});
    }
  }
  return labels;
}
