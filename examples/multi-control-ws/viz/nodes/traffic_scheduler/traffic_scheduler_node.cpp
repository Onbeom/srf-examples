#include "nodes/traffic_scheduler/traffic_scheduler_node.hpp"

#include <chrono>
#include <cmath>
#include <cstdio>

#include "srf_engine/math.hpp"
#include "srf_engine/net/origin.hpp"
#include "srf_engine/util/i18n.hpp"

namespace multi_control {

namespace {
double wall_now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
}  // namespace

TrafficSchedulerNode::TrafficSchedulerNode(srf_engine::Context& context, fleet::Graph graph)
    : Node(context, "traffic_scheduler"), graph_(std::move(graph)), nav_(*this, srf_nav::NAVIGATE_TO_POSE_ACTION), thread_([this] { loop(); }) {}

TrafficSchedulerNode::~TrafficSchedulerNode() {
  stop_ = true;
  thread_.join();
}

void TrafficSchedulerNode::place(const std::string& name, const std::string& vertex) {
  std::lock_guard<std::mutex> lock(mutex_);
  auto& robot = robots_[name];
  if (robot.at >= 0) return;
  robot.at = graph_.find(vertex);
  robot.mutexes = mutexes_for(robot.at, -1);
}

bool TrafficSchedulerNode::assign(const std::string& name, const std::string& goal, const std::string& order, std::function<void()> done) {
  {
    std::lock_guard<std::mutex> lock(mutex_);
    auto& robot = robots_[name];
    if (robot.lost || robot.at < 0 || robot.heading >= 0 || !robot.path.empty()) return false;
    auto path = graph_.path(robot.at, graph_.find(goal));
    if (path.empty()) return false;
    path.erase(path.begin());  // 지금 정점
    if (!path.empty()) {
      robot.path = std::move(path), robot.order = order, robot.goal = goal, robot.done = std::move(done), robot.waiting.clear();
      return true;
    }
  }
  if (done) done();  // 이미 그 자리 (잠금 밖에서 — 부르는 쪽이 자기 잠금을 잡고 있어도 엉키지 않게)
  return true;
}

void TrafficSchedulerNode::cancel_all() {
  std::lock_guard<std::mutex> lock(mutex_);
  for (auto& [name, robot] : robots_) {
    robot.path.clear(), robot.done = nullptr, robot.order.clear(), robot.goal.clear();
    if (robot.lost) {
      robot.stopped = true;  // 자리는 막아 둔 채 그대로, 다시 붙어도 저절로 가지 않게
    } else {
      robot.waiting.clear();
      if (!robot.handle) robot.heading = -1;  // 다시 붙어 가던 차선을 다시 보내려던 로봇
    }
    if (robot.handle) {
      srf_engine::net::detail::PublishTargetScope scope(srf_engine::net::app_named(name));  // 그 로봇의 bt_navigator 에게만 (ActionClient 에 받을 App 인자가 없다 — srf-viz web_rpc 와 같은 방법)
      try {
        nav_.cancel(robot.handle->goal_id());
      } catch (const std::exception&) {
      }
    }
  }
}

void TrafficSchedulerNode::remove(const std::string& name) {
  std::lock_guard<std::mutex> lock(mutex_);
  robots_.erase(name);
}

void TrafficSchedulerNode::hold(const std::string& name) {
  std::lock_guard<std::mutex> lock(mutex_);
  const auto it = robots_.find(name);
  if (it == robots_.end()) return;
  auto& robot = it->second;
  // 주문은 버린다 (배차가 다른 로봇에게 넘기거나, 다시 붙으면 이 로봇에게 다시 준다). 로봇은 받은 구간 목표를 계속한다 (ROS 2 와 같다) — 끝 정점까지 가거나 그 사이에 있다
  robot.stopped = robot.path.empty();  // 가는 중인데 남은 정점이 없다 = 끊기기 바로 전에 멈추라고 했다
  robot.lost = true, robot.path.clear(), robot.done = nullptr, robot.order.clear(), robot.goal.clear(), robot.handle.reset();
  const auto vname = [this](int v) { return graph_.vertices()[static_cast<std::size_t>(v)].name; };
  robot.waiting = robot.at < 0        ? std::string(srf_engine::i18n::english("multi-control-ws.traffic_scheduler.disconnected_off_the_graph"))
                  : robot.heading < 0 ? std::string(srf_engine::i18n::english("multi-control-ws.traffic_scheduler.disconnected_its_vertex_stays")) + ": " + vname(robot.at)
                                      : std::string(srf_engine::i18n::english("multi-control-ws.traffic_scheduler.disconnected_its_lane_stays")) + ": " + vname(robot.at) + " → " + vname(robot.heading);
}

bool TrafficSchedulerNode::resume(const std::string& name) {
  std::lock_guard<std::mutex> lock(mutex_);
  const auto it = robots_.find(name);
  if (it == robots_.end() || !it->second.lost) return false;
  // 가던 차선이 있으면 걸음이 끝 정점을 다시 보낸다 (끊긴 동안 취소됐거나 결과를 못 받았다 — 이미 닿았으면 바로 성공)
  if (it->second.stopped) it->second.heading = -1;
  it->second.lost = false, it->second.retry_at = 0.0, it->second.waiting.clear();
  return true;
}

std::set<std::string> TrafficSchedulerNode::mutexes_for(int vertex, int from) const {
  std::set<std::string> out;
  if (vertex >= 0 && !graph_.vertices()[static_cast<std::size_t>(vertex)].mutex.empty()) out.insert(graph_.vertices()[static_cast<std::size_t>(vertex)].mutex);
  if (const auto* lane = graph_.lane(from, vertex); lane != nullptr && !lane->mutex.empty()) out.insert(lane->mutex);
  return out;
}

std::string TrafficSchedulerNode::vertex_user(const std::string& name, int vertex) const {
  for (const auto& [other, robot] : robots_) {
    if (other != name && (robot.at == vertex || robot.heading == vertex)) return other;
  }
  return {};
}

std::string TrafficSchedulerNode::mutex_user(const std::string& name, const std::string& mutex) const {
  for (const auto& [other, robot] : robots_) {
    if (other != name && robot.mutexes.count(mutex) != 0) return other;
  }
  return {};
}

bool TrafficSchedulerNode::is_lost(const std::string& name) const {
  const auto it = robots_.find(name);
  return it != robots_.end() && it->second.lost;
}

bool TrafficSchedulerNode::send_segment(const std::string& name, Robot& robot, int next) {
  const auto& from = graph_.vertices()[static_cast<std::size_t>(robot.at)];
  const auto& to = graph_.vertices()[static_cast<std::size_t>(next)];
  srf_nav::NavigateToPoseGoal goal;
  goal.pose.header.frame_id = "map";
  goal.pose.header.stamp = now();
  goal.pose.pose.position = {to.x, to.y, 0.0};
  // 방향: 차선을 따라 (마지막 정점이면 들어온 방향 그대로)
  goal.pose.pose.orientation = srf_engine::math::from_yaw(std::atan2(to.y - from.y, to.x - from.x));
  try {
    srf_engine::net::detail::PublishTargetScope scope(srf_engine::net::app_named(name));  // 그 로봇의 bt_navigator 에게만 (ActionClient 에 받을 App 인자가 없다 — srf-viz web_rpc 와 같은 방법)
    robot.handle = nav_.send_goal(goal);
  } catch (const std::exception& error) {
    std::fprintf(stderr, "%s\n", srf_engine::i18n::text("multi-control-ws.traffic_scheduler.traffic_scheduler_not_sent", name.c_str(), to.name.c_str(), error.what()).c_str());
    robot.handle.reset();
    return false;
  }
  return robot.handle && robot.handle->accepted();
}

void TrafficSchedulerNode::step() {
  std::vector<std::function<void()>> arrived;  // 도착 콜백은 잠금을 놓은 뒤에 부른다 (디스패처가 자기 잠금을 잡고 assign 을 부르면 엉킨다)
  std::unique_lock<std::mutex> lock(mutex_);
  const double t = wall_now();
  for (auto& [name, robot] : robots_) {
    if (robot.lost) continue;  // 연결 끊김: 잡은 자리를 그대로 막아 둔다 (hold)
    if (robot.heading >= 0 && !robot.handle) {  // 다시 붙은 로봇의 가던 차선: 끝 정점을 다시 보낸다
      if (t >= robot.retry_at && !send_segment(name, robot, robot.heading)) {
        robot.retry_at = t + 1.0, robot.waiting = srf_engine::i18n::english("multi-control-ws.traffic_scheduler.the_next_goal_was_not");
      }
      continue;
    }
    if (robot.heading >= 0) {  // 가는 중: 결과를 본다
      const auto status = robot.handle ? robot.handle->status() : srf_engine::GoalStatus::Aborted;
      if (status == srf_engine::GoalStatus::Succeeded) {
        robot.at = robot.heading, robot.heading = -1, robot.handle.reset();
        robot.mutexes = mutexes_for(robot.at, -1);  // 떠난 정점 · 차선의 공용 구간을 놓고, 선 정점의 것만 남긴다
        if (!robot.path.empty()) robot.path.erase(robot.path.begin());
        if (robot.path.empty()) {
          auto done = std::move(robot.done);
          robot.done = nullptr, robot.order.clear(), robot.goal.clear();
          if (done) arrived.push_back(std::move(done));
        }
      } else if (status == srf_engine::GoalStatus::Aborted || status == srf_engine::GoalStatus::Rejected || status == srf_engine::GoalStatus::Canceled ||
                 status == srf_engine::GoalStatus::Unknown) {
        robot.heading = -1, robot.handle.reset(), robot.retry_at = t + 1.0;  // 다시 보낸다 (잡은 것은 그대로)
        robot.waiting = status == srf_engine::GoalStatus::Unknown ? srf_engine::i18n::english("multi-control-ws.traffic_scheduler.disconnected_sent_again_when_it") : srf_engine::i18n::tr_later("multi-control-ws.traffic_scheduler.the_drive_failed_sending_again");
      }
      continue;
    }
    if (robot.path.empty() || t < robot.retry_at) continue;
    const int next = robot.path.front();
    if (const auto other = vertex_user(name, next); !other.empty()) {
      robot.waiting = std::string(is_lost(other) ? srf_engine::i18n::english("multi-control-ws.traffic_scheduler.disconnected_is_on_the_vertex") : srf_engine::i18n::english("multi-control-ws.traffic_scheduler.another_robot_is_on_the")) + ": " +
                      graph_.vertices()[static_cast<std::size_t>(next)].name + " (" + other + ")";
      continue;
    }
    const auto need = mutexes_for(next, robot.at);
    std::string busy, other;
    for (const auto& m : need) {
      if (auto user = mutex_user(name, m); !user.empty()) busy = m, other = std::move(user);
    }
    if (!busy.empty()) {
      robot.waiting = std::string(is_lost(other) ? srf_engine::i18n::english("multi-control-ws.traffic_scheduler.disconnected_is_in_the_shared") : srf_engine::i18n::english("multi-control-ws.traffic_scheduler.another_robot_is_in_the")) + ": " + busy + " (" + other + ")";
      continue;
    }
    robot.waiting.clear();
    robot.mutexes.insert(need.begin(), need.end());
    robot.heading = next;
    if (!send_segment(name, robot, next)) {
      robot.heading = -1, robot.retry_at = t + 1.0;
      robot.waiting = srf_engine::i18n::english("multi-control-ws.traffic_scheduler.the_next_goal_was_not");
    }
  }
  lock.unlock();
  for (auto& done : arrived) done();
}

void TrafficSchedulerNode::loop() {
  unsigned done = 0;
  while (!stop_) {
    if (const unsigned halts = halts_; halts != done) cancel_all(), done = halts;
    step();
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
  }
}

std::string TrafficSchedulerNode::lost_block(const std::string& name, const std::string& goal) const {
  std::lock_guard<std::mutex> lock(mutex_);
  const auto it = robots_.find(name);
  const auto path = it == robots_.end() ? std::vector<int>{} : graph_.path(it->second.at, graph_.find(goal));
  if (path.empty()) return std::string(srf_engine::i18n::english("multi-control-ws.fleet.there_is_no_way_to")) + ": " + goal;
  const auto vname = [this](int v) { return graph_.vertices()[static_cast<std::size_t>(v)].name; };
  for (std::size_t i = 1; i < path.size(); ++i) {
    const auto need = mutexes_for(path[i], path[i - 1]);
    for (const auto& [other, robot] : robots_) {
      if (other == name || !robot.lost) continue;
      if (robot.at == path[i] || robot.heading == path[i]) return std::string(srf_engine::i18n::english("multi-control-ws.traffic_scheduler.disconnected_is_on_the_vertex")) + ": " + vname(path[i]) + " (" + other + ")";
      for (const auto& m : need) {
        if (robot.mutexes.count(m) != 0) return std::string(srf_engine::i18n::english("multi-control-ws.traffic_scheduler.disconnected_is_in_the_shared")) + ": " + m + " (" + other + ")";
      }
    }
  }
  return {};
}

srf_engine::Json TrafficSchedulerNode::status() const {
  std::lock_guard<std::mutex> lock(mutex_);
  srf_engine::Json out = srf_engine::Json::object();
  const auto vname = [this](int v) { return v >= 0 ? graph_.vertices()[static_cast<std::size_t>(v)].name : std::string(); };
  for (const auto& [name, robot] : robots_) {
    srf_engine::Json r = srf_engine::Json::object();
    r["at"] = vname(robot.at);
    r["heading"] = vname(robot.heading);
    r["order"] = robot.order;
    r["goal"] = robot.goal;
    r["waiting"] = robot.waiting;
    r["lost"] = robot.lost;
    srf_engine::Json path = srf_engine::Json::array();
    for (const int v : robot.path) path.push(vname(v));
    r["path"] = std::move(path);
    srf_engine::Json held = srf_engine::Json::array();
    for (const auto& m : robot.mutexes) held.push(m);
    r["mutexes"] = std::move(held);
    out[name] = std::move(r);
  }
  return out;
}

}  // namespace multi_control
