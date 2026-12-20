#pragma once

// 시뮬레이터 로봇의 스캔을 LDS-03 실기 장치처럼 보이게 하는 어댑터 (recycling-ws 의 SimulatorLds 자리).
// 거리 잡음 · 빠지는 빔은 로봇 모델 (srf_simulator::robots::robotis::TurtleBot3WafflePi) 이 만든다 — 여기는 값만 전달한다.
#include <atomic>
#include <chrono>
#include <cstdint>
#include <mutex>
#include <optional>
#include <string>

#include "lds03_srf/lds_device.hpp"
#include "srf_simulator/robots/robotis/turtlebot3_waffle_pi/turtlebot3_waffle_pi.hpp"

class SimulatorLds final : public lds03_srf::LdsDevice {
 public:
  explicit SimulatorLds(srf_simulator::robots::robotis::TurtleBot3WafflePi& robot) {
    robot.set_scan_callback([this](const srf_engine::msgs::LaserScan& scan) {
      std::lock_guard<std::mutex> lock(mutex_);
      scan_ = scan;
      ++scans_;
      last_scan_ = std::chrono::steady_clock::now();
    });
  }

  void start() override { connected_.store(true); }
  void stop() override { connected_.store(false); }
  void connect() override { connected_.store(true); }
  void disconnect() override { connected_.store(false); }
  [[nodiscard]] bool is_connected() const override { return connected_.load(); }

  [[nodiscard]] std::optional<srf_engine::msgs::LaserScan> take_scan(double stamp) override {
    std::lock_guard<std::mutex> lock(mutex_);
    auto scan = std::move(scan_);
    scan_.reset();
    if (scan) scan->header.stamp = stamp;
    return scan;
  }
  [[nodiscard]] std::uint64_t scans() const override {
    std::lock_guard<std::mutex> lock(mutex_);
    return scans_;
  }
  [[nodiscard]] std::uint64_t bad_packets() const override { return 0; }
  [[nodiscard]] double scan_age() const override {
    std::lock_guard<std::mutex> lock(mutex_);
    return scans_ == 0 ? 1e9 : std::chrono::duration<double>(std::chrono::steady_clock::now() - last_scan_).count();
  }
  [[nodiscard]] const std::string& port() const override { return port_; }

 private:
  std::atomic<bool> connected_{true};
  std::string port_ = "sim";
  mutable std::mutex mutex_;
  std::optional<srf_engine::msgs::LaserScan> scan_;
  std::uint64_t scans_ = 0;
  std::chrono::steady_clock::time_point last_scan_{};
};
