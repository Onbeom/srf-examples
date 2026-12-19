#include "engine.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <map>

#include "realsense_srf/nodes/realsense_node.hpp"
#include "realsense_srf/realsense_camera.hpp"
#include "srf_cartographer/nodes/cartographer_node.hpp"
#include "srf_engine/nodes/diagnostic_aggregator_node.hpp"
#include "srf_engine/nodes/twist_mux_node.hpp"
#include "srf_engine/sensor/sensor_manager.hpp"
#include "srf_map/codecs.hpp"
#include "srf_map/nodes/map_catalog_node.hpp"
#include "srf_map/nodes/map_marker_node.hpp"
#include "srf_map/nodes/map_saver_node.hpp"
#include "srf_map/nodes/map_server_node.hpp"
#include "srf_nav/nodes/velocity_smoother_node.hpp"
#include "srf_point_cloud_reconstruction/nodes/point_cloud_reconstruction_node.hpp"
#include "srf_tf/nodes/robot_state_publisher_node.hpp"
#include "srf_tf/tf_topics.hpp"

namespace rgbd_slam {

namespace {
using Params = std::map<std::string, srf_engine::ParamValue>;

// 손에 든 장치의 odom: 움직임을 모르므로 odom → base_footprint 는 제자리 (항등), base_footprint → base_link 는 손에 든 높이.
// 실제 움직임은 cartographer 가 map → odom 으로 고친다 (지도 좌표의 자세 = map → odom 그대로).
class HeldOdomNode final : public srf_engine::Node {
 public:
  HeldOdomNode(srf_engine::Context& context, double height) : Node(context, "held_odom"), tf_(*this) {
    srf_engine::msgs::TransformStamped ground, up;
    ground.header.frame_id = "odom";
    ground.child_frame_id = "base_footprint";
    ground.transform.rotation = {0.0, 0.0, 0.0, 1.0};
    up.header.frame_id = "base_footprint";
    up.child_frame_id = "base_link";
    up.transform.translation = {0.0, 0.0, height};
    up.transform.rotation = {0.0, 0.0, 0.0, 1.0};
    tf_.send_transform(std::vector<srf_engine::msgs::TransformStamped>{ground, up});
  }

