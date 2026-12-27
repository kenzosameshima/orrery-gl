#ifndef ORRERY_GL_INCLUDE_RENDER_RENDER_CONFIG_H_
#define ORRERY_GL_INCLUDE_RENDER_RENDER_CONFIG_H_

namespace render_config {

// Depth is logarithmic, so these can span a few hundred meters to well past
// the outer dwarf planets (1 AU = 5000 units).
inline constexpr float kNearPlane = 1.0e-5f;
inline constexpr float kFarPlane = 5.0e7f;

inline constexpr int kSphereStacks = 48;
inline constexpr int kSphereSectors = 96;

}  // namespace render_config

#endif  // ORRERY_GL_INCLUDE_RENDER_RENDER_CONFIG_H_
