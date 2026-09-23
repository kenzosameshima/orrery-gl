#ifndef GRAVITY_SIM_INCLUDE_PHYSICS_PHYSICS_CONFIG_H_
#define GRAVITY_SIM_INCLUDE_PHYSICS_PHYSICS_CONFIG_H_

namespace physics_config {

// Fundamental physical constants.
inline constexpr double kGravitationalConstant = 6.674184e-11;
inline constexpr double kSpeedOfLightMps = 299792458.0;
inline constexpr double kGravityScale = 1.0;
inline constexpr double kEffectiveGravitationalConstant =
    kGravitationalConstant * kGravityScale;

// Unit conversion.
inline constexpr double kMetersPerAstronomicalUnit = 149597870700.0;
inline constexpr double kRenderUnitsPerAstronomicalUnit = 5000.0;
inline constexpr double kRenderUnitsPerMeter =
    kRenderUnitsPerAstronomicalUnit / kMetersPerAstronomicalUnit;
inline constexpr double kRadiusVisualScale = 20.0;
inline constexpr double kMinimumRenderRadius = 0.15;

// Interactive body creation.
inline constexpr double kMassGrowthPerSecond = 1.0;

// Time integration parameters.
inline constexpr double kPhysicsTimeScale = 86400.0;
inline constexpr double kMaxDeltaTime = 0.1;
inline constexpr double kFixedPhysicsStepSeconds = 120.0;
inline constexpr int kMaxFixedPhysicsStepsPerFrame = 2048;
inline constexpr double kAdaptiveTimestepSafety = 0.1;
inline constexpr double kOrbitalPeriodDtFraction = 0.02;

// Numerical stability.
inline constexpr double kGravitationalSoftening = 1.0;

}  // namespace physics_config

#endif  // GRAVITY_SIM_INCLUDE_PHYSICS_PHYSICS_CONFIG_H_
