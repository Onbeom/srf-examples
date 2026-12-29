#pragma once
// 한 팔이 제 통들의 종류를 벨트에서 집어 통에 넣는 일을 되풀이한다. 제 스레드에서 돈다
//   고르기 → 물건 위로 → 처짐을 다시 재고 내려가 닫기 → 쥐었나 보기 → 통 위에서 놓기. 못 쥐었으면 다음 것으로
#include <map>
#include <string>
#include <thread>

#include "engine/picking/arm_client.hpp"
#include "engine/picking/item_source.hpp"
#include "engine/picking/pick_planner.hpp"

namespace openarm_recycling {

// 한 종류를 집으려던 것들
struct PickCount {
  int tried = 0;    // 내려간 수. 아래 넷의 합 (멈추거나 끊길 때 하던 것은 빼고)
  int brought = 0;  // 통 위까지 쥐고 갔다
  int empty = 0;    // 닫았는데 손이 비었다
  int lost = 0;     // 옮기다 놓쳤다
  int stuck = 0;    // 쥐었는데 통으로 가는 길이 없었다
  int beside = 0;   // 손가락이 물건에 닿을 때 손이 옆으로 벗어나 있었다 (내려간 것 가운데)
  int gone = 0;     // 위에 와 보니 물건이 거기 없다 (내려가지 않았다)
};

class ArmPicker {
 public:
  // 셋이 이것보다 오래 산다
  ArmPicker(std::string name, ArmClient& arm, const PickPlanner& planner, ItemSource& source);
  ~ArmPicker() { stop(); }
  void start();
  void stop();
  [[nodiscard]] const std::string& name() const { return name_; }
  // 멈춘 뒤에
  [[nodiscard]] const std::map<std::string, PickCount>& counts() const { return counts_; }  // 종류마다
  [[nodiscard]] double lag() const { return arm_.measured_lag(); }  // s: 잰 늦음
  [[nodiscard]] int refused() const { return refused_; }  // 제어기가 거절한 길
  [[nodiscard]] int stopped() const { return stopped_; }  // 가던 길이 끊겼다 (E-STOP · 스스로 선 것): 이 팔은 거기서 그만둔다. 풀어 주는 것은 사람이다

 private:
  void run(const std::stop_token& stop);
  [[nodiscard]] std::optional<Pick> choose() const;
  void carry_out(const Pick& pick, const std::stop_token& stop);
  [[nodiscard]] std::optional<BeltItem> look(const std::string& name) const;
  bool wait_until(double time, const std::stop_token& stop) const;  // false: 그만두라거나 가던 길이 끊겼다
  void refuse(const std::string& why, const std::stop_token& stop);
  bool move(const Motion& motion, double begin, const std::stop_token& stop);  // 팔이 begin 에 떠나게. 거절되면 세고 1 초 쉰다

  const std::string name_;
  ArmClient& arm_;
  const PickPlanner& planner_;
  ItemSource& source_;
  srf_manipulation::Joints at_;  // 처짐을 뺀, 마지막에 시킨 자리
  std::string last_;             // 마지막에 집으려던 것: 놓쳤으면 두 번 쫓지 않는다
  std::map<std::string, PickCount> counts_;
  int refused_ = 0, stopped_ = 0;
  std::jthread thread_;
};

}  // namespace openarm_recycling
