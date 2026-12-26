#include "view/orbit_camera.h"

#include <algorithm>
#include <cmath>

#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

namespace {

constexpr double kTransitionSeconds = 2.0;
constexpr double kFramingRadii = 5.0;
constexpr double kMinimumRadii = 1.15;
constexpr double kMaximumDistanceMeters = 3.0e13;
constexpr double kZoomFactorPerStep = 0.88;
constexpr float kMaximumPitchDegrees = 89.0f;

}  // namespace

OrbitCamera::OrbitCamera(int body_index,
                         double body_radius_m,
                         double distance_m)
    : body_index_(body_index),
      previous_body_index_(body_index),
      body_radius_m_(body_radius_m),
      distance_m_(distance_m),
      previous_distance_m_(distance_m),
      current_distance_m_(distance_m) {
  SetDistance(distance_m);
  current_distance_m_ = distance_m_;
}

void OrbitCamera::FocusOn(int body_index, double body_radius_m) {
  previous_body_index_ = body_index_;
  previous_distance_m_ = current_distance_m_;
  previous_offset_m_ = current_offset_m_;
  body_index_ = body_index;
  body_radius_m_ = body_radius_m;
  transition_progress_ = 0.0;
  SetDistance(kFramingRadii * body_radius_m);
}

int OrbitCamera::FocusedBody() const {
  return body_index_;
}

void OrbitCamera::SetDistance(double distance_m) {
  distance_m_ = std::clamp(distance_m, kMinimumRadii * body_radius_m_,
                           kMaximumDistanceMeters);
}

void OrbitCamera::SetAngles(float yaw_degrees, float pitch_degrees) {
  yaw_degrees_ = std::remainder(yaw_degrees, 360.0f);
  pitch_degrees_ =
      std::clamp(pitch_degrees, -kMaximumPitchDegrees, kMaximumPitchDegrees);
}

void OrbitCamera::Rotate(float yaw_delta_degrees, float pitch_delta_degrees) {
  SetAngles(yaw_degrees_ + yaw_delta_degrees,
            pitch_degrees_ + pitch_delta_degrees);
}

void OrbitCamera::Zoom(double steps) {
  SetDistance(distance_m_ * std::pow(kZoomFactorPerStep, steps));
}

void OrbitCamera::Update(std::span<const glm::dvec3> body_positions_m,
                         double real_seconds) {
  const glm::dvec3 target =
      body_positions_m[static_cast<size_t>(body_index_)];
  transition_progress_ = std::min(
      1.0, transition_progress_ + real_seconds / kTransitionSeconds);
  if (transition_progress_ >= 1.0) {
    current_offset_m_ = glm::dvec3(0.0);
    current_distance_m_ = distance_m_;
    position_m_ = target - Front() * distance_m_;
    return;
  }

  // Pull back until both bodies fit, travel, then close in. Interpolating the
  // distance logarithmically keeps the zoom speed steady across scales.
  const glm::dvec3 origin =
      body_positions_m[static_cast<size_t>(previous_body_index_)] +
      previous_offset_m_;
  const double eased =
      glm::smoothstep(0.0, 1.0, transition_progress_);
  const double farthest = std::max(previous_distance_m_, distance_m_);
  const double pull_back =
      std::log(std::max(1.0, glm::distance(origin, target) / farthest)) *
      std::sin(glm::pi<double>() * eased);
  current_distance_m_ =
      std::exp(glm::mix(std::log(previous_distance_m_),
                        std::log(distance_m_), eased) +
               pull_back);
  // The offset shrinks logarithmically too. Linearly it would stay far larger
  // than the distance, keeping the target off screen until the last frame.
  current_offset_m_ =
      (origin - target) * (1.0 - eased) *
      std::pow(distance_m_ / std::max(distance_m_,
                                      glm::distance(origin, target)),
               eased);
  position_m_ = target + current_offset_m_ - Front() * current_distance_m_;
}

const glm::dvec3& OrbitCamera::Position() const {
  return position_m_;
}

glm::mat4 OrbitCamera::View() const {
  return glm::mat4(glm::lookAt(glm::dvec3(0.0), Front(),
                               glm::dvec3(0.0, 1.0, 0.0)));
}

glm::dvec3 OrbitCamera::Front() const {
  const double yaw = glm::radians(static_cast<double>(yaw_degrees_));
  const double pitch = glm::radians(static_cast<double>(pitch_degrees_));
  return glm::dvec3(std::cos(yaw) * std::cos(pitch), std::sin(pitch),
                    std::sin(yaw) * std::cos(pitch));
}
