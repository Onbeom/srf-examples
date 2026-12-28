# openarm: ROS 2 로 도는 두 팔 (OpenArm) 을 srf 에서 보고 움직인다. ROS 와는 ros2-bridge-srf 로만 말한다
#   engine/ 브리지와 고정 좌표   bridge/ 그 app   viz/ 화면 (web)
#   독립 프로젝트: tests/CMakeLists.txt 에 넣지 않고 이 폴더만으로 빌드한다 (./build.sh). bridge 는 ROS 2 를 source 한 셸에서만 생긴다
cmake_minimum_required(VERSION 3.25)
project(openarm LANGUAGES CXX)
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
foreach(lib srf-engine srf-tf srf-viz)
  add_subdirectory(${_libs}/${lib} ${CMAKE_CURRENT_BINARY_DIR}/${lib})
endforeach()

find_package(ament_cmake QUIET)  # ROS 2
if(ament_cmake_FOUND)
  # 이 앱이 안 쓰는 것: NavigateToPose (srf-nav 가 필요하다) · bag 변환 (srf 가 필요하다)
  set(CMAKE_DISABLE_FIND_PACKAGE_nav2_msgs ON)
  set(CMAKE_DISABLE_FIND_PACKAGE_rosbag2_cpp ON)
  add_subdirectory(${_libs}/ros2-bridge-srf ${CMAKE_CURRENT_BINARY_DIR}/ros2-bridge-srf)

  add_library(openarm_engine STATIC engine/engine.cpp)
  target_include_directories(openarm_engine PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
  target_link_libraries(openarm_engine PUBLIC ros2_bridge_srf::ros2_bridge_srf PRIVATE srf_tf::srf_tf)
  target_compile_options(openarm_engine PRIVATE -Wall -Wextra -Wpedantic)

  add_executable(bridge bridge/main.cpp)
  target_link_libraries(bridge PRIVATE openarm_engine)
  target_compile_options(bridge PRIVATE -Wall -Wextra -Wpedantic)
else()
  message(STATUS "openarm: ROS 2 가 없다 — 화면만 빌드한다")
endif()

add_subdirectory(${_libs}/srf-tf/viz ${CMAKE_CURRENT_BINARY_DIR}/srf-tf_viz)
add_executable(viz_web viz/web/main.cpp)
target_link_libraries(viz_web PRIVATE srf_viz::web srf_tf::viz_web)
target_compile_definitions(viz_web PRIVATE OPENARM_VIZ_WEB_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/artifacts/viz/web")
srf_viz_web_library(viz_web "${CMAKE_CURRENT_SOURCE_DIR}")  # viz/web/front/*.ts → artifacts/viz/web/openarm.js
srf_engine_translations(viz_web)  # artifacts/lang
target_compile_options(viz_web PRIVATE -Wall -Wextra -Wpedantic)
