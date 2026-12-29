#include "engine/arm_check.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <utility>

#include "srf_engine/app_config.hpp"
#include "srf_engine/urdf.hpp"

namespace openarm {
namespace {

using srf_manipulation::Pose;
using srf_manipulation::SelfCollision;

constexpr double kPath = 0.03;  // m: 갈 길에서 두 팔 사이 · 팔과 몸통 사이에 두는 틈. 팔은 무게로 목표보다 처지고 (손에서 몇 cm), 메시는 진짜와 조금 다르다
constexpr double kGuard = 0.012;  // m: 움직이는 내내의 틈. 갈 길의 틈보다 좁아야 허락한 길에서 서지 않는다
constexpr double kPathShoulder = 0.008, kGuardShoulder = 0.004;  // m: 어깨 · 위팔과 몸통. 평소에도 12 – 32 mm 로 붙어 돈다 (URDF 의 메시로 잰 값)

constexpr double kAhead = 0.05;  // s: 멈추라고 한 뒤에도 팔은 더 간다. 이만큼 뒤의 자리까지 틈을 본다

// 팔 하나 안의 쌍은 만든 모양대로 몇 mm 까지 붙는다 (link5 와 link7 은 거의 늘 4 mm 안): 그 둘은 겹치는 것만 본다
srf_manipulation::SelfPadding padding(const srf_engine::UrdfRobot& robot, double wide, double by_shoulder) {
  srf_manipulation::SelfPadding out{.all = 0.004, .pairs = {}};
  const auto side = [](const std::string& link) { return link.starts_with("openarm_left_") ? 1 : link.starts_with("openarm_right_") ? 2 : 0; };
  const auto shoulder = [](const std::string& link) { return link.ends_with("_link0") || link.ends_with("_link1") || link.ends_with("_link2") || link.ends_with("_link3"); };
  for (const auto& a : robot.links) {
    for (const auto& b : robot.links) {
      if (a.name == b.name || a.collisions.empty() || b.collisions.empty()) continue;
      const int sa = side(a.name), sb = side(b.name);
      if (sa != sb) out.pairs[{a.name, b.name}] = (sa == 0 && shoulder(b.name)) || (sb == 0 && shoulder(a.name)) ? by_shoulder : wide;
      if (sa == sb && sa != 0 && ((a.name.ends_with("_link5") && b.name.ends_with("_link7")) || (a.name.ends_with("_link7") && b.name.ends_with("_link5")))) out.pairs[{a.name, b.name}] = 0.0;
    }
  }
  return out;
}

// 다른 손가락은 모터가 없고 첫 손가락을 따라간다 (URDF 의 mimic)
void follow(Pose& pose) {
  for (const char* side : {"openarm_left_", "openarm_right_", "openarm_"}) {
    if (const auto at = pose.find(std::string(side) + "finger_joint1"); at != pose.end()) pose[std::string(side) + "finger_joint2"] = at->second;
  }
}

}  // namespace

std::string text_of(const srf_engine::Json& arms, const char* key, const std::map<std::string, std::string>& packages) {
  if (!arms[key].is_string()) throw std::runtime_error(std::string("arms config: ") + key + " is missing");
  const auto uri = arms[key].as_string();
  const auto path = srf_engine::resolve_package_uri(packages, uri);
  std::ifstream file(path.value_or(uri));
  std::stringstream text;
  if (!file || !(text << file.rdbuf())) throw std::runtime_error("cannot read " + uri + " (is its package in packages? ./make-config.sh finds them in a shell with ROS 2)");
  return text.str();
}

ArmCheck::ArmCheck(const srf_engine::Json& arms, const std::map<std::string, std::string>& packages) {
  const auto urdf = text_of(arms, "urdf", packages), srdf = text_of(arms, "srdf", packages);
  for (const auto& joint : openarm_srf::openarm_joints(urdf)) joints_.push_back(joint.name);
  const auto robot = srf_engine::parse_urdf(urdf);
  far_ = std::make_unique<const SelfCollision>(urdf, srdf, packages, padding(robot, kPath, kPathShoulder));
  near_ = std::make_unique<const SelfCollision>(urdf, srdf, packages, padding(robot, kGuard, kGuardShoulder));
}

std::vector<std::vector<double>> ArmCheck::around(const std::vector<std::string>& names, const std::vector<double>& goal, const srf_manipulation::Pose& now) const {
  if (path(names, {goal}, now).empty()) return {goal};
  const auto side = std::find_if(names.begin(), names.end(), [](const std::string& name) { return name.ends_with("joint2"); });  // 어깨: 팔을 옆으로 벌린다
  if (side == names.end() || goal.size() != names.size()) return {};
  const auto j = static_cast<std::size_t>(side - names.begin());
  std::vector<double> from;
  for (const auto& name : names) {
    const auto at = now.find(name);
    if (at == now.end()) return {};
    from.push_back(at->second);
  }
  for (const double open : {0.5, -0.5, 0.8, -0.8, 0.3, -0.3, 1.1, -1.1}) {  // rad. 안쪽은 몸에 닿아 path() 가 거른다. 넉넉한 것부터: 움직이는 팔은 시킨 자리에서 몇 cm 뒤처진다
    auto out = from, over = goal;
    out[j] += open, over[j] = out[j];
    std::vector<std::vector<double>> way{out, over, goal};
    if (path(names, way, now).empty()) return way;
  }
  return {};
}

std::optional<ArmWalk> ArmCheck::walk(const Pose& now, std::string& error, double nearer) const {
  Pose from;
  for (const auto& joint : joints_) {
    const auto at = now.find(joint);
    if (at == now.end() || !std::isfinite(at->second)) {
      error = "it is not known where " + joint + " is, so nobody can say what the arm would touch";
      return std::nullopt;
    }
    from[joint] = at->second;
  }
  return ArmWalk(*far_, std::move(from), nearer);
}

std::string ArmCheck::path(const std::vector<std::string>& names, const std::vector<std::vector<double>>& points, const Pose& now) const {
  std::string why;
  auto way = walk(now, why);
  for (std::size_t i = 0; way && why.empty() && i < points.size(); ++i) why = way->step(names, points[i]);
  return why;
}

openarm_srf::OpenArmBaseHardware::Guard ArmCheck::guard(std::vector<openarm_srf::Joint> joints) const {
  struct State {
    std::vector<double> last;  // 마지막으로 잰 것. 조용한 관절은 거기 있다고 본다
    std::vector<double> target;  // 앞 바퀴에 시킨 것
    std::optional<SelfCollision::Watch> told, ahead, is;
  };
  return [this, joints = std::move(joints), state = std::make_shared<State>()](const std::vector<double>& target, const std::vector<double>& measured, bool fresh) -> std::string {
    auto& s = *state;
    s.last.resize(joints.size(), std::nan(""));
    if (fresh || s.target.empty()) s.target = target;
    Pose told, ahead, is;
    for (std::size_t i = 0; i < joints.size(); ++i) {
      if (std::isfinite(measured[i])) s.last[i] = measured[i];
      is[joints[i].name] = s.last[i];
      const double to = told[joints[i].name] = std::isfinite(target[i]) ? target[i] : s.last[i];
      const double step = std::isfinite(target[i]) && std::isfinite(s.target[i]) ? target[i] - s.target[i] : 0.0, most = joints[i].max_speed * kAhead;  // 조용하다 돌아온 관절은 건너뛴 것이지 그 빠르기로 가는 것이 아니다
      ahead[joints[i].name] = to + std::clamp(step * kAhead / kCycle, -most, most);
    }
    s.target = target;
    if (std::any_of(s.last.begin(), s.last.end(), [](double at) { return !std::isfinite(at); })) return {};  // 아직 자세를 다 모른다: path() 가 그동안 아무 길도 안 내준다
    follow(told), follow(ahead), follow(is);
    if (fresh || !s.is) {
      s.told.emplace(*near_, told), s.ahead.emplace(*near_, ahead), s.is.emplace(*near_, is);  // 저마다 제 자리에서: 멈춰 있던 팔은 시킨 자리보다 처져 있어, 잰 자리에서 시작하면 풀자마자 시킨 자리가 "다가온 것" 이 되어 다시 선다
      return {};
    }
    if (auto why = s.is->step(is); !why.empty()) return why;
    if (auto why = s.told->step(told); !why.empty()) return why;
    return s.ahead->step(ahead);
  };
}

}  // namespace openarm
