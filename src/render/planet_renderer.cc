#include "render/planet_renderer.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <limits>
#include <string>
#include <utility>

#include <GL/glew.h>
#include <glm/gtc/type_ptr.hpp>

#include "render/gl_state_guard.h"
#include "render/glsl_common.h"
#include "render/mesh.h"
#include "render/render_config.h"

namespace {

// Saturn's ring texture is a radial profile. Its limits come from fitting the
// B ring edge, the Encke and Keeler gaps and the F ring to their real radii.
constexpr float kSaturnEquatorialRadiusKm = 60268.0f;
constexpr float kRingInnerRadius = 69290.0f / kSaturnEquatorialRadiusKm;
constexpr float kRingOuterRadius = 141030.0f / kSaturnEquatorialRadiusKm;

constexpr GLint kSurfaceUnit = 0;
// A body has either a surface map or a detail map.
constexpr GLint kDetailUnit = kSurfaceUnit;
constexpr GLint kNightUnit = 1;
constexpr GLint kCloudUnit = 2;
constexpr GLint kRingUnit = 3;

// Below this angular size (radius over distance) a body covers a few pixels,
// so a coarse mesh is enough and its atmosphere is invisible.
constexpr float kDetailedAngularRadius = 0.01f;

// Evaluating the procedural surface for every pixel is too slow once a body
// fills the view, so it is rendered to a map as the body gets near. The finest
// noise spans about 6 texels at this size.
constexpr int kDetailMapHeight = 2048;
constexpr float kDetailMapAngularRadius = 0.05f;
// Below this a body may lose its map to any other that needs one, and above it
// only to the focused body. Lower, so that a body near the threshold does not
// come and go.
constexpr float kDetailMapReleaseAngularRadius = 0.025f;
// Allocated once, because it can take 100 ms. One is for the focused body and
// one for a neighbor, such as Charon next to Pluto, or the previous body.
constexpr int kDetailMaps = 2;
// Rows rendered per frame, per unit of angular radius. Spreading the work
// avoids a stall, but the closer the body, the more each frame without the map
// costs.
constexpr float kDetailRowsPerAngularRadius = 640.0f;
// Enough to finish during the flight to a body, which is still small then, as
// long as it runs at 32 fps or more.
constexpr int kDetailMinimumRows = 32;

struct AtmosphereStyle {
  std::string_view name;
  glm::vec3 color;
  // Height above the surface, in radii.
  float thickness;
  float density;
};

constexpr AtmosphereStyle kAtmospheres[] = {
    {"Venus", {1.0f, 0.86f, 0.60f}, 0.015f, 0.8f},  {"Earth", {0.30f, 0.56f, 1.0f}, 0.020f, 1.5f},
    {"Mars", {0.95f, 0.66f, 0.48f}, 0.015f, 0.35f}, {"Titan", {0.90f, 0.58f, 0.28f}, 0.060f, 1.4f},
    {"Uranus", {0.60f, 0.88f, 0.94f}, 0.010f, 0.5f}, {"Neptune", {0.35f, 0.55f, 1.0f}, 0.010f, 0.6f},
};

// How the procedural surface departs from a cratered, rocky moon.
struct ProceduralStyle {
  std::string_view name;
  float crater_strength;
  float relief;
  float contrast;
  float band_strength;
};

constexpr ProceduralStyle kDefaultStyle = {"", 1.0f, 1.0f, 0.45f, 0.0f};

constexpr ProceduralStyle kProceduralStyles[] = {
    {"Earth", 0.0f, 0.2f, 0.50f, 0.0f},   {"Venus", 0.0f, 0.0f, 0.12f, 0.35f},
    {"Jupiter", 0.0f, 0.0f, 0.15f, 1.0f},
    {"Saturn", 0.0f, 0.0f, 0.08f, 0.6f},  {"Uranus", 0.0f, 0.0f, 0.03f, 0.1f},
    {"Neptune", 0.0f, 0.0f, 0.10f, 0.3f}, {"Titan", 0.0f, 0.0f, 0.12f, 0.1f},
    {"Io", 0.0f, 0.5f, 0.70f, 0.0f},      {"Europa", 0.05f, 0.25f, 0.35f, 0.0f},
    {"Enceladus", 0.3f, 0.5f, 0.12f, 0.0f}, {"Triton", 0.1f, 0.5f, 0.25f, 0.0f},
    {"Pluto", 0.4f, 0.7f, 0.60f, 0.0f},
};

template <typename Style, size_t kCount>
const Style* FindStyle(const Style (&styles)[kCount], std::string_view name) {
  const auto* found = std::find_if(std::begin(styles), std::end(styles),
                                   [name](const Style& style) { return style.name == name; });
  return found == std::end(styles) ? nullptr : found;
}

// FNV-1a, because std::hash may differ between platforms.
std::uint32_t SeedFromName(std::string_view name) {
  std::uint32_t hash = 2166136261U;
  for (const char character : name) {
    hash ^= static_cast<unsigned char>(character);
    hash *= 16777619U;
  }
  return hash;
}

float AngularRadius(const PlanetDrawItem& item) {
  return item.radii.x / std::max(glm::length(item.position), 1.0e-12f);
}

// Offset from the body's center to `point`, in body-fixed axes.
glm::vec3 ToBodyFrame(const PlanetDrawItem& item, const glm::vec3& point) {
  return glm::transpose(item.orientation) * (point - item.position);
}

void SetVec3(const Program& program, const char* name, const glm::vec3& value) {
  glUniform3fv(program.Uniform(name), 1, glm::value_ptr(value));
}

void SetProceduralUniforms(const Program& program, const PlanetDrawItem& item) {
  const ProceduralStyle* found_style = FindStyle(kProceduralStyles, item.name);
  const ProceduralStyle& style = found_style != nullptr ? *found_style : kDefaultStyle;
  glUniform1ui(program.Uniform("seed"), SeedFromName(item.name));
  glUniform1f(program.Uniform("crater_strength"), style.crater_strength);
  glUniform1f(program.Uniform("relief"), item.emissive ? 0.0f : style.relief);
  glUniform1f(program.Uniform("contrast"), style.contrast);
  glUniform1f(program.Uniform("band_strength"), style.band_strength);
}

void SetBodyUniforms(const Program& program, const PlanetDrawItem& item, const glm::vec3& sun_position) {
  SetVec3(program, "body_position", item.position);
  SetVec3(program, "radii", item.radii);
  glUniformMatrix3fv(program.Uniform("orientation"), 1, GL_FALSE, glm::value_ptr(item.orientation));
  SetVec3(program, "sun_in_body", ToBodyFrame(item, sun_position));
  SetVec3(program, "camera_in_body", ToBodyFrame(item, glm::vec3(0.0f)));
}

constexpr char kSphereVertexSource[] = R"glsl(#version 330 core
layout(location=0) in vec3 aPos;
uniform mat4 view_projection;
uniform vec3 body_position;
uniform mat3 orientation;
uniform vec3 radii;
uniform float shell_scale;
out vec3 unitPosition;
out float viewDepth;
void main() {
  // The mesh has its poles on Y, the body-fixed frame on Z.
  unitPosition = vec3(aPos.x, -aPos.z, aPos.y) * shell_scale;
  gl_Position = view_projection * vec4(body_position + orientation * (radii * unitPosition), 1.0);
  viewDepth = gl_Position.w;
}
)glsl";

