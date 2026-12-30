# 벨트 줄의 아래층: 물건 · 겉그림 · 월드 · 그리기 · 로봇의 카메라. App 도 제어기도 없다
#   ../ 의 벨트 줄 (BeltLine) 과 ../data-make (학습 그림) 가 함께 쓴다
find_package(Qt6 REQUIRED COMPONENTS Gui)
add_library(belt_world STATIC prints/print_maker.cpp items/item_shop.cpp items/file_items.cpp items/item_placement.cpp items/shapes/shape_builder.cpp items/shapes/crusher.cpp items/shapes/made_shape.cpp items/shapes/look.cpp items/shapes/wrinkles.cpp items/shapes/gather.cpp items/shapes/can_shape.cpp items/shapes/bottle_shape.cpp items/shapes/pack_shape.cpp
  items/shapes/dish_shape.cpp items/shapes/tube_shape.cpp items/shapes/crumple_shape.cpp items/shapes/sheet_shape.cpp items/shapes/bracket_shape.cpp items/shapes/glove_shape.cpp
  world/line_world.cpp view/robot_figure.cpp camera/link_camera.cpp)
target_include_directories(belt_world PUBLIC .)
target_compile_options(belt_world PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(belt_world PUBLIC srf_simulator::srf_simulator srf_simulator::render Qt6::Gui)
