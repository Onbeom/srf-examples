# srf_default_ws 전용 웹 Viz 앱/플러그인. srf/build에서
#   -DSRF_VIZ_WEB_PROJECT_DIR=<this dir>
# 로 추가된다. HTTP 게이트웨이는 srf_viz::web 코어를 그대로 쓴다.

add_executable(srf_default_ws_viz_web main.cpp)
target_link_libraries(srf_default_ws_viz_web PRIVATE srf_viz::web srf_manipulation::srf_manipulation)  # moveit/* RPC (move_action 코덱)
# 하드웨어 드라이버 패널 (realsense · lds03 · opencr): 드라이버 저장소의 viz/ 를 이 빌드에 더한다 (드라이버 README "Viewer plugins").
foreach(driver realsense lds03 opencr)
  add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/../../../libs/${driver}-srf/viz" "${CMAKE_CURRENT_BINARY_DIR}/${driver}_srf_viz")
endforeach()
target_link_libraries(srf_default_ws_viz_web PRIVATE realsense_srf::viz_web lds03_srf::viz_web opencr_srf::viz_web)
# 주행·지도 패널 (slam · navigation): srf-nav 의 viz/ (srf-nav README "Viewer plugins")
add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/../../../libs/srf-nav/viz" "${CMAKE_CURRENT_BINARY_DIR}/srf_nav_viz")
target_link_libraries(srf_default_ws_viz_web PRIVATE srf_nav::viz_web)
target_compile_definitions(srf_default_ws_viz_web PRIVATE
  SRF_DEFAULT_WS_VIZ_WEB_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/www")
target_compile_options(srf_default_ws_viz_web PRIVATE -Wall -Wextra -Wpedantic)
set_target_properties(srf_default_ws_viz_web PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/viz/web"
)