// Shared by the surface shader and the one that renders detail maps.
constexpr char kProceduralSource[] = R"glsl(
uniform uint seed;
uniform float crater_strength;
uniform float relief;
uniform float contrast;
uniform float band_strength;

vec3 East(vec3 position) {
  // The offset only matters at the poles, where any direction will do.
  return normalize(vec3(-position.y, position.x + 1e-7, 0.0));
}

float ValueNoise(vec3 position, uint salt) {
  ivec3 cell = ivec3(floor(position));
  vec3 f = fract(position);
  f = f * f * (3.0 - 2.0 * f);
  float result = 0.0;
  for (int i = 0; i < 8; ++i) {
    ivec3 corner = ivec3(i & 1, (i >> 1) & 1, i >> 2);
    vec3 weight = mix(1.0 - f, f, vec3(corner));
    result += weight.x * weight.y * weight.z * HashCell(cell + corner, seed + salt).x;
  }
  return 2.0 * result - 1.0;
}

// Fades features out before they get smaller than a pixel, which would
// otherwise shimmer.
float Visibility(float frequency, float pixel) {
  return clamp(2.0 - 3.0 * frequency * pixel, 0.0, 1.0);
}

float Fractal(vec3 position, float frequency, int octaves, float pixel, uint salt) {
  float sum = 0.0;
  float amplitude = 0.5;
  for (int i = 0; i < octaves; ++i) {
    float visibility = Visibility(frequency, pixel);
    if (visibility <= 0.0) {
      break;
    }
    sum += visibility * amplitude * ValueNoise(position * frequency, salt + uint(i));
    frequency *= 2.03;
    amplitude *= 0.5;
  }
  return sum;
}

