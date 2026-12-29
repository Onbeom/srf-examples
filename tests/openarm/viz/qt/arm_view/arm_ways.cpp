#include "viz/qt/arm_view/arm_ways.hpp"

#include <algorithm>

namespace openarm::qt {
namespace {

constexpr double kAhead = 3.0;  // 팔보다 이만큼 빨리 달려간다
constexpr std::size_t kPoints = 40;
constexpr std::chrono::seconds kNoWayShown{6};

}  // namespace

ArmWays::ArmWays(ArmMover& mover, srf_viz::qt::RobotModel& robot)
    : mover_(mover), robot_(robot), told_(mover.unreachable.connect([this](const std::vector<srf_manipulation::Pose>& poses) { no_way_ = poses, no_way_until_ = Clock::now() + kNoWayShown; })) {}

srf_manipulation::Joints ArmWays::at(const srf_engine::msgs::control::JointTrajectory& trajectory, double time) {
  srf_manipulation::Joints q;
  const auto& points = trajectory.points;
  if (points.empty()) return q;
  const auto next = std::ranges::find_if(points, [time](const auto& point) { return point.time_from_start > time; });
  if (next == points.end() || next == points.begin()) {
    const auto& stand = next == points.end() ? points.back() : points.front();
    q.assign(stand.positions.begin(), stand.positions.end());
    return q;
  }
  const auto& before = *(next - 1);
  const double part = (time - before.time_from_start) / (next->time_from_start - before.time_from_start);
  for (std::size_t i = 0; i < before.positions.size(); ++i) q.push_back(before.positions[i] + (next->positions[i] - before.positions[i]) * part);
  return q;
}

std::vector<srf_engine::msgs::Vector3> ArmWays::hand_way(const srf_engine::msgs::control::JointTrajectory& trajectory, const ArmHandle& arm) {
  std::vector<srf_engine::msgs::Vector3> out;
  const auto& points = trajectory.points;
  const std::size_t every = points.size() / kPoints + 1;
  for (std::size_t i = 0; i < points.size(); ++i) {
    if (i % every != 0 && i + 1 != points.size()) continue;
    srf_manipulation::Joints q;
    q.assign(points[i].positions.begin(), points[i].positions.end());
    out.push_back(arm.hand(q));
  }
  return out;
}

std::vector<srf_viz::qt::SceneView::Ghost> ArmWays::ghosts() {
  std::vector<srf_viz::qt::SceneView::Ghost> out;
  for (const auto& [controller, run] : mover_.runs()) {
    const auto& trajectory = run.plan.trajectory;
    const auto q = at(trajectory, kAhead * std::chrono::duration<double>(Clock::now() - run.since).count());
    srf_manipulation::Pose pose;
    for (std::size_t i = 0; i < q.size() && i < trajectory.joint_names.size(); ++i) pose[trajectory.joint_names[i]] = q[i];
    out.push_back(ghost(pose, kGhost));
  }
  if (Clock::now() < no_way_until_)
    for (const auto& pose : no_way_) out.push_back(ghost(pose, kNoWay));
  return out;
}

void ArmWays::draw(QPainter& painter, const srf_viz::qt::SceneView& scene, const std::string& root, const std::vector<ArmHandle>& arms) {
  for (const auto& [controller, run] : mover_.runs()) {
    const auto arm = std::ranges::find(arms, controller, &ArmHandle::controller);
    if (arm == arms.end()) continue;
    auto& way = ways_[controller];
    if (way.plan != run.plan.id) way = {run.plan.id, hand_way(run.plan.trajectory, *arm)};
    scene.draw_way(painter, root, way.points, QColor(kGhost), 3.0);
  }
}

}  // namespace openarm::qt
