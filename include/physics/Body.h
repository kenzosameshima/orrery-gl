#ifndef GRAVITY_SIM_INCLUDE_PHYSICS_BODY_H_
#define GRAVITY_SIM_INCLUDE_PHYSICS_BODY_H_

#include <glm/glm.hpp>

struct Body {
  glm::dvec3 position = glm::dvec3(0.0);
  glm::dvec3 velocity = glm::dvec3(0.0);
  glm::dvec3 acceleration = glm::dvec3(0.0);

  double mass = 0.0;
  double density = 3344.0;
  double physical_radius_m = 0.0;
  double render_radius = 0.0;
  double visual_radius_scale = 1.0;
  double minimum_render_radius = 0.0;
  bool radius_from_density = true;

  bool initializing = false;
  bool launched = false;
  bool target = false;

  Body(glm::dvec3 initial_position,
       glm::dvec3 initial_velocity,
       double initial_mass,
       double initial_density = 3344.0,
       double initial_physical_radius_m = 0.0);

  void RecomputeRadius();
};

#endif  // GRAVITY_SIM_INCLUDE_PHYSICS_BODY_H_