// Bowls with raised rims, as height in units of the crater spacing.
float CraterLayer(vec3 position, float frequency, uint salt) {
  vec3 q = position * frequency;
  ivec3 base = ivec3(floor(q - 0.5));
  float height = 0.0;
  for (int i = 0; i < 8; ++i) {
    ivec3 cell = base + ivec3(i & 1, (i >> 1) & 1, i >> 2);
    vec3 random = HashCell(cell, seed + salt);
    float radius = 0.12 + 0.4 * fract(random.x * 7.0 + random.z * 31.0) * random.y;
    float d = distance(q, vec3(cell) + 0.25 + 0.5 * random) / radius;
    float bowl = -0.7 * (1.0 - smoothstep(0.35, 1.0, d));
    float rim = 0.35 * exp(-28.0 * (d - 1.0) * (d - 1.0));
    height += radius * (bowl + rim);
  }
  return height;
}

float Height(vec3 position, float pixel) {
  float height = 0.05 * relief * Fractal(position, 2.5, 6, pixel, 11u);
  if (crater_strength > 0.0) {
    float frequency = 2.5;
    for (int i = 0; i < 4; ++i) {
      float visibility = Visibility(frequency, pixel);
      if (visibility <= 0.0) {
        break;
      }
      height += 0.22 * crater_strength * visibility * CraterLayer(position, frequency, 101u + uint(i)) / frequency;
      frequency *= 2.3;
    }
  }
  return height;
}

// What makes the surface look irregular: the broad noise that tints it, its
// brightness, and how far the relief tilts the normal to the east and north.
// Features smaller than `pixel` are left out.
vec4 ProceduralDetail(vec3 position, float pixel) {
  float broad = Fractal(position, 1.4, 4, pixel, 31u);
  float fine = Fractal(position + 0.3 * broad, 6.0, 5, pixel, 47u);
  float shade = 1.0 + contrast * (1.3 * broad + 0.8 * fine);
  vec2 tilt = vec2(0.0);

  if (band_strength > 0.0) {
    float latitude = position.z + 0.02 * Fractal(position * vec3(1.0, 1.0, 3.0), 3.0, 4, pixel, 61u);
    float bands = 0.6 * ValueNoise(vec3(0.5, 0.5, latitude * 9.0), 71u) +
                  0.4 * ValueNoise(vec3(0.5, 0.5, latitude * 23.0), 73u);
    shade *= 1.0 + 0.5 * band_strength * bands;
  }

  if (relief > 0.0) {
    float step_size = max(pixel, 5e-4);
    vec3 east = East(position);
    vec3 north = cross(position, east);
    float center = Height(position, pixel);
    tilt = vec2(center - Height(position + step_size * east, pixel),
                center - Height(position + step_size * north, pixel)) / step_size;
    shade *= clamp(1.0 + 4.0 * center, 0.6, 1.3);
  }
  return vec4(broad, shade, tilt);
}
)glsl";

constexpr char kDetailVertexSource[] = R"glsl(#version 330 core
void main() {
  // One triangle that covers the viewport.
  gl_Position = vec4(gl_VertexID == 1 ? 3.0 : -1.0, gl_VertexID == 2 ? 3.0 : -1.0, 0.0, 1.0);
}
)glsl";

// Inverse of the mapping in SampleEquirectangular.
constexpr char kDetailFragmentSource[] = R"glsl(
out vec4 Detail;
uniform vec2 map_size;

void main() {
  vec2 uv = gl_FragCoord.xy / map_size;
  float longitude = 6.28318530718 * (uv.x - 0.5);
  float latitude = 3.14159265359 * (0.5 - uv.y);
  vec3 position = vec3(cos(latitude) * vec2(cos(longitude), sin(longitude)), sin(latitude));
  // The map resolves every feature; mipmaps take care of distant views.
  Detail = ProceduralDetail(position, 0.0);
}
)glsl";

// "Unit" positions below are body-fixed and divided by the radii, which turns
// the ellipsoid into a unit sphere and keeps straight lines straight.
constexpr char kSurfaceFragmentSource[] = R"glsl(
in vec3 unitPosition;
in float viewDepth;
out vec4 FragColor;
uniform vec3 radii;
uniform vec3 sun_in_body;
uniform vec3 camera_in_body;
uniform vec3 base_color;
uniform bool emissive;
uniform bool has_surface_map;
uniform bool has_detail_map;
uniform bool has_night_map;
uniform bool has_cloud_map;
uniform bool has_rings;
uniform bool is_earth;
uniform sampler2D surface_map;
uniform sampler2D detail_map;
uniform sampler2D night_map;
uniform sampler2D cloud_map;
uniform sampler2D ring_map;
uniform vec2 ring_limits;

