#ifndef ORRERY_GL_INCLUDE_RENDER_PLANET_RENDERER_H_
#define ORRERY_GL_INCLUDE_RENDER_PLANET_RENDERER_H_

#include <filesystem>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include <glm/glm.hpp>

#include "render/frame_view.h"
#include "render/gl_resources.h"
#include "render/shader_program.h"
#include "render/texture.h"

struct PlanetDrawItem {
  // English name; selects the texture and seeds the procedural surface.
  std::string_view name;
  glm::vec3 position;
  // Maps the body-fixed frame (+Z north pole, +X prime meridian) to world.
  glm::mat3 orientation;
  // Along the body-fixed axes.
  glm::vec3 radii;
  // sRGB base color, used where no texture is available.
  glm::vec3 color;
  bool emissive;
  // Whether the camera orbits this body or is flying to it.
  bool focused;
};

// Draws stars, planets and moons with their rings, atmospheres and halos.
//
// Shaders write sRGB-encoded colors themselves, so GL_FRAMEBUFFER_SRGB must be
// disabled, as it is by default.
class PlanetRenderer {
 public:
  explicit PlanetRenderer(const std::filesystem::path& texture_dir);

  // Draws all opaque surfaces, then the blended parts from back to front.
  void Draw(const FrameView& frame, std::span<const PlanetDrawItem> items);

 private:
  struct SphereMesh {
    VAO vao;
    VBO vbo;
    GLsizei vertex_count = 0;
  };

  struct SurfaceTexture {
    std::string_view body_name;
    std::optional<Texture> texture;
  };

  // The procedural surface of a body, computed once instead of every frame.
  struct DetailMap {
    Texture texture;
    // Empty until the map is first used.
    std::string_view body_name;
    // Of that body in the last frame, or infinite while it is focused.
    float angular_radius = 0.0f;
    // The map is usable once every row has been rendered.
    int rows_done = 0;
  };

  [[nodiscard]] static SphereMesh CreateSphereMesh(int stacks, int sectors);
  [[nodiscard]] const Texture* FindSurface(std::string_view name) const;
  [[nodiscard]] const Texture* FindDetail(std::string_view name) const;

  // Renders some more rows of the maps of the focused body and nearby ones,
  // which take over the maps of distant ones.
  void UpdateDetailMaps(std::span<const PlanetDrawItem> items);
  void RenderDetailRows(const PlanetDrawItem& item, DetailMap& map) const;
  void DrawSurface(const PlanetDrawItem& item, const glm::vec3& sun_position) const;
  void DrawRings(const PlanetDrawItem& item, const glm::vec3& sun_position) const;
  void DrawAtmosphere(const PlanetDrawItem& item, const glm::vec3& sun_position) const;
  void DrawHalo(const PlanetDrawItem& item) const;
  void DrawSphere(const PlanetDrawItem& item) const;

  Program surface_program_;
  Program detail_program_;
  Program ring_program_;
  Program atmosphere_program_;
  Program halo_program_;
  SphereMesh near_mesh_;
  SphereMesh far_mesh_;
  // Core profile needs a bound VAO even for shader-generated vertices.
  VAO empty_vao_;
  std::vector<SurfaceTexture> surfaces_;
  std::vector<DetailMap> details_;
  int detail_height_ = 0;
  std::optional<Texture> earth_night_;
  std::optional<Texture> earth_clouds_;
  std::optional<Texture> saturn_rings_;
  std::vector<const PlanetDrawItem*> blended_;
};

#endif  // ORRERY_GL_INCLUDE_RENDER_PLANET_RENDERER_H_
