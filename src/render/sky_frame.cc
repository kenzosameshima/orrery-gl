#include "render/sky_frame.h"

#include <cmath>

#include <glm/gtc/constants.hpp>

glm::dmat3 SimulationToSkyMap() {
  // glm matrices are written column by column, hence the transposes below.
  const glm::dmat3 simulation_to_ecliptic = glm::transpose(glm::dmat3(1.0, 0.0, 0.0,   //
                                                                      0.0, 0.0, -1.0,  //
                                                                      0.0, 1.0, 0.0));

  constexpr double kObliquityDegrees = 23.4392911;
  const double cosine = std::cos(glm::radians(kObliquityDegrees));
  const double sine = std::sin(glm::radians(kObliquityDegrees));
  const glm::dmat3 ecliptic_to_equatorial = glm::transpose(glm::dmat3(1.0, 0.0, 0.0,       //
                                                                      0.0, cosine, -sine,  //
                                                                      0.0, sine, cosine));

  // J2000 equatorial to galactic, from the Hipparcos catalogue (ESA SP-1200,
  // volume 1, section 1.5.3).
  const glm::dmat3 equatorial_to_galactic =
      glm::transpose(glm::dmat3(-0.0548755604, -0.8734370902, -0.4838350155,  //
                                0.4941094279, -0.4448296300, 0.7469822445,    //
                                -0.8676661490, -0.1980763734, 0.4559837762));

  // Half a turn about +X undoes both the leftward longitude and the
  // upside-down latitude.
  const glm::dmat3 galactic_to_map(1.0, 0.0, 0.0,   //
                                   0.0, -1.0, 0.0,  //
                                   0.0, 0.0, -1.0);

  return galactic_to_map * equatorial_to_galactic * ecliptic_to_equatorial * simulation_to_ecliptic;
}
