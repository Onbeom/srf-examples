#include "engine/nodes/nearest/nearest_node.hpp"

#include <cmath>
#include <cstdio>
#include <numbers>

namespace my_app {

NearestNode::NearestNode(srf_engine::Context& context) : Node(context, "nearest") {
  publisher_ = create_publisher<srf_engine::msgs::String>("nearest_obstacle");
  subscription_ = subscribe<srf_engine::msgs::LaserScan>("scan", [this](const srf_engine::msgs::LaserScan& scan) { scan_ = scan; }, srf_engine::QOS_SENSOR_DATA);
  timer_ = create_timer(1.0, [this] { say(); });
}

void NearestNode::say() {
  double nearest = scan_.range_max, angle = 0.0;
  for (std::size_t i = 0; i < scan_.ranges.size(); ++i) {
    const double range = scan_.ranges[i];  // out of range is inf or 0
    if (range >= scan_.range_min && range < nearest) nearest = range, angle = scan_.angle_min + static_cast<double>(i) * scan_.angle_increment;
  }
  if (nearest >= scan_.range_max) return;
  char text[64];
  std::snprintf(text, sizeof(text), "%.2f m at %.0f deg", nearest, std::remainder(angle, 2.0 * std::numbers::pi) * 180.0 / std::numbers::pi);
  publisher_.publish(srf_engine::msgs::String{text});
}

}  // namespace my_app
