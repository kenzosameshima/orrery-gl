#ifndef GRAVITY_SIM_INCLUDE_RENDER_RENDER_CONFIG_H_
#define GRAVITY_SIM_INCLUDE_RENDER_RENDER_CONFIG_H_

#include <cstddef>

namespace render_config {

inline constexpr float kGridProjectionFarPlane = 250000.0f;

// Multiplies the physically-derived (real-meters) Schwarzschild bulge after
// it is converted to render units, since at real astronomical scale (1
// render unit ~= 3e7 meters) the raw conversion is imperceptibly small.
// Tune by eye against the grid's spacing (kGridDivisions / grid size).
inline constexpr float kGridDisplacementScale = 200.0f;
inline constexpr double kGridUpdateThresholdMeters = 1.0e7;

inline constexpr int kSphereStacks = 10;
inline constexpr int kSphereSectors = 10;

// Multiplies emissive-body (e.g. star) color so it reads as glowing/lit
// rather than shaded like the other instanced bodies.
inline constexpr float kGlowBrightnessMultiplier = 3.0f;

inline constexpr size_t kMaxTrailLength = 28000;
inline constexpr double kTrailMinSampleInterval = 0.01;

}  // namespace render_config

#endif  // GRAVITY_SIM_INCLUDE_RENDER_RENDER_CONFIG_H_
