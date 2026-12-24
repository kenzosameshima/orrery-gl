#include "simulation/catalog.h"

#include <cstddef>
#include <stdexcept>
#include <string>

#include "physics/physics_config.h"

namespace {

struct CatalogRow {
  std::string_view name;
  BodyKind kind;
  std::string_view parent;
  double mass_kg;
  double equatorial_radius_km;
  double polar_radius_km;
  glm::vec3 color;
  RotationModel rotation;
};

// GM is known far better than G, so masses are derived from GM (km^3/s^2) with
// the constant the rest of the program multiplies them by.
constexpr double MassFromGm(double gm) {
  return gm * 1e9 / physics_config::kGravitationalConstant;
}

// Sources, unless a comment beside the row says otherwise:
// - GM: NAIF kernel gm_de440.tpc (JPL DE440 and the satellite ephemerides).
// - Radii: NAIF kernel pck00011.tpc, from the IAU WGCCRE 2015 report (Archinal
//   et al. 2018). Triaxial bodies use the mean of their two equatorial axes.
// - Rotation: IAU WGCCRE 2015 report, as given in pck00011.tpc. RotationModel
//   has no room for the report's drift and periodic terms, so terms slower than
//   72 years are evaluated at 2025.0 (which matters for Triton, whose pole
//   circles in 688 years) and faster ones are dropped, leaving the mean pole.
//   Synchronous moons are synchronous here because the IAU model is.
// - Colors: rough visual impression of the disc, not measurements.
std::vector<CatalogRow> Rows() {
  return {
      {"Sun", BodyKind::kStar, "", MassFromGm(1.3271244e+11), 695700.0, 695700.0,
       {1.00f, 0.93f, 0.80f}, {286.13, 63.87, 84.176, 14.1844}},
      {"Mercury", BodyKind::kPlanet, "Sun", MassFromGm(22031.86855), 2440.53, 2438.26,
       {0.55f, 0.52f, 0.50f}, {281.0021, 61.4143, 329.5988, 6.1385108}},
      {"Venus", BodyKind::kPlanet, "Sun", MassFromGm(324858.592), 6051.8, 6051.8,
       {0.90f, 0.80f, 0.58f}, {272.76, 67.16, 160.2, -1.4813688}},
      {"Earth", BodyKind::kPlanet, "Sun", MassFromGm(398600.4355), 6378.137, 6356.752,
       {0.25f, 0.45f, 0.80f}, {359.8397, 89.8607, 190.147, 360.9856235}},
      {"Mars", BodyKind::kPlanet, "Sun", MassFromGm(42828.37362), 3396.19, 3376.2,
       {0.76f, 0.40f, 0.24f}, {317.654, 52.871, 176.6318, 350.8919824}},
      {"Jupiter", BodyKind::kPlanet, "Sun", MassFromGm(126686531.9), 71492.0, 66854.0,
       {0.80f, 0.68f, 0.54f}, {268.0571, 64.4969, 284.95, 870.536}},
      {"Saturn", BodyKind::kPlanet, "Sun", MassFromGm(37931206.23), 60268.0, 54364.0,
       {0.88f, 0.79f, 0.60f}, {40.58, 83.536, 38.9, 810.7939024}},
      {"Uranus", BodyKind::kPlanet, "Sun", MassFromGm(5793951.257), 25559.0, 24973.0,
       {0.62f, 0.84f, 0.88f}, {257.311, -15.175, 203.81, -501.1600928}},
      {"Neptune", BodyKind::kPlanet, "Sun", MassFromGm(6835103.145), 24764.0, 24341.0,
       {0.36f, 0.52f, 0.85f}, {299.4927, 42.9592, 249.9946, 541.1397639}},

      {"Ceres", BodyKind::kDwarfPlanet, "Sun", MassFromGm(62.62888864), 487.3, 446.0,
       {0.45f, 0.44f, 0.42f}, {291.418, 66.764, 170.65, 952.1532}},
      {"Pluto", BodyKind::kDwarfPlanet, "Sun", MassFromGm(869.6138178), 1188.3, 1188.3,
       {0.80f, 0.69f, 0.57f}, {132.993, -6.163, 302.695, 56.3625225}},
      // Pole: the ring plane of Ortiz et al. 2017 (Nature 550, 219), which
      // also gives the 1161 x 852 x 513 km axes. Period: Horizons, 3.9154 h.
      // Prime meridian undefined.
      {"Haumea", BodyKind::kDwarfPlanet, "Sun", MassFromGm(264.413), 1006.5, 513.0,
       {0.85f, 0.84f, 0.83f}, {285.1, -10.6, 0.0, 2206.6711}},
      // Mass: arXiv 2509.05880. Radius: Brown 2013. Period: Horizons,
      // 22.8266 h. No measured pole: ecliptic north is a placeholder.
      {"Makemake", BodyKind::kDwarfPlanet, "Sun", 2.69e21, 715.0, 715.0,
       {0.80f, 0.60f, 0.48f}, {270.0, 66.5607, 0.0, 378.5058}},
      // Mass and pole: Holler et al. 2021 (arXiv 2009.13733); the pole is that
      // of Dysnomia's orbit, to which Eris is tidally locked (Szakats et al.
      // 2023, arXiv 2211.07987) with a period of 15.785899 days. Radius:
      // Sicardy et al. 2011. Prime meridian undefined.
      {"Eris", BodyKind::kDwarfPlanet, "Sun", 1.6466e22, 1163.0, 1163.0,
       {0.88f, 0.88f, 0.87f}, {36.17, 44.51, 0.0, 22.805163}},
      // Mass and radius: Kiss et al. 2019 (arXiv 1903.05439). Period: Horizons,
      // 22.4 h. No measured pole: ecliptic north is a placeholder.
      {"Gonggong", BodyKind::kDwarfPlanet, "Sun", 1.75e21, 615.0, 615.0,
       {0.66f, 0.38f, 0.30f}, {270.0, 66.5607, 0.0, 385.7143}},

      {"Moon", BodyKind::kMoon, "Earth", MassFromGm(4902.800118), 1737.4, 1737.4,
       {0.62f, 0.61f, 0.59f}, {269.9957, 66.5424, 38.3253, 13.1763579}},
      {"Phobos", BodyKind::kMoon, "Mars", MassFromGm(0.0007087546067), 12.2, 9.1,
       {0.46f, 0.41f, 0.37f}, {317.6436, 52.8709, 34.3926, 1128.8449334}},
      {"Deimos", BodyKind::kMoon, "Mars", MassFromGm(9.615569648e-05), 6.9, 5.1,
       {0.56f, 0.50f, 0.44f}, {316.6308, 53.495, 79.3993, 285.161889}},
      {"Io", BodyKind::kMoon, "Jupiter", MassFromGm(5959.915466), 1824.4, 1815.7,
       {0.89f, 0.80f, 0.42f}, {268.0478, 64.5007, 200.39, 203.4889538}},
      {"Europa", BodyKind::kMoon, "Jupiter", MassFromGm(3202.7121), 1561.45, 1559.5,
       {0.82f, 0.77f, 0.68f}, {268.0584, 64.482, 35.9768, 101.3747304}},
      {"Ganymede", BodyKind::kMoon, "Jupiter", MassFromGm(9887.832753), 2631.2, 2631.2,
       {0.60f, 0.55f, 0.48f}, {268.074, 64.3696, 43.7233, 50.3176576}},
      {"Callisto", BodyKind::kMoon, "Jupiter", MassFromGm(7179.283403), 2410.3, 2410.3,
       {0.42f, 0.38f, 0.33f}, {268.1857, 64.7558, 259.999, 21.5710706}},
      {"Mimas", BodyKind::kMoon, "Saturn", MassFromGm(2.503488768), 202.25, 190.6,
       {0.72f, 0.72f, 0.71f}, {40.651, 83.519, 333.46, 381.994555}},
      {"Enceladus", BodyKind::kMoon, "Saturn", MassFromGm(7.210366689), 254.0, 248.3,
       {0.95f, 0.96f, 0.98f}, {40.651, 83.519, 6.32, 262.7318996}},
      {"Tethys", BodyKind::kMoon, "Saturn", MassFromGm(41.21352885), 533.35, 526.3,
       {0.84f, 0.83f, 0.81f}, {40.651, 83.519, 8.95, 190.6979085}},
      {"Dione", BodyKind::kMoon, "Saturn", MassFromGm(73.11607172), 562.35, 559.6,
       {0.78f, 0.77f, 0.75f}, {40.651, 83.519, 357.6, 131.5349316}},
      {"Rhea", BodyKind::kMoon, "Saturn", MassFromGm(153.9417519), 764.05, 762.4,
       {0.74f, 0.72f, 0.69f}, {40.371, 83.549, 235.16, 79.6900478}},
      {"Titan", BodyKind::kMoon, "Saturn", MassFromGm(8978.137096), 2574.965, 2574.47,
       {0.87f, 0.66f, 0.30f}, {39.4827, 83.4279, 186.5855, 22.5769768}},
      // Hyperion tumbles chaotically, so no pole or period exists. Ecliptic
      // north and the orbital period are placeholders.
      {"Hyperion", BodyKind::kMoon, "Saturn", MassFromGm(0.3704913748), 156.55, 102.7,
       {0.64f, 0.54f, 0.44f}, {270.0, 66.5607, 0.0, 16.919857}},
      {"Iapetus", BodyKind::kMoon, "Saturn", MassFromGm(120.515106), 745.7, 712.1,
       {0.58f, 0.52f, 0.45f}, {317.1728, 74.7443, 355.2, 4.5379572}},
      {"Miranda", BodyKind::kMoon, "Uranus", MassFromGm(4.319516899), 237.3, 232.9,
       {0.66f, 0.66f, 0.66f}, {257.43, -15.08, 30.7, -254.6906892}},
      {"Ariel", BodyKind::kMoon, "Uranus", MassFromGm(83.46344432), 579.5, 577.7,
       {0.72f, 0.70f, 0.68f}, {257.1593, -14.9995, 156.1518, -142.8356688}},
      {"Umbriel", BodyKind::kMoon, "Uranus", MassFromGm(85.09338094), 584.7, 584.7,
       {0.45f, 0.45f, 0.46f}, {257.2276, -15.0468, 107.9986, -86.868893}},
      {"Titania", BodyKind::kMoon, "Uranus", MassFromGm(226.9437004), 788.9, 788.9,
       {0.64f, 0.60f, 0.57f}, {257.2514, -14.8794, 77.7115, -41.3514339}},
      {"Oberon", BodyKind::kMoon, "Uranus", MassFromGm(205.3234303), 761.4, 761.4,
       {0.58f, 0.53f, 0.50f}, {257.43, -15.1, 6.77, -26.7394932}},
      {"Triton", BodyKind::kMoon, "Neptune", MassFromGm(1428.495463), 1352.6, 1352.6,
       {0.84f, 0.76f, 0.72f}, {303.9564, 20.6083, 297.0155, -61.2575883}},
      // Mass never measured: assumes 1.5 g/cm^3. Period: 11.594 h, Kiss et al.
      // 2016 (arXiv 1601.02395). No measured pole: ecliptic north is a
      // placeholder.
      {"Nereid", BodyKind::kMoon, "Neptune", 3.09e19, 170.0, 170.0,
       {0.52f, 0.52f, 0.52f}, {270.0, 66.5607, 0.0, 745.2130}},
      {"Proteus", BodyKind::kMoon, "Neptune", MassFromGm(2.583422379), 213.0, 201.0,
       {0.40f, 0.39f, 0.38f}, {299.4027, 42.4092, 93.3966, 320.765411}},
      // IAU pole. The IAU spin rate predates the orbit's recovery and drifts
      // 130 degrees from it by 2025, so the prime meridian follows the
      // NEP098 mean longitude used in ephemeris.cc to stay synchronous.
      {"Naiad", BodyKind::kMoon, "Neptune", MassFromGm(0.008530281247), 29.0, 29.0,
       {0.40f, 0.40f, 0.40f}, {299.4927, 42.8592, 308.2054, 1222.858415}},
      {"Charon", BodyKind::kMoon, "Pluto", MassFromGm(105.8799889), 606.0, 606.0,
       {0.58f, 0.55f, 0.52f}, {132.993, -6.163, 122.695, 56.3625225}},
  };
}

int FindByName(const std::vector<CatalogBody>& bodies, std::string_view name) {
  for (std::size_t i = 0; i < bodies.size(); ++i) {
    if (bodies[i].name == name) {
      return static_cast<int>(i);
    }
  }
  return -1;
}

std::vector<CatalogBody> BuildCatalog() {
  constexpr double kMetersPerKm = 1000.0;
  std::vector<CatalogBody> bodies;
  for (const CatalogRow& row : Rows()) {
    const int parent = FindByName(bodies, row.parent);
    if (parent < 0 && !row.parent.empty()) {
      throw std::logic_error(std::string(row.name) + " is listed before its parent");
    }
    bodies.push_back({row.name, row.kind, parent, row.mass_kg, row.equatorial_radius_km * kMetersPerKm,
                      row.polar_radius_km * kMetersPerKm, row.color, row.rotation});
  }
  return bodies;
}

}  // namespace

const std::vector<CatalogBody>& Catalog() {
  static const std::vector<CatalogBody> bodies = BuildCatalog();
  return bodies;
}

int FindCatalogBody(std::string_view name) {
  return FindByName(Catalog(), name);
}
