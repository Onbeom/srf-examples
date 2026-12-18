#include <cstdlib>
#include "hardwares/realsense/simulator_realsense.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "render/gpu_renderer.hpp"

namespace points_map_surface::sim {

namespace {
constexpr double kPi = 3.14159265358979323846;
}

double SimulatorRealSense::vfov_deg() { return 2.0 * std::atan(std::tan(kHfovDeg / 2.0 * kPi / 180.0) * kHeight / kWidth) * 180.0 / kPi; }

SimulatorRealSense::SimulatorRealSense(bool noisy, std::uint32_t seed) : noisy_(noisy), rng_(seed), worker_([this] { worker_loop(); }) {}

SimulatorRealSense::~SimulatorRealSense() {
  {
    std::lock_guard<std::mutex> lock(job_mutex_);
    worker_stop_ = true;
  }
  job_ready_.notify_one();
  worker_.join();
}

void SimulatorRealSense::capture(std::vector<render::Instance> instances, const render::Pose& world_from_optical, double stamp) {
  Job job;
  job.instances = std::move(instances);
  job.camera.width = kWidth, job.camera.height = kHeight;
  job.camera.set_fov(kHfovDeg * kPi / 180.0);
  job.camera.world_from_optical = world_from_optical;
  // SRF_SIM_CAMERA_LAG (s): 실기처럼 찍은 뒤 늦게 도장이 찍힌다 — 도는 동안 점들이 그만큼 돌아가 보인다 (SLAM 시험용)
  static const double stamp_lag = std::atof(std::getenv("SRF_SIM_CAMERA_LAG") ? std::getenv("SRF_SIM_CAMERA_LAG") : "0");
  job.stamp = stamp + stamp_lag;
  {
    std::lock_guard<std::mutex> lock(job_mutex_);
    job_ = std::move(job);  // 렌더가 밀리면 이전 프레임은 버리고 최신만
  }
  job_ready_.notify_one();
}

void SimulatorRealSense::worker_loop() {
  const render::Lighting lighting;
  render::Frame frame;
  std::normal_distribution<double> normal(0.0, 1.0);
  std::uint32_t sequence = 0;
  for (;;) {
    Job job;
    {
      std::unique_lock<std::mutex> lock(job_mutex_);
      job_ready_.wait(lock, [this] { return worker_stop_ || job_.has_value(); });
      if (worker_stop_) return;
      job = std::move(*job_);
      job_.reset();
    }
    realsense_srf::RealSenseImage color, depth;
    color.width = depth.width = kWidth, color.height = depth.height = kHeight, color.stamp = depth.stamp = job.stamp;
    color.encoding = "rgb8", color.step = kWidth * 3;
    depth.encoding = "16UC1", depth.step = kWidth * 2;

    render::RenderOptions options;
    options.supersample = 2;  // 계단 없이 (실제 센서 영상처럼)
    options.threads = 4;
    options.noise = noisy_ ? 0.008F : 0.0F;
    options.seed = ++sequence;
    const std::string backend = render::render_camera(job.camera, job.instances, lighting, frame, options);
    color.data = frame.rgb;
    // depth: 같은 카메라로 따로 그린다 (슈퍼샘플 · 화소 잡음 없이) — color 와 화소가 맞는다
    options.supersample = 1, options.noise = 0.0F;
    render::render_camera(job.camera, job.instances, lighting, frame, options);
    depth.data.assign(static_cast<std::size_t>(kWidth) * kHeight * 2, 0);
    for (std::size_t i = 0; i < frame.depth_mm.size(); ++i) {
      double millimeters = frame.depth_mm[i];
      if (millimeters < kDepthMinZ * 1000.0 || millimeters > kDepthMaxZ * 1000.0) continue;  // 0 = 값 없음
      if (noisy_) {
        const double z = millimeters / 1000.0;
        millimeters = std::clamp(millimeters + normal(rng_) * kDepthSigma * z * z * 1000.0, 1.0, 65535.0);  // σ(z) = σ(1 m) · z²
      }
      const auto value = static_cast<std::uint16_t>(millimeters);
      depth.data[i * 2] = static_cast<std::uint8_t>(value & 0xFF), depth.data[i * 2 + 1] = static_cast<std::uint8_t>(value >> 8);  // little-endian
    }
    std::lock_guard<std::mutex> lock(mutex_);
    if (backend_ != backend) std::fprintf(stderr, "[realsense] 카메라 렌더: %s\n", backend.c_str());
    backend_ = backend;
    color_ = latest_color_ = std::move(color);
    depth_ = latest_depth_ = std::move(depth);
    ++frames_;
    last_frame_ = std::chrono::steady_clock::now();
  }
}

std::optional<realsense_srf::RealSenseImage> SimulatorRealSense::take_color() {
  std::lock_guard<std::mutex> lock(mutex_);
  auto image = std::move(color_);
  color_.reset();
  return image;
}
std::optional<realsense_srf::RealSenseImage> SimulatorRealSense::take_depth() {
  std::lock_guard<std::mutex> lock(mutex_);
  auto image = std::move(depth_);
  depth_.reset();
  return image;
}
realsense_srf::RealSenseStats SimulatorRealSense::stats() const {
  std::lock_guard<std::mutex> lock(mutex_);
  realsense_srf::RealSenseStats stats;
  stats.running = connected_.load();
  stats.frames = stats.color_frames = stats.depth_frames = frames_;
  stats.color_age = stats.depth_age = frames_ == 0 ? 1e9 : std::chrono::duration<double>(std::chrono::steady_clock::now() - last_frame_).count();
  stats.serial = "sim", stats.product = "Simulated D435";
  return stats;
}
std::optional<realsense_srf::RealSenseImage> SimulatorRealSense::snapshot_color() const {
  std::lock_guard<std::mutex> lock(mutex_);
  return latest_color_;
}
std::optional<realsense_srf::RealSenseImage> SimulatorRealSense::snapshot_depth() const {
  std::lock_guard<std::mutex> lock(mutex_);
  return latest_depth_;
}
std::string SimulatorRealSense::noise_summary() const {
  if (!noisy_) return "off";
  char buffer[96];
  std::snprintf(buffer, sizeof(buffer), "depth sigma=%.1fmm·z² %dx%d", kDepthSigma * 1000.0, kWidth, kHeight);
  return buffer;
}

}  // namespace points_map_surface::sim
