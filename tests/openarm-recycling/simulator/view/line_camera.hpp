#pragma once
// 줄을 정해 둔 자리 (configs/line.yaml 의 views) 에서 보고 그림 파일로 쓴다. 화면은 필요 없다
#include <memory>
#include <string>
#include <vector>

#include "belt_line.hpp"
#include "srf_simulator/render/scene_renderer.hpp"

namespace openarm_recycling {

class LineCamera {
 public:
  LineCamera(BeltLine& line, const srf_engine::Json& views);
  [[nodiscard]] std::vector<std::string> views() const;
  void take(const std::string& view, const std::string& file, std::vector<srf_simulator::render::Instance> more = {}) const;  // 시뮬레이션이 서 있는 동안 부른다. more: 더 그릴 것

 private:
  BeltLine& line_;
  srf_engine::Json views_;
  std::unique_ptr<srf_simulator::render::RobotMesh> mesh_;  // 두 로봇의 몸은 같다
  srf_simulator::render::Lighting light_;
};

}  // namespace openarm_recycling
