#include "viz/core/arms_model.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <tuple>
#include <utility>

#include "srf_viz/core/i18n.hpp"

namespace openarm {
namespace {

using srf_viz::core::Tone;

std::string fixed(double value, int digits) {
  char text[32];
  std::snprintf(text, sizeof(text), "%.*f", digits, value);
  return text;
}

}  // namespace

std::string ArmsModel::Joint::value() const {
  const auto shown = limits.value_or(JointLimits{});
  return fixed(position * shown.scale(), 1) + (shown.linear ? " " : "") + shown.unit();
}

std::string ArmsModel::Joint::load() const {
  if (!effort || !std::isfinite(*effort)) return {};
  return fixed(*effort, std::abs(*effort) < 10.0 ? 2 : 1) + " " + limits.value_or(JointLimits{}).effort_unit();
}

Tone ArmsModel::Joint::load_tone() const {
  if (!effort || !limits || limits->effort <= 0.0) return Tone::Dim;
  const double part = std::abs(*effort) / limits->effort;
  return part > 0.9 ? Tone::Error : part > 0.6 ? Tone::Warn : Tone::Dim;
}

ArmsModel::ArmsModel(srf_engine::Context& context, const ArmsConfig& arms, const ArmCheck* check, srf_viz::core::Dispatcher& screen)
    : phones_(context, "iphone_imu_arm_teleop"), teleop_(context, arms, check, &phones_), mover_(teleop_, screen), told_(mover_.told.connect([this](const std::string& text) { note_ = text; })) {
  for (const auto& [controller, own] : arms.controllers()) {
    for (const auto& name : own.joints) {
      const std::string side = name.find("left_") != std::string::npos ? "left" : name.find("right_") != std::string::npos ? "right" : "other";
      const auto at = side == "other" ? std::string::npos : name.find(side + "_");
      known_.push_back({.name = name, .side = side, .label = own.tip.empty() ? "" : at == std::string::npos ? name : name.substr(at + side.size() + 1), .limits = {}, .effort = {}, .goal = {}, .torque = {}, .error = {}});
    }
  }
  std::ranges::sort(known_, {}, [](const Joint& joint) { return std::tuple(joint.side, joint.label.empty(), joint.name); });
}

void ArmsModel::follow(const std::string& app, const srf_engine::net::AppFilter& to) {
  if (app_ == app) return;
  app_ = app;
  mover_.follow(to);
  state_.reset(), urdf_.reset(), status_.reset();
  limits_.clear(), joints_.clear();
  heard_ = {};
}

void ArmsModel::hear(const std::shared_ptr<const srf_engine::msgs::JointState>& state, const std::shared_ptr<const srf_engine::msgs::String>& urdf) {
  if (urdf != urdf_) urdf_ = urdf, limits_ = JointLimits::of(urdf ? urdf->data : std::string());
  if (!state || state == state_) return;
  state_ = state;
  heard_ = std::chrono::steady_clock::now();
  srf_manipulation::Pose at;
  for (std::size_t i = 0; i < state->name.size() && i < state->position.size(); ++i) at[state->name[i]] = state->position[i];
  mover_.hear(std::move(at), limits_);
}

void ArmsModel::status(std::optional<srf_engine::msgs::DiagnosticStatus> status) { status_ = std::move(status); }

void ArmsModel::tick() {
  mover_.tick();
  read();
}

void ArmsModel::read() {
  joints_.clear();
  if (!state_) return;
  for (auto joint : known_) {
    const auto at = std::ranges::find(state_->name, joint.name);
    const auto i = static_cast<std::size_t>(at - state_->name.begin());
    if (at == state_->name.end() || i >= state_->position.size()) continue;
    if (joint.label.empty()) joint.label = srf_viz::tr("openarm.gripper");
    if (const auto limits = limits_.find(joint.name); limits != limits_.end()) joint.limits = limits->second;
    joint.position = state_->position[i];
    if (i < state_->effort.size()) joint.effort = state_->effort[i];
    joint.goal = mover_.goal(joint.name);
    if (const auto torque = said(joint.name + "/torque"); !torque.empty()) joint.torque = torque == "on";
    joint.error = said(joint.name + "/error");
    joints_.push_back(std::move(joint));
  }
}

std::string ArmsModel::said(const std::string& key) const {
  if (status_)
    for (const auto& value : status_->values)
      if (value.key == key) return value.value;
  return {};
}

bool ArmsModel::silent() const { return !state_ || std::chrono::steady_clock::now() - heard_ > ArmMover::kSilent; }

ArmsModel::Said ArmsModel::link() const {
  if (!state_) return {srf_viz::tr("openarm.waiting"), Tone::Warn};
  if (!silent()) return {srf_viz::tr("openarm.connected"), Tone::Good};
  return {srf_viz::i18n::text("openarm.silent", std::to_string(std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now() - heard_).count())), Tone::Error};
}

ArmsModel::Said ArmsModel::trouble() const {
  if (!status_ || status_->level == 0) return {};
  return {status_->message, status_->level > 1 ? Tone::Error : Tone::Warn};
}

std::optional<bool> ArmsModel::torque() const {
  const auto state = said("state");
  return state.empty() ? std::nullopt : std::optional(state == "active");
}

}  // namespace openarm
