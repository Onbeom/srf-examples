#pragma once

// rgbd-slam ws 의 엔진: RealSense 하나 (+ 라즈베리파이) 를 손에 들고 걸으며 SLAM 한다 — 바퀴 · IMU · 2D 라이다가 없다.
//   움직임을 알 수 있는 것은 카메라 (색 + depth) 뿐이라 odom 은 "움직이지 않는다" 로 둔다 (odom → base_footprint → base_link 고정 TF).
//   cartographer 가 포인트 클라우드 (바닥에 눌러 2D 점으로) 를 지도에 맞춰 map → odom 을 고치고, 시각 오도메트리 (visual_topic) 가 프레임 사이 움직임을 거든다.
//   밖에서 장치를 넣어 주면 드라이버 노드와 스택을 조립한다 — 실기든 시뮬레이터든 같은 노드가 돈다 (시뮬레이터는 대역 장치를 넣는다).
//   스택: RealSenseNode (color · depth · 컬러 포인트 클라우드) · robot_state_publisher · point_cloud_reconstruction (points · map_surface)
//         · cartographer (points · visual → map · map → odom) · map_server · map_saver · map_marker · map_catalog · diagnostics
//         · twist_mux (cmd_vel_teleop → cmd_vel: 시뮬레이터의 몸을 움직일 때만 쓴다. 실기에는 받는 쪽이 없다)
#include <memory>
#include <string>
#include <vector>

#include "srf_engine/context.hpp"
#include "srf_engine/msgs.hpp"
#include "srf_engine/node.hpp"

namespace realsense_srf {
class RealSenseCamera;
}

namespace rgbd_slam {

struct EngineOptions {
  std::string robot_description;  // URDF 본문 (base_link → camera_link → camera_rgb_optical_frame)
  std::string maps_directory = "maps";
  std::string camera_color_topic = "camera/color/image_raw";
  std::string camera_depth_topic = "camera/depth/image_rect_raw";
  std::string camera_points_topic = "camera/depth/color/points";  // RealSenseNode 가 depth + color 로 만든다 → 재구성 노드의 입력 · 시각 오도메트리의 입력
  std::string camera_color_frame = "camera_rgb_optical_frame";
  std::string camera_depth_frame = "camera_rgb_optical_frame";
  double camera_color_hfov_deg = 69.4;  // D435 기본. 시뮬레이터는 렌더 화각을 넣는다
  double camera_depth_hfov_deg = 87.0;
  double camera_depth_vfov_deg = 58.0;
  double camera_depth_period = 0.1;
  double hold_height = 1.3;           // 손에 든 높이 (바닥에서, m): base_footprint → base_link 고정 높이 = 바닥을 알려 주는 값
  double surface_voxel_size = 0.05;   // 3D 지도의 칸 (m) — 사무실처럼 넓은 곳은 크게 (map_surface 메시지 하나가 4 MiB 를 넘지 않게)
  double points_min_height = 0.15;    // 바닥에서 이 높이 구간의 점만 2D 지도의 벽이 된다 (바닥 · 천장 제외)
  double points_max_height = 2.0;
  bool visual = true;                 // 시각 오도메트리 (visual_topic) — 끄면 depth 매칭만
  double linear_search_window = 0.5;  // 걸음 사이에 움직인 만큼을 찾는 창 (odom 이 없어서 예상 자리 = 직전 자리)
  double angular_search_window = 0.5;
};

class Engine {
 public:
  Engine(srf_engine::Context& context, const EngineOptions& options, realsense_srf::RealSenseCamera* camera);
  ~Engine();

  bool start();  // 센서를 돌린다 (드라이버 노드가 장치를 읽기 시작한다)
  void stop();

 private:
  srf_engine::Context& context_;
  realsense_srf::RealSenseCamera* camera_;
  std::vector<std::unique_ptr<srf_engine::Node>> nodes_;
  bool started_ = false;
};

}  // namespace rgbd_slam
