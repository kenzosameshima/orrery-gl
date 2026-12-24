#include "render/star_renderer.h"

#include <string>

#include <GL/glew.h>
#include <glm/gtc/type_ptr.hpp>

#include "render/gl_state_guard.h"
#include "render/glsl_common.h"
#include "render/sky_frame.h"

namespace {

constexpr char kVertexSource[] = R"glsl(#version 330 core
uniform mat4 projection;
uniform mat3 view_to_map;
out vec3 mapDirection;
void main() {
  // One triangle covering the whole screen.
  vec2 corner = vec2(gl_VertexID == 1 ? 3.0 : -1.0, gl_VertexID == 2 ? 3.0 : -1.0);
  gl_Position = vec4(corner, 0.0, 1.0);
  // Inverting the matrix numerically would lose too much precision with near
  // and far planes this far apart.
  vec3 view_direction = vec3((corner.x + projection[2][0]) / projection[0][0],
                             (corner.y + projection[2][1]) / projection[1][1], -1.0);
  mapDirection = view_to_map * view_direction;
}
)glsl";

constexpr char kFragmentSource[] = R"glsl(
in vec3 mapDirection;
out vec4 FragColor;
uniform sampler2D sky_map;
uniform bool has_map;

vec3 ProceduralStars(vec3 direction) {
  vec3 color = vec3(0.0);
  for (int layer = 0; layer < 2; ++layer) {
    float cells = layer == 0 ? 40.0 : 110.0;
    vec3 position = direction * cells;
    ivec3 cell = ivec3(floor(position));
    vec3 random = HashCell(cell, uint(layer) + 17u);
    vec3 star = normalize(vec3(cell) + 0.25 + 0.5 * random);
    float pixel = length(fwidth(direction));
    float disc = 1.0 - smoothstep(0.5 * pixel, 1.6 * pixel, distance(direction, star));
    float magnitude = fract(random.x * 57.0 + random.y * 13.0);
    color += disc * pow(magnitude, 25.0) * mix(vec3(1.0, 0.8, 0.6), vec3(0.7, 0.85, 1.0), random.z);
  }
  return color;
}

void main() {
  vec3 direction = normalize(mapDirection);
  vec3 color = has_map ? 1.6 * SampleEquirectangular(sky_map, direction).rgb : ProceduralStars(direction);
  FragColor = vec4(LinearToSrgb(color), 1.0);
}
)glsl";

}  // namespace

StarRenderer::StarRenderer(const std::filesystem::path& texture_dir)
    : program_(kVertexSource, (std::string(kGlslFragmentCommon) + kFragmentSource).c_str()),
      sky_(Texture::Load(texture_dir / "8k_stars_milky_way.jpg", TextureEncoding::kSrgb)) {}

void StarRenderer::Draw(const FrameView& frame) {
  if (!program_.IsValid()) {
    return;
  }
  const GlStateGuard state_guard;
  glDisable(GL_DEPTH_TEST);
  glDisable(GL_BLEND);
  glDisable(GL_CULL_FACE);
  glDepthMask(GL_FALSE);

  const glm::mat3 view_to_map = glm::mat3(SimulationToSkyMap()) * glm::transpose(glm::mat3(frame.view));
  program_.Use();
  glUniformMatrix4fv(program_.Uniform("projection"), 1, GL_FALSE, glm::value_ptr(frame.projection));
  glUniformMatrix3fv(program_.Uniform("view_to_map"), 1, GL_FALSE, glm::value_ptr(view_to_map));
  glUniform1i(program_.Uniform("sky_map"), 0);
  glUniform1i(program_.Uniform("has_map"), sky_ ? 1 : 0);
  if (sky_) {
    sky_->Bind(0);
  }
  empty_vao_.Bind();
  glDrawArrays(GL_TRIANGLES, 0, 3);
}
