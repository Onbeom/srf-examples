#pragma once
// 카메라들: 렌즈 값 (설정의 cameras) 과 로봇의 링크에서 자리를 정하고, 장면을 찍어 그림과 정답 상자를 낸다
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "belt_scene.hpp"
#include "openarm.hpp"
#include "srf_simulator/render/scene_renderer.hpp"

namespace openarm_recycling::data_make {

struct Shot {
  std::string camera;  // chest · left_wrist · right_wrist
  srf_simulator::render::Camera lens;
  srf_simulator::render::Lighting light;
  double exposure = 0.0;  // s: 이 동안 벨트가 흐른 만큼 번진다
};

struct Seen {  // 그림에 보이는 물건 하나
  const Thing* thing = nullptr;
  int x0 = 0, y0 = 0, x1 = 0, y1 = 0;  // 보이는 화소를 두른 상자 (x1 · y1 은 그 다음 화소)
  int pixels = 0, whole = 0;           // 보이는 화소 · 가리는 것이 없을 때의 화소
  bool cut = false;                    // 화면 끝에 닿았다
};

struct Picture {
  int width = 0, height = 0;
  std::vector<std::uint8_t> rgb;  // 로봇이 너무 가려 쓸모없으면 비어 있다
  std::vector<Seen> seen;
};

constexpr int kRobot = 0;  // 번호 버퍼에서 로봇 (세상의 물건은 1 부터)

class CameraRig {
 public:
  CameraRig(const srf_engine::Json& cameras, const srf_engine::Json& light) : cameras_(cameras), light_(light) {}
  [[nodiscard]] Shot aim(const std::string& camera, const OpenArm& robot, const srf_simulator::render::Pose& base, const OpenArm::Joints& joints, double raised, Dice& dice) const;  // raised: 받침대의 높이가 범위의 어디인가 (0 … 1)
  // robots: 로봇들의 조각 (벨트와 같이 흐르지 않는다). 그 번호는 kRobot
  [[nodiscard]] Picture take(const Shot& shot, const BeltScene& scene, const std::vector<srf_simulator::render::Instance>& robots) const;
  [[nodiscard]] const std::string& backend() const { return backend_; }  // 무엇으로 그렸나 ("cuda: …")

 private:
  [[nodiscard]] srf_simulator::render::Lighting lighting(Dice& dice) const;
  void draw(const Shot& shot, const std::vector<srf_simulator::render::Instance>& instances, srf_simulator::render::Frame& frame, bool ids) const;

  srf_engine::Json cameras_, light_;
  mutable std::string backend_;
};

}  // namespace openarm_recycling::data_make
