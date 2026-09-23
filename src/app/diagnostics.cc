#include "app/diagnostics.h"

#include <iostream>

#include "physics/physics_config.h"

void MaybePrintConservationMetrics(AppState& state) {
  if (!state.simulation.conservation_monitoring_enabled) {
    return;
  }

  if (state.simulation.frame_counter < 99) {
    ++state.simulation.frame_counter;
    return;
  }

  const ConservationMetrics metrics =
      state.physics_engine.ComputeConservationMetrics(state.simulation.bodies);
  const unsigned int frame_sample =
      static_cast<unsigned int>(state.simulation.frame_counter) + 1U;
  std::cout << "\n=== Conservation Metrics (Frame " << frame_sample
            << ") ===" << std::endl;
  const double physical_potential_energy =
      metrics.potential_energy / physics_config::kGravityScale;
  const double physical_total_energy =
      metrics.kinetic_energy + physical_potential_energy;
  std::cout << "KE: " << metrics.kinetic_energy << std::endl;
  std::cout << "PE (physical-G equivalent): " << physical_potential_energy
            << std::endl;
  std::cout << "Total Energy (physical-G equivalent): "
            << physical_total_energy << std::endl;
  std::cout << "PE (sim scaled): " << metrics.potential_energy << std::endl;
  std::cout << "Total Energy (sim scaled): " << metrics.total_energy
            << std::endl;
  std::cout << "Momentum: [" << metrics.total_momentum.x << ", "
            << metrics.total_momentum.y << ", " << metrics.total_momentum.z
            << "]" << std::endl;
  state.simulation.frame_counter = 0;
}
