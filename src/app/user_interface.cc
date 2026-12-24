#include "app/user_interface.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>

#include <backends/imgui_impl_glfw.h>
#include <backends/imgui_impl_opengl3.h>
#include <imgui.h>

#include "simulation/catalog.h"
#include "simulation/ephemeris.h"
#include "view/format.h"

namespace {

constexpr float kDegreesPerPixel = 0.25f;
constexpr float kClickSlackPixels = 4.0f;
constexpr float kMargin = 12.0f;
constexpr double kSpeedOfLightMps = 299792458.0;

// Dates outside this range are drawn, but the moon models drift.
constexpr double kAccurateFromUnix = 946684800.0;  // 2000-01-01
constexpr double kAccurateUntilUnix = 2524608000.0;  // 2050-01-01
constexpr double kEarliestUnix = -5364662400.0;  // 1800-01-01
constexpr double kLatestUnix = 7258118400.0;  // 2200-01-01

constexpr std::array<double, 8> kRates = {
    1.0, 60.0, 3600.0, 86400.0, 604800.0, 2592000.0, 8640000.0, 31557600.0};

const CatalogBody& BodyAt(int index) {
  return Catalog()[static_cast<size_t>(index)];
}

const char* KindName(BodyKind kind) {
  switch (kind) {
    case BodyKind::kStar:
      return "Star";
    case BodyKind::kPlanet:
      return "Planet";
    case BodyKind::kDwarfPlanet:
      return "Dwarf planet";
    case BodyKind::kMoon:
      return "Moon";
  }
  return "";
}

bool ContainsIgnoringCase(std::string_view text, std::string_view query) {
  return std::ranges::search(text, query, [](char a, char b) {
           return std::tolower(static_cast<unsigned char>(a)) ==
                  std::tolower(static_cast<unsigned char>(b));
         }).begin() != text.end() ||
         query.empty();
}

// Moves the rate one notch, going through real time into reverse.
double StepRate(double rate, int direction) {
  const double sign = rate < 0.0 ? -1.0 : 1.0;
  const auto current =
      std::ranges::lower_bound(kRates, std::abs(rate)) - kRates.begin();
  const auto next = current + (sign > 0.0 ? direction : -direction);
  if (next < 0) {
    return -sign;
  }
  const auto last = std::ssize(kRates) - 1;
  return sign * kRates[static_cast<size_t>(std::min(next, last))];
}

void Row(const char* label, const std::string& value) {
  ImGui::TableNextRow();
  ImGui::TableNextColumn();
  ImGui::TextDisabled("%s", label);
  ImGui::TableNextColumn();
  ImGui::TextUnformatted(value.c_str());
}

std::string Scientific(double value, const char* unit) {
  std::array<char, 48> buffer{};
  std::snprintf(buffer.data(), buffer.size(), "%.3g %s", value, unit);
  return buffer.data();
}

constexpr ImGuiWindowFlags kPanelFlags =
    ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
    ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoTitleBar |
    ImGuiWindowFlags_NoSavedSettings;

}  // namespace

void Focus(OrbitCamera& camera, int body_index) {
  camera.FocusOn(body_index, BodyAt(body_index).equatorial_radius_m);
}

UserInterface::UserInterface(GLFWwindow* window,
                             const std::filesystem::path& font_path)
    : window_(window) {
  IMGUI_CHECKVERSION();
  ImGui::CreateContext();
  ImGuiIO& io = ImGui::GetIO();
  io.IniFilename = nullptr;

  float scale = 1.0f;
  glfwGetWindowContentScale(window, &scale, nullptr);
  if (std::filesystem::exists(font_path)) {
    io.Fonts->AddFontFromFileTTF(font_path.string().c_str(),
                                 std::floor(16.0f * scale));
    // Loaded at its own size, as enlarging the text font blurs it.
    title_font_ = io.Fonts->AddFontFromFileTTF(font_path.string().c_str(),
                                               std::floor(22.0f * scale));
  }
  ImGui::StyleColorsDark();
  ImGuiStyle& style = ImGui::GetStyle();
  style.WindowRounding = 6.0f;
  style.FrameRounding = 4.0f;
  style.WindowBorderSize = 0.0f;
  style.Colors[ImGuiCol_WindowBg] = ImVec4(0.04f, 0.05f, 0.08f, 0.94f);
  style.ScaleAllSizes(scale);

  ImGui_ImplGlfw_InitForOpenGL(window, true);
  ImGui_ImplOpenGL3_Init("#version 330 core");
}

UserInterface::~UserInterface() {
  ImGui_ImplOpenGL3_Shutdown();
  ImGui_ImplGlfw_Shutdown();
  ImGui::DestroyContext();
}

const DisplayOptions& UserInterface::Display() const {
  return display_;
}

