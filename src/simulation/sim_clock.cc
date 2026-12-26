#include "simulation/sim_clock.h"

#include <algorithm>
#include <chrono>

namespace {

constexpr double kUnixSecondsAtJ2000Noon = 946728000.0;

// TT - UTC, constant since the 2017 leap second. TDB differs from TT by less
// than 2 ms, which is irrelevant here.
constexpr double kDynamicalMinusUtcSeconds = 69.184;

// The most real time that one step covers at any rate but real time.
constexpr double kMaximumStepSeconds = 0.1;

}  // namespace

SimClock::SimClock(double unix_seconds) : unix_seconds_(unix_seconds) {}

void SimClock::Advance(double real_seconds) {
  if (paused_) {
    return;
  }
  unix_seconds_ += rate_ == 1.0
                       ? real_seconds
                       : std::min(real_seconds, kMaximumStepSeconds) * rate_;
}

void SimClock::SetUnixSeconds(double unix_seconds) {
  unix_seconds_ = unix_seconds;
}

double SimClock::UnixSeconds() const {
  return unix_seconds_;
}

void SimClock::ReturnToNow() {
  SetUnixSeconds(CurrentUnixSeconds());
  SetRate(1.0);
  SetPaused(false);
}

double SimClock::SecondsSinceJ2000() const {
  return unix_seconds_ - kUnixSecondsAtJ2000Noon + kDynamicalMinusUtcSeconds;
}

void SimClock::SetRate(double rate) {
  rate_ = rate;
}

double SimClock::Rate() const {
  return rate_;
}

void SimClock::SetPaused(bool paused) {
  paused_ = paused;
}

bool SimClock::Paused() const {
  return paused_;
}

double CurrentUnixSeconds() {
  return std::chrono::duration<double>(
             std::chrono::system_clock::now().time_since_epoch())
      .count();
}
