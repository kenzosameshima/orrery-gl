#include <array>
#include <span>
#include <string>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "check.h"
#include "simulation/catalog.h"
#include "view/format.h"
#include "view/orbit_camera.h"
#include "view/screen_layout.h"

namespace {

const std::array<glm::dvec3, 2> kTwoBodies = {glm::dvec3(0.0),
                                              glm::dvec3(1.0e12, 0.0, 0.0)};

void TestCameraFollowsItsBody() {
  OrbitCamera camera(0, 1.0e6, 1.0e7);
  camera.Update(kTwoBodies, 0.0);
  RequireNear(glm::length(camera.Position()), 1.0e7, 1.0, "distance");
}

void TestCameraFliesToANewBody() {
  OrbitCamera camera(0, 1.0e6, 1.0e7);
  camera.Update(kTwoBodies, 0.0);
  const glm::dvec3 start = camera.Position();
  camera.FocusOn(1, 1.0e6);
  camera.Update(kTwoBodies, 0.0);
  RequireNear(glm::distance(camera.Position(), start), 0.0, 1.0,
              "flight starts where the camera was");
  camera.Update(kTwoBodies, 1.0);
  Require(glm::distance(camera.Position(), kTwoBodies[0]) > 1.0e11 &&
              glm::distance(camera.Position(), kTwoBodies[1]) > 1.0e11,
          "midway the camera should have pulled back from both bodies");
  camera.Update(kTwoBodies, 10.0);
  RequireNear(glm::distance(camera.Position(), kTwoBodies[1]), 5.0e6, 1.0,
              "flight ends framing the new body");
}

void TestCameraChangesCourseWithoutJumping() {
  const std::array<glm::dvec3, 3> bodies = {
      glm::dvec3(0.0), glm::dvec3(1.0e12, 0.0, 0.0),
      glm::dvec3(0.0, 0.0, 1.0e12)};
  OrbitCamera camera(0, 1.0e6, 1.0e7);
  camera.Update(bodies, 0.0);
  camera.FocusOn(1, 1.0e6);
  camera.Update(bodies, 1.0);
  const glm::dvec3 midway = camera.Position();
  camera.FocusOn(2, 1.0e6);
  camera.Update(bodies, 0.0);
  RequireNear(glm::distance(camera.Position(), midway), 0.0, 1.0,
              "the new flight starts where the camera was");
  camera.Update(bodies, 10.0);
  RequireNear(glm::distance(camera.Position(), bodies[2]), 5.0e6, 1.0,
              "flight ends framing the last body chosen");
}

// Runs a flight at 60 fps and requires its target to be on screen for the last
// half second.
void RequireTargetInViewOnArrival(OrbitCamera& camera,
                                  std::span<const glm::dvec3> positions_m,
                                  double radius_m,
                                  const std::string& flight) {
  const auto target = static_cast<size_t>(camera.FocusedBody());
  const glm::vec2 viewport(1280.0f, 720.0f);
  const glm::mat4 projection = glm::perspective(
      glm::radians(45.0f), viewport.x / viewport.y, 0.1f, 100.0f);
  for (int frame = 1; frame <= 120; ++frame) {
    camera.Update(positions_m, 1.0 / 60.0);
    const std::array<Sphere, 1> sphere = {
        {{positions_m[target] - camera.Position(), radius_m}}};
    const ScreenBody body =
        ProjectBodies(sphere, camera.View(), projection, viewport)[0];
    Require(frame < 90 || body.visible,
            flight + ": target off screen at frame " + std::to_string(frame));
  }
}

void TestFlightTargetIsInViewBeforeArrival() {
  // Sun, Pluto, Io and Europa, spread across the screen.
  const std::array<glm::dvec3, 4> bodies = {
      glm::dvec3(0.0), glm::dvec3(5.9e12, 0.0, 0.0),
      glm::dvec3(-7.8e11, 0.0, 0.0), glm::dvec3(-7.8e11 + 1.09e9, 0.0, 0.0)};
  OrbitCamera from_sun(0, 6.957e8, 3.5e9);
  from_sun.FocusOn(1, 1.1883e6);
  RequireTargetInViewOnArrival(from_sun, bodies, 1.1883e6, "Sun to Pluto");

  OrbitCamera from_io(2, 1.8216e6, 9.1e6);
  from_io.FocusOn(3, 1.5608e6);
  RequireTargetInViewOnArrival(from_io, bodies, 1.5608e6, "Io to Europa");

  OrbitCamera interrupted(0, 6.957e8, 3.5e9);
  interrupted.FocusOn(1, 1.1883e6);
  interrupted.Update(bodies, 0.5);
  interrupted.FocusOn(3, 1.5608e6);
  RequireTargetInViewOnArrival(interrupted, bodies, 1.5608e6, "interrupted");
}

void TestCameraNeverEntersItsBody() {
  OrbitCamera camera(0, 1.0e6, 1.0e7);
  camera.Zoom(1000.0);
  camera.Update(kTwoBodies, 0.0);
  Require(glm::length(camera.Position()) > 1.0e6, "camera is above ground");
}

std::vector<ScreenBody> Project(const std::vector<Sphere>& spheres) {
  // Looking along -Z with a 90 degree field of view in a square viewport.
  return ProjectBodies(
      spheres, glm::mat4(1.0f),
      glm::perspective(glm::radians(90.0f), 1.0f, 0.1f, 100.0f),
      glm::vec2(200.0f));
}

void TestProjectsToPixels() {
  const std::vector<ScreenBody> bodies =
      Project({{glm::dvec3(5.0, 5.0, -10.0), 1.0},
               {glm::dvec3(0.0, 0.0, 10.0), 1.0}});
  RequireNear(bodies[0].center.x, 150.0, 1e-3, "x grows rightwards");
  RequireNear(bodies[0].center.y, 50.0, 1e-3, "y grows downwards");
  RequireNear(bodies[0].radius_pixels, 10.0, 1e-3, "radius");
  Require(bodies[0].visible, "body in front is visible");
  Require(!bodies[1].visible, "body behind the camera is not");
}

void TestBodyBehindAnotherIsHidden() {
  const std::vector<ScreenBody> bodies =
      Project({{glm::dvec3(0.0, 0.0, -10.0), 2.0},
               {glm::dvec3(0.5, 0.0, -20.0), 0.5}});
  Require(bodies[0].visible, "front body is visible");
  Require(!bodies[1].visible, "occluded body is hidden");
}

void TestPlanetBehindASmallMoonIsVisible() {
  const std::vector<ScreenBody> bodies =
      Project({{glm::dvec3(0.0, 0.0, -10.0), 0.5},
               {glm::dvec3(0.0, 0.0, -100.0), 10.0}});
  Require(bodies[1].visible, "a planet that shows around a moon is visible");
}

void TestPickPrefersTheNearestDisc() {
  const std::vector<ScreenBody> bodies = {
      {glm::vec2(100.0f), 50.0f, 20.0, true},
      {glm::vec2(110.0f, 100.0f), 5.0f, 10.0, true},
      {glm::vec2(300.0f), 1.0f, 30.0, true},
      {glm::vec2(400.0f), 50.0f, 1.0, false}};
  Require(PickBody(bodies, glm::vec2(110.0f, 100.0f)) == 1,
          "a moon in front of its planet is picked");
  Require(PickBody(bodies, glm::vec2(70.0f, 100.0f)) == 0, "planet disc");
  Require(PickBody(bodies, glm::vec2(305.0f, 300.0f)) == 2,
          "a dot can be clicked slightly off");
  Require(!PickBody(bodies, glm::vec2(400.0f)), "hidden bodies are ignored");
  Require(!PickBody(bodies, glm::vec2(0.0f, 300.0f)), "empty space");
}

void TestMoonsTooCloseToTheirPlanetAreHidden() {
  const auto earth = static_cast<size_t>(FindCatalogBody("Earth"));
  const auto moon = static_cast<size_t>(FindCatalogBody("Moon"));
  const auto mars = static_cast<size_t>(FindCatalogBody("Mars"));
  std::vector<ScreenBody> bodies(Catalog().size());
  bodies[earth] = {glm::vec2(100.0f), 0.1f, 20.0, true};
  bodies[moon] = {glm::vec2(101.0f, 100.0f), 0.1f, 10.0, true};
  bodies[mars] = {glm::vec2(110.0f, 100.0f), 0.1f, 20.0, true};
  const auto visible = [&](size_t index, int focused_body) {
    std::vector<ScreenBody> copy = bodies;
    HideCrowdedMoons(copy, focused_body);
    return copy[index].visible;
  };
  Require(!visible(moon, 0), "a dot on top of its planet is hidden");
  Require(visible(moon, static_cast<int>(moon)), "unless it is focused");
  Require(visible(earth, 0) && visible(mars, 0), "planets are never hidden");
  bodies[moon].center.x = 130.0f;
  Require(visible(moon, 0), "a moon clear of its planet stays");
  bodies[moon] = {glm::vec2(101.0f, 100.0f), 8.0f, 10.0, true};
  Require(visible(moon, 0), "a moon drawn as a disc stays");
}

void TestLabelsDoNotOverlap() {
  const std::vector<ScreenBody> bodies = {
      {glm::vec2(100.0f), 1.0f, 1.0, true},
      {glm::vec2(104.0f, 100.0f), 1.0f, 1.0, true},
      {glm::vec2(100.0f, 200.0f), 1.0f, 1.0, true}};
  const glm::vec2 size(40.0f, 12.0f);
  const std::vector<LabelRequest> requests = {{1, size}, {0, size}, {2, size}};
  const std::vector<Label> labels =
      PlaceLabels(requests, bodies, glm::vec2(800.0f, 600.0f), {});
  Require(labels.size() == 2, "the crowded label is dropped");
  Require(labels[0].body_index == 1 && labels[1].body_index == 2,
          "earlier requests win");
}

void TestLabelsAvoidObstacles() {
  std::vector<ScreenBody> bodies(2);
  bodies[0].center = glm::vec2(100.0f, 100.0f);
  bodies[1].center = glm::vec2(400.0f, 100.0f);
  bodies[0].visible = bodies[1].visible = true;
  const glm::vec2 size(40.0f, 10.0f);
  const std::vector<LabelRequest> requests = {{0, size}, {1, size}};
  // Covers the end of the first label but not its body.
  const std::vector<ScreenBox> panels = {
      {glm::vec2(130.0f, 0.0f), glm::vec2(300.0f, 300.0f)}};
  const std::vector<Label> labels =
      PlaceLabels(requests, bodies, glm::vec2(800.0f, 600.0f), panels);
  Require(labels.size() == 1 && labels[0].body_index == 1,
          "only the label clear of the panel is placed");
}

void TestLabelsStayInsideTheViewport() {
  const glm::vec2 viewport(800.0f, 600.0f);
  const glm::vec2 size(40.0f, 12.0f);
  const std::vector<ScreenBody> bodies = {
      {glm::vec2(790.0f, 300.0f), 2.0f, 1.0, true},
      {glm::vec2(400.0f, 2.0f), 2.0f, 1.0, true},
      {glm::vec2(2.0f, 599.0f), 2.0f, 1.0, true}};
  const std::vector<LabelRequest> requests = {{0, size}, {1, size}, {2, size}};
  const std::vector<Label> labels =
      PlaceLabels(requests, bodies, viewport, {});
  Require(labels.size() == 3, "every label is placed");
  for (const Label& label : labels) {
    Require(glm::all(glm::greaterThanEqual(label.top_left, glm::vec2(0.0f))) &&
                glm::all(glm::lessThanEqual(label.top_left + size, viewport)),
            "the label is whole");
  }
  Require(labels[0].top_left.x + size.x < 788.0f,
          "a label at the right edge moves to the left of its body");
}

void TestDatesRoundTrip() {
  Require(FormatUtc(1767225600.0) == "2026-01-01 00:00:00", "format");
  Require(FormatUtc(-1.0) == "1969-12-31 23:59:59", "before 1970");
  RequireNear(ParseUtc("2026-01-01").value_or(0.0), 1767225600.0, 0.0, "date");
  RequireNear(ParseUtc("2000-01-01 12:00").value_or(0.0), 946728000.0, 0.0,
              "date and time");
  RequireNear(ParseUtc("1969-12-31 23:59:59").value_or(0.0), -1.0, 0.0,
              "seconds");
  for (const char* invalid : {"", "2026", "2026-02-30", "2026-01-01 25:00",
                              "2026-01-01x", "2026-01-01 10:00:00 "}) {
    Require(!ParseUtc(invalid), std::string("should reject: ") + invalid);
  }
}

void TestQuantitiesAreReadable() {
  Require(FormatDistance(3.844e8) == "384400 km", "Moon distance");
  Require(FormatDistance(1.495978707e11) == "1.000 AU", "Earth distance");
  Require(FormatDuration(27.32 * 86400.0) == "27.3 days", "Moon period");
  Require(FormatDuration(499.0) == "8.3 min", "light from the Sun");
  Require(FormatRate(1.0) == "Real time", "real time");
  Require(FormatRate(86400.0) == "1 day/s", "one day");
  Require(FormatRate(-30.0 * 86400.0) == "-30 days/s", "reverse");
}

}  // namespace

