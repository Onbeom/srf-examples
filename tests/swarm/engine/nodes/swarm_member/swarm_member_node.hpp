#pragma once
#include <atomic>
#include <map>
#include <optional>
#include <string>

#include "engine/battery_device.hpp"
#include "engine/flight_device.hpp"
#include "engine/light_device.hpp"
#include "srf_engine/msgs.hpp"
#include "srf_engine/node.hpp"
#include "srf_tf/tf_topics.hpp"

namespace swarm {

// 드론: 조장이 정해 준 자리로 날고, 둘레의 드론은 스스로 피한다.
//   받는 것 swarm/command (swarm_leader_node.hpp)
//   내는 것 swarm/pose (PoseStamped), swarm/home (처음 자리, latched), swarm/devices (String JSON) {light: LED 모듈에서 읽은 색, battery: 0 ~ 1, voltage} — null = 모른다
//          tf (map → base_footprint = 바닥에 내린 자리 → base_link = 높이): viz 의 2D · 3D 지도가 드론을 그리게
//   배터리가 5 % 아래면 조장의 말을 듣지 않고 그 자리에 내려앉는다 (떨어지는 것보다 낫다)
//   첫 명령을 받기 전에는 날지 않는다
//   조장의 말이 0.5 초 없으면 그 자리에 떠서 빨간 불을 켜고 기다린다 — 새 조장에게 붙는 것은 네트워크가 한다 (app.yaml 의 fallback)
class SwarmMemberNode final : public srf_engine::Node {
 public:
  SwarmMemberNode(srf_engine::Context& context, FlightDevice& flight, LightDevice* light, BatteryDevice* battery, double top_speed);
  [[nodiscard]] bool lost() const { return lost_; }                // 조장의 말이 없다
  [[nodiscard]] std::string leader() const;                        // 마지막으로 나를 부른 조장
  [[nodiscard]] double error() const { return error_; }            // m: 갈 자리까지

 private:
  void command(const srf_engine::msgs::String& text);
  void tick();

  FlightDevice& flight_;
  LightDevice* light_;
  BatteryDevice* battery_;
  int ticks_ = 0;
  srf_tf::TransformBroadcaster tf_{*this};
  double top_speed_;
  std::optional<Vec3> goal_, home_;  // 갈 자리 (없으면 아직 날지 않는다), 켤 때의 자리
  Vec3 landed_from_{};
  bool landing_ = false;  // 배터리가 다 됐다
  Vec3 goal_velocity_{};
  double goal_when_ = 0.0, heard_ = 0.0;  // 단조 시계
  std::map<std::string, Vec3> others_;
  mutable std::mutex mutex_;  // leader_ 만: 밖에서 읽는다
  std::string leader_;
  std::atomic<bool> lost_{true};
  std::atomic<double> error_{0.0};
  srf_engine::Subscription<srf_engine::msgs::String> subscription_;
  srf_engine::Publisher<srf_engine::msgs::PoseStamped> publisher_, home_publisher_;
  srf_engine::Publisher<srf_engine::msgs::String> devices_publisher_;
  srf_engine::Timer timer_;
};

}  // namespace swarm