void UserInterface::BeginFrame(OrbitCamera& camera, SimClock& clock) {
  ImGui_ImplOpenGL3_NewFrame();
  ImGui_ImplGlfw_NewFrame();
  ImGui::NewFrame();

  const ImGuiIO& io = ImGui::GetIO();
  if (!io.WantCaptureMouse) {
    if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
      drag_distance_ = 0.0f;
    }
    if (ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
      drag_distance_ += std::abs(io.MouseDelta.x) + std::abs(io.MouseDelta.y);
      if (drag_distance_ > kClickSlackPixels) {
        camera.Rotate(io.MouseDelta.x * kDegreesPerPixel,
                      -io.MouseDelta.y * kDegreesPerPixel);
      }
    }
    if (io.MouseWheel != 0.0f) {
      camera.Zoom(static_cast<double>(io.MouseWheel));
    }
  }
  if (!io.WantTextInput) {
    if (ImGui::IsKeyPressed(ImGuiKey_Space, false)) {
      clock.SetPaused(!clock.Paused());
    }
    if (ImGui::IsKeyPressed(ImGuiKey_Period)) {
      clock.SetRate(StepRate(clock.Rate(), 1));
    }
    if (ImGui::IsKeyPressed(ImGuiKey_Comma)) {
      clock.SetRate(StepRate(clock.Rate(), -1));
    }
    if (ImGui::IsKeyPressed(ImGuiKey_N, false)) {
      clock.SetUnixSeconds(CurrentUnixSeconds());
      clock.SetRate(1.0);
    }
    if (ImGui::IsKeyPressed(ImGuiKey_O, false)) {
      display_.orbits = !display_.orbits;
    }
    if (ImGui::IsKeyPressed(ImGuiKey_L, false)) {
      display_.labels = !display_.labels;
    }
    if (ImGui::IsKeyPressed(ImGuiKey_H, false)) {
      visible_ = !visible_;
    }
    if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
      glfwSetWindowShouldClose(window_, GLFW_TRUE);
    }
  }

  const double instant =
      std::clamp(clock.UnixSeconds(), kEarliestUnix, kLatestUnix);
  if (instant != clock.UnixSeconds()) {
    clock.SetUnixSeconds(instant);
    clock.SetPaused(true);
  }
}

void UserInterface::Draw(const Scene& scene,
                         const std::vector<glm::dvec3>& positions_m,
                         OrbitCamera& camera,
                         SimClock& clock) {
  const ImGuiIO& io = ImGui::GetIO();
  if (!io.WantCaptureMouse) {
    // Bodies are laid out in framebuffer pixels, the mouse in window units.
    const glm::vec2 cursor(io.MousePos.x * io.DisplayFramebufferScale.x,
                           io.MousePos.y * io.DisplayFramebufferScale.y);
    const std::optional<int> hovered = PickBody(scene.screen_bodies, cursor);
    if (hovered) {
      ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
      if (ImGui::IsMouseReleased(ImGuiMouseButton_Left) &&
          drag_distance_ <= kClickSlackPixels &&
          *hovered != camera.FocusedBody()) {
        Focus(camera, *hovered);
      }
    }
  }

  panels_.clear();
  if (visible_) {
    DrawBodyList(camera);
    DrawBodyDetails(positions_m, camera.FocusedBody());
    DrawTimeBar(clock);
  }
  // Placed last to avoid the panels, though painted behind them.
  DrawLabels(scene, camera.FocusedBody());
  ImGui::Render();
  ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}

