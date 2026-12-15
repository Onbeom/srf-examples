# srf_recycling_ws 전용 웹 Viz 앱/플러그인. srf/build에서
#   -DSRF_VIZ_WEB_PROJECT_DIR=<this dir>
# 로 추가된다. HTTP 게이트웨이는 srf_viz::web 코어를 그대로 쓴다.

add_executable(srf_recycling_ws_viz_web main.cpp)
target_link_libraries(srf_recycling_ws_viz_web PRIVATE srf_viz::web srf_manipulation::srf_manipulation)  # mission_manager.hpp 가 moveit 헤더를 쓴다
target_include_directories(srf_recycling_ws_viz_web PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../../engine")  # recycle action 코덱 (engine/nodes/mission/mission_manager.hpp)
# 하드웨어 드라이버 패널 (realsense · lds03 · opencr): 드라이버 저장소의 viz/ 를 이 빌드에 더한다 (드라이버 README "Viewer plugins").
foreach(driver realsense lds03 opencr)
  add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/../../../libs/${driver}-srf/viz" "${CMAKE_CURRENT_BINARY_DIR}/${driver}_srf_viz")
endforeach()
target_link_libraries(srf_recycling_ws_viz_web PRIVATE realsense_srf::viz_web lds03_srf::viz_web opencr_srf::viz_web)
# 주행·지도 패널 (slam · navigation · mapeditor): srf-nav 의 viz/ (srf-nav README "Viewer plugins")
add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/../../../libs/srf-nav/viz" "${CMAKE_CURRENT_BINARY_DIR}/srf_nav_viz")
target_link_libraries(srf_recycling_ws_viz_web PRIVATE srf_nav::viz_web)
# 장비 자원 · 웹 터미널 패널 (resources): srf-system-agent 와 그 viz/
if(NOT TARGET srf_system_agent::srf_system_agent)
  add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/../../../libs/srf-system-agent" "${CMAKE_CURRENT_BINARY_DIR}/srf_system_agent")
endif()
# 라이브러리가 이미 다른 뷰어(먼저 처리된 프로젝트)에서 더해졌으면 그때 없던 패널 대상이 빠져 있다 — viz/ 를 다시 더한다 (대상마다 한 번만 정의)
add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/../../../libs/srf-system-agent/viz" "${CMAKE_CURRENT_BINARY_DIR}/srf_system_agent_viz")
target_link_libraries(srf_recycling_ws_viz_web PRIVATE srf_system_agent::viz_web)
target_compile_definitions(srf_recycling_ws_viz_web PRIVATE
  SRF_RECYCLING_WS_VIZ_WEB_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/www")
target_compile_options(srf_recycling_ws_viz_web PRIVATE -Wall -Wextra -Wpedantic)
set_target_properties(srf_recycling_ws_viz_web PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/viz/web"
)
