#pragma once
// 로봇 몸을 MuJoCo 명세 (mjSpec) 에 쌓는 도우미: 몸 · 형상 · 관절 · 위치/속도 모터 · 사이트를 이름으로 붙이고,
//   화면에 그릴 형상 목록 (모양 · 색 · 표면) 을 함께 모은다. 화면용 자세는 매 tick 에 MuJoCo 가 계산한 형상 자세를 읽는다.
#include <array>
#include <string>
#include <vector>

#include "srf_simulator/physics.hpp"
#include "srf_simulator/world.hpp"

namespace scenario {

using Vec3 = std::array<double, 3>;
using Quat = std::array<double, 4>;  // w, x, y, z (MuJoCo 순서, 정규화 안 해도 된다)

// 겉모습: 색 (그림에 곱한다) · 그림 이름 (artifacts/textures/, 비면 색만) · 그림 한 장 크기 (m) · 광택 0 ~ 1
struct Look {
  Vec3 color{0.7, 0.7, 0.7};
  std::string texture;
  double texture_size = 0.3;
  double gloss = 0.3;
};

// 위치 모터: kp (목표 − q) − kv q̇, 힘 한계
struct Motor {
  double kp, kv, force;
};

struct GeomVisual {
  std::string geom;
  srf_simulator::RobotVisualType type;
  Vec3 size;
  double radius, length;
  Look look;
};

class RobotBuilder {
 public:
  RobotBuilder(mjSpec* spec, std::vector<GeomVisual>& visuals) : spec_(spec), visuals_(visuals) {}

  mjsBody* body(mjsBody* parent, const std::string& name, Vec3 pos, Quat quat = {1, 0, 0, 0});
  void inertial(mjsBody* body, double mass, Vec3 pos, Vec3 diagonal);  // 실제 로봇 자료의 질량 · 관성을 그대로
  // 형상: size 는 MuJoCo 규약 (캡슐 · 원기둥 = 반지름, 반길이 / 상자 = 반폭 / 구 = 반지름). mass < 0 = 몸의 관성을 쓰고 형상 질량 없음.
  //   collides = false 이면 부딪히지 않는 장식 (화면에만)
  mjsGeom* geom(mjsBody* body, const std::string& name, mjtGeom type, Vec3 size, Vec3 pos, Quat quat, double mass, const Look& look, bool collides = true);
  void hinge(mjsBody* body, const std::string& name, Vec3 axis, double lower, double upper, double armature, const Motor& motor);
  void slide(mjsBody* body, const std::string& name, Vec3 axis, double lower, double upper, const Motor& motor);
  void wheel(mjsBody* body, const std::string& name, Vec3 axis, double gain, double force);  // 속도 모터 (rad/s 목표)
  mjsSite* site(mjsBody* body, const std::string& name, Vec3 pos, Quat quat = {1, 0, 0, 0});
  void imu(mjsBody* body, const std::string& name);  // 사이트 + accelerometer (name_accel) + gyro (name_gyro)

 private:
  void position_actuator(const std::string& joint, const Motor& motor);
  mjSpec* spec_;
  std::vector<GeomVisual>& visuals_;
};

}  // namespace scenario