void UserInterface::DrawLabels(const Scene& scene, int focused_body) const {
  const std::vector<CatalogBody>& catalog = Catalog();
  const ImVec2 scale = ImGui::GetIO().DisplayFramebufferScale;
  const ImVec2 display_size = ImGui::GetIO().DisplaySize;

  // Focused body first, then by importance; ties keep catalog order.
  std::vector<int> order;
  for (int i = 0; i < std::ssize(catalog); ++i) {
    order.push_back(i);
  }
  std::ranges::stable_sort(order, {}, [&](int index) {
    return index == focused_body ? -1 : static_cast<int>(BodyAt(index).kind);
  });

  constexpr float kMinimumMoonSeparationPixels = 24.0f;
  constexpr float kMarkerPixels = 3.0f;
  ImDrawList* draw_list = ImGui::GetBackgroundDrawList();
  std::vector<LabelRequest> requests;
  for (const int index : order) {
    const CatalogBody& body = BodyAt(index);
    if (body.kind == BodyKind::kMoon && index != focused_body) {
      const glm::vec2 offset =
          scene.screen_bodies[static_cast<size_t>(index)].center -
          scene.screen_bodies[static_cast<size_t>(body.parent_index)].center;
      if (glm::length(offset) < kMinimumMoonSeparationPixels) {
        continue;
      }
    }
    const ScreenBody& on_screen =
        scene.screen_bodies[static_cast<size_t>(index)];
    if (on_screen.visible && on_screen.radius_pixels < kMarkerPixels) {
      const ImVec2 center(on_screen.center.x / scale.x,
                          on_screen.center.y / scale.y);
      draw_list->AddCircleFilled(
          center, body.kind == BodyKind::kMoon ? 2.0f : kMarkerPixels,
          ImGui::ColorConvertFloat4ToU32(
              ImVec4(body.color.r, body.color.g, body.color.b, 1.0f)));
    }
    if (!display_.labels) {
      continue;
    }
    const ImVec2 size = ImGui::CalcTextSize(
        body.name.data(), body.name.data() + body.name.size());
    requests.push_back({index, glm::vec2(size.x * scale.x, size.y * scale.y)});
  }

  for (const Label& label :
       PlaceLabels(requests, scene.screen_bodies,
                   glm::vec2(display_size.x * scale.x, display_size.y * scale.y),
                   panels_)) {
    const CatalogBody& body = BodyAt(label.body_index);
    const ImVec2 position(label.top_left.x / scale.x,
                          label.top_left.y / scale.y);
    const char* begin = body.name.data();
    const char* end = begin + body.name.size();
    draw_list->AddText(ImVec2(position.x + 1.0f, position.y + 1.0f),
                       IM_COL32(0, 0, 0, 200), begin, end);
    draw_list->AddText(position,
                       label.body_index == focused_body
                           ? IM_COL32(255, 255, 255, 255)
                           : IM_COL32(200, 210, 225, 200),
                       begin, end);
  }
}

void UserInterface::DrawBodyList(OrbitCamera& camera) {
  const float font_size = ImGui::GetFontSize();
  ImGui::SetNextWindowPos(ImVec2(kMargin, kMargin));
  ImGui::SetNextWindowSize(
      ImVec2(font_size * 13.0f,
             std::min(font_size * 34.0f, ImGui::GetIO().DisplaySize.y -
                                             font_size * 7.0f)));
  ImGui::Begin("Bodies", nullptr, kPanelFlags);
  ImGui::SetNextItemWidth(-1.0f);
  const bool submitted = ImGui::InputTextWithHint(
      "##search", "Search...", search_.data(), search_.size(),
      ImGuiInputTextFlags_EnterReturnsTrue);
  const std::string_view query = search_.data();

  ImGui::BeginChild("list");
  std::optional<int> chosen;
  std::optional<int> first_match;
  const std::vector<CatalogBody>& catalog = Catalog();
  const auto item = [&](int index, float indent) {
    const CatalogBody& body = BodyAt(index);
    if (!ContainsIgnoringCase(body.name, query)) {
      return;
    }
    if (!first_match) {
      first_match = index;
    }
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + indent);
    if (ImGui::Selectable(std::string(body.name).c_str(),
                          index == camera.FocusedBody())) {
      chosen = index;
    }
  };
  item(0, 0.0f);
  for (const BodyKind kind : {BodyKind::kPlanet, BodyKind::kDwarfPlanet}) {
    ImGui::SeparatorText(kind == BodyKind::kPlanet ? "Planets"
                                                   : "Dwarf planets");
    for (int i = 0; i < std::ssize(catalog); ++i) {
      if (BodyAt(i).kind != kind) {
        continue;
      }
      item(i, 0.0f);
      for (int moon = 0; moon < std::ssize(catalog); ++moon) {
        if (BodyAt(moon).parent_index == i) {
          item(moon, font_size);
        }
      }
    }
  }
  ImGui::EndChild();
  EndPanel();

  if (submitted && first_match) {
    chosen = first_match;
    search_.fill('\0');
  }
  if (chosen && *chosen != camera.FocusedBody()) {
    Focus(camera, *chosen);
  }
}

