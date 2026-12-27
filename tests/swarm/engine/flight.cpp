#include "engine/flight.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <set>
#include <stdexcept>
#include <utility>

namespace swarm {
using srf_engine::Json;

namespace {
double squared(const Vec3& a, const Vec3& b) { return (a[0] - b[0]) * (a[0] - b[0]) + (a[1] - b[1]) * (a[1] - b[1]) + (a[2] - b[2]) * (a[2] - b[2]); }
double number(const Json& json, double low, double high, const char* what) {
  const double value = json.as_double(std::numeric_limits<double>::quiet_NaN());
  if (!(value >= low && value <= high)) throw std::invalid_argument(std::string(what) + " is not in range");  // NaN 도
  return value;
}
Vec3 point(const Json& json, double lowest) {
  if (!json.is_array() || json.as_array().size() != 3) throw std::invalid_argument("a point is [x, y, z]");
  const auto& p = json.as_array();
  return {number(p[0], -60, 60, "x"), number(p[1], -60, 60, "y"), number(p[2], lowest, 40, "z")};
}
Json triple(const Vec3& p) {
  Json out = Json::array();
  for (const double value : p) out.push(value);
  return out;
}
}  // namespace

Plan Plan::from_json(const Json& json, bool order) {
  Plan out;
  out.id = json["id"].as_string();
  if (out.id.empty() || out.id.size() > 80) throw std::invalid_argument("id is missing");
  out.freeze = json["freeze"].as_bool();
  if (!json["units"].is_array() || (!out.freeze && !json["scenes"].is_array())) throw std::invalid_argument("units and scenes are lists");
  for (const auto& unit : json["units"].as_array()) out.units.push_back(unit.as_string());
  const std::size_t n = out.units.size();
  if (n == 0 || n > 200 || std::set<std::string>(out.units.begin(), out.units.end()).size() != n) throw std::invalid_argument("units: 1 to 200 different names");
  if (!out.freeze) for (const auto& given : json["scenes"].as_array()) {
    Scene scene;
    if (!given["points"].is_array() || given["points"].as_array().size() != n) throw std::invalid_argument("a scene needs one point for every unit");
    for (const auto& p : given["points"].as_array()) scene.points.push_back(point(p, 0.0));
    for (std::size_t i = 0; i < n; ++i)
      for (std::size_t j = 0; j < i; ++j)
        if (squared(scene.points[i], scene.points[j]) < kSpacing * kSpacing * 0.98) throw std::invalid_argument("two points of a scene are too near each other");
    if (given["colors"].is_array()) {
      if (given["colors"].as_array().size() != n) throw std::invalid_argument("a scene needs one color for every point");
      for (const auto& c : given["colors"].as_array()) {
        if (!c.is_array() || c.as_array().size() != 3) throw std::invalid_argument("a color is [r, g, b]");
        scene.colors.push_back({number(c.as_array()[0], 0, 1, "color"), number(c.as_array()[1], 0, 1, "color"), number(c.as_array()[2], 0, 1, "color")});
      }
    }
    scene.hold = number(given.contains("hold") ? given["hold"] : Json(0.0), 0, 600, "hold");
    out.scenes.push_back(std::move(scene));
  }
  if (!out.freeze && (out.scenes.empty() || out.scenes.size() > 60)) throw std::invalid_argument("1 to 60 scenes");
  out.loop = json["loop"].as_bool(), out.keep = json["keep"].as_bool();
  out.speed = number(json.contains("speed") ? json["speed"] : Json(1.0), 0.1, 3.0, "speed");
  if (order) return out;
  out.leader = json["leader"].as_string();
  out.start = number(json["start"], 0, 1e12, "start");
  out.revision = static_cast<int>(number(json["revision"], 0, 1e6, "revision"));
  out.paused = number(json["paused"], 0, 1e12, "paused");
  out.waiting = json["waiting"].as_bool();
  if (json["without"].is_array())
    for (const auto& unit : json["without"].as_array()) out.without.push_back(unit.as_string());
  if (!json["from"].is_array() || json["from"].as_array().size() != n) throw std::invalid_argument("from needs one point for every unit");
  for (const auto& p : json["from"].as_array()) out.from.push_back(point(p, -5.0));  // 있는 자리는 잰 값이다: 땅에 있어도 GPS 는 조금 아래라고 할 수 있다
  return out;
}

Json Plan::to_json() const {
  Json out = Json::object(), names = Json::array(), begin = Json::array(), list = Json::array();
  for (const auto& unit : units) names.push(unit);
  for (const auto& p : from) begin.push(triple(p));
  for (const auto& scene : scenes) {
    Json one = Json::object(), points = Json::array(), colors = Json::array();
    for (const auto& p : scene.points) points.push(triple(p));
    for (const auto& c : scene.colors) colors.push(triple(c));
    one["points"] = points;
    if (!scene.colors.empty()) one["colors"] = colors;
    one["hold"] = scene.hold;
    list.push(one);
  }
  out["id"] = id, out["leader"] = leader, out["start"] = start, out["units"] = names, out["from"] = begin, out["scenes"] = list;
  out["loop"] = loop, out["keep"] = keep, out["speed"] = speed;
  out["freeze"] = freeze, out["revision"] = revision, out["paused"] = paused, out["waiting"] = waiting;
  Json left = Json::array();
  for (const auto& unit : without) left.push(unit);
  out["without"] = left;
  return out;
}

// 헝가리안 (Jonker · Volgenant 꼴), O(n³): 50 대에 1 ms 안
std::vector<int> assign(const std::vector<Vec3>& a, const std::vector<Vec3>& b) {
  const int n = static_cast<int>(a.size());
  std::vector<double> u(n + 1), v(n + 1);
  std::vector<int> row(n + 1), way(n + 1);
  for (int i = 1; i <= n; ++i) {
    row[0] = i;
    int column = 0;
    std::vector<double> least(n + 1, std::numeric_limits<double>::infinity());
    std::vector<char> used(n + 1);
    do {
      used[column] = 1;
      const int from = row[column];
      double delta = std::numeric_limits<double>::infinity();
      int best = 0;
      for (int j = 1; j <= n; ++j) {
        if (used[j]) continue;
        const double cost = squared(a[from - 1], b[j - 1]) - u[from] - v[j];
        if (cost < least[j]) least[j] = cost, way[j] = column;
        if (least[j] < delta) delta = least[j], best = j;
      }
      for (int j = 0; j <= n; ++j)
        if (used[j]) u[row[j]] += delta, v[j] -= delta;
        else least[j] -= delta;
      column = best;
    } while (row[column] != 0);
    while (column != 0) row[column] = row[way[column]], column = way[column];
  }
  std::vector<int> out(n);
  for (int j = 1; j <= n; ++j) out[row[j] - 1] = j - 1;
  return out;
}

Flight::Flight(Plan plan) : plan_(std::move(plan)) {
  b_ = plan_.from;
  color_b_.assign(b_.size(), {});
  leave_ = arrive_ = depart_ = plan_.start;
  if (plan_.freeze) {  // 그 자리에
    plan_.loop = false, a_ = b_, color_a_ = color_b_, arrive_ += 1.0;
    return;
  }
  scene_ = plan_.scenes.size() - 1;  // next() 가 첫 장면으로 넘긴다
  next();
}

void Flight::next() {
  scene_ = (scene_ + 1) % plan_.scenes.size();
  const Scene& scene = plan_.scenes[scene_];
  a_ = b_, color_a_ = color_b_;
  const auto to = plan_.keep ? std::vector<int>{} : assign(a_, scene.points);
  double farthest = 0.0;
  for (std::size_t i = 0; i < a_.size(); ++i) {
    const std::size_t j = plan_.keep ? i : static_cast<std::size_t>(to[i]);
    b_[i] = scene.points[j];
    color_b_[i] = scene.colors.empty() ? std::array<double, 4>{} : std::array<double, 4>{scene.colors[j][0], scene.colors[j][1], scene.colors[j][2], 1.0};
    farthest = std::max(farthest, squared(a_[i], b_[i]));
  }
  depart_ = leave_;
  arrive_ = depart_ + std::max(0.5, 1.5 * std::sqrt(farthest) / plan_.speed);  // 1.5: 부드럽게 떠나고 멎으면 (3s² − 2s³) 가운데가 평균의 1.5 배 빠르다
  leave_ = arrive_ + scene.hold;
}

Flight::Sample Flight::at(std::size_t unit, double time) {
  if (plan_.paused != 0.0) time = plan_.paused;
  while (time >= leave_ && !plan_.freeze && (plan_.loop || scene_ + 1 < plan_.scenes.size())) next();
  double s = std::clamp((time - depart_) / (arrive_ - depart_), 0.0, 1.0);
  s = s * s * (3.0 - 2.0 * s);
  Sample out;
  for (int i = 0; i < 3; ++i) out.at[i] = a_[unit][i] + (b_[unit][i] - a_[unit][i]) * s;
  const auto &from = color_a_[unit], &to = color_b_[unit];
  out.color = from[3] == 0.0 || to[3] == 0.0 ? (s < 0.5 ? from : to) : std::array<double, 4>{from[0] + (to[0] - from[0]) * s, from[1] + (to[1] - from[1]) * s, from[2] + (to[2] - from[2]) * s, 1.0};
  return out;
}

Preview preview(const Plan& given) {
  Plan plan = given;
  const std::size_t scenes = plan.scenes.size(), n = plan.units.size();
  plan.start = 0.0, plan.paused = 0.0, plan.revision = 0;
  if (plan.loop) plan.scenes.push_back(plan.scenes.front()), plan.loop = false;  // 되돌아가는 길까지
  Flight flight(plan);
  Preview out;
  std::vector<Vec3> before;
  // ponytail: 긴 쇼는 걸음을 늘려 600 장 안으로 (글이 1 MB 를 넘지 않게). 그 사이의 더 가까운 순간은 놓칠 수 있다
  double total = 0.0;
  for (std::size_t scene = 0; !plan.freeze && scene < plan.scenes.size(); ++scene) {
    (void)flight.at(0, total);
    out.legs.push_back(flight.leg());
    if (scene == scenes) out.legs.back().scene = 0;
    total = flight.leg().leave + 1e-9;
  }
  out.duration = total;
  out.step = std::max(0.25, total / 600.0);
  Flight again(plan);
  for (int k = 0; k * out.step <= total + out.step; ++k) {
    std::vector<Vec3> now;
    for (std::size_t i = 0; i < n; ++i) now.push_back(again.at(i, k * out.step).at);
    double nearest = 1e9, fastest = 0.0;
    for (std::size_t i = 0; i < n; ++i) {
      for (std::size_t j = 0; j < i; ++j) nearest = std::min(nearest, squared(now[i], now[j]));
      if (!before.empty()) fastest = std::max(fastest, squared(now[i], before[i]));
    }
    out.nearest.push_back(n > 1 ? std::sqrt(nearest) : 99.0), out.fastest.push_back(std::sqrt(fastest) / out.step);
    before = now, out.tracks.push_back(std::move(now));
  }
  return out;
}

Json Preview::to_json() const {
  const auto round = [](double value) { return std::round(value * 100.0) / 100.0; };
  Json out = Json::object(), marks = Json::array(), near = Json::array(), fast = Json::array(), all = Json::array();
  for (const auto& leg : legs) {
    Json one = Json::object();
    one["scene"] = static_cast<int>(leg.scene), one["depart"] = round(leg.depart), one["arrive"] = round(leg.arrive), one["leave"] = round(leg.leave);
    marks.push(one);
  }
  for (const double value : nearest) near.push(round(value));
  for (const double value : fastest) fast.push(round(value));
  for (const auto& now : tracks) {
    Json one = Json::array();
    for (const auto& p : now)
      for (const double value : p) one.push(round(value));
    all.push(one);
  }
  out["step"] = step, out["duration"] = round(duration), out["legs"] = marks, out["nearest"] = near, out["fastest"] = fast, out["tracks"] = all;
  return out;
}

}  // namespace swarm
