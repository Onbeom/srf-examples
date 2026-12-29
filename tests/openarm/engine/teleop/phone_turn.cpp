#include "engine/teleop/phone_turn.hpp"

#include <algorithm>
#include <cmath>

#include "srf_engine/math.hpp"

namespace openarm {
namespace {

constexpr double kJump = 0.7;     // rad: 메시지 하나 (50 Hz) 사이에 사람은 이만큼 못 돌린다. 폰이 방향을 새로 잡았다
constexpr double kFarthest = 2.6;  // rad (150°): 180° 를 넘으면 팔이 반대쪽으로 돌아간다

// from 에서 to 까지, 폰의 세상의 축으로 (z 위)
srf_engine::msgs::Quaternion between(const srf_engine::msgs::Quaternion& from, const srf_engine::msgs::Quaternion& to) { return srf_engine::math::multiply(to, srf_engine::math::conjugate(from)); }

double size(const srf_engine::msgs::Quaternion& q) { return 2.0 * std::atan2(std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z), std::abs(q.w)); }  // rad, 가까운 쪽으로

}  // namespace

void PhoneTurn::take(const srf_engine::msgs::Imu& imu, double now) {
  const auto& q = imu.orientation;
  const double norm = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
  const bool known = imu.orientation_covariance[0] >= 0.0 && std::abs(norm - 1.0) < 0.05;  // NaN 도 거짓
  std::lock_guard<std::mutex> lock(mutex_);
  if (!known) {
    if (now_) jumped_ = true;  // 다음 방향이 이어진 것인지 알 수 없다
    now_.reset();
    if (!calibration_.done()) calibration_.restart();
    return;
  }
  const auto unit = srf_engine::math::normalize(q);
  if (now_ && size(between(*now_, unit)) > kJump) {
    jumped_ = true;
    if (!calibration_.done()) calibration_.restart();
  }
  now_ = unit;
  at_ = std::min(now, imu.header.stamp);  // 와이파이에서 밀려 늦게 온 방향은 새것이 아니다
  calibration_.take(unit, at_);
}

void PhoneTurn::latch() {
  start_ = now_;
  jumped_ = false;
  if (!now_) return;
  const auto forward = srf_engine::math::rotate(*now_, calibration_.forward());
  ahead_ = std::atan2(forward.y, forward.x);
}

void PhoneTurn::forget(double delay) {
  std::lock_guard<std::mutex> lock(mutex_);
  start_.reset();
  calibration_.start(delay);
}

void PhoneTurn::resume() {
  std::lock_guard<std::mutex> lock(mutex_);
  if (jumped_ || !start_) latch();
  else start_ = now_;
}

std::string PhoneTurn::missing(double now, double timeout) const {
  std::lock_guard<std::mutex> lock(mutex_);
  if (!now_) return "the phone has not told which way it is held";
  if (now - at_ > timeout) return "the phone sends no motion";
  return {};
}

bool PhoneTurn::calibrated() const {
  std::lock_guard<std::mutex> lock(mutex_);
  return calibration_.done();
}

std::string PhoneTurn::calibration() const {
  std::lock_guard<std::mutex> lock(mutex_);
  return calibration_.step();
}

double PhoneTurn::calibration_left() const {
  std::lock_guard<std::mutex> lock(mutex_);
  return calibration_.left();
}

bool PhoneTurn::jumped() const {
  std::lock_guard<std::mutex> lock(mutex_);
  return jumped_;
}

bool PhoneTurn::too_far() const {
  std::lock_guard<std::mutex> lock(mutex_);
  return start_ && now_ && size(between(*start_, *now_)) > kFarthest;
}

srf_engine::msgs::Quaternion PhoneTurn::turn() const {
  std::lock_guard<std::mutex> lock(mutex_);
  if (!start_ || !now_) return {0.0, 0.0, 0.0, 1.0};
  const auto turned = between(*start_, *now_);
  const auto axis = srf_engine::math::rotate(srf_engine::math::from_yaw(-ahead_), {turned.x, turned.y, turned.z});
  return {axis.x, axis.y, axis.z, turned.w};
}

double PhoneTurn::angle() const { return size(turn()); }

}  // namespace openarm
