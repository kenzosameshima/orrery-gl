#ifndef ORRERY_GL_INCLUDE_VIEW_ORBIT_CAMERA_H_
#define ORRERY_GL_INCLUDE_VIEW_ORBIT_CAMERA_H_

#include <span>

#include <glm/glm.hpp>

// Camera that always orbits a body and flies between bodies on focus changes.
class OrbitCamera {
 public:
  // Starts out focused on a body, with no transition.
  OrbitCamera(int body_index, double body_radius_m, double distance_m);

  // Starts flying to another body from wherever the camera is, ending at a
  // distance that frames it.
  void FocusOn(int body_index, double body_radius_m);
  [[nodiscard]] int FocusedBody() const;

  void SetDistance(double distance_m);
  void SetAngles(float yaw_degrees, float pitch_degrees);
  void Rotate(float yaw_delta_degrees, float pitch_delta_degrees);
  // Positive steps move closer.
  void Zoom(double steps);

  // Advances any transition and follows the focused body.
  void Update(std::span<const glm::dvec3> body_positions_m,
              double real_seconds);

  [[nodiscard]] const glm::dvec3& Position() const;
  // Rotation only: the scene is drawn relative to the camera position.
  [[nodiscard]] glm::mat4 View() const;

 private:
  [[nodiscard]] glm::dvec3 Front() const;

  int body_index_;
  int previous_body_index_;
  double body_radius_m_;
  double distance_m_;
  double previous_distance_m_;
  // Where the flight started from, relative to the previous body. Only nonzero
  // when it interrupted another flight.
  glm::dvec3 previous_offset_m_ = glm::dvec3(0.0);
  // What the camera is looking at now, relative to the focused body, and how
  // far away that is.
  glm::dvec3 current_offset_m_ = glm::dvec3(0.0);
  double current_distance_m_;
  double transition_progress_ = 1.0;
  float yaw_degrees_ = -90.0f;
  float pitch_degrees_ = -25.0f;
  glm::dvec3 position_m_ = glm::dvec3(0.0);
};

#endif  // ORRERY_GL_INCLUDE_VIEW_ORBIT_CAMERA_H_
