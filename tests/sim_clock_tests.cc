#include "simulation/sim_clock.h"

#include "check.h"

namespace {

constexpr double kStartOf2026Unix = 1767225600.0;

void TestConvertsToDynamicalTime() {
  // 2026-01-01T00:00Z is JD 2461041.5, i.e. 9496.5 days after J2000, and
  // dynamical time runs 69.184 s ahead of UTC.
  const SimClock clock(kStartOf2026Unix);
  RequireNear(clock.SecondsSinceJ2000(), 820497669.184, 1e-3, "J2000 seconds");
}

void TestRunsForwardBackwardAndPauses() {
  SimClock clock(kStartOf2026Unix);
  clock.Advance(2.0);
  RequireNear(clock.UnixSeconds(), 1767225602.0, 1e-6, "real time");
  clock.SetRate(-86400.0);
  clock.Advance(0.05);
  RequireNear(clock.UnixSeconds(), 1767221282.0, 1e-6, "reverse");
  clock.SetPaused(true);
  clock.Advance(1.0);
  RequireNear(clock.UnixSeconds(), 1767221282.0, 1e-6, "paused");
}

void TestOnlyRealTimeCatchesUpAfterAStall() {
  SimClock clock(kStartOf2026Unix);
  clock.Advance(3600.0);
  RequireNear(clock.UnixSeconds(), 1767229200.0, 1e-6, "real time");
  clock.SetRate(86400.0);
  clock.Advance(3600.0);
  RequireNear(clock.UnixSeconds(), 1767237840.0, 1e-6, "a day per second");
}

void TestReturnsToNow() {
  SimClock clock(kStartOf2026Unix);
  clock.SetRate(-86400.0);
  clock.SetPaused(true);
  clock.ReturnToNow();
  RequireNear(clock.UnixSeconds(), CurrentUnixSeconds(), 5.0, "instant");
  RequireNear(clock.Rate(), 1.0, 0.0, "rate");
  Require(!clock.Paused(), "the clock runs again");
}

}  // namespace

int main() {
  int failures = 0;
  failures += RunTest("converts to dynamical time", TestConvertsToDynamicalTime);
  failures += RunTest("runs forward, backward and pauses",
                      TestRunsForwardBackwardAndPauses);
  failures += RunTest("only real time catches up after a stall",
                      TestOnlyRealTimeCatchesUpAfterAStall);
  failures += RunTest("returns to now", TestReturnsToNow);
  return failures == 0 ? 0 : 1;
}
