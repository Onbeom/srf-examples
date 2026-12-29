#pragma once
// 팔 하나와 그 손끝의 손잡이 (웹의 front/ArmHandle.ts): 어디로 끌었나, 그 자리로 손을 가져가는 관절값, 그리퍼를 얼마나 벌리려나
#include <QPainter>
#include <QPointF>

#include <optional>
#include <string>
#include <vector>

#include "engine/arms_config.hpp"
#include "srf_manipulation/arm_chain.hpp"
#include "srf_viz/qt/tip_handle.hpp"
#include "viz/core/arm_mover.hpp"

namespace openarm::qt {

class ArmHandle {
 public:
  using Transform = srf_engine::msgs::Transform;
  using Part = srf_viz::qt::TipHandle::Part;
  struct Goal {
    srf_manipulation::Joints q;
    bool reached = false;  // false = 팔이 거기까지 못 간다
  };
  struct Hit {
    Part part;
    double depth = 0.0;  // 눈에서 멀수록 크다
  };

  // 로봇의 글에 있는 팔들: 손끝이 있는 제어기마다 하나. mover 는 이것보다 오래 산다
  static std::vector<ArmHandle> of(const std::string& urdf, const ArmsConfig& arms, ArmMover& mover);

  [[nodiscard]] const std::string& controller() const { return controller_; }
  [[nodiscard]] const std::string& side() const { return side_; }
  [[nodiscard]] const std::optional<Goal>& goal() const { return goal_; }
  [[nodiscard]] bool held() const { return target_.has_value(); }
  [[nodiscard]] srf_manipulation::Pose pose(const srf_manipulation::Joints& q) const;     // 이 팔의 관절 이름 → 값
  [[nodiscard]] srf_engine::msgs::Vector3 hand(const srf_manipulation::Joints& q) const { return chain_.fk(q).translation; }
  [[nodiscard]] std::optional<srf_manipulation::Joints> joints(const srf_manipulation::Pose& from) const;  // 이 팔의 것만, 손까지의 차례로. 없는 관절이 있으면 없다
  [[nodiscard]] std::optional<srf_manipulation::Joints> aim() const;  // 가고 있는 곳: 막대가 시킨 것도. 없으면 서 있다

  void hear(srf_manipulation::Pose now) { now_ = std::move(now); }
  void let_go() { target_.reset(), goal_.reset(), opened_.reset(); }
  void drop_fingers() { opened_.reset(); }
  void drag(const srf_viz::qt::TipHandle::Eye& eye, Part part, QPointF from, QPointF to);
  bool open_gripper();  // 손가락을 놓았다: 막대처럼 그리로 간다. false = 이 화면은 팔을 움직이지 않는다

  [[nodiscard]] std::optional<Hit> pick(const srf_viz::qt::TipHandle::Eye& eye, QPointF at) const;
  void draw(QPainter& painter, const srf_viz::qt::TipHandle::Eye& eye, std::optional<Part> lit) const;  // lit: 잡았거나 마우스 밑의 것

 private:
  struct Finger {
    std::string joint;
    double most = 0.0;
  };
  ArmHandle(std::string controller, srf_manipulation::ArmChain chain, ArmMover& mover);

  [[nodiscard]] std::optional<srf_manipulation::Joints> now() const { return joints(now_); }
  [[nodiscard]] std::optional<Transform> tip() const;
  [[nodiscard]] std::optional<srf_viz::qt::TipHandle::Grip> grip() const;

  std::string controller_, side_;
  srf_manipulation::ArmChain chain_;
  std::optional<Finger> finger_;
  ArmMover* mover_;
  srf_viz::qt::TipHandle handle_;
  srf_manipulation::Pose now_;
  std::optional<Transform> target_;  // 끌고 있는 자리. 없으면 아무도 안 잡았다
  std::optional<Goal> goal_;
  std::optional<double> opened_;  // 끌고 있는 손가락, m
};

}  // namespace openarm::qt
