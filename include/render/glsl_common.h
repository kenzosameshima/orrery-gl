#ifndef ORRERY_GL_INCLUDE_RENDER_GLSL_COMMON_H_
#define ORRERY_GL_INCLUDE_RENDER_GLSL_COMMON_H_

// Version line and helpers shared by fragment shaders; prepend to the source.
//
// LogDepth must match the default program in shader_program.cc, or passes
// would sort wrongly against each other.
inline constexpr char kGlslFragmentCommon[] = R"glsl(#version 330 core
uniform float far_plane;

float LogDepth(float view_depth) {
  return log2(1.0 + view_depth) / log2(1.0 + far_plane);
}

vec3 LinearToSrgb(vec3 color) {
  vec3 c = clamp(color, 0.0, 1.0);
  return mix(12.92 * c, 1.055 * pow(c, vec3(1.0 / 2.4)) - 0.055, step(0.0031308, c));
}

vec3 SrgbToLinear(vec3 c) {
  return mix(c / 12.92, pow((c + 0.055) / 1.055, vec3(2.4)), step(0.04045, c));
}

// Samples an equirectangular map whose center column is +X and whose top row
// is +Z. Explicit gradients avoid a seam where the longitude wraps around.
vec4 SampleEquirectangular(sampler2D map, vec3 direction) {
  vec2 uv = vec2(0.5 + atan(direction.y, direction.x) / 6.28318530718,
                 0.5 - asin(clamp(direction.z, -1.0, 1.0)) / 3.14159265359);
  vec2 dx = dFdx(uv);
  vec2 dy = dFdy(uv);
  dx.x -= round(dx.x);
  dy.x -= round(dy.x);
  return textureGrad(map, uv, dx, dy);
}

uint Scramble(uint h) {
  h ^= h >> 16;
  h *= 0x7feb352du;
  h ^= h >> 15;
  h *= 0x846ca68bu;
  return h ^ (h >> 16);
}

// Three uniform random numbers in [0, 1) for a lattice cell.
vec3 HashCell(ivec3 cell, uint seed) {
  uint h = Scramble(uint(cell.x) + Scramble(uint(cell.y) + Scramble(uint(cell.z) + seed)));
  uint h2 = Scramble(h + 1u);
  return vec3(h & 0xffffu, h >> 16, h2 & 0xffffu) / 65536.0;
}
)glsl";

#endif  // ORRERY_GL_INCLUDE_RENDER_GLSL_COMMON_H_
