#ifndef ORRERY_GL_INCLUDE_APP_BENCHMARK_H_
#define ORRERY_GL_INCLUDE_APP_BENCHMARK_H_

#include <optional>
#include <vector>

#include <GL/glew.h>

#include "view/orbit_camera.h"

// Times the flight to a body and then a still view. Runs that start at the same
// instant (--unix) draw the same frames, so that two builds can be compared.
class Benchmark {
 public:
  // Simulated and camera time per frame, however long the frame takes.
  static constexpr double kFrameSeconds = 1.0 / 60.0;

  // Flies to the body that `steady_camera` focuses on, if any is given, and
  // then draws `steady_frames` frames from `steady_camera`.
  Benchmark(int steady_frames,
            std::optional<int> arrival_body,
            const OrbitCamera& steady_camera);

  // Moves the camera when a phase starts and starts the timers.
  void BeginFrame(OrbitCamera& camera);
  // Call before swapping buffers. Returns whether that was the last frame.
  [[nodiscard]] bool EndFrame();

  void Print(int width, int height) const;

 private:
  struct Sample {
    double start = 0.0;
    // From one frame's start to the next one's, including the buffer swap.
    double frame_ms = 0.0;
    double cpu_ms = 0.0;
    GLuint gpu_query = 0;
  };

  static void PrintPhase(const char* name, const std::vector<Sample>& samples);

  std::optional<int> arrival_body_;
  OrbitCamera steady_camera_;
  int steady_start_;
  int last_frame_;
  int frame_ = -1;
  // Belongs to one of the vectors below, or null while warming up.
  std::vector<Sample>* phase_ = nullptr;
  std::vector<Sample> arrival_;
  std::vector<Sample> steady_;
};

#endif  // ORRERY_GL_INCLUDE_APP_BENCHMARK_H_
