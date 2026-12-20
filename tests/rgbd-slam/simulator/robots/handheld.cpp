// 손에 든 RealSense: 몸은 srf_simulator::robots::Drone (벽에 막히고, 앞 · 옆 · 위아래 · 제자리 회전을 하는 자유로운 몸) 이다.
//   바퀴 · IMU · odom 이 없다 — 드론의 odom 은 안 쓴다 (진짜 움직임을 SLAM 에 흘리지 않는다). 엔진이 odom → base_link 를 고정 TF 로 낸다.
//   cmd_vel → 몸: Viz 텔레옵 · 창의 키보드 (twist_mux → velocity_smoother) 와 걷기 (walker.hpp) 가 같은 길로 움직인다.
#include "robots/robot.hpp"
#include "srf_engine/node.hpp"
#include "srf_engine/qos.hpp"
#include "srf_simulator/robots/drone/drone.hpp"

namespace {
using namespace srf_engine;

class BodyNode final : public Node {
 public:
  BodyNode(Context& context, srf_simulator::robots::Drone& body) : Node(context, "handheld_body") {
    subscribe<msgs::Twist>("cmd_vel", [&body](const msgs::Twist& twist) { body.set_command(twist); }, QOS_COMMAND);
  }
};
}  // namespace

SimRobot make_handheld(const RobotArgs& a) {
  SimRobot r;
  auto* body = static_cast<srf_simulator::robots::Drone*>(a.world.add(std::make_unique<srf_simulator::robots::Drone>(a.noisy, 42U, a.hold_height), a.start));
  r.robot = body;
  static std::unique_ptr<BodyNode> node;  // shortcut: 프로세스가 끝날 때까지 산다 (시뮬레이터는 로봇을 하나만 만든다)
  node = std::make_unique<BodyNode>(a.context, *body);
  r.engine.robot_description = read_text(std::string(RGBD_SLAM_DESCRIPTION_DIR) + "/handheld.urdf");
  r.engine.hold_height = a.hold_height;
  r.joints = [] { return std::map<std::string, double>{}; };
  r.camera_title = "손에 든 RealSense";
  return r;
}