 private:
  srf_tf::StaticTransformBroadcaster tf_;
};
}  // namespace

Engine::Engine(srf_engine::Context& context, const EngineOptions& o, realsense_srf::RealSenseCamera* camera) : context_(context), camera_(camera) {
  srf_map::register_codecs();  // 지도 서비스를 다른 프로세스 (Viz) 가 부른다
  const auto add = [this](std::unique_ptr<srf_engine::Node> node) { nodes_.push_back(std::move(node)); };

  add(std::make_unique<HeldOdomNode>(context, o.hold_height));
  if (camera_ != nullptr) {
    add(std::make_unique<realsense_srf::RealSenseNode>(
        context, *camera_, "realsense",
        Params{{"color_topic", o.camera_color_topic}, {"depth_topic", o.camera_depth_topic}, {"color_frame", o.camera_color_frame}, {"depth_frame", o.camera_depth_frame},
               {"depth_period", o.camera_depth_period}, {"pointcloud", true}, {"pointcloud_topic", o.camera_points_topic},
               {"color_hfov_deg", o.camera_color_hfov_deg}, {"depth_hfov_deg", o.camera_depth_hfov_deg}, {"depth_vfov_deg", o.camera_depth_vfov_deg}}));
  }
  add(std::make_unique<srf_engine::nodes::DiagnosticAggregatorNode>(context));  // diagnostics → diagnostics_agg (Viz 의 Diagnostics 탭)
  // 시뮬레이터의 몸을 키보드 · Viz 텔레옵으로 움직일 때: cmd_vel_teleop → twist_mux → velocity_smoother → cmd_vel (실기에서는 받는 쪽이 없다)
  add(std::make_unique<srf_engine::nodes::TwistMuxNode>(
      context, "twist_mux",
      Params{{"cmd_vel_out", std::string("cmd_vel_mux")}, {"topics", std::vector<std::string>{"teleop"}},
             {"teleop.topic", std::string("cmd_vel_teleop")}, {"teleop.priority", std::int64_t{100}}, {"teleop.timeout", 0.5}}));
  add(std::make_unique<srf_nav::VelocitySmootherNode>(
      context, "velocity_smoother",
      Params{{"cmd_vel_in_topic", std::string("cmd_vel_mux")}, {"cmd_vel_out_topic", std::string("cmd_vel")}, {"max_linear_accel", 1.0}, {"max_angular_accel", 2.0},
             {"max_linear_speed", 1.0}, {"max_angular_speed", 1.5}, {"max_linear_speed_y", 1.0}, {"max_linear_speed_z", 0.5}, {"max_linear_accel_z", 1.0},
             {"frequency", 100.0}, {"input_timeout", 0.5}}));
  add(std::make_unique<srf_tf::RobotStatePublisherNode>(context, "robot_state_publisher", Params{{"robot_description", o.robot_description}}));
  add(std::make_unique<srf_point_cloud_reconstruction::PointCloudReconstructionNode>(
      context, "point_cloud_reconstruction",
      Params{{"device", std::string("auto")}, {"cloud_topic", o.camera_points_topic}, {"slam_status_topic", std::string("slam_status")}, {"clear_range_m", 10.0},
             {"occluded_clear_m", 1.5},
             // shortcut: map_surface 는 지도 전체가 메시지 하나 (점마다 16 바이트) 라 4 MiB (약 26 만 점) 를 넘으면 연결이 끊긴다 — 넓은 곳은 칸을 크게 (제대로는 조각으로)
             {"voxel_size", o.surface_voxel_size}, {"truncation", std::max(0.04, 3.0 * o.surface_voxel_size)}}));
  // SLAM: 2D 라이다 · odom 이 없다. points (재구성 노드가 내보내는 카메라 클라우드) 를 바닥에 눌러 지도에 맞추고, visual_topic (색 포인트 클라우드) 의 특징점으로 프레임 사이 움직임을 구한다.
  //   예상 자리 = 직전 자리 (고정 odom) 이므로 검색 창을 넓히고, "예상 자리에서 멀수록 깎는" 가중치는 0 (사람은 예상을 따라 움직이지 않는다).
  Params slam{{"mode", std::string("mapping")}, {"scan_topic", std::string()}, {"points_topic", srf_engine::POINTS_TOPIC_NAME},
              {"points_min_height", o.points_min_height}, {"points_max_height", o.points_max_height},
              {"linear_search_window", o.linear_search_window}, {"angular_search_window", o.angular_search_window},
              {"translation_delta_cost_weight", 0.0}, {"rotation_delta_cost_weight", 0.0},
              {"loop_closure", true}, {"loop_search_radius", 2.0}, {"loop_min_travel", 6.0},
              {"body_clear_radius", 0.3}, {"odom_static", true}};
  if (o.visual) slam["visual_topic"] = o.camera_points_topic;
  // shortcut: 튜닝용 — RGBD_SLAM_PARAMS="num_matching_points=300,min_score=0.5" 로 cartographer 값을 덮는다 (숫자 · true/false · 문자열). 정해지면 위 기본값으로 옮기고 지운다
  if (const char* extra = std::getenv("RGBD_SLAM_PARAMS")) {
    std::string text = extra;
    for (std::size_t from = 0; from < text.size();) {
      const std::size_t end = std::min(text.find(',', from), text.size());
      const std::string item = text.substr(from, end - from);
      from = end + 1;
      const std::size_t eq = item.find('=');
      if (eq == std::string::npos) continue;
      const std::string key = item.substr(0, eq), value = item.substr(eq + 1);
      char* rest = nullptr;
      const double number = std::strtod(value.c_str(), &rest);
      if (value == "true" || value == "false") slam[key] = value == "true";
      else if (rest != value.c_str() && *rest == '\0') slam[key] = number;  // int 인 값 (num_matching_points) 은 아래에서 되돌린다
      else slam[key] = value;
      if (key == "num_matching_points" || key == "match_every") slam[key] = static_cast<std::int64_t>(number);
      std::fprintf(stderr, "[rgbd_slam] cartographer %s = %s\n", key.c_str(), value.c_str());
    }
  }
  add(std::make_unique<srf_cartographer::CartographerNode>(context, "cartographer_node", slam));
  add(std::make_unique<srf_map::MapServerNode>(context, "map_server", Params{{"maps_directory", o.maps_directory}}));
  add(std::make_unique<srf_map::MapSaverNode>(context, "map_saver", Params{{"maps_directory", o.maps_directory}}));
  add(std::make_unique<srf_map::MapMarkerNode>(context, "map_marker"));
  add(std::make_unique<srf_map::MapCatalogNode>(
      context, "map_catalog",
      Params{{"maps_directory", o.maps_directory}, {"map_server", std::string("map_server")}, {"map_saver", std::string("map_saver")}, {"list_period", 1.0}}));
}

Engine::~Engine() {
  stop();
  while (!nodes_.empty()) nodes_.pop_back();  // 뒤 (나중에 만든 노드) 부터
}

bool Engine::start() {
  if (started_) return false;
  (void)context_.sensors().start();
  started_ = true;
  std::fprintf(stderr, "[rgbd_slam] hardware: camera=%s\n", camera_ == nullptr ? "off" : camera_->is_connected() ? "yes" : "no");
  return true;
}

void Engine::stop() {
  if (!started_) return;
  context_.sensors().stop();
  if (camera_ != nullptr) camera_->stop();
  started_ = false;
}

}  // namespace rgbd_slam