float RingShadow(vec3 position, vec3 to_sun_unit) {
  float t = -position.z / to_sun_unit.z;
  if (t <= 0.0) {
    return 1.0;
  }
  vec3 crossing = position + t * to_sun_unit;
  float u = (length(crossing.xy) - ring_limits.x) / (ring_limits.y - ring_limits.x);
  // Level 0 avoids seams where the derivatives jump.
  float opacity = u < 0.0 || u > 1.0 ? 0.0 : textureLod(ring_map, vec2(u, 0.5), 1.0).a;
  return 1.0 - 0.85 * opacity;
}

void main() {
  gl_FragDepth = LogDepth(viewDepth);
  vec3 position = normalize(unitPosition);
  // The gradient of an ellipsoid, so oblate bodies are lit correctly.
  vec3 smooth_normal = normalize(position / radii);
  vec3 normal = smooth_normal;
  vec3 to_camera = normalize(camera_in_body - radii * position);
  vec3 to_sun = normalize(sun_in_body - radii * position);

  vec3 albedo;
  if (has_surface_map) {
    albedo = SampleEquirectangular(surface_map, position).rgb;
  } else {
    vec4 detail = has_detail_map ? SampleEquirectangular(detail_map, position)
                                 : ProceduralDetail(position, length(fwidth(position)));
    vec3 tint = vec3(1.0) + 0.35 * contrast * detail.x * vec3(1.0, 0.1, -0.8);
    albedo = SrgbToLinear(base_color) * max(tint * detail.y, 0.0);
    vec3 east = East(position);
    normal = normalize(normal + detail.z * east + detail.w * cross(position, east));
  }

  if (emissive) {
    float facing = max(dot(smooth_normal, to_camera), 0.0);
    vec3 limb_darkening = mix(vec3(0.55, 0.36, 0.22), vec3(1.0), pow(facing, 0.6));
    // From afar the eye sees a white-hot point rather than surface detail.
    float angular_radius = radii.x / length(camera_in_body);
    vec3 surface = 1.7 * albedo * limb_darkening;
    FragColor = vec4(LinearToSrgb(mix(vec3(1.0, 0.95, 0.85), surface, smoothstep(0.01, 0.08, angular_radius))), 1.0);
    return;
  }

  float cloud = has_cloud_map ? SampleEquirectangular(cloud_map, position).r : 0.0;
  float water = is_earth && has_surface_map ? smoothstep(0.02, 0.07, albedo.b - albedo.r) * (1.0 - cloud) : 0.0;
  albedo = mix(albedo, vec3(0.9), cloud);

  float elevation = dot(smooth_normal, to_sun);
  // Relief must not catch light on the night side.
  float sunlight = max(dot(normal, to_sun), 0.0) * smoothstep(-0.02, 0.06, elevation);
  if (has_rings) {
    sunlight *= RingShadow(position, normalize(to_sun / radii));
  }
  vec3 color = albedo * (0.004 + 1.15 * sunlight);

  if (is_earth) {
    vec3 half_vector = normalize(to_sun + to_camera);
    float glint = pow(max(dot(smooth_normal, half_vector), 0.0), 90.0);
    color += 0.35 * water * glint * sunlight * vec3(1.0, 0.95, 0.85);
    // Air scatters more blue light towards the limb.
    float limb = pow(1.0 - max(dot(smooth_normal, to_camera), 0.0), 3.0);
    color += 0.45 * limb * sunlight * vec3(0.18, 0.42, 1.0);
  }
  if (has_night_map) {
    // The map also has faint moonlit terrain, which would tint the night blue.
    vec3 lights = max(SampleEquirectangular(night_map, position).rgb - vec3(0.004, 0.006, 0.018), 0.0);
    color += 2.4 * lights * (1.0 - 0.8 * cloud) * (1.0 - smoothstep(-0.12, 0.05, elevation));
  }
  FragColor = vec4(LinearToSrgb(color), 1.0);
}
)glsl";

constexpr char kRingVertexSource[] = R"glsl(#version 330 core
uniform mat4 view_projection;
uniform vec3 body_position;
uniform mat3 orientation;
uniform vec3 radii;
uniform vec2 ring_limits;
out vec2 ringPosition;
out float viewDepth;
void main() {
  // A square around the rings; the fragment shader cuts out the annulus.
  ringPosition = ring_limits.y * vec2((gl_VertexID & 1) == 0 ? -1.0 : 1.0, gl_VertexID < 2 ? -1.0 : 1.0);
  gl_Position = view_projection * vec4(body_position + orientation * vec3(radii.x * ringPosition, 0.0), 1.0);
  viewDepth = gl_Position.w;
}
)glsl";

constexpr char kRingFragmentSource[] = R"glsl(
in vec2 ringPosition;
in float viewDepth;
out vec4 FragColor;
uniform vec3 radii;
uniform vec3 sun_in_body;
uniform vec3 camera_in_body;
uniform vec2 ring_limits;
uniform sampler2D ring_map;
uniform float minimum_alpha;

