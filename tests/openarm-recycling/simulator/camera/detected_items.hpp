#pragma once
// 로봇의 카메라들과 검출 서버 (object-detector-server) 가 본 물건만, 서버가 말한 종류로
//   upstream: 벨트의 앞쪽 로봇이 본 것 (SeenItems)
//   shortcut: 자리 · 크기 · 자세는 시뮬레이터의 것이다. 검출망이 잃는 몫만 잰다. 진짜 로봇에는 깊이에서 재는 것이 있어야 한다
#include <atomic>
#include <map>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "camera/scene_eye.hpp"
#include "camera/seen_items.hpp"
#include "engine/picking/item_source.hpp"
#include "robot_station.hpp"

namespace openarm_recycling {

class DetectedItems : public ItemSource {
 public:
  struct Settings {
    std::string url;           // http://…/detect/<모델>
    double look = 0.0;                   // 이보다 낮은 답은 버린다
    std::map<std::string, double> grip;  // 종류마다: 한 번은 이보다 높아야 집는다
    srf_simulator::render::Lighting light;
  };
  // 모두 이것보다 오래 산다
  DetectedItems(srf_simulator::Simulator& simulator, const std::vector<std::unique_ptr<RobotStation>>& robots, RobotStation& robot, const RobotFigure& figure, std::vector<LinkCamera> cameras, const ItemSource& known, Settings settings, const DetectedItems* upstream);
  ~DetectedItems() override { stop(); }
  void start();
  void stop();
  [[nodiscard]] std::vector<BeltItem> items() const override;
  void tried(const std::string& name) override { seen_.tried(name); }
  [[nodiscard]] std::string report() const;  // 영어

 private:
  static constexpr double kEvery = 0.2;   // s: 카메라마다
  void run(const std::stop_token& stop);
  void ask(const SceneEye::Scene& scene);

  RobotStation& robot_;
  std::vector<SceneEye> eyes_;
  const ItemSource& known_;
  const Settings settings_;
  SeenItems seen_;
  std::atomic<int> asked_ = 0, failed_ = 0;
  std::jthread thread_;
};

}  // namespace openarm_recycling
