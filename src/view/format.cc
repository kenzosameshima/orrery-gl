#include "view/format.h"

#include <array>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstdio>

#include "physics/physics_config.h"

namespace {

constexpr double kHour = 3600.0;
constexpr double kDay = 86400.0;
constexpr double kYear = 365.25 * kDay;

template <typename... Values>
std::string Print(const char* format, Values... values) {
  std::array<char, 96> buffer{};
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wformat-nonliteral"
#endif
  std::snprintf(buffer.data(), buffer.size(), format, values...);
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif
  return buffer.data();
}

// Reads exactly `digits` digits at `position`, which moves past them.
std::optional<int> ReadNumber(std::string_view text,
                              size_t& position,
                              size_t digits) {
  if (position + digits > text.size()) {
    return std::nullopt;
  }
  const char* begin = text.data() + position;
  const char* end = begin + digits;
  int value = 0;
  const std::from_chars_result result = std::from_chars(begin, end, value);
  if (result.ec != std::errc() || result.ptr != end || value < 0) {
    return std::nullopt;
  }
  position += digits;
  return value;
}

bool ReadCharacter(std::string_view text, size_t& position, char expected) {
  if (position >= text.size() || text[position] != expected) {
    return false;
  }
  ++position;
  return true;
}

}  // namespace

std::string FormatUtc(double unix_seconds) {
  using namespace std::chrono;
  const sys_seconds instant{
      seconds(static_cast<long long>(std::floor(unix_seconds)))};
  const sys_days day = floor<days>(instant);
  const year_month_day date(day);
  const hh_mm_ss time(instant - day);
  return Print("%04d-%02u-%02u %02d:%02d:%02d", static_cast<int>(date.year()),
               static_cast<unsigned>(date.month()),
               static_cast<unsigned>(date.day()),
               static_cast<int>(time.hours().count()),
               static_cast<int>(time.minutes().count()),
               static_cast<int>(time.seconds().count()));
}

std::optional<double> ParseUtc(std::string_view text) {
  using namespace std::chrono;
  size_t position = 0;
  const std::optional<int> year_number = ReadNumber(text, position, 4);
  if (!year_number || !ReadCharacter(text, position, '-')) {
    return std::nullopt;
  }
  const std::optional<int> month_number = ReadNumber(text, position, 2);
  if (!month_number || !ReadCharacter(text, position, '-')) {
    return std::nullopt;
  }
  const std::optional<int> day_number = ReadNumber(text, position, 2);
  if (!day_number) {
    return std::nullopt;
  }
  const year_month_day date(year(*year_number),
                            month(static_cast<unsigned>(*month_number)),
                            day(static_cast<unsigned>(*day_number)));
  if (!date.ok()) {
    return std::nullopt;
  }

  int seconds_of_day = 0;
  if (position < text.size()) {
    if (!ReadCharacter(text, position, ' ')) {
      return std::nullopt;
    }
    const std::optional<int> hour = ReadNumber(text, position, 2);
    if (!hour || *hour > 23 || !ReadCharacter(text, position, ':')) {
      return std::nullopt;
    }
    const std::optional<int> minute = ReadNumber(text, position, 2);
    if (!minute || *minute > 59) {
      return std::nullopt;
    }
    seconds_of_day = *hour * 3600 + *minute * 60;
    if (position < text.size()) {
      if (!ReadCharacter(text, position, ':')) {
        return std::nullopt;
      }
      const std::optional<int> second = ReadNumber(text, position, 2);
      if (!second || *second > 59 || position != text.size()) {
        return std::nullopt;
      }
      seconds_of_day += *second;
    }
  }
  return static_cast<double>(
             sys_days(date).time_since_epoch().count()) *
             kDay +
         seconds_of_day;
}

std::string FormatDistance(double meters) {
  const double au = meters / physics_config::kMetersPerAstronomicalUnit;
  if (au >= 0.1) {
    return Print("%.3f AU", au);
  }
  const double km = meters / 1000.0;
  return km >= 1.0e6 ? Print("%.2f million km", km / 1.0e6)
                     : Print("%.0f km", km);
}

std::string FormatDuration(double seconds) {
  if (seconds < 2.0 * kHour) {
    return Print("%.1f min", seconds / 60.0);
  }
  if (seconds < 2.0 * kDay) {
    return Print("%.1f h", seconds / kHour);
  }
  if (seconds < 2.0 * kYear) {
    return Print("%.1f days", seconds / kDay);
  }
  return Print("%.1f years", seconds / kYear);
}

std::string FormatRate(double rate) {
  if (rate == 1.0) {
    return "Real time";
  }
  struct Unit {
    double seconds;
    const char* name;
  };
  constexpr std::array<Unit, 4> kUnits = {
      Unit{kDay, "day"}, Unit{kHour, "hour"}, Unit{60.0, "minute"},
      Unit{1.0, "second"}};
  for (const Unit& unit : kUnits) {
    const double count = rate / unit.seconds;
    if (std::abs(count) >= 1.0) {
      return Print("%g %s%s/s", count, unit.name,
                   std::abs(count) == 1.0 ? "" : "s");
    }
  }
  return Print("%gx", rate);
}