void main() {
  gl_FragDepth = LogDepth(viewDepth);
  float u = (length(ringPosition) - ring_limits.x) / (ring_limits.y - ring_limits.x);
  vec4 ring = texture(ring_map, vec2(u, 0.5));
  if (u < 0.0 || u > 1.0 || ring.a <= minimum_alpha) {
    discard;
  }

  // Closest approach of the sunlight to the planet, as a unit sphere.
  vec3 position = vec3(ringPosition, 0.0);
  vec3 to_sun = normalize(sun_in_body / radii - position);
  float along = dot(-position, to_sun);
  float clearance = length(position + along * to_sun);
  float sunlight = along > 0.0 ? smoothstep(0.99, 1.01, clearance) : 1.0;

  // The far side only shows light that leaks through: the denser the ring,
  // the darker it looks.
  bool sunlit_side = sun_in_body.z * camera_in_body.z > 0.0;
  float brightness = sunlit_side ? 1.0 : 0.45 * (1.0 - 0.75 * ring.a);

  // The texture color is premultiplied by its opacity and rather dark.
  vec3 albedo = min(3.0 * ring.rgb / max(ring.a, 0.05), 1.0);
  FragColor = vec4(LinearToSrgb(albedo * brightness * (0.01 + sunlight)), ring.a);
}
)glsl";

constexpr char kAtmosphereFragmentSource[] = R"glsl(
in vec3 unitPosition;
in float viewDepth;
out vec4 FragColor;
uniform vec3 radii;
uniform vec3 sun_in_body;
uniform vec3 camera_in_body;
uniform vec3 atmosphere_color;
uniform float density;
uniform float shell_scale;

void main() {
  gl_FragDepth = LogDepth(viewDepth);
  vec3 entry = unitPosition;
  vec3 ray = normalize(entry - camera_in_body / radii);

  // Closest approach to the center decides how much air the ray crosses.
  float to_closest = -dot(entry, ray);
  vec3 closest = entry + to_closest * ray;
  float closest_radius = length(closest);
  float path = 2.0 * to_closest;
  vec3 lit_point = closest;
  if (closest_radius < 1.0) {
    path = to_closest - sqrt(1.0 - closest_radius * closest_radius);
    lit_point = entry + path * ray;
  }
  float thickness = shell_scale - 1.0;
  float altitude = clamp((closest_radius - 1.0) / thickness, 0.0, 1.0);
  float longest_path = 2.0 * sqrt(shell_scale * shell_scale - 1.0);
  float falloff = exp(-3.5 * altitude) * (1.0 - altitude);
  float opacity = 1.0 - exp(-density * max(path, 0.0) / longest_path * falloff);

  float elevation = dot(normalize(lit_point / radii), normalize(sun_in_body - radii * lit_point));
  float daylight = smoothstep(-0.18, 0.25, elevation);
  FragColor = vec4(LinearToSrgb(atmosphere_color), opacity * daylight);
}
)glsl";

constexpr char kHaloVertexSource[] = R"glsl(#version 330 core
uniform mat4 view_projection;
uniform vec3 body_position;
uniform vec3 right;
uniform vec3 up;
uniform float disc_radius;
uniform float halo_radius;
out vec2 haloPosition;
out float viewDepth;
void main() {
  haloPosition = halo_radius * vec2((gl_VertexID & 1) == 0 ? -1.0 : 1.0, gl_VertexID < 2 ? -1.0 : 1.0);
  gl_Position = view_projection * vec4(body_position + disc_radius * (haloPosition.x * right + haloPosition.y * up), 1.0);
  viewDepth = gl_Position.w;
}
)glsl";

constexpr char kHaloFragmentSource[] = R"glsl(
in vec2 haloPosition;
in float viewDepth;
out vec4 FragColor;
uniform vec3 halo_color;
uniform float halo_radius;
uniform float glare;
void main() {
  gl_FragDepth = LogDepth(viewDepth);
  // 1 at the edge of the disc.
  float r = length(haloPosition);
  float fade = 1.0 - smoothstep(0.3 * halo_radius, halo_radius, r);
  float corona = 0.6 * pow(max(r, 1.0), -2.5) * fade;
  float spread = r / halo_radius;
  float bloom = glare * (0.9 * exp(-40.0 * spread) + 0.35 * exp(-9.0 * spread)) * fade;
  FragColor = vec4(halo_color * corona + mix(halo_color, vec3(1.0), 0.5) * bloom, 1.0);
}
)glsl";

std::string FragmentSource(const std::string& body) {
  return std::string(kGlslFragmentCommon) + body;
}

}  // namespace

