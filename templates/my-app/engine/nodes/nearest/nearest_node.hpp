#pragma once
#include "srf_engine/node.hpp"

namespace my_app {

// Your own node, the smallest useful one: reads the lidar (scan) and says where the nearest thing is (nearest_obstacle), once a second.
//   srf topic echo nearest_obstacle
class NearestNode final : public srf_engine::Node {
 public:
  explicit NearestNode(srf_engine::Context& context);

 private:
  void say();

  srf_engine::msgs::LaserScan scan_;  // callbacks of one node never run at the same time: no lock needed
  srf_engine::Subscription<srf_engine::msgs::LaserScan> subscription_;
  srf_engine::Publisher<srf_engine::msgs::String> publisher_;
  srf_engine::Timer timer_;
};

}  // namespace my_app
