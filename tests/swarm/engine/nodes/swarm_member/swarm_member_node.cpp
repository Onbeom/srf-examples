#include "engine/nodes/swarm_member/swarm_member_node.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>

#include "srf_engine/util/json.hpp"

namespace swarm {
using srf_engine::Json;

namespace {
constexpr double kPeriod = 0.05;    // s
constexpr double kLost = 0.5;       // s
constexpr double kLand = 0.05;      // 남은 배터리
constexpr double kHold = 2.5;      // 1/s: 바람 0.15 m/s 에 6 cm 밀린다. 비행 컨트롤러가 0.15 초 늦게 따라오므로 더 크면 출렁인다
constexpr double kNear = 0.55;      // m: 이보다 가까우면 밀려난다
double steady() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
double length(const Vec3& v) { return std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); }
std::optional<Vec3> triple(const Json& json) {
  if (!json.is_array() || json.as_array().size() != 3) return std::nullopt;
  const auto& p = json.as_array();
  const Vec3 out{p[0].as_double(), p[1].as_double(), p[2].as_double()};
  return std::isfinite(length(out)) ? std::optional(out) : std::nullopt;
}
}  // namespace

SwarmMemberNode::SwarmMemberNode(srf_engine::Context& context, FlightDevice& flight, LightDevice* light, BatteryDevice* battery, double top_speed) : Node(context, "swarm_member"), flight_(flight), light_(light), battery_(battery), top_speed_(top_speed) {
  publisher_ = create_publisher<srf_engine::msgs::PoseStamped>("swarm/pose");
  subscription_ = subscribe<srf_engine::msgs::String>("swarm/command", [this](const srf_engine::msgs::String& text) { command(text); });
  home_publisher_ = create_publisher<srf_engine::msgs::PoseStamped>("swarm/home", srf_engine::QOS_LATCHED);
  devices_publisher_ = create_publisher<srf_engine::msgs::String>("swarm/devices");
  timer_ = create_timer(kPeriod, [this] { tick(); });
}

std::string SwarmMemberNode::leader() const {
  std::lock_guard<std::mutex> lock(mutex_);
  return leader_;
}

void SwarmMemberNode::command(const srf_engine::msgs::String& text) {
  const auto json = Json::parse(text.data);
  if (!json) return;
  const Json &units = (*json)["units"], &me = units[context().name()];
  if (!me.contains("goal")) return;  // 내 조장이 아니다
  others_.clear();
  for (const auto& [name, unit] : units.as_object())
    if (const auto at = triple(unit["p"]); at && name != context().name()) others_[name] = *at;
  heard_ = steady();
  if (const auto led = triple(me["led"]); led && light_ != nullptr) light_->set_color(*led);
  {
    const std::string leader = (*json)["leader"].as_string();
    std::lock_guard<std::mutex> lock(mutex_);
    if (leader != leader_) logger().info("leader: %s", leader.c_str());
    leader_ = leader;
  }
  if (landing_) return;
  const double now = heard_;
  const auto goal = triple(me["goal"]);
  goal_velocity_ = {};
  if (goal && goal_ && now - goal_when_ < 0.5 && now > goal_when_) {  // 자리가 움직이는 빠르기: 뒤처지지 않게 미리 낸다
    for (int i = 0; i < 3; ++i) goal_velocity_[i] = ((*goal)[i] - (*goal_)[i]) / std::max(0.05, now - goal_when_);
    if (length(goal_velocity_) > top_speed_) goal_velocity_ = {};  // 새 명령으로 뛴 것
  }
  if (goal) goal_ = *goal;
  goal_when_ = now;
}

void SwarmMemberNode::tick() {
  if (ticks_++ % 2 == 0) {  // 시킨 것이 아니라 장치에서 읽은 것
    const auto color = light_ != nullptr ? light_->color() : std::nullopt;
    const auto battery = battery_ != nullptr ? battery_->battery() : std::nullopt;
    Json out = Json::object(), rgb = Json::array();
    if (color) for (const double value : *color) rgb.push(std::round(value * 1000.0) / 1000.0);
    out["light"] = color ? rgb : Json(nullptr);
    out["battery"] = battery ? Json(std::round(battery->charge * 1000.0) / 1000.0) : Json(nullptr);
    out["voltage"] = battery ? Json(std::round(battery->voltage * 100.0) / 100.0) : Json(nullptr);
    devices_publisher_.publish(srf_engine::msgs::String{out.dump()});
    if (battery && battery->charge < kLand && !landing_ && goal_) {
      landing_ = true;
      logger().warn("battery %.0f %%: landing here", battery->charge * 100.0);
    }
  }
  const auto place = flight_.position();
  if (!place) return flight_.set_velocity({});  // 자리를 모르면 날지 않는다: 조용한 드론이 된다
  const Vec3 at = *place;
  if (!home_) {
    home_ = at;
    srf_engine::msgs::PoseStamped home;
    home.header.frame_id = "world", home.pose.position = {at[0], at[1], at[2]};
    home_publisher_.publish(home);
  }
  srf_engine::msgs::PoseStamped pose;
  pose.header = {context().now(), "world"};
  pose.pose.position = {at[0], at[1], at[2]};
  publisher_.publish(pose);
  if (ticks_ % 2 == 0) {  // ponytail: 머리 방향은 내지 않는다 (떼는 방향을 쓰지 않는다)
    srf_engine::msgs::TransformStamped ground, up;
    ground.header = {pose.header.stamp, "map"}, ground.child_frame_id = "base_footprint", ground.transform.translation = {at[0], at[1], 0.0};
    up.header = {pose.header.stamp, "base_footprint"}, up.child_frame_id = "base_link", up.transform.translation = {0.0, 0.0, at[2]};
    tf_.send_transform({ground, up});
  }

  const bool lost = steady() - heard_ > kLost;
  if (lost && !lost_ && goal_) goal_ = at, goal_velocity_ = {};  // 그 자리에
  lost_ = lost;
  if (landing_) {
    if (landed_from_ == Vec3{}) landed_from_ = at;
    goal_ = Vec3{landed_from_[0], landed_from_[1], std::min(at[2], std::max((*home_)[2], at[2] - 0.4))}, goal_velocity_ = {};
  }
  if ((lost || landing_) && light_ != nullptr) light_->set_color({1.0, 0.05, 0.05});
  if (!goal_) return flight_.set_velocity({});
  Vec3 v{};
  Vec3 off{};
  for (int i = 0; i < 3; ++i) off[i] = (*goal_)[i] - at[i], v[i] = goal_velocity_[i] + kHold * off[i];
  error_ = length(off);
  if (!lost) {
    for (const auto& [name, other] : others_) {
      const Vec3 away{at[0] - other[0], at[1] - other[1], at[2] - other[2]};
      const double d = length(away);
      if (d >= kNear || d < 1e-6) continue;
      const double push = 3.0 * (kNear - d) / d;
      for (int i = 0; i < 3; ++i) v[i] += push * away[i];
      v[0] -= 0.4 * push * away[1], v[1] += 0.4 * push * away[0];  // 마주 보면 둘 다 같은 쪽으로 비켜 돈다
    }
  }
  const double fast = length(v);
  if (fast > top_speed_)
    for (double& value : v) value *= top_speed_ / fast;
  flight_.set_velocity(v);
}

}  // namespace swarm
