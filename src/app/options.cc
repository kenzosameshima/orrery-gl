#include "app/options.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string_view>

namespace {

constexpr double kMaximumBenchFrames = 100000.0;

constexpr char kUsage[] =
    "Usage: orrery-gl [options]\n"
    "  --focus NAME        start focused on a body, e.g. Saturn\n"
    "  --radii N           camera distance in radii of the focused body\n"
    "  --au N              camera distance from the Sun in AU\n"
    "  --yaw DEG           camera yaw\n"
    "  --pitch DEG         camera pitch\n"
    "  --unix SECONDS      start instant in Unix time (default: now)\n"
    "  --screenshot FILE   write a PNG and exit\n"
    "  --bench N           time N still frames, after a flight to the --focus\n"
    "                      body if there is one, and exit\n"
    "  --help              show this message\n";

std::optional<double> ParseNumber(const char* text) {
  char* end = nullptr;
  const double value = std::strtod(text, &end);
  if (end == text || *end != '\0' || !std::isfinite(value)) {
    return std::nullopt;
  }
  return value;
}

}  // namespace

std::optional<Options> ParseOptions(int argc, char** argv) {
  Options options;
  for (int i = 1; i < argc; i += 2) {
    const std::string_view flag = argv[i];
    if (flag == "--help" || flag == "-h") {
      std::cout << kUsage;
      std::exit(EXIT_SUCCESS);
    }
    if (i + 1 >= argc) {
      std::cerr << kUsage;
      return std::nullopt;
    }
    const char* value = argv[i + 1];
    if (flag == "--focus") {
      options.focus = value;
      continue;
    }
    if (flag == "--screenshot") {
      options.screenshot_path = value;
      continue;
    }

    const std::optional<double> number = ParseNumber(value);
    if (number && flag == "--radii") {
      options.distance_radii = number;
    } else if (number && flag == "--au") {
      options.distance_au = number;
    } else if (number && flag == "--yaw") {
      options.yaw_degrees = static_cast<float>(*number);
    } else if (number && flag == "--pitch") {
      options.pitch_degrees = static_cast<float>(*number);
    } else if (number && flag == "--unix") {
      options.unix_seconds = number;
    } else if (number && flag == "--bench" && *number >= 1.0 &&
               *number <= kMaximumBenchFrames) {
      options.bench_frames = static_cast<int>(*number);
    } else {
      std::cerr << "Invalid option: " << flag << ' ' << value << '\n'
                << kUsage;
      return std::nullopt;
    }
  }
  return options;
}
