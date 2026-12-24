#ifndef ORRERY_GL_INCLUDE_VIEW_FORMAT_H_
#define ORRERY_GL_INCLUDE_VIEW_FORMAT_H_

#include <optional>
#include <string>
#include <string_view>

// "2026-12-23 18:30:05"
[[nodiscard]] std::string FormatUtc(double unix_seconds);

// Accepts "YYYY-MM-DD", optionally followed by " HH:MM" or " HH:MM:SS".
[[nodiscard]] std::optional<double> ParseUtc(std::string_view text);

// Kilometers up close, astronomical units across the Solar System.
[[nodiscard]] std::string FormatDistance(double meters);

// "8.3 min", "9.9 h", "27.3 days" or "11.9 years".
[[nodiscard]] std::string FormatDuration(double seconds);

// "Real time", "1 day/s", "-30 days/s"
[[nodiscard]] std::string FormatRate(double simulated_seconds_per_second);

#endif  // ORRERY_GL_INCLUDE_VIEW_FORMAT_H_
