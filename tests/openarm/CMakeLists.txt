# openarm: ROS 2 로 도는 두 팔 (OpenArm) 을 srf 에서 보고 움직인다. ROS 와는 ros2-bridge-srf 로만 말한다
#   simulator/ 물리 속의 팔 (openarm-srf, ROS 없이)   engine/ 브리지 · 문지기 · 로봇의 노드들   bridge/ 그 app   viz/ 화면 (web)   tools/ 관절 옮기기 (move)   tests/ 시험과 가짜 팔
#   독립 프로젝트: tests/CMakeLists.txt 에 넣지 않고 이 폴더만으로 빌드한다 (./build.sh). bridge 는 ROS 2 를 source 한 셸에서만 생긴다
cmake_minimum_required(VERSION 3.25)
project(openarm LANGUAGES C CXX)  # C: 물리 (MuJoCo)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(_libs ${CMAKE_CURRENT_SOURCE_DIR}/../../libs)

set(SRF_BUILD_TESTS OFF)
set(SRF_BUILD_BENCH OFF)
set(SRF_BUILD_EXAMPLES OFF)
set(SRF_BUILD_VIZ OFF)
set(SRF_BUILD_VIZ_TUI OFF)
set(SRF_BUILD_TOOLS OFF)
set(BUILD_TESTING OFF)
foreach(lib srf-engine srf-tf srf-viz srf-control srf-manipulation opencr-srf openarm-srf srf-simulator)  # opencr-srf: E-STOP 노드만
  add_subdirectory(${_libs}/${lib} ${CMAKE_CURRENT_BINARY_DIR}/${lib})
endforeach()

find_package(ament_cmake QUIET)  # ROS 2
if(ament_cmake_FOUND)
  # 이 앱이 안 쓰는 것: NavigateToPose (srf-nav 가 필요하다) · bag 변환 (srf 가 필요하다)
  set(CMAKE_DISABLE_FIND_PACKAGE_nav2_msgs ON)
  set(CMAKE_DISABLE_FIND_PACKAGE_rosbag2_cpp ON)
  add_subdirectory(${_libs}/ros2-bridge-srf ${CMAKE_CURRENT_BINARY_DIR}/ros2-bridge-srf)

  add_library(openarm_engine STATIC engine/engine.cpp engine/arm_guard.cpp)
  target_include_directories(openarm_engine PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
  target_link_libraries(openarm_engine PUBLIC ros2_bridge_srf::ros2_bridge_srf PRIVATE srf_tf::srf_tf)
  target_compile_options(openarm_engine PRIVATE -Wall -Wextra -Wpedantic)

  add_executable(bridge bridge/main.cpp)
  target_link_libraries(bridge PRIVATE openarm_engine)
  target_compile_options(bridge PRIVATE -Wall -Wextra -Wpedantic)

  # 시험: ./run-tests.sh
  get_target_property(SRF_ENGINE_SOURCE_DIR srf_engine SOURCE_DIR)  # 엔진의 시험 틀
  add_executable(openarm_tests tests/test_arm_guard.cpp ${SRF_ENGINE_SOURCE_DIR}/tests/test_main.cpp)
  target_include_directories(openarm_tests PRIVATE ${SRF_ENGINE_SOURCE_DIR}/tests)
  target_link_libraries(openarm_tests PRIVATE openarm_engine)
  target_compile_options(openarm_tests PRIVATE -Wall -Wextra -Wpedantic)
else()
  message(STATUS "openarm: ROS 2 가 없다 — 화면만 빌드한다")
endif()

# 시뮬레이터: ROS 가 없어도 된다
add_subdirectory(${_libs}/openarm-srf/simulator ${CMAKE_CURRENT_BINARY_DIR}/openarm-srf_simulator)
add_executable(simulator simulator/main.cpp engine/robot.cpp)
target_include_directories(simulator PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(simulator PRIVATE openarm_srf::simulator opencr_srf::opencr_srf srf_control::srf_control srf_tf::srf_tf srf_simulator::robots)
target_compile_options(simulator PRIVATE -Wall -Wextra -Wpedantic)

add_executable(move tools/move.cpp)
target_link_libraries(move PRIVATE srf_engine::srf_engine)
target_compile_options(move PRIVATE -Wall -Wextra -Wpedantic)

add_subdirectory(${_libs}/srf-tf/viz ${CMAKE_CURRENT_BINARY_DIR}/srf-tf_viz)
add_executable(viz_web viz/web/main.cpp)
target_include_directories(viz_web PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(viz_web PRIVATE srf_viz::web srf_tf::viz_web srf_manipulation::srf_manipulation)  # 계획 노드 (arm_teleop.hpp)
target_compile_definitions(viz_web PRIVATE OPENARM_VIZ_WEB_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/artifacts/viz/web")
srf_viz_web_library(viz_web "${CMAKE_CURRENT_SOURCE_DIR}")  # viz/web/front/*.ts → artifacts/viz/web/openarm.js
srf_engine_translations(viz_web)  # artifacts/lang
target_compile_options(viz_web PRIVATE -Wall -Wextra -Wpedantic)
