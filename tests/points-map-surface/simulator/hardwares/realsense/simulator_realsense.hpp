#pragma once

// 시뮬레이터의 RealSense (D435 꼴) 를 실기 장치처럼 보이게 한다 (recycling-ws 의 SimulatorRealSense 와 같은 짜임):
// 진실 화면과 같은 장면 (render::Instance — 월드 + 로봇 자신의 메시) 을 같은 렌더러로 그려 color (rgb8) · depth (16UC1 mm, color 에 맞춤) 를 낸다.
// 토픽 · 포인트 클라우드는 실기와 같은 RealSenseNode 가 만든다. 렌더는 워커 스레드가 한다 (GPU 가 있으면 GPU — render/gpu_renderer.hpp).
//   잡음 (noisy): 컬러 화소 잡음 + depth σ(z) = 5 mm · z² (recycling-ws 의 D435 와 같은 식), 14.2 cm 보다 가까우면 값 없음
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <optional>
#include <random>
#include <string>
#include <thread>
#include <vector>

#include "realsense_srf/realsense_camera.hpp"
#include "render/scene_renderer.hpp"

namespace points_map_surface::sim {

class SimulatorRealSense final : public realsense_srf::RealSenseCamera {
 public:
  static constexpr int kWidth = 320, kHeight = 240;
  static constexpr double kHfovDeg = 87.0;
  static constexpr double kDepthSigma = 0.005;  // 1 m 에서의 depth 표준편차 (m)
  static constexpr double kDepthMinZ = 0.142, kDepthMaxZ = 10.0;
  [[nodiscard]] static double vfov_deg();  // 세로 화각 (정사각 화소): RealSenseNode 의 depth_vfov_deg 에 넣는다

  explicit SimulatorRealSense(bool noisy = true, std::uint32_t seed = 42);
  ~SimulatorRealSense() override;

  void start() override { connected_.store(true); }
  void stop() override { connected_.store(false); }
  void connect() override { connected_.store(true); }
  void disconnect() override { connected_.store(false); }
  [[nodiscard]] bool is_connected() const override { return connected_.load(); }

  // 시뮬레이션 스레드가 부른다: 이 장면을 이 자세 (월드 ← 광학 프레임) 로 찍는다. stamp = 찍은 시각 (시뮬레이션 시간). 렌더가 밀리면 최신 것만 남는다
  void capture(std::vector<render::Instance> instances, const render::Pose& world_from_optical, double stamp);

  // 드라이버 (RealSenseNode) 가 가져간다: 새 프레임이 있을 때만
  [[nodiscard]] std::optional<realsense_srf::RealSenseImage> take_color() override;
  [[nodiscard]] std::optional<realsense_srf::RealSenseImage> take_depth() override;
  [[nodiscard]] realsense_srf::RealSenseStats stats() const override;
  // 패널 (CameraPanel) 이 그린다: 마지막 프레임의 복사본
  [[nodiscard]] std::optional<realsense_srf::RealSenseImage> snapshot_color() const;
  [[nodiscard]] std::optional<realsense_srf::RealSenseImage> snapshot_depth() const;
  [[nodiscard]] std::string noise_summary() const;

 private:
  struct Job {
    std::vector<render::Instance> instances;
    render::Camera camera;
    double stamp = 0.0;
  };
  void worker_loop();

  bool noisy_;
  std::mt19937 rng_;
  std::atomic<bool> connected_{true};
  std::mutex job_mutex_;
  std::condition_variable job_ready_;
  std::optional<Job> job_;
  bool worker_stop_ = false;
  mutable std::mutex mutex_;
  std::optional<realsense_srf::RealSenseImage> color_, depth_, latest_color_, latest_depth_;
  std::uint64_t frames_ = 0;
  std::chrono::steady_clock::time_point last_frame_{};
  std::string backend_;
  std::thread worker_;
};

}  // namespace points_map_surface::sim