PlanetRenderer::SphereMesh PlanetRenderer::CreateSphereMesh(int stacks, int sectors) {
  const GlStateGuard state_guard;
  const std::vector<float> vertices = GenerateUnitSphereMesh(stacks, sectors);
  SphereMesh mesh;
  mesh.vertex_count = static_cast<GLsizei>(vertices.size() / 3U);
  mesh.vao.Bind();
  mesh.vbo.Bind();
  glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vertices.size() * sizeof(float)), vertices.data(),
               GL_STATIC_DRAW);
  glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), nullptr);
  glEnableVertexAttribArray(0);
  return mesh;
}

PlanetRenderer::PlanetRenderer(const std::filesystem::path& texture_dir)
    : surface_program_(kSphereVertexSource,
                       FragmentSource(std::string(kProceduralSource) + kSurfaceFragmentSource).c_str()),
      detail_program_(kDetailVertexSource,
                      FragmentSource(std::string(kProceduralSource) + kDetailFragmentSource).c_str()),
      ring_program_(kRingVertexSource, FragmentSource(kRingFragmentSource).c_str()),
      atmosphere_program_(kSphereVertexSource, FragmentSource(kAtmosphereFragmentSource).c_str()),
      halo_program_(kHaloVertexSource, FragmentSource(kHaloFragmentSource).c_str()),
      near_mesh_(CreateSphereMesh(2 * render_config::kSphereStacks, 2 * render_config::kSphereSectors)),
      far_mesh_(CreateSphereMesh(12, 24)),
      earth_night_(Texture::Load(texture_dir / "2k_earth_nightmap.jpg", TextureEncoding::kSrgb)),
      // Cloud values are coverage, not color.
      earth_clouds_(Texture::Load(texture_dir / "2k_earth_clouds.jpg", TextureEncoding::kLinear)),
      saturn_rings_(Texture::Load(texture_dir / "2k_saturn_ring_alpha.png", TextureEncoding::kSrgb)) {
  constexpr struct {
    std::string_view body_name;
    const char* file_name;
  } kSurfaceFiles[] = {
      {"Sun", "2k_sun.jpg"},         {"Mercury", "2k_mercury.jpg"}, {"Venus", "2k_venus_atmosphere.jpg"},
      {"Earth", "2k_earth_daymap.jpg"}, {"Moon", "2k_moon.jpg"},    {"Mars", "2k_mars.jpg"},
      {"Jupiter", "2k_jupiter.jpg"}, {"Saturn", "2k_saturn.jpg"},   {"Uranus", "2k_uranus.jpg"},
      {"Neptune", "2k_neptune.jpg"},
  };
  for (const auto& file : kSurfaceFiles) {
    surfaces_.push_back({file.body_name, Texture::Load(texture_dir / file.file_name, TextureEncoding::kSrgb)});
  }
  GLint max_size = 0;
  glGetIntegerv(GL_MAX_TEXTURE_SIZE, &max_size);
  detail_height_ = std::min(kDetailMapHeight, max_size / 2);
  for (int i = 0; i < kDetailMaps; ++i) {
    // Without a map, bodies just draw more slowly.
    if (auto texture = Texture::CreateRenderTarget(2 * detail_height_, detail_height_)) {
      details_.push_back({std::move(*texture), {}});
    }
  }
}

const Texture* PlanetRenderer::FindSurface(std::string_view name) const {
  for (const SurfaceTexture& surface : surfaces_) {
    if (surface.body_name == name) {
      return surface.texture ? &*surface.texture : nullptr;
    }
  }
  return nullptr;
}

const Texture* PlanetRenderer::FindDetail(std::string_view name) const {
  for (const DetailMap& map : details_) {
    if (map.body_name == name) {
      return map.rows_done == detail_height_ ? &map.texture : nullptr;
    }
  }
  return nullptr;
}

void PlanetRenderer::UpdateDetailMaps(std::span<const PlanetDrawItem> items) {
  for (const PlanetDrawItem& item : items) {
    if (FindSurface(item.name) != nullptr) {
      continue;
    }
    const float angular_radius = AngularRadius(item);
    auto map = std::find_if(details_.begin(), details_.end(),
                            [&item](const DetailMap& candidate) { return candidate.body_name == item.name; });
    if (map == details_.end()) {
      if (!item.focused && angular_radius < kDetailMapAngularRadius) {
        continue;
      }
      map = std::ranges::min_element(details_, {}, &DetailMap::angular_radius);
      if (map == details_.end() || (!item.focused && map->angular_radius >= kDetailMapReleaseAngularRadius)) {
        continue;
      }
      map->body_name = item.name;
      map->rows_done = 0;
    }
    map->angular_radius = item.focused ? std::numeric_limits<float>::infinity() : angular_radius;
    if (map->rows_done < detail_height_) {
      RenderDetailRows(item, *map);
    }
  }
}

