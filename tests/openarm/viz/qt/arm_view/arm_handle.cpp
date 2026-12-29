#include "viz/qt/arm_view/arm_handle.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

#include "srf_engine/math.hpp"
#include "srf_engine/urdf.hpp"
#include "srf_viz/core/i18n.hpp"
#include "viz/core/joint_limits.hpp"

namespace openarm::qt {
namespace {

constexpr double kTurnWeight = 0.3;             // 손의 1 rad 를 몇 m 로 세나
constexpr double kNearM = 0.002, kNearRad = 0.01;  // 이만큼 가까우면 다 왔다

bool near(const srf_engine::msgs::Transform& a, const srf_engine::msgs::Transform& b) {
  const auto way = srf_engine::math::compose(srf_engine::math::inverse(a), b);
  return std::hypot(way.translation.x, way.translation.y, way.translation.z) < kNearM && 2.0 * std::acos(std::min(1.0, std::abs(way.rotation.w))) < kNearRad;
}

}  // namespace

std::vector<ArmHandle> ArmHandle::of(const std::string& urdf, const ArmsConfig& arms, ArmMover& mover) {
  std::vector<ArmHandle> out;
  srf_engine::UrdfRobot robot;
  try {
    robot = srf_engine::parse_urdf(urdf);
  } catch (const std::exception&) {
    return out;
  }
  const auto limits = JointLimits::of(urdf);
  for (const auto& [name, own] : arms.controllers()) {
    std::string error;
    if (own.tip.empty()) continue;
    auto chain = srf_manipulation::ArmChain::from_urdf(robot, arms.root_frame(), own.tip, own.joints, error);
    if (!chain) continue;  // 다른 로봇의 글이다
    ArmHandle arm(name, std::move(*chain), mover);
    for (const auto& [other, gripper] : arms.controllers()) {
      if (!gripper.tip.empty() || gripper.joints.empty() || gripper.joints.front().find(arm.side_ + "_") == std::string::npos) continue;
      if (const auto found = limits.find(gripper.joints.front()); found != limits.end()) arm.finger_ = Finger{found->first, found->second.upper};
    }
    out.push_back(std::move(arm));
  }
  return out;
}

ArmHandle::ArmHandle(std::string controller, srf_manipulation::ArmChain chain, ArmMover& mover)
    : controller_(std::move(controller)), side_(chain.joint_names.front().find("left_") != std::string::npos ? "left" : "right"), chain_(std::move(chain)), mover_(&mover) {
  handle_.size = 0.14, handle_.ahead = 2, handle_.across = 1;
}

srf_manipulation::Pose ArmHandle::pose(const srf_manipulation::Joints& q) const {
  srf_manipulation::Pose out;
  for (std::size_t i = 0; i < q.size(); ++i) out[chain_.joint_names[i]] = q[i];
  return out;
}

std::optional<srf_manipulation::Joints> ArmHandle::aim() const {
  srf_manipulation::Joints q;
  for (const auto& joint : chain_.joint_names) {
    const auto to = mover_->goal(joint);
    if (!to) return std::nullopt;
    q.push_back(*to);
  }
  return q;
}

std::optional<srf_manipulation::Joints> ArmHandle::joints(const srf_manipulation::Pose& from) const {
  srf_manipulation::Joints q;
  for (const auto& joint : chain_.joint_names) {
    const auto at = from.find(joint);
    if (at == from.end()) return std::nullopt;
    q.push_back(at->second);
  }
  return q;
}

std::optional<ArmHandle::Transform> ArmHandle::tip() const {
  if (target_) return target_;
  auto q = aim();
  if (!q) q = now();
  return q ? std::optional(chain_.fk(*q)) : std::nullopt;
}

std::optional<srf_viz::qt::TipHandle::Grip> ArmHandle::grip() const {
  if (!finger_) return std::nullopt;
  auto open = opened_ ? opened_ : mover_->goal(finger_->joint);
  if (const auto at = now_.find(finger_->joint); !open && at != now_.end()) open = at->second;
  if (!open) return std::nullopt;
  const double shown = std::max(0.0, *open);
  return srf_viz::qt::TipHandle::Grip{shown, finger_->most, QString::fromStdString(srf_viz::i18n::text("openarm.grip_mm", std::to_string(std::lround(shown * 1000.0))))};
}

void ArmHandle::drag(const srf_viz::qt::TipHandle::Eye& eye, Part part, QPointF from, QPointF to) {
  const auto at = tip();
  if (!at) return;
  if (part.kind == srf_viz::qt::TipHandle::Kind::Finger) {
    if (const auto held = grip()) opened_ = handle_.open(eye, *at, *held, part.which, to - from);
    return;
  }
  target_ = handle_.drag(eye, *at, part, from, to);
  auto seed = goal_ && goal_->reached ? std::optional(goal_->q) : aim();
  if (!seed) seed = now();
  if (!seed) return;
  auto q = chain_.nearest(*target_, *seed, kTurnWeight);
  const bool reached = near(chain_.fk(q), *target_);
  goal_ = Goal{std::move(q), reached};
}

bool ArmHandle::open_gripper() {
  const auto opened = std::exchange(opened_, std::nullopt);
  if (!opened || !finger_) return true;
  mover_->slide(finger_->joint, *opened);
  return mover_->driving();
}

std::optional<ArmHandle::Hit> ArmHandle::pick(const srf_viz::qt::TipHandle::Eye& eye, QPointF at) const {
  const auto place = tip();
  const auto part = place ? handle_.pick(eye, *place, grip(), at) : std::nullopt;
  if (!part) return std::nullopt;
  const auto& p = place->translation;
  return Hit{*part, p.x * eye.away.x + p.y * eye.away.y + p.z * eye.away.z};
}

void ArmHandle::draw(QPainter& painter, const srf_viz::qt::TipHandle::Eye& eye, std::optional<Part> lit) const {
  if (const auto at = tip()) handle_.draw(painter, eye, *at, grip(), lit, QString::fromStdString(srf_viz::tr(("openarm." + side_).c_str())));
}

}  // namespace openarm::qt
