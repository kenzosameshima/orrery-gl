#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include "check.h"
#include "simulation/catalog.h"

namespace {

const CatalogBody& Find(std::string_view name) {
  const int index = FindCatalogBody(name);
  Require(index >= 0, std::string(name) + " is missing");
  return Catalog()[static_cast<std::size_t>(index)];
}

void ListsEveryBodyUnderItsParent() {
  struct Family {
    std::string_view parent;
    BodyKind kind;
    std::vector<std::string_view> names;
  };
  const std::vector<Family> families = {
      {"Sun",
       BodyKind::kPlanet,
       {"Mercury", "Venus", "Earth", "Mars", "Jupiter", "Saturn", "Uranus", "Neptune"}},
      {"Sun", BodyKind::kDwarfPlanet, {"Ceres", "Pluto", "Haumea", "Makemake", "Eris", "Gonggong"}},
      {"Earth", BodyKind::kMoon, {"Moon"}},
      {"Mars", BodyKind::kMoon, {"Phobos", "Deimos"}},
      {"Jupiter", BodyKind::kMoon, {"Io", "Europa", "Ganymede", "Callisto"}},
      {"Saturn",
       BodyKind::kMoon,
       {"Mimas", "Enceladus", "Tethys", "Dione", "Rhea", "Titan", "Hyperion", "Iapetus"}},
      {"Uranus", BodyKind::kMoon, {"Miranda", "Ariel", "Umbriel", "Titania", "Oberon"}},
      {"Neptune", BodyKind::kMoon, {"Triton", "Nereid", "Proteus", "Naiad"}},
      {"Pluto", BodyKind::kMoon, {"Charon"}},
  };
  std::size_t count = 1;
  for (const Family& family : families) {
    for (const std::string_view name : family.names) {
      const CatalogBody& body = Find(name);
      const std::string label(name);
      Require(body.kind == family.kind, label + " has the wrong kind");
      Require(body.parent_index == FindCatalogBody(family.parent), label + " has the wrong parent");
      ++count;
    }
  }
  Require(Catalog().size() == count, "unexpected extra bodies");
}

void PutsSunFirstAndParentsBeforeChildren() {
  const std::vector<CatalogBody>& bodies = Catalog();
  Require(!bodies.empty() && bodies[0].name == "Sun", "the Sun must come first");
  Require(bodies[0].kind == BodyKind::kStar && bodies[0].parent_index == -1, "the Sun is a parentless star");
  for (std::size_t i = 1; i < bodies.size(); ++i) {
    const std::string label(bodies[i].name);
    Require(bodies[i].parent_index >= 0 && bodies[i].parent_index < static_cast<int>(i),
            label + " must follow its parent");
    Require(FindCatalogBody(bodies[i].name) == static_cast<int>(i), label + " is not unique");
  }
}

void LookupIsCaseSensitive() {
  Require(FindCatalogBody("earth") == -1, "lower case must not match");
  Require(FindCatalogBody("Vulcan") == -1, "unknown body must not match");
  Require(FindCatalogBody("") == -1, "empty name must not match");
}

// Masses from the JPL Horizons object pages (COMMAND 10, 199, 399, 599, 899,
// 301, 606 and 999), except Eris: Holler et al. 2021, arXiv 2009.13733.
void MassesMatchPublishedValues() {
  struct Expected {
    std::string_view name;
    double mass_kg;
  };
  const std::vector<Expected> expected = {
      {"Sun", 1.98841e30},   {"Mercury", 3.302e23},  {"Earth", 5.97219e24}, {"Jupiter", 1.89819e27},
      {"Neptune", 1.02409e26}, {"Moon", 7.349e22},   {"Titan", 1.34553e23}, {"Pluto", 1.307e22},
      {"Eris", 1.6466e22},
  };
  for (const Expected& row : expected) {
    RequireNear(Find(row.name).mass_kg / row.mass_kg, 1.0, 0.005, std::string(row.name) + " mass ratio");
  }
}

void PhysicalDataIsPlausible() {
  for (const CatalogBody& body : Catalog()) {
    const std::string label(body.name);
    Require(body.mass_kg > 0.0, label + " needs a mass");
    Require(body.polar_radius_m > 0.0 && body.polar_radius_m <= body.equatorial_radius_m,
            label + " must be a sphere or oblate");
    Require(body.rotation.degrees_per_day != 0.0, label + " must rotate");
    for (int channel = 0; channel < 3; ++channel) {
      Require(body.color[channel] >= 0.0f && body.color[channel] <= 1.0f, label + " color out of range");
    }
  }
  RequireNear(Find("Earth").equatorial_radius_m, 6378137.0, 1000.0, "Earth equatorial radius");
  RequireNear(Find("Saturn").polar_radius_m, 54364000.0, 1000.0, "Saturn polar radius");
}

}  // namespace

int main() {
  int failures = 0;
  failures += RunTest("lists every body under its parent", ListsEveryBodyUnderItsParent);
  failures += RunTest("puts the Sun first and parents before children", PutsSunFirstAndParentsBeforeChildren);
  failures += RunTest("lookup is case sensitive", LookupIsCaseSensitive);
  failures += RunTest("masses match published values", MassesMatchPublishedValues);
  failures += RunTest("physical data is plausible", PhysicalDataIsPlausible);
  return failures;
}
