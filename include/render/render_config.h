#ifndef ORRERY_GL_INCLUDE_RENDER_RENDER_CONFIG_H_
#define ORRERY_GL_INCLUDE_RENDER_RENDER_CONFIG_H_

#include <cstddef>

namespace render_config {

// Depth is logarithmic, so these can span a few hundred meters to well past
// the outer dwarf planets (1 AU = 5000 units).
inline constexpr float kNearPlane = 1.0e-5f;
inline constexpr float kFarPlane = 5.0e7f;

// Multiplies the physically-derived (real-meters) Schwarzschild bulge after
// it is converted to render units, since at real astronomical scale (1
// render unit ~= 3e7 meters) the raw conversion is imperceptibly small.
// Tune by eye against the grid's spacing (kGridDivisions / grid size).
inline constexpr float kGridDisplacementScale = 200.0f;
inline constexpr double kGridUpdateThresholdMeters = 1.0e7;

inline constexpr int kSphereStacks = 48;
inline constexpr int kSphereSectors = 96;

// Multiplies emissive-body (e.g. star) color so it reads as glowing/lit
// rather than shaded like the other instanced bodies.
inline constexpr float kGlowBrightnessMultiplier = 3.0f;

inline constexpr size_t kMaxTrailLength = 28000;
inline constexpr double kTrailMinSampleInterval = 0.01;

}  // namespace render_config

#endif  // ORRERY_GL_INCLUDE_RENDER_RENDER_CONFIG_H_
