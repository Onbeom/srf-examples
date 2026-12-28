#pragma once
// 교통 관제 (viz 중앙 서버의 노드 — Open-RMF 의 교통 일정 · 어댑터 자리): 로봇마다 그래프 경로를 정점 하나씩 나눠 보내고,
//   다음 정점 · 그 차선 · 정점의 공용 구간 (mutex) 을 다른 로봇이 쓰고 있으면 지금 정점에서 기다린다.
//   - 로봇은 서 있는 정점 · 가는 정점과 그 공용 구간을 잡는다. 정점에 닿으면 떠난 정점과 이제 안 쓰는 공용 구간을 놓는다.
//   - 구간 목표 = 그 로봇 App 의 navigate_to_pose (srf-nav bt_navigator, 지도 좌표 · 차선 방향). 실패하면 1 초 뒤 같은 구간을 다시 보낸다.
//   - 연결이 끊긴 로봇은 그 자리에 멈춰 있는 장애물로 본다 (hold): 선 정점 · 가던 정점 · 공용 구간을 그대로 잡아 두어 다른 로봇이 그 앞에서 기다린다.
//     같은 App 이 다시 붙으면 (resume) 가던 차선의 끝 정점을 다시 보내 정점에 세운다. 돌아가는 길은 찾지 않는다 (경기장 그래프는 한 방향 순환로 하나다).
//   걸음은 자기 스레드 (5 Hz) — 로봇에 보내는 서비스 호출이 viz 의 다른 일을 막지 않게.
#include <atomic>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include "nodes/fleet/fleet.hpp"
#include "srf_engine/action.hpp"
#include "srf_engine/node.hpp"
#include "srf_engine/util/json.hpp"
#include "srf_nav/msgs.hpp"

namespace multi_control {

class TrafficSchedulerNode final : public srf_engine::Node {
 public:
  TrafficSchedulerNode(srf_engine::Context& context, fleet::Graph graph);
  ~TrafficSchedulerNode() override;

  // 로봇을 정점에 둔다 (출발점 — 그 정점과 공용 구간을 잡는다). 이미 있으면 그대로
  void place(const std::string& robot, const std::string& vertex);
  // 목적지로 보낸다. 다 가면 done (스레드: 이 노드의 걸음). 가는 중이면 false
  bool assign(const std::string& robot, const std::string& goal, const std::string& order, std::function<void()> done);
  void cancel_all();  // 모든 로봇의 경로를 비우고 주행 목표를 취소한다
  // cancel_all 을 이 노드의 스레드가 곧 (0.2 초 안에, 다음 구간을 보내기 전에) 하게 한다. 기다리지 않으니 받은 메시지의 콜백에서 불러도 된다 — cancel_all 은 답을 그 스레드로 받아야 해서 거기서는 막힌다
  void halt() { ++halts_; }
  [[nodiscard]] unsigned halts() const { return halts_; }  // 지금까지 몇 번
  void remove(const std::string& robot);  // 로봇을 잊는다 (잡은 정점 · 공용 구간을 놓는다 — 다시 place 부터). 다시 켜져 새 App 으로 붙은 로봇
  void hold(const std::string& robot);    // 연결이 끊겼다: 경로 · 주문을 버리고 잡은 정점 · 가던 정점 · 공용 구간은 그대로 둔다 (다른 로봇이 들어오지 않게)
  bool resume(const std::string& robot);  // 같은 App 이 다시 붙었다: 막아 둔 자리에서 이어간다 (가던 차선이 있으면 끝 정점을 다시 보낸다). 막아 둔 로봇이 아니면 false
  [[nodiscard]] srf_engine::Json status() const;  // 로봇마다 정점 · 다음 정점 · 기다림 · 잡은 공용 구간
  // 이 로봇이 지금 정점에서 goal 까지 가는 길을 연결 끊긴 로봇이 막고 있으면 그 까닭 (막지 않으면 빈 문자열).
  //   배차가 끊긴 로봇의 주문을 넘길 로봇을 고를 때 쓴다 — 막힌 길로 보내면 그 앞에서 끝없이 기다린다 (경기장 순환로는 돌아가는 길이 없다)
  [[nodiscard]] std::string lost_block(const std::string& robot, const std::string& goal) const;
  [[nodiscard]] const fleet::Graph& graph() const { return graph_; }

 private:
  using Nav = srf_engine::ActionClient<srf_nav::NavigateToPoseGoal, srf_nav::NavigateToPoseFeedback, srf_nav::NavigateToPoseResult>;
  struct Robot {
    int at = -1;                 // 서 있는 정점 (가는 중이면 떠난 정점)
    std::vector<int> path;       // 남은 정점 (다음부터)
    int heading = -1;            // 가는 정점 (-1 = 서 있다)
    std::string order, goal, waiting;  // 맡은 주문 · 목적지 · 기다리는 까닭
    std::shared_ptr<srf_engine::ClientGoalHandle<srf_nav::NavigateToPoseGoal, srf_nav::NavigateToPoseFeedback, srf_nav::NavigateToPoseResult>> handle;
    double retry_at = 0.0;       // 실패한 구간을 다시 보낼 시각
    std::function<void()> done;
    std::set<std::string> mutexes;  // 잡은 공용 구간
    bool stopped = false;           // 끊긴 동안 (또는 바로 전에) 멈추라고 했다: 다시 붙어도 가던 차선을 다시 보내지 않는다
    bool lost = false;              // 연결 끊김 (hold): 걸음이 건드리지 않는다
  };
  void loop();
  void step();
  bool send_segment(const std::string& name, Robot& robot, int next);
  [[nodiscard]] bool vertex_free(const std::string& name, int vertex) const { return vertex_user(name, vertex).empty(); }
  [[nodiscard]] bool mutex_free(const std::string& name, const std::string& mutex) const { return mutex_user(name, mutex).empty(); }
  [[nodiscard]] std::string vertex_user(const std::string& name, int vertex) const;  // 그 정점에 서 있거나 가는 다른 로봇 (없으면 빈 문자열)
  [[nodiscard]] std::string mutex_user(const std::string& name, const std::string& mutex) const;
  [[nodiscard]] bool is_lost(const std::string& name) const;
  [[nodiscard]] std::set<std::string> mutexes_for(int vertex, int from) const;  // 그 정점 · 들어오는 차선의 공용 구간

  fleet::Graph graph_;
  Nav nav_;
  mutable std::mutex mutex_;
  std::map<std::string, Robot> robots_;
  std::atomic<unsigned> halts_{0};
  std::atomic<bool> stop_{false};
  std::thread thread_;
};

}  // namespace multi_control
