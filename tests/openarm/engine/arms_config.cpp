#include "engine/arms_config.hpp"

#include <fstream>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace openarm {

ArmsConfig::ArmsConfig(const srf_engine::Json& arms, std::map<std::string, std::string> packages)
    : packages_(std::move(packages)), urdf_(arms["urdf"].as_string()), srdf_(arms["srdf"].as_string()), root_frame_(arms["root_frame"].as_string()),
      max_speed_(arms["limits"]["rad_per_s"].as_double()), max_finger_speed_(arms["limits"]["m_per_s"].as_double()),
      can_{arms["can"]["right"].as_string(), arms["can"]["left"].as_string(), arms["can"]["fd"].as_bool()}, simulator_only_(arms["simulator_only"].as_bool()) {
  for (const auto& [name, joints] : arms["controllers"].as_object()) {
    auto& controller = controllers_[name];
    for (const auto& joint : joints.as_array()) controller.joints.push_back(joint.as_string());
    if (controller.joints.empty()) throw std::runtime_error("arms config: " + name + " has no joints");
    controller.tip = arms["tips"][name].as_string();
  }
  if (controllers_.empty()) throw std::runtime_error("arms config: controllers is empty");
}

ArmsConfig ArmsConfig::load(const srf_engine::AppConfig& app) {
  const auto arms = app.config("arms");
  if (!arms) throw std::runtime_error("'arms' is not in configs of the app.yaml");
  return ArmsConfig(*arms, app.packages());
}

const ArmsConfig::Controller& ArmsConfig::controller(const std::string& name) const {
  const auto found = controllers_.find(name);
  if (found == controllers_.end()) throw std::runtime_error("no such controller in the arms config: " + name);
  return found->second;
}

std::string ArmsConfig::text(const char* key, const std::string& uri) const {
  if (uri.empty()) throw std::runtime_error(std::string("arms config: ") + key + " is missing");
  std::ifstream file(srf_engine::resolve_package_uri(packages_, uri).value_or(uri));
  std::stringstream text;
  if (!file || !(text << file.rdbuf())) throw std::runtime_error("cannot read " + uri + " (is its package in packages? ./make-config.sh finds them in a shell with ROS 2)");
  return text.str();
}

}  // namespace openarm
