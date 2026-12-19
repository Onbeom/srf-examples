#pragma once
// 관제 (viz 중앙 서버) 가 쓰는 경기장 그래프 · 미션 · 배정 계산 — lessons 20 · 21 과 같은 식.
//   그래프 (graph.yaml, Open-RMF 형식): 정점 = 출발점 home1..4 · 목적지 goal1..4 · 순환로, 차선 = 방향 있는 간선 (주차 칸은 양방향, 순환로는 시계 방향 일방통행).
//     정점 · 차선의 mutex (C · E · D · W) = 같은 이름끼리 한 대만 쓰는 공용 구간.
//   미션 (mission.json): 로봇 A..D (이름 · 출발점 · 앞선 작업이 남은 초 · 처음 맡은 주문과 목적지) · 예측 속도 · 인계 초.
//   배정: keep = 처음 담당 그대로. reassign = J17 (reassign_order) 을 가장 빨리 끝낼 로봇에게 (남은 초 + 이동 초, 담당이 바뀌면 인계 초를 한 번 더한다.
//     같으면 A, 그다음 이름 차례). 새 담당자의 원래 주문은 A 가 받는다. 이미 보낸 작업은 넘기지 않는다
#include <limits>
#include <string>
#include <vector>

#include "srf_engine/util/json.hpp"

namespace multi_control::fleet {

struct Vertex {
  std::string name;
  double x = 0.0, y = 0.0;
  std::string mutex;     // 공용 구간 이름 (없으면 빈 문자열)
  bool holding = false;  // 기다릴 수 있는 자리
};

struct Lane {
  int from = 0, to = 0;
  std::string mutex;
  double length = 0.0;
};

class Graph {
 public:
  static Graph load(const std::string& path);  // graph.yaml (levels.L1.vertices · lanes). 못 읽으면 예외
  [[nodiscard]] const std::vector<Vertex>& vertices() const { return vertices_; }
  [[nodiscard]] const std::vector<Lane>& lanes() const { return lanes_; }
  [[nodiscard]] int find(const std::string& name) const;            // 없으면 -1
  [[nodiscard]] const Lane* lane(int from, int to) const;           // 없으면 nullptr
  [[nodiscard]] std::vector<int> path(int from, int to) const;      // 차선 방향을 따른 가장 짧은 정점 목록 (양 끝 포함). 못 가면 빈 목록
  [[nodiscard]] double distance(int from, int to) const;            // 그 길이 (m). 못 가면 무한대

 private:
  std::vector<Vertex> vertices_;
  std::vector<Lane> lanes_;
};

struct MissionRobot {
  std::string key, name, home, order, goal;
  double yaw = 0.0;      // 출발점에서 바라보는 방향 (rad)
  double backlog = 0.0;  // 앞선 작업이 남은 초 (그만큼 늦게 보낸다)
};

struct Mission {
  std::string map, graph, reassign_order;
  double speed = 0.185, handoff = 3.0;
  std::vector<MissionRobot> robots;
  static Mission load(const std::string& path);  // mission.json. 못 읽으면 예외
};

struct Job {
  std::string order, robot, goal;
  double release = 0.0;    // 보내는 시각 (미션 시작부터 초)
  double predicted = 0.0;  // 예상 도착 (보내는 시각 + 이동 초)
};

struct Plan {
  std::string policy;  // keep · reassign
  double handoff = 0.0;
  std::string owner;   // reassign_order 의 담당 로봇 이름
  struct Candidate {
    std::string key, name;
    double left = 0.0, travel = 0.0, finish = 0.0;
  };
  std::vector<Candidate> queue;  // reassign_order 후보 (남은 초 · 이동 초 · 끝나는 시각)
  std::vector<Job> jobs;
  [[nodiscard]] srf_engine::Json to_json() const;
};

// 미션 · 그래프로 계획을 세운다. policy 가 keep · reassign 이 아니면 예외
Plan make_plan(const Mission& mission, const Graph& graph, const std::string& policy, double handoff);

}  // namespace multi_control::fleet
