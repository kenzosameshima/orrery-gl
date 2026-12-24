#ifndef ORRERY_GL_INCLUDE_RENDER_SKY_FRAME_H_
#define ORRERY_GL_INCLUDE_RENDER_SKY_FRAME_H_

#include <glm/glm.hpp>

// Rotates directions from the simulation frame (+X J2000 equinox, +Y ecliptic
// north) into the frame of the Milky Way sky map.
//
// The map is equirectangular in galactic coordinates, centered on the galactic
// center, with longitude growing to the left and galactic north at the bottom.
// In the returned frame it reads like a planet map instead: +X is the image
// center, +Y points right along the image equator and +Z points to the top.
[[nodiscard]] glm::dmat3 SimulationToSkyMap();

#endif  // ORRERY_GL_INCLUDE_RENDER_SKY_FRAME_H_
