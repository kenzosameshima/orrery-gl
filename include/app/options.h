#ifndef ORRERY_GL_INCLUDE_APP_OPTIONS_H_
#define ORRERY_GL_INCLUDE_APP_OPTIONS_H_

#include <optional>
#include <string>

struct Options {
  // Name of the body to focus on at startup, e.g. "Saturn".
  std::string focus;
  // Initial camera distance, in radii of the focused body.
  std::optional<double> distance_radii;
  // Initial camera distance from the Sun in AU, when nothing is focused.
  std::optional<double> distance_au;
  std::optional<float> yaw_degrees;
  std::optional<float> pitch_degrees;
  // Start instant in Unix seconds; defaults to the current time.
  std::optional<double> unix_seconds;
  // When not 0, times this many frames, prints the results and exits.
  int bench_frames = 0;
  // When set, renders a few frames, writes a PNG here and exits. With
  // bench_frames it holds the last of those frames.
  std::string screenshot_path;
};

// Prints usage to stderr and returns nullopt when the arguments are invalid.
// With --help, prints it to stdout and exits the program.
[[nodiscard]] std::optional<Options> ParseOptions(int argc, char** argv);

#endif  // ORRERY_GL_INCLUDE_APP_OPTIONS_H_
