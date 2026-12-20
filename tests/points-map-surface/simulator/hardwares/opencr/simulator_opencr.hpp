#pragma once

// 시뮬레이터 로봇 (srf_simulator::robots::robotis::TurtleBot3WafflePi, 팔이 있으면 TurtleBotManipulator) 을 OpenCR 실기 장치처럼 보이게 하는 어댑터 (recycling-ws 의 SimulatorOpenCr 자리).
// 바퀴 미끄러짐 · 엔코더 · IMU 잡음은 로봇 모델이 만든다 — 여기는 실기 OpenCR 처럼 값만 전달한다.
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <mutex>
#include <optional>
#include <string>

#include "opencr_srf/opencr_device.hpp"
#include "srf_simulator/robots/robotis/turtlebot3_waffle_pi/turtlebot3_waffle_pi.hpp"
#include "srf_simulator/robots/robotis/turtlebot3_manipulation/turtlebot3_manipulation.hpp"

class SimulatorOpenCr final : public opencr_srf::OpenCrDevice {
 public:
  explicit SimulatorOpenCr(srf_simulator::robots::robotis::TurtleBot3WafflePi& robot, srf_simulator::robots::robotis::TurtleBot3Manipulation* arm = nullptr) : robot_(robot), arm_(arm) {
    robot_.set_imu_callback([this](const srf_engine::msgs::Imu& imu) {
      std::lock_guard<std::mutex> lock(imu_mutex_);
      imu_ = imu;
    });
  }

  void start() override { connected_.store(true); }
  void stop() override { connected_.store(false); }
  void connect() override { connected_.store(true); }
  void disconnect() override { connected_.store(false); }
  [[nodiscard]] bool is_connected() const override { return connected_.load(); }

  void write(const srf_engine::msgs::Twist& command) override { robot_.set_command(command); }
  // shortcut: 팔 명령은 받지 않는다 (engine 에 팔 컨트롤러가 없고 팔은 시뮬레이터 패널이 직접 움직인다), 팔 컨트롤러 · MoveIt 을 붙이면 arm_->set_arm_target 으로
  void write_arm(const std::array<double, 5>&) override {}
  void set_arm_torque(bool) override {}
  void buzzer(int, int) override {}
  void reboot_arm(const std::array<bool, 5>&) override {}
  void tick() override {}

  [[nodiscard]] std::optional<srf_engine::msgs::Imu> consume_imu() override {
    std::lock_guard<std::mutex> lock(imu_mutex_);
    auto imu = std::move(imu_);
    imu_.reset();
    return imu;
  }
  [[nodiscard]] opencr_srf::ArmStatus arm_status() const override {
    opencr_srf::ArmStatus status;
    if (arm_ == nullptr) return status;  // 팔 없음
    const auto measured = arm_->arm_state().position;  // 잰 관절 넷 + 그리퍼
    for (std::size_t i = 0; i < status.position.size() && i < measured.size(); ++i) status.position[i] = measured[i];
    status.temperature.fill(30.0);
    status.error.fill(0);
    status.present = true;
    return status;
  }
  [[nodiscard]] double left_position() const override { return robot_.left_position(); }
  [[nodiscard]] double right_position() const override { return robot_.right_position(); }
  [[nodiscard]] double left_velocity() const override { return robot_.left_velocity(); }
  [[nodiscard]] double right_velocity() const override { return robot_.right_velocity(); }
  [[nodiscard]] std::optional<opencr_srf::BoardStatus> status() const override {
    opencr_srf::BoardStatus board;
    const double left = robot_.left_velocity(), right = robot_.right_velocity(), load = std::abs(left) + std::abs(right);
    board.left_position = robot_.left_position(), board.right_position = robot_.right_position();
    board.left_velocity = left, board.right_velocity = right;
    board.left_current = 0.18 + std::abs(left) * 0.55, board.right_current = 0.18 + std::abs(right) * 0.55;
    board.left_temperature = board.right_temperature = 29.0 + load * 4.0;
    board.battery_voltage = std::clamp(12.4 - load * 0.12, 10.5, 12.6);
    board.uptime_ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started_).count();
    return board;
  }
  [[nodiscard]] double status_age() const override { return 0.0; }
  [[nodiscard]] std::uint64_t error_count() const override { return 0; }
  [[nodiscard]] std::uint64_t bad_lines() const override { return 0; }
  [[nodiscard]] std::string last_error() const override { return {}; }
  [[nodiscard]] const std::string& port() const override { return port_; }

 private:
  srf_simulator::robots::robotis::TurtleBot3WafflePi& robot_;
  srf_simulator::robots::robotis::TurtleBot3Manipulation* arm_;
  std::atomic<bool> connected_{true};
  std::string port_ = "sim";
  std::chrono::steady_clock::time_point started_{std::chrono::steady_clock::now()};
  std::mutex imu_mutex_;
  std::optional<srf_engine::msgs::Imu> imu_;
};
