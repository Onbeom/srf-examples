# openarm-recycling: 벨트 옆의 OpenArm 두 대가 캔과 PET 를 골라낸다. 시뮬레이터만 있다 (진짜 팔은 아직 아니다)
#   simulator/ 벨트 줄 · 물건 · 통 세기 · 그림   data-make/ · ml/ 검출기의 그림과 학습 (따로 빌드한다)
#   독립 프로젝트: tests/CMakeLists.txt 에 넣지 않고 이 폴더만으로 빌드한다 (./build.sh)
cmake_minimum_required(VERSION 3.25)
project(openarm_recycling LANGUAGES C CXX)  # C: 물리 (MuJoCo)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(_libs ${CMAKE_CURRENT_SOURCE_DIR}/../../libs)
set(_openarm ${CMAKE_CURRENT_SOURCE_DIR}/../openarm)

foreach(option SRF_BUILD_TESTS SRF_BUILD_BENCH SRF_BUILD_EXAMPLES SRF_BUILD_VIZ SRF_BUILD_VIZ_TUI SRF_BUILD_TOOLS BUILD_TESTING SRF_SIMULATOR_USD OPENARM_SRF_BUILD_HARDWARE)
  set(${option} OFF)
endforeach()
foreach(lib srf-engine srf-tf srf-control srf-manipulation opencr-srf openarm-srf srf-localization srf-simulator)  # opencr-srf: E-STOP 노드만
  add_subdirectory(${_libs}/${lib} ${CMAKE_CURRENT_BINARY_DIR}/${lib})
endforeach()
add_subdirectory(${_libs}/openarm-srf/simulator ${CMAKE_CURRENT_BINARY_DIR}/openarm-srf_simulator)

# 팔 하나의 노드들과 충돌 검사: tests/openarm 의 것을 그대로
add_library(openarm_engine STATIC ${_openarm}/engine/arm_check.cpp ${_openarm}/engine/arm_controller.cpp ${_openarm}/engine/robot.cpp)
target_include_directories(openarm_engine PUBLIC ${_openarm})
target_link_libraries(openarm_engine PUBLIC openarm_srf::openarm_srf srf_control::srf_control srf_manipulation::srf_manipulation PRIVATE opencr_srf::opencr_srf srf_tf::srf_tf)

# 물건 만들기 (모양 · 크기 · 색을 흔든다) 는 data-make 의 것
find_package(Qt6 REQUIRED COMPONENTS Gui)
add_library(belt_line STATIC data-make/src/items/item_shop.cpp simulator/items/item_feeder.cpp simulator/items/item_counter.cpp simulator/robot_station.cpp simulator/belt_line.cpp simulator/view/line_camera.cpp)
target_include_directories(belt_line PUBLIC simulator data-make/src)
target_link_libraries(belt_line PUBLIC openarm_engine openarm_srf::simulator srf_simulator::robots PRIVATE Qt6::Gui)
target_compile_options(belt_line PRIVATE -Wall -Wextra -Wpedantic)
add_executable(simulator simulator/main.cpp)
target_link_libraries(simulator PRIVATE belt_line)
target_compile_options(simulator PRIVATE -Wall -Wextra -Wpedantic)
