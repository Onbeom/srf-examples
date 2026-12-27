#pragma once
#include <map>
#include <set>
#include <string>
#include <vector>

#include "engine/flight.hpp"
#include "srf_engine/msgs.hpp"
#include "srf_engine/node.hpp"

namespace swarm {

// 조장: 이 App 에 붙어 온 드론들에게 갈 자리와 불빛을 0.1 초마다 정해 준다.
//   받는 것  swarm/pose · swarm/home (PoseStamped, 드론마다: 지금 · 처음 자리), swarm/devices (String JSON, 드론마다: LED · 배터리에서 읽은 것)
//           swarm/order (String JSON, 조종 화면) flight.hpp 의 명령, 또는 {pause: 계획의 id} · {resume: 계획의 id}
//           swarm/check (String JSON) 같은 명령을 날리지 않고 계산만: 답은 swarm/preview {id, leader, ...Preview} 나 {id, leader, refused: 까닭}
//   내는 것  swarm/command (String JSON) {leader, units: {이름: {p: 지금 자리, home, age: 마지막 소식 (s), goal: 갈 자리, led: 시킨 색, light: 드론이 읽어 준 색, battery: 0 ~ 1, voltage}}} — null = 모른다. goal 부터는 내 조원에게만. 다른 조의 드론은 p 만 (피하라고)
//           swarm/plans (String JSON, latched) 하고 있는 계획들. 조장끼리 서로 듣고 똑같이 간직한다: 하나가 죽으면 남은 조장이 이어서 하고, 새로 켠 조장은 남은 조장에게서 받는다
//           swarm/events (String JSON) {leader, level: info | warn | error, kind, count, text, id?}: 명령을 받음 · 거절, 조원이 들어오고 나감, 이어받음
//   조원 = 붙어 온 App 가운데 이름이 members (정규식) 에 맞는 것. 조가 바뀌는 것 자체 (예비로 가고 돌아오기) 는 이 노드가 아니라 네트워크가 한다 (app.yaml 의 fallback)
class SwarmLeaderNode final : public srf_engine::Node {
 public:
  SwarmLeaderNode(srf_engine::Context& context, const std::string& members, const Vec3& color);

 private:
  void order(const srf_engine::msgs::String& text);
  void check(const srf_engine::msgs::String& text);
  void pause(const std::string& id, bool stop);
  void change(Plan plan);  // 멈춤 · 이어 하기의 새 판
  void wait_for_all(const std::set<std::string>& mine, double now, double time);
  [[nodiscard]] Plan plan_of(const srf_engine::Json& json) const;  // 명령 → 지금 자리에서 떠나는 계획
  void announce(const char* level, const char* kind, std::size_t count, const std::string& text, const std::string& id = {});
  void merge(const srf_engine::msgs::String& text);
  void add(Plan plan);
  void prune();
  void tick();

  std::string members_;
  Vec3 color_;
  struct Seen {
    Vec3 at{};
    double when = 0.0;  // 단조 시계
  };
  std::map<std::string, Seen> seen_;
  std::map<std::string, Vec3> homes_;
  std::map<std::string, std::pair<srf_engine::Json, double>> devices_;  // 드론이 제 장치에서 읽은 것 · 들은 때 (단조 시계)
  std::set<std::string> mine_;
  std::set<std::string> missing_;  // 지금 기다리는 드론
  double awake_ = 0.0, ticked_ = 0.0;  // steady: 이때부터 남을 판단한다, 마지막 tick
  std::map<std::string, Flight> flights_;                       // 계획의 id →
  std::map<std::string, std::pair<std::string, std::size_t>> doing_;  // 드론 → 지금 하는 계획 · 그 안의 순번
  srf_engine::Subscription<srf_engine::msgs::PoseStamped> pose_subscription_, home_subscription_;
  srf_engine::Subscription<srf_engine::msgs::String> order_subscription_, check_subscription_, devices_subscription_, plans_subscription_, command_subscription_;
  srf_engine::Publisher<srf_engine::msgs::String> command_publisher_, plans_publisher_, preview_publisher_, events_publisher_;
  srf_engine::Timer timer_;
};

}  // namespace swarm
