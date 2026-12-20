# rgbd-slam ws: 손에 든 RealSense (+ 라즈베리파이) 로 큰 사무실을 걸으며 SLAM — recycling-ws · default-ws 와 무관한 독립 프로젝트 (라이브러리는 libs/ 만 쓴다)
set(_libs ${PROJECT_SOURCE_DIR}/../libs)

# 1) ctest: 걷는 사람 (웨이포인트 따라가기) 의 확인 — 시뮬레이터 · 엔진 없이
srf_examples_test(rgbd_slam rgbd_slam.cpp)
target_include_directories(rgbd_slam PRIVATE simulator)
target_link_libraries(rgbd_slam PRIVATE srf_engine::srf_engine)

# 2) 스택 (engine/): RealSense 장치 (실기든 시뮬레이터의 대역이든) 를 받아 드라이버 노드와 SLAM 스택을 띄운다 — 바퀴 · IMU · 라이다는 없다
add_library(rgbd_slam_engine STATIC engine/engine.cpp)
target_include_directories(rgbd_slam_engine PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(rgbd_slam_engine PUBLIC srf_engine::srf_engine PRIVATE srf_tf::srf_tf srf_map::srf_map
  srf_point_cloud_reconstruction::srf_point_cloud_reconstruction srf_cartographer::srf_cartographer srf_nav::srf_nav realsense_srf::realsense_srf)
target_compile_options(rgbd_slam_engine PRIVATE -Wall -Wextra -Wpedantic)

# 3) 시뮬레이터 (진실 화면 창, --headless 면 창 없이) — 월드 · 몸 · 렌더 · 진실 화면 · 시뮬 카메라는 라이브러리 (srf-simulator · realsense-srf/sim), 여기는 짜 맞추기만 (./run-simulator.sh)
find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Widgets)
# macOS SDK 에는 AGL.framework 가 없다 — Qt 가 WrapOpenGL 에 다시 넣는 것을 걷어낸다 (tests/simulator · recycling-ws 와 같은 처리)
if(APPLE AND TARGET WrapOpenGL::WrapOpenGL)
  get_target_property(_wrap_gl_libs WrapOpenGL::WrapOpenGL INTERFACE_LINK_LIBRARIES)
  if(_wrap_gl_libs)
    list(FILTER _wrap_gl_libs EXCLUDE REGEX "AGL")
    set_target_properties(WrapOpenGL::WrapOpenGL PROPERTIES INTERFACE_LINK_LIBRARIES "${_wrap_gl_libs}")
  endif()
endif()
add_subdirectory(${_libs}/realsense-srf/sim realsense_srf_sim_build)  # srf-simulator · Qt 뒤에 더해야 그 타깃을 본다
add_executable(rgbd_slam_simulator simulator/main.cpp simulator/robots/handheld.cpp)
target_include_directories(rgbd_slam_simulator PRIVATE simulator)
target_link_libraries(rgbd_slam_simulator PRIVATE rgbd_slam_engine srf_simulator::assets srf_simulator::scene realsense_srf::sim realsense_srf::sim_qt srf_tf::srf_tf Qt6::Widgets)
target_compile_definitions(rgbd_slam_simulator PRIVATE RGBD_SLAM_DESCRIPTION_DIR="${CMAKE_CURRENT_SOURCE_DIR}/engine/description"
  RGBD_SLAM_MAPS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/artifacts/maps")
target_compile_options(rgbd_slam_simulator PRIVATE -Wall -Wextra -Wpedantic)

# 4) 웹 Viz: 지도 · TF · SLAM 패널 (지도 저장 · 모드) · 텔레옵 + map_surface (3D 탭) · 카메라 — ./run-viz-web.sh
foreach(lib srf-map srf-tf srf-localization srf-nav realsense-srf)  # 라이브러리마다의 viz/ (두 번 더해도 된다)
  add_subdirectory(${_libs}/${lib}/viz ${CMAKE_CURRENT_BINARY_DIR}/${lib}_viz)
endforeach()
add_executable(rgbd_slam_viz_web viz/web/main.cpp)
target_link_libraries(rgbd_slam_viz_web PRIVATE srf_viz::web srf_map::viz_web srf_tf::viz_web srf_localization::viz_web srf_nav::viz_web realsense_srf::viz_web)
target_compile_definitions(rgbd_slam_viz_web PRIVATE RGBD_SLAM_VIZ_WEB_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/viz/web/www")
target_compile_options(rgbd_slam_viz_web PRIVATE -Wall -Wextra -Wpedantic)

# 5) 시뮬레이터에 붙어 걷는 동안 SLAM 오차를 재는 확인 (ctest 가 아니다 — ./sim.sh 가 시뮬레이터를 띄우고 이걸 돌린다)
add_executable(rgbd_slam_walk_check walk_check.cpp)
target_link_libraries(rgbd_slam_walk_check PRIVATE srf_map::srf_map srf_tf::srf_tf)
target_compile_options(rgbd_slam_walk_check PRIVATE -Wall -Wextra -Wpedantic)
