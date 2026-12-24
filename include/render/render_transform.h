#ifndef ORRERY_GL_INCLUDE_RENDER_RENDER_TRANSFORM_H_
#define ORRERY_GL_INCLUDE_RENDER_RENDER_TRANSFORM_H_

#include <algorithm>

#include <glm/glm.hpp>

#include "physics/physics_config.h"

struct RenderTransform {
  double render_units_per_meter = physics_config::kRenderUnitsPerMeter;

  [[nodiscard]] glm::vec3 PositionRelativeToCamera(
      const glm::dvec3& position_m,
      const glm::dvec3& camera_position_m) const {
    return glm::vec3((position_m - camera_position_m) *
                     render_units_per_meter);
  }

  [[nodiscard]] glm::dvec3 RenderToPhysicsOffset(
      const glm::vec3& render_offset) const {
    return glm::dvec3(render_offset) / render_units_per_meter;
  }

  // True-scale radius in render units, enlarged only as far as needed to keep
  // a distant body visible as a dot.
  [[nodiscard]] float ApparentRadius(double radius_m, double distance_m) const {
    constexpr double kMinimumAngularRadius = 0.0015;
    return Length(std::max(radius_m, distance_m * kMinimumAngularRadius));
  }

  [[nodiscard]] float Length(double meters) const {
    return static_cast<float>(meters * render_units_per_meter);
  }
};

#endif  // ORRERY_GL_INCLUDE_RENDER_RENDER_TRANSFORM_H_