void UserInterface::DrawBodyDetails(const std::vector<glm::dvec3>& positions_m,
                                    int focused_body) {
  const CatalogBody& body = BodyAt(focused_body);
  const glm::dvec3 position = positions_m[static_cast<size_t>(focused_body)];
  ImGui::SetNextWindowPos(
      ImVec2(ImGui::GetIO().DisplaySize.x - kMargin, kMargin),
      ImGuiCond_Always, ImVec2(1.0f, 0.0f));
  ImGui::Begin("Details", nullptr,
               kPanelFlags | ImGuiWindowFlags_AlwaysAutoResize);
  ImGui::PushFont(title_font_);
  ImGui::TextUnformatted(body.name.data(),
                         body.name.data() + body.name.size());
  ImGui::PopFont();

  if (ImGui::BeginTable("facts", 2, ImGuiTableFlags_SizingFixedFit)) {
    if (body.kind == BodyKind::kMoon) {
      Row("Type", "Moon of " + std::string(BodyAt(body.parent_index).name));
    } else {
      Row("Type", KindName(body.kind));
    }
    Row("Radius", FormatDistance(body.equatorial_radius_m));
    Row("Mass", Scientific(body.mass_kg, "kg"));
    if (body.rotation.degrees_per_day != 0.0) {
      Row("Rotation",
          FormatDuration(360.0 / std::abs(body.rotation.degrees_per_day) *
                         86400.0));
    }
    if (body.parent_index >= 0) {
      Row("Orbital period",
          FormatDuration(ephemeris::OrbitalPeriodSeconds(focused_body)));
      const double sun_distance = glm::distance(position, positions_m[0]);
      Row("From the Sun", FormatDistance(sun_distance));
      Row("Sunlight takes", FormatDuration(sun_distance / kSpeedOfLightMps));
    }
    if (body.parent_index > 0) {
      Row(("From " + std::string(BodyAt(body.parent_index).name)).c_str(),
          FormatDistance(glm::distance(
              position,
              positions_m[static_cast<size_t>(body.parent_index)])));
    }
    ImGui::EndTable();
  }
  EndPanel();
}

void UserInterface::DrawTimeBar(SimClock& clock) {
  const ImVec2 display_size = ImGui::GetIO().DisplaySize;
  const float font_size = ImGui::GetFontSize();
  ImGui::SetNextWindowPos(
      ImVec2(display_size.x * 0.5f, display_size.y - kMargin),
      ImGuiCond_Always, ImVec2(0.5f, 1.0f));
  ImGui::Begin("Time", nullptr,
               kPanelFlags | ImGuiWindowFlags_AlwaysAutoResize);

  ImGui::Text("%s UTC", FormatUtc(clock.UnixSeconds()).c_str());
  ImGui::SameLine(font_size * 13.0f);
  if (ImGui::Button("<<")) {
    clock.SetRate(StepRate(clock.Rate(), -1));
  }
  ImGui::SetItemTooltip("Slower, then backwards (,)");
  ImGui::SameLine();
  if (ImGui::Button(clock.Paused() ? "Play" : "Pause",
                    ImVec2(font_size * 3.5f, 0.0f))) {
    clock.SetPaused(!clock.Paused());
  }
  ImGui::SetItemTooltip("Space");
  ImGui::SameLine();
  if (ImGui::Button(">>")) {
    clock.SetRate(StepRate(clock.Rate(), 1));
  }
  ImGui::SetItemTooltip("Faster (.)");
  ImGui::SameLine();
  if (ImGui::Button("Now")) {
    clock.SetUnixSeconds(CurrentUnixSeconds());
    clock.SetRate(1.0);
    clock.SetPaused(false);
  }
  ImGui::SetItemTooltip("Back to the current instant (N)");
  ImGui::SameLine();
  ImGui::TextUnformatted(FormatRate(clock.Rate()).c_str());

  ImGui::SetNextItemWidth(font_size * 11.5f);
  if (ImGui::InputTextWithHint("##date", "Go to YYYY-MM-DD", date_.data(),
                               date_.size(),
                               ImGuiInputTextFlags_EnterReturnsTrue)) {
    const std::optional<double> instant = ParseUtc(date_.data());
    date_invalid_ = !instant || *instant < kEarliestUnix ||
                    *instant > kLatestUnix;
    if (!date_invalid_) {
      clock.SetUnixSeconds(*instant);
      date_.fill('\0');
    }
  }
  ImGui::SameLine(font_size * 13.0f);
  ImGui::Checkbox("Orbits", &display_.orbits);
  ImGui::SameLine();
  ImGui::Checkbox("Labels", &display_.labels);
  ImGui::SameLine();
  ImGui::Checkbox("Stars", &display_.stars);
  if (date_invalid_) {
    ImGui::TextUnformatted("Use a date from 1800 to 2200, as YYYY-MM-DD.");
  }
  if (clock.UnixSeconds() < kAccurateFromUnix ||
      clock.UnixSeconds() > kAccurateUntilUnix) {
    ImGui::TextDisabled("Moon positions are approximate at this date.");
  }
  EndPanel();
}

void UserInterface::EndPanel() {
  const ImVec2 scale = ImGui::GetIO().DisplayFramebufferScale;
  const ImVec2 low = ImGui::GetWindowPos();
  const ImVec2 size = ImGui::GetWindowSize();
  panels_.push_back(
      {glm::vec2(low.x * scale.x, low.y * scale.y),
       glm::vec2((low.x + size.x) * scale.x, (low.y + size.y) * scale.y)});
  ImGui::End();
}
