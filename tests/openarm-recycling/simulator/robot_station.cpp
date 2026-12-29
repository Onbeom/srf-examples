#include "robot_station.hpp"

#include <utility>

namespace openarm_recycling {

RobotStation::RobotStation(srf_simulator::Simulator& simulator, srf_simulator::robots::ArmRobot& body, const srf_engine::Json& arms, const std::string& urdf, const openarm::ArmCheck& check, srf_engine::Context::Options options)
    : body_(body), app_(nullptr, std::move(options)), device_(openarm_srf::openarm_joints(urdf, arms["limits"]["rad_per_s"].as_double(), arms["limits"]["m_per_s"].as_double())) {
  body_.set_manual_arm(false);  // 처음부터 제어기의 명령을 듣는다
  simulator.add_plugin(device_, simulator.add_robot(body_, app_));
  robot_ = std::make_unique<openarm::Robot>(app_.context(), device_, check, openarm::robot_options(arms, urdf));
  robot_->start();
}

}  // namespace openarm_recycling
