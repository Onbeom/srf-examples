#include "viz/web/iphone_imu_arm_teleop_web_plugin.hpp"

#include <utility>

#include "srf_viz/web/web_rpc.hpp"

namespace openarm {
namespace {

srf_engine::Json answer(const std::string& error) {
  auto reply = srf_engine::Json::object();
  if (!error.empty()) reply["error"] = error;
  return reply;
}

}  // namespace

IphoneImuArmTeleopWebPlugin::IphoneImuArmTeleopWebPlugin(const srf_engine::Json& teleop, srf_engine::LifecycleServiceClient& node) : IphoneImuArmTeleopWebPlugin(PhoneTeleopModel::phones_of(teleop), node) {}

IphoneImuArmTeleopWebPlugin::IphoneImuArmTeleopWebPlugin(PhoneTeleopModel::Phones phones, srf_engine::LifecycleServiceClient& node)
    : VizWebPlugin({PhoneTeleopModel::kNode, "iPhone → OpenArm", "/openarm.js", phones}), phones_(std::move(phones)), teleop_(node) {}

void IphoneImuArmTeleopWebPlugin::configure(srf_viz::web::VizWebHost& host) {
  using srf_engine::Json;
  for (const auto& [phone, controller] : phones_) {
    host.add_topic({phone + "/imu/data", srf_engine::net::Kind::Imu, srf_engine::QOS_SENSOR_DATA});
    host.add_topic({phone + "/target_pose", srf_engine::net::Kind::Pose, srf_engine::QOS_DEFAULT});
    host.add_topic({phone + "/target_joint_states", srf_engine::net::Kind::JointState, srf_engine::QOS_DEFAULT});
  }
  host.rpc().add_service("teleop/start", [this](const Json&) { return answer(teleop_.activate()); }, true);  // 멈추기가 기다리지 않게
  host.rpc().add_stop_service("teleop/stop", [this](const Json&) { return answer(teleop_.deactivate_everywhere()); });
}

}  // namespace openarm
