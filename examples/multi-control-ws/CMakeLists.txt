cmake_minimum_required(VERSION 3.25)
project(multi_control_ws LANGUAGES CXX)

# 로봇 2대를 한 viz 서버로 조종하는 ws (recycling-ws 와 같은 짜임). 라이브러리는 ../../libs 만 쓴다
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(SRF_BUILD_TESTS OFF)
set(SRF_BUILD_BENCH OFF)
set(SRF_BUILD_EXAMPLES OFF)
set(SRF_BUILD_VIZ OFF)      # Qt 뷰어 · 터미널 뷰어는 안 쓴다 (웹 게이트웨이만)
set(SRF_BUILD_VIZ_TUI OFF)
add_subdirectory(../../libs/srf-engine srf_engine_build)
add_subdirectory(../../libs/srf-tf srf_tf_build)
add_subdirectory(../../libs/srf-viz srf_viz_build)
add_subdirectory(../../libs/srf-map srf_map_build)
add_subdirectory(../../libs/srf-localization srf_localization_build)
add_subdirectory(../../libs/srf-nav srf_nav_build)  # 웹 Viz 의 SLAM 패널 (지도 저장)
add_subdirectory(../../libs/srf-point-cloud-reconstruction srf_point_cloud_reconstruction_build)
add_subdirectory(../../libs/srf-cartographer srf_cartographer_build)
# 하드웨어 드라이버 (실기 장치 · 시뮬레이터의 대역 장치가 같은 드라이버 노드를 탄다)
add_subdirectory(../../libs/opencr-srf opencr_srf_build)
add_subdirectory(../../libs/lds03-srf lds03_srf_build)
add_subdirectory(../../libs/realsense-srf realsense_srf_build)  # librealsense2 가 있으면 realsense_srf::device 도
add_subdirectory(../../libs/srf-simulator srf_simulator_build)  # 첫 빌드는 MuJoCo 를 받아 빌드한다 (몇 분)

set(_libs ${PROJECT_SOURCE_DIR}/../../libs)

# 2) 로봇 스택 (engine/): 하드웨어 장치 (OpenCR · LDS · RealSense — 실기든 시뮬레이터의 대역이든) 를 받아 드라이버 노드와 로봇 스택을 띄운다
add_library(multi_control_engine STATIC engine/engine.cpp)
target_include_directories(multi_control_engine PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(multi_control_engine PUBLIC srf_engine::srf_engine PRIVATE srf_tf::srf_tf srf_localization::srf_localization srf_map::srf_map
  srf_point_cloud_reconstruction::srf_point_cloud_reconstruction srf_cartographer::srf_cartographer srf_nav::srf_nav
  opencr_srf::opencr_srf lds03_srf::lds03_srf realsense_srf::realsense_srf)
target_compile_options(multi_control_engine PRIVATE -Wall -Wextra -Wpedantic)

# 3) 시뮬레이터 (진실 화면 창, --headless 면 창 없이) — recycling-ws/simulator 와 같은 짜임 (./run-simulator.sh):
#    world (월드 → 메시) · render (3D 렌더러, CPU · GPU) · robots (로봇마다 파일 하나) · hardwares (실기 장치의 대역) · view (진실 화면 · 창) · panels
find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Widgets OPTIONAL_COMPONENTS OpenGLWidgets)
# macOS SDK 에는 AGL.framework 가 없다 — Qt 가 WrapOpenGL 에 다시 넣는 것을 걷어낸다 (recycling-ws 와 같은 처리)
if(APPLE AND TARGET WrapOpenGL::WrapOpenGL)
  get_target_property(_multi_control_wrap_libs WrapOpenGL::WrapOpenGL INTERFACE_LINK_LIBRARIES)
  if(_multi_control_wrap_libs)
    list(FILTER _multi_control_wrap_libs EXCLUDE REGEX "AGL")
    set_target_properties(WrapOpenGL::WrapOpenGL PROPERTIES INTERFACE_LINK_LIBRARIES "${_multi_control_wrap_libs}")
  endif()
endif()
add_executable(multi_control_simulator simulator/main.cpp
  simulator/world/scene_world.cpp
  simulator/render/scene_renderer.cpp simulator/render/gpu_renderer.cpp
  simulator/robots/turtlebot.cpp simulator/robots/turtlebot_manipulator.cpp simulator/robots/drone.cpp
  simulator/hardwares/realsense/simulator_realsense.cpp
  simulator/view/scene_view.cpp simulator/view/gpu_scene_view.cpp)
target_include_directories(multi_control_simulator PRIVATE simulator)
target_link_libraries(multi_control_simulator PRIVATE multi_control_engine srf_simulator::assets srf_tf::srf_tf Qt6::Widgets
  opencr_srf::opencr_srf lds03_srf::lds03_srf realsense_srf::realsense_srf)
target_compile_definitions(multi_control_simulator PRIVATE SRF_SIMULATOR_DATA="${_libs}/srf-simulator/data"
  MULTI_CONTROL_DESCRIPTION_DIR="${CMAKE_CURRENT_SOURCE_DIR}/engine/description"
  MULTI_CONTROL_MAPS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/artifacts/maps")
target_compile_options(multi_control_simulator PRIVATE -Wall -Wextra -Wpedantic)
if(TARGET Qt6::OpenGLWidgets)  # 진실 화면을 GPU (OpenGL) 로 — 없으면 CPU 렌더러만
  target_link_libraries(multi_control_simulator PRIVATE Qt6::OpenGLWidgets)
  target_compile_definitions(multi_control_simulator PRIVATE MULTI_CONTROL_HAS_OPENGL=1)
endif()
find_package(OpenGL QUIET COMPONENTS OpenGL EGL)  # 카메라 GPU 렌더 (render/gpu_renderer.cpp): EGL — 없으면 CPU 만
if(OpenGL_OpenGL_FOUND AND OpenGL_EGL_FOUND)
  target_link_libraries(multi_control_simulator PRIVATE OpenGL::OpenGL OpenGL::EGL)
  target_compile_definitions(multi_control_simulator PRIVATE MULTI_CONTROL_GPU_EGL)
endif()

# 4) 웹 Viz: 지도 · TF · SLAM 패널 · 텔레옵 + map_surface (3D 탭) — ./run-viz-web.sh
foreach(lib srf-map srf-tf srf-localization srf-nav realsense-srf lds03-srf opencr-srf)  # 라이브러리마다의 viz/ (두 번 더해도 된다)
  add_subdirectory(${_libs}/${lib}/viz ${CMAKE_CURRENT_BINARY_DIR}/${lib}_viz)
endforeach()
add_executable(multi_control_viz_web viz/web/main.cpp)
target_link_libraries(multi_control_viz_web PRIVATE srf_viz::web srf_map::viz_web srf_tf::viz_web srf_localization::viz_web srf_nav::viz_web realsense_srf::viz_web lds03_srf::viz_web opencr_srf::viz_web)
target_compile_definitions(multi_control_viz_web PRIVATE MULTI_CONTROL_VIZ_WEB_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/viz/web/www")
target_compile_options(multi_control_viz_web PRIVATE -Wall -Wextra -Wpedantic)

