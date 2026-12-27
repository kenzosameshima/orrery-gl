#include "app/benchmark.h"

#include <algorithm>
#include <cstdio>
#include <utility>

#include <GLFW/glfw3.h>

#include "app/user_interface.h"

namespace {

// Lets shaders, textures and clocks settle.
constexpr int kWarmupFrames = 60;
// A flight takes 2 s, plus as long again close to the body.
constexpr int kArrivalFrames = 240;

// `values` must be sorted.
double Percentile(const std::vector<double>& values, double fraction) {
  const double last = static_cast<double>(values.size() - 1);
  return values[static_cast<size_t>(fraction * last + 0.5)];
}

void PrintRow(const char* label, std::vector<double> values) {
  std::ranges::sort(values);
  std::printf("  %-6s%9.2f%9.2f%9.2f\n", label, Percentile(values, 0.5),
              Percentile(values, 0.95), values.back());
}

}  // namespace

Benchmark::Benchmark(int steady_frames,
                     std::optional<int> arrival_body,
                     const OrbitCamera& steady_camera)
    : arrival_body_(arrival_body),
      steady_camera_(steady_camera),
      steady_start_(arrival_body ? 2 * kWarmupFrames + kArrivalFrames
                                 : kWarmupFrames),
      last_frame_(steady_start_ + steady_frames) {
  glfwSwapInterval(0);
}

void Benchmark::BeginFrame(OrbitCamera& camera) {
  const double now = glfwGetTime();
  if (phase_ != nullptr) {
    phase_->back().frame_ms = 1000.0 * (now - phase_->back().start);
  }
  ++frame_;

  phase_ = nullptr;
  if (frame_ >= steady_start_ && frame_ < last_frame_) {
    phase_ = &steady_;
  } else if (arrival_body_ && frame_ >= kWarmupFrames &&
             frame_ < kWarmupFrames + kArrivalFrames) {
    phase_ = &arrival_;
  }
  if (arrival_body_ && frame_ == kWarmupFrames) {
    Focus(camera, *arrival_body_);
  } else if (arrival_body_ && frame_ == kWarmupFrames + kArrivalFrames) {
    camera = steady_camera_;
  }

  if (phase_ != nullptr) {
    Sample& sample = phase_->emplace_back();
    sample.start = now;
    glGenQueries(1, &sample.gpu_query);
    glBeginQuery(GL_TIME_ELAPSED, sample.gpu_query);
  }
}

bool Benchmark::EndFrame() {
  if (phase_ != nullptr) {
    glEndQuery(GL_TIME_ELAPSED);
    phase_->back().cpu_ms = 1000.0 * (glfwGetTime() - phase_->back().start);
  }
  // One frame more than measured, which closes the last sample.
  return frame_ == last_frame_;
}

void Benchmark::Print(int width, int height) const {
  std::printf("%s, %dx%d\n",
              reinterpret_cast<const char*>(glGetString(GL_RENDERER)), width,
              height);
  if (!arrival_.empty()) {
    PrintPhase("Arrival", arrival_);
  }
  PrintPhase("Steady", steady_);
}

void Benchmark::PrintPhase(const char* name,
                           const std::vector<Sample>& samples) {
  std::vector<double> frame;
  std::vector<double> cpu;
  std::vector<double> gpu;
  for (const Sample& sample : samples) {
    frame.push_back(sample.frame_ms);
    cpu.push_back(sample.cpu_ms);
    // Read only now, because waiting for a result would slow the frames down.
    GLuint64 nanoseconds = 0;
    glGetQueryObjectui64v(sample.gpu_query, GL_QUERY_RESULT, &nanoseconds);
    gpu.push_back(static_cast<double>(nanoseconds) / 1.0e6);
  }
  std::printf("%s, %zu frames (ms)\n          median      p95      max\n", name,
              samples.size());
  PrintRow("frame", std::move(frame));
  PrintRow("CPU", std::move(cpu));
  PrintRow("GPU", std::move(gpu));
}
