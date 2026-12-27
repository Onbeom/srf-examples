#include "engine/nodes/swarm_leader/swarm_leader_node.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <exception>
#include <iterator>
#include <regex>
#include <set>
#include <utility>

#include "srf_engine/net/net_peer.hpp"
#include "srf_engine/net/origin.hpp"

namespace swarm {
using srf_engine::Json;
using srf_engine::msgs::String;

namespace {
double steady() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
// ponytail: 조장들의 벽시계가 맞다고 본다 (NTP). 어긋나면 그만큼 앞뒤로 뛴다 → 그때는 PeerNetwork::clocks() 로 고쳐 쓴다
double wall() { return std::chrono::duration<double>(std::chrono::system_clock::now().time_since_epoch()).count(); }
Json triple(const Vec3& p) {
  Json out = Json::array();
  for (const double value : p) out.push(std::round(value * 1000.0) / 1000.0);
  return out;
}
}  // namespace

SwarmLeaderNode::SwarmLeaderNode(srf_engine::Context& context, const std::string& members, const Vec3& color) : Node(context, "swarm_leader"), members_(members), color_(color) {
  command_publisher_ = create_publisher<String>("swarm/command");
  plans_publisher_ = create_publisher<String>("swarm/plans", srf_engine::QOS_LATCHED);
  pose_subscription_ = subscribe<srf_engine::msgs::PoseStamped>("swarm/pose", [this](const srf_engine::msgs::PoseStamped& pose) {
    const auto& p = pose.pose.position;
    seen_[srf_engine::net::message_origin().name] = {{p.x, p.y, p.z}, steady()};
  });
  order_subscription_ = subscribe<String>("swarm/order", [this](const String& text) { order(text); }, srf_engine::QOS_KEEP_ALL);
  plans_subscription_ = subscribe<String>("swarm/plans", [this](const String& text) { if (srf_engine::net::message_origin().remote()) merge(text); }, srf_engine::QOS_LATCHED);
  command_subscription_ = subscribe<String>("swarm/command", [this](const String& text) {  // 다른 조의 드론이 어디 있나
    if (!srf_engine::net::message_origin().remote()) return;
    const auto json = Json::parse(text.data);
    if (!json) return;
    for (const auto& [name, unit] : (*json)["units"].as_object()) {
      if (!unit.contains("goal") || !unit["p"].is_array() || unit["p"].as_array().size() != 3) continue;  // 그 조장의 조원만: 전해 들은 것을 또 전하면 옛 자리가 돈다
      const auto& p = unit["p"].as_array();
      seen_[name] = {{p[0].as_double(), p[1].as_double(), p[2].as_double()}, steady()};
    }
  });
  check_subscription_ = subscribe<String>("swarm/check", [this](const String& text) { check(text); });
  home_subscription_ = subscribe<srf_engine::msgs::PoseStamped>("swarm/home", [this](const srf_engine::msgs::PoseStamped& pose) {
    const auto& p = pose.pose.position;
    homes_[srf_engine::net::message_origin().name] = {p.x, p.y, p.z};
  }, srf_engine::QOS_LATCHED);
  devices_subscription_ = subscribe<String>("swarm/devices", [this](const String& text) {
    if (auto json = Json::parse(text.data); json && json->is_object()) devices_[srf_engine::net::message_origin().name] = {std::move(*json), steady()};
  });
  preview_publisher_ = create_publisher<String>("swarm/preview");
  events_publisher_ = create_publisher<String>("swarm/events", srf_engine::QOS_KEEP_ALL);
  timer_ = create_timer(0.1, [this] { tick(); });
}

void SwarmLeaderNode::announce(const char* level, const char* kind, std::size_t count, const std::string& text, const std::string& id) {
  Json out = Json::object();
  out["leader"] = context().name(), out["level"] = level, out["kind"] = kind, out["count"] = static_cast<double>(count), out["text"] = text;
  if (!id.empty()) out["id"] = id;
  events_publisher_.publish(String{out.dump()});
  if (std::string(level) == "info") logger().info("%s", text.c_str());
  else logger().warn("%s", text.c_str());
}

Plan SwarmLeaderNode::plan_of(const Json& json) const {
  Plan plan = Plan::from_json(json, true);
  for (const auto& unit : plan.units) {
    const auto at = seen_.find(unit);
    if (at == seen_.end()) throw std::invalid_argument("no such drone: " + unit);
    plan.from.push_back(at->second.at);
  }
  plan.leader = context().name(), plan.start = wall();
  return Plan::from_json(*Json::parse(plan.to_json().dump()), false);  // 글로 옮긴 것으로 셈한다: 받는 조장과 끝자리까지 같게
}

void SwarmLeaderNode::order(const String& text) {
  const auto json = Json::parse(text.data);
  const std::string id = json ? (*json)["id"].as_string() : "";
  try {
    if (!json) throw std::invalid_argument("not JSON");
    if (json->contains("pause")) return pause((*json)["pause"].as_string(), true);
    if (json->contains("resume")) return pause((*json)["resume"].as_string(), false);
    if (flights_.count(id) != 0) return;
    Plan plan = plan_of(*json);
    const std::string what = std::to_string(plan.units.size()) + " drones, " + (plan.freeze ? "hold" : std::to_string(plan.scenes.size()) + " scenes");
    const std::size_t count = plan.units.size();
    add(std::move(plan));
    announce("info", "taken", count, "order taken: " + what, id);
  } catch (const std::exception& error) {
    announce("error", "refused", 0, std::string("order refused: ") + error.what(), id);
  }
}

void SwarmLeaderNode::pause(const std::string& id, bool stop) {
  const auto at = flights_.find(id);
  if (at == flights_.end()) return;
  Plan plan = at->second.plan();
  if ((plan.paused != 0.0) == stop && !plan.waiting) return;
  const double now = wall();
  if (stop) plan.paused = plan.paused != 0.0 ? plan.paused : now;
  else {
    if (plan.waiting) for (const auto& unit : plan.units) if (missing_.count(unit) != 0) plan.without.push_back(unit);
    plan.start += now - plan.paused, plan.paused = 0.0;
  }
  plan.waiting = false;
  change(std::move(plan));
  announce("info", stop ? "paused" : "resumed", 0, stop ? "paused" : "resumed", id);
}

void SwarmLeaderNode::change(Plan plan) {
  ++plan.revision, plan.leader = context().name();
  add(Plan::from_json(*Json::parse(plan.to_json().dump()), false));
}

// 한 비행은 모두를 기다린다: 길이 서로 부딪히지 않는 것은 모두 같은 때에 있을 때뿐이다.
//   조장이 죽으면 그 조는 그 자리에 서는데 다른 조가 계속 가면 길이 엇갈린다. 그래서 소식이 끊긴 때로 시계를 세우고, 다 제자리에 오면 잇는다
void SwarmLeaderNode::wait_for_all(const std::set<std::string>& mine, double now, double time) {
  constexpr double kSilent = 0.5, kOff = 1.0, kBack = 0.3;  // s, m, m
  if (now - ticked_ > kSilent) awake_ = now + 2.0;  // 막 켜졌거나 멈춰 있다 깨어났다: 옛 소식으로 남을 판단하지 않는다
  ticked_ = now;
  if (now < awake_ || mine.empty()) return;
  std::vector<Plan> changed;
  std::set<std::string> missing;
  for (auto& [id, flight] : flights_) {
    const Plan& plan = flight.plan();
    if (plan.freeze || (plan.paused != 0.0 && !plan.waiting)) continue;
    if (std::none_of(plan.units.begin(), plan.units.end(), [&](const std::string& unit) { return mine.count(unit) != 0; })) continue;
    double silent = 0.0;
    std::size_t count = 0;
    for (std::size_t i = 0; i < plan.units.size(); ++i) {
      const std::string& unit = plan.units[i];
      if (doing_.at(unit).first != id || std::count(plan.without.begin(), plan.without.end(), unit) != 0) continue;
      const auto seen = seen_.find(unit);
      const double age = seen == seen_.end() ? 1.0 : now - seen->second.when;
      double off = 0.0;
      if (seen != seen_.end()) {
        const Vec3 goal = flight.at(i, time).at, &at = seen->second.at;
        off = std::hypot(goal[0] - at[0], goal[1] - at[1], goal[2] - at[2]);
      }
      if (age <= kSilent && off <= (plan.waiting ? kBack : kOff)) continue;
      missing.insert(unit), ++count, silent = std::max(silent, std::min(age, 1.0));
    }
    if ((count != 0) == plan.waiting) continue;
    Plan next = plan;
    if (count != 0) next.waiting = true, next.paused = std::max(plan.start, time - silent), announce("warn", "waiting", count, "waiting for " + std::to_string(count) + " drones", id);
    else next.waiting = false, next.start += time - plan.paused, next.paused = 0.0, announce("info", "resumed", 0, "all are back", id);
    changed.push_back(std::move(next));
  }
  missing_ = std::move(missing);
  for (auto& plan : changed) change(std::move(plan));
}

void SwarmLeaderNode::check(const String& text) {
  const auto json = Json::parse(text.data);
  Json out = Json::object();
  try {
    if (!json) throw std::invalid_argument("not JSON");
    out = preview(plan_of(*json)).to_json();
  } catch (const std::exception& error) {
    out["refused"] = error.what();
  }
  out["id"] = json ? (*json)["id"].as_string() : "", out["leader"] = context().name();
  preview_publisher_.publish(String{out.dump()});
}

void SwarmLeaderNode::merge(const String& text) {
  const auto json = Json::parse(text.data);
  if (!json || !json->is_array()) return;
  for (const auto& one : json->as_array()) {
    try {
      Plan plan = Plan::from_json(one, false);
      const auto mine = flights_.find(plan.id);
      if (mine != flights_.end() && !plan.newer_than(mine->second.plan())) continue;  // 같은 명령을 둘 다 받았으면 이름이 앞선 조장의 것으로
      const bool fresh = mine == flights_.end();
      const std::string id = plan.id, from = plan.leader;
      add(std::move(plan));
      if (fresh && flights_.count(id) != 0 && flights_.at(id).plan().start < wall() - 2.0) announce("info", "took_over", flights_.at(id).plan().units.size(), "took over a running plan of " + from, id);
    } catch (const std::exception& error) {
      logger().warn("plan refused: %s", error.what());
    }
  }
}

void SwarmLeaderNode::add(Plan plan) {
  const std::string id = plan.id;
  flights_.erase(id);
  flights_.emplace(id, Flight(std::move(plan)));
  prune();
  if (flights_.count(id) == 0) return;  // 이미 새 명령이 덮은 것
  Json out = Json::array();
  for (const auto& [name, flight] : flights_) out.push(flight.plan().to_json());
  plans_publisher_.publish(String{out.dump()});
}

// 드론마다 가장 늦은 명령 하나만 산다. 아무도 하지 않는 계획은 버린다
void SwarmLeaderNode::prune() {
  doing_.clear();
  for (const auto& [id, flight] : flights_) {
    for (std::size_t i = 0; i < flight.plan().units.size(); ++i) {
      auto& now = doing_[flight.plan().units[i]];
      if (now.first.empty() || std::pair(flights_.at(now.first).plan().start, now.first) < std::pair(flight.plan().start, id)) now = {id, i};
    }
  }
  std::set<std::string> used;
  for (const auto& [unit, now] : doing_) used.insert(now.first);
  std::erase_if(flights_, [&](const auto& one) { return used.count(one.first) == 0; });
}

void SwarmLeaderNode::tick() {
  const std::regex pattern(members_);
  std::set<std::string> mine, came, left;
  if (auto* network = context().peer_network())
    for (const auto& peer : network->peers())
      if (std::regex_match(peer.name, pattern)) mine.insert(peer.name);
  std::set_difference(mine.begin(), mine.end(), mine_.begin(), mine_.end(), std::inserter(came, came.end()));
  std::set_difference(mine_.begin(), mine_.end(), mine.begin(), mine.end(), std::inserter(left, left.end()));
  if (!came.empty()) announce("info", "joined", came.size(), std::to_string(came.size()) + " drones joined (" + std::to_string(mine.size()) + " now)");
  if (!left.empty()) announce("warn", "left", left.size(), std::to_string(left.size()) + " drones left (" + std::to_string(mine.size()) + " now)");
  mine_ = mine;
  const double now = steady(), time = wall();
  wait_for_all(mine, now, time);
  std::erase_if(seen_, [&](const auto& one) { return now - one.second.when > 2.0; });
  std::erase_if(devices_, [&](const auto& one) { return now - one.second.second > 1.0; });
  Json out = Json::object(), units = Json::object();
  for (const auto& [name, seen] : seen_) {
    Json one = Json::object();
    one["p"] = triple(seen.at);
    one["age"] = std::round((now - seen.when) * 100.0) / 100.0;
    if (const auto home = homes_.find(name); home != homes_.end()) one["home"] = triple(home->second);
    if (mine.count(name) != 0) {
      auto doing = doing_.find(name);
      if (doing != doing_.end())
        if (const auto& without = flights_.at(doing->second.first).plan().without; std::count(without.begin(), without.end(), name) != 0) doing = doing_.end();
      Flight::Sample sample{seen.at, {}};
      if (doing != doing_.end()) sample = flights_.at(doing->second.first).at(doing->second.second, time);
      one["goal"] = doing == doing_.end() ? Json(nullptr) : triple(sample.at);  // 시킨 것이 없으면 있던 자리에
      one["led"] = triple(sample.color[3] != 0.0 ? Vec3{sample.color[0], sample.color[1], sample.color[2]} : color_);
      const auto devices = devices_.find(name);
      for (const char* what : {"light", "battery", "voltage"}) one[what] = devices == devices_.end() ? Json(nullptr) : std::as_const(devices->second.first)[what];
    }
    units[name] = one;
  }
  out["leader"] = context().name(), out["units"] = units;
  command_publisher_.publish(String{out.dump()});
}

}  // namespace swarm
