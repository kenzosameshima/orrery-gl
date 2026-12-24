# Textures

All files come from [Solar System Scope](https://www.solarsystemscope.com/textures/) (INOVE), are
licensed under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) and are stored unmodified.
The source page states that they are based on NASA elevation and imagery data. Each one was
downloaded from `https://www.solarsystemscope.com/textures/download/<file>`.

| File | Used for |
| --- | --- |
| `2k_sun.jpg` | Sun |
| `2k_mercury.jpg` | Mercury |
| `2k_venus_atmosphere.jpg` | Venus, cloud tops |
| `2k_earth_daymap.jpg` | Earth, day side |
| `2k_earth_nightmap.jpg` | Earth, city lights |
| `2k_earth_clouds.jpg` | Earth, cloud coverage |
| `2k_moon.jpg` | Moon |
| `2k_mars.jpg` | Mars |
| `2k_jupiter.jpg` | Jupiter |
| `2k_saturn.jpg` | Saturn |
| `2k_saturn_ring_alpha.png` | Saturn's rings, radial profile with opacity |
| `2k_uranus.jpg` | Uranus |
| `2k_neptune.jpg` | Neptune |
| `8k_stars_milky_way.jpg` | Sky background |

Planet maps are equirectangular, with north at the top and longitude 0 at the center column.

The sky map is equirectangular in galactic coordinates, centered on the galactic center, with
longitude growing to the left and galactic **south** at the top. The page does not document this; it
was established from the positions of bright stars, which `tests/sky_frame_tests.cc` checks.

The ring profile runs from 69,290 km to 141,030 km from Saturn's center, fitted to the known radii of
the B ring edge, the Encke and Keeler gaps and the F ring.