int main() {
  int failures = 0;
  failures += RunTest("camera follows its body", TestCameraFollowsItsBody);
  failures += RunTest("camera flies to a new body", TestCameraFliesToANewBody);
  failures += RunTest("camera changes course without jumping",
                      TestCameraChangesCourseWithoutJumping);
  failures += RunTest("flight target is in view before arrival",
                      TestFlightTargetIsInViewBeforeArrival);
  failures += RunTest("camera never enters its body",
                      TestCameraNeverEntersItsBody);
  failures += RunTest("projects to pixels", TestProjectsToPixels);
  failures += RunTest("body behind another is hidden",
                      TestBodyBehindAnotherIsHidden);
  failures += RunTest("a planet behind a small moon is visible",
                      TestPlanetBehindASmallMoonIsVisible);
  failures += RunTest("pick prefers the nearest disc",
                      TestPickPrefersTheNearestDisc);
  failures += RunTest("moons too close to their planet are hidden",
                      TestMoonsTooCloseToTheirPlanetAreHidden);
  failures += RunTest("labels do not overlap", TestLabelsDoNotOverlap);
  failures += RunTest("labels avoid obstacles", TestLabelsAvoidObstacles);
  failures += RunTest("labels stay inside the viewport",
                      TestLabelsStayInsideTheViewport);
  failures += RunTest("dates round trip", TestDatesRoundTrip);
  failures += RunTest("quantities are readable", TestQuantitiesAreReadable);
  return failures == 0 ? 0 : 1;
}