void PlanetRenderer::RenderDetailRows(const PlanetDrawItem& item, DetailMap& map) const {
  GLint previous_framebuffer = 0;
  GLint previous_viewport[4] = {};
  glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &previous_framebuffer);
  glGetIntegerv(GL_VIEWPORT, previous_viewport);

  const int rows = std::min(
      std::max(kDetailMinimumRows, static_cast<int>(std::ceil(kDetailRowsPerAngularRadius * AngularRadius(item)))),
      detail_height_ - map.rows_done);
  GLuint framebuffer = 0;
  glGenFramebuffers(1, &framebuffer);
  glBindFramebuffer(GL_DRAW_FRAMEBUFFER, framebuffer);
  glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, map.texture.Id(), 0);
  glViewport(0, map.rows_done, 2 * detail_height_, rows);
  detail_program_.Use();
  SetProceduralUniforms(detail_program_, item);
  glUniform2f(detail_program_.Uniform("map_size"), static_cast<float>(2 * detail_height_),
              static_cast<float>(detail_height_));
  empty_vao_.Bind();
  glDisable(GL_DEPTH_TEST);
  glDisable(GL_CULL_FACE);
  glDisable(GL_BLEND);
  glDrawArrays(GL_TRIANGLES, 0, 3);

  glBindFramebuffer(GL_DRAW_FRAMEBUFFER, static_cast<GLuint>(previous_framebuffer));
  glDeleteFramebuffers(1, &framebuffer);
  glViewport(previous_viewport[0], previous_viewport[1], previous_viewport[2], previous_viewport[3]);

  map.rows_done += rows;
  if (map.rows_done == detail_height_) {
    map.texture.Bind(static_cast<GLuint>(kDetailUnit));
    glGenerateMipmap(GL_TEXTURE_2D);
  }
}

void PlanetRenderer::Draw(const FrameView& frame, std::span<const PlanetDrawItem> items) {
  if (items.empty()) {
    return;
  }
  const GlStateGuard state_guard;
  glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
  UpdateDetailMaps(items);
  glEnable(GL_DEPTH_TEST);
  glDepthFunc(GL_LESS);
  glDepthMask(GL_TRUE);
  glEnable(GL_CULL_FACE);
  glCullFace(GL_BACK);
  glFrontFace(GL_CCW);
  glDisable(GL_BLEND);
  glBlendEquation(GL_FUNC_ADD);

  const glm::mat4 view_projection = frame.projection * frame.view;
  for (const Program* program : {&ring_program_, &atmosphere_program_, &halo_program_, &surface_program_}) {
    program->Use();
    glUniformMatrix4fv(program->Uniform("view_projection"), 1, GL_FALSE, glm::value_ptr(view_projection));
    glUniform1f(program->Uniform("far_plane"), frame.far_plane);
  }

  blended_.clear();
  for (const PlanetDrawItem& item : items) {
    DrawSurface(item, frame.sun_position);
    blended_.push_back(&item);
  }

  std::sort(blended_.begin(), blended_.end(), [](const PlanetDrawItem* a, const PlanetDrawItem* b) {
    return glm::dot(a->position, a->position) > glm::dot(b->position, b->position);
  });
  glEnable(GL_BLEND);
  glDepthMask(GL_FALSE);
  halo_program_.Use();
  SetVec3(halo_program_, "right", glm::vec3(frame.view[0][0], frame.view[1][0], frame.view[2][0]));
  SetVec3(halo_program_, "up", glm::vec3(frame.view[0][1], frame.view[1][1], frame.view[2][1]));
  for (const PlanetDrawItem* item : blended_) {
    if (item->emissive) {
      DrawHalo(*item);
    } else {
      DrawAtmosphere(*item, frame.sun_position);
      DrawRings(*item, frame.sun_position);
    }
  }
}

void PlanetRenderer::DrawSphere(const PlanetDrawItem& item) const {
  const SphereMesh& mesh = AngularRadius(item) > kDetailedAngularRadius ? near_mesh_ : far_mesh_;
  mesh.vao.Bind();
  glDrawArrays(GL_TRIANGLES, 0, mesh.vertex_count);
}

