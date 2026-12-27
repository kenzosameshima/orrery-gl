#ifndef ORRERY_GL_INCLUDE_SIMULATION_SIM_CLOCK_H_
#define ORRERY_GL_INCLUDE_SIMULATION_SIM_CLOCK_H_

// The simulated instant and how fast it moves relative to real time.
class SimClock {
 public:
  explicit SimClock(double unix_seconds);

  // Moves the simulated instant by real_seconds times the current rate. After a
  // stall, such as a minimized window, real time catches up, so that it stays
  // true. Any other rate skips the stall, as it would make the bodies jump.
  void Advance(double real_seconds);

  void SetUnixSeconds(double unix_seconds);
  [[nodiscard]] double UnixSeconds() const;

  // Follows the present again: current instant, real time, not paused.
  void ReturnToNow();

  // Dynamical time (TDB) in seconds past J2000, the argument of every
  // ephemeris function.
  [[nodiscard]] double SecondsSinceJ2000() const;

  // Simulated seconds per real second; 1 is real time, negative runs
  // backwards.
  void SetRate(double rate);
  [[nodiscard]] double Rate() const;

  void SetPaused(bool paused);
  [[nodiscard]] bool Paused() const;

 private:
  double unix_seconds_;
  double rate_ = 1.0;
  bool paused_ = false;
};

[[nodiscard]] double CurrentUnixSeconds();

#endif  // ORRERY_GL_INCLUDE_SIMULATION_SIM_CLOCK_H_
