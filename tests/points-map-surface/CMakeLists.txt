# points · map_surface ws: recycling-ws · default-ws 와 무관한 독립 프로젝트 (라이브러리는 libs/ 만 쓴다)
set(_libs ${PROJECT_SOURCE_DIR}/../libs)

# 1) ctest: 재구성 노드 + cartographer 를 한 Context 에 띄우고 만든 스캔 · 클라우드를 흘린다
srf_examples_test(points_map_surface points_map_surface.cpp)
target_link_libraries(points_map_surface PRIVATE srf_point_cloud_reconstruction::srf_point_cloud_reconstruction srf_cartographer::srf_cartographer)

# 2) 로봇 스택 (engine/): 하드웨어 장치 (OpenCR · LDS · RealSense — 실기든 시뮬레이터의 대역이든) 를 받아 드라이버 노드와 로봇 스택을 띄운다
add_library(points_map_surface_engine STATIC engine/engine.cpp)
target_include_directories(points_map_surface_engine PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(points_map_surface_engine PUBLIC srf_engine::srf_engine PRIVATE srf_tf::srf_tf srf_localization::srf_localization srf_map::srf_map
  srf_point_cloud_reconstruction::srf_point_cloud_reconstruction srf_cartographer::srf_cartographer srf_nav::srf_nav
  opencr_srf::opencr_srf lds03_srf::lds03_srf realsense_srf::realsense_srf)
target_compile_options(points_map_surface_engine PRIVATE -Wall -Wextra -Wpedantic)

# 3) 시뮬레이터 (진실 화면 창, --headless 면 창 없이) — examples/recycling-ws/simulator 와 같은 짜임 (./run-simulator.sh):
#    world (월드 → 메시) · render (3D 렌더러, CPU · GPU) · robots (로봇마다 파일 하나) · hardwares (실기 장치의 대역) · view (진실 화면 · 창) · panels
find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Widgets OPTIONAL_COMPONENTS OpenGLWidgets)
# macOS SDK 에는 AGL.framework 가 없다 — Qt 가 WrapOpenGL 에 다시 넣는 것을 걷어낸다 (tests/simulator · recycling-ws 와 같은 처리)
if(APPLE AND TARGET WrapOpenGL::WrapOpenGL)
  get_target_property(_wrap_gl_libs WrapOpenGL::WrapOpenGL INTERFACE_LINK_LIBRARIES)
  if(_wrap_gl_libs)
    list(FILTER _wrap_gl_libs EXCLUDE REGEX "AGL")
    set_target_properties(WrapOpenGL::WrapOpenGL PROPERTIES INTERFACE_LINK_LIBRARIES "${_wrap_gl_libs}")
  endif()
endif()
add_executable(points_map_surface_simulator simulator/main.cpp
  simulator/world/scene_world.cpp
  simulator/render/scene_renderer.cpp simulator/render/gpu_renderer.cpp
  simulator/robots/turtlebot.cpp simulator/robots/turtlebot_manipulator.cpp simulator/robots/drone.cpp
  simulator/hardwares/realsense/simulator_realsense.cpp
  simulator/view/scene_view.cpp simulator/view/gpu_scene_view.cpp)
target_include_directories(points_map_surface_simulator PRIVATE simulator)
target_link_libraries(points_map_surface_simulator PRIVATE points_map_surface_engine srf_simulator::assets srf_tf::srf_tf Qt6::Widgets
  opencr_srf::opencr_srf lds03_srf::lds03_srf realsense_srf::realsense_srf)
target_compile_definitions(points_map_surface_simulator PRIVATE SRF_SIMULATOR_DATA="${_libs}/srf-simulator/data"
  POINTS_MAP_SURFACE_DESCRIPTION_DIR="${CMAKE_CURRENT_SOURCE_DIR}/engine/description"
  POINTS_MAP_SURFACE_MAPS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/artifacts/maps")
target_compile_options(points_map_surface_simulator PRIVATE -Wall -Wextra -Wpedantic)
if(TARGET Qt6::OpenGLWidgets)  # 진실 화면을 GPU (OpenGL) 로 — 없으면 CPU 렌더러만
  target_link_libraries(points_map_surface_simulator PRIVATE Qt6::OpenGLWidgets)
  target_compile_definitions(points_map_surface_simulator PRIVATE POINTS_MAP_SURFACE_HAS_OPENGL=1)
endif()
find_package(OpenGL QUIET COMPONENTS OpenGL EGL)  # 카메라 GPU 렌더 (render/gpu_renderer.cpp): EGL — 없으면 CPU 만
if(OpenGL_OpenGL_FOUND AND OpenGL_EGL_FOUND)
  target_link_libraries(points_map_surface_simulator PRIVATE OpenGL::OpenGL OpenGL::EGL)
  target_compile_definitions(points_map_surface_simulator PRIVATE POINTS_MAP_SURFACE_GPU_EGL)
endif()

# 4) 웹 Viz: 지도 · TF · SLAM 패널 · 텔레옵 + map_surface (3D 탭) — ./run-viz-web.sh
foreach(lib srf-map srf-tf srf-localization srf-nav realsense-srf lds03-srf opencr-srf)  # 라이브러리마다의 viz/ (두 번 더해도 된다)
  add_subdirectory(${_libs}/${lib}/viz ${CMAKE_CURRENT_BINARY_DIR}/${lib}_viz)
endforeach()
add_executable(points_map_surface_viz_web viz/web/main.cpp)
target_link_libraries(points_map_surface_viz_web PRIVATE srf_viz::web srf_map::viz_web srf_tf::viz_web srf_localization::viz_web srf_nav::viz_web realsense_srf::viz_web lds03_srf::viz_web opencr_srf::viz_web)
target_compile_definitions(points_map_surface_viz_web PRIVATE POINTS_MAP_SURFACE_VIZ_WEB_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/viz/web/www")
target_compile_options(points_map_surface_viz_web PRIVATE -Wall -Wextra -Wpedantic)

# 5) 시뮬레이터에 붙어 몰고 · 보고 · 저장하는 확인 (ctest 가 아니다 — ./sim.sh 가 시뮬레이터를 띄우고 이걸 돌린다)
add_executable(points_map_surface_sim_check sim_check.cpp)
target_link_libraries(points_map_surface_sim_check PRIVATE srf_map::srf_map srf_nav::srf_nav)  # 8) 주행: navigate_to_pose 액션
target_compile_options(points_map_surface_sim_check PRIVATE -Wall -Wextra -Wpedantic)