void PlanetRenderer::DrawSurface(const PlanetDrawItem& item, const glm::vec3& sun_position) const {
  const Program& program = surface_program_;
  const bool is_earth = item.name == "Earth";
  const Texture* surface = FindSurface(item.name);
  const Texture* night = is_earth && earth_night_ ? &*earth_night_ : nullptr;
  const Texture* clouds = is_earth && earth_clouds_ ? &*earth_clouds_ : nullptr;
  const Texture* rings = item.name == "Saturn" && saturn_rings_ ? &*saturn_rings_ : nullptr;

  program.Use();
  SetBodyUniforms(program, item, sun_position);
  glUniform1f(program.Uniform("shell_scale"), 1.0f);
  SetVec3(program, "base_color", item.color);
  glUniform1i(program.Uniform("emissive"), item.emissive ? 1 : 0);
  glUniform1i(program.Uniform("is_earth"), is_earth ? 1 : 0);

  const struct {
    const char* sampler;
    const char* flag;
    GLint unit;
    const Texture* texture;
  } maps[] = {
      {"surface_map", "has_surface_map", kSurfaceUnit, surface},
      {"detail_map", "has_detail_map", kDetailUnit, surface == nullptr ? FindDetail(item.name) : nullptr},
      {"night_map", "has_night_map", kNightUnit, night},
      {"cloud_map", "has_cloud_map", kCloudUnit, clouds},
      {"ring_map", "has_rings", kRingUnit, rings},
  };
  for (const auto& map : maps) {
    glUniform1i(program.Uniform(map.sampler), map.unit);
    glUniform1i(program.Uniform(map.flag), map.texture != nullptr ? 1 : 0);
    if (map.texture != nullptr) {
      map.texture->Bind(static_cast<GLuint>(map.unit));
    }
  }
  glUniform2f(program.Uniform("ring_limits"), kRingInnerRadius, kRingOuterRadius);

  SetProceduralUniforms(program, item);

  DrawSphere(item);
}

void PlanetRenderer::DrawAtmosphere(const PlanetDrawItem& item, const glm::vec3& sun_position) const {
  const AtmosphereStyle* style = FindStyle(kAtmospheres, item.name);
  if (style == nullptr || AngularRadius(item) < kDetailedAngularRadius) {
    return;
  }
  const Program& program = atmosphere_program_;
  program.Use();
  SetBodyUniforms(program, item, sun_position);
  glUniform1f(program.Uniform("shell_scale"), 1.0f + style->thickness);
  SetVec3(program, "atmosphere_color", style->color);
  glUniform1f(program.Uniform("density"), style->density);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  DrawSphere(item);
}

void PlanetRenderer::DrawRings(const PlanetDrawItem& item, const glm::vec3& sun_position) const {
  if (item.name != "Saturn" || !saturn_rings_) {
    return;
  }
  const Program& program = ring_program_;
  program.Use();
  SetBodyUniforms(program, item, sun_position);
  glUniform2f(program.Uniform("ring_limits"), kRingInnerRadius, kRingOuterRadius);
  glUniform1i(program.Uniform("ring_map"), kRingUnit);
  glUniform1f(program.Uniform("minimum_alpha"), 0.0f);
  saturn_rings_->Bind(static_cast<GLuint>(kRingUnit));
  empty_vao_.Bind();
  glDisable(GL_CULL_FACE);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

  // Then depth alone where the rings are mostly opaque, so that orbit lines
  // drawn later are hidden behind them.
  glUniform1f(program.Uniform("minimum_alpha"), 0.5f);
  glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
  glDepthMask(GL_TRUE);
  glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
  glDepthMask(GL_FALSE);
  glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
  glEnable(GL_CULL_FACE);
}

void PlanetRenderer::DrawHalo(const PlanetDrawItem& item) const {
  // Seen up close, a sphere's outline is wider than its cross-section.
  const float sine = std::min(AngularRadius(item), 0.999f);
  const float disc_radius = item.radii.x / std::sqrt(1.0f - sine * sine);

  const Program& program = halo_program_;
  program.Use();
  SetVec3(program, "body_position", item.position);
  SetVec3(program, "halo_color", glm::mix(item.color, glm::vec3(1.0f, 0.75f, 0.45f), 0.6f));
  glUniform1f(program.Uniform("disc_radius"), disc_radius);
  // A distant star keeps a glare of constant angular size, so it stands out
  // from the background however small its disc gets.
  constexpr float kCoronaRadii = 8.0f;
  constexpr float kGlareAngularRadius = 0.12f;
  const float glare_radii = kGlareAngularRadius / std::max(sine, 1.0e-6f);
  glUniform1f(program.Uniform("halo_radius"), std::max(kCoronaRadii, glare_radii));
  glUniform1f(program.Uniform("glare"), glm::smoothstep(kCoronaRadii, 3.0f * kCoronaRadii, glare_radii));
  empty_vao_.Bind();
  glBlendFunc(GL_ONE, GL_ONE);
  glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}
