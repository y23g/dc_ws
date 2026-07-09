cmake_minimum_required(VERSION 3.8)
project(ui)

if(NOT CMAKE_CXX_STANDARD)
  set(CMAKE_CXX_STANDARD 17)
  set(CMAKE_CXX_STANDARD_REQUIRED ON)
endif()
if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(edge_agent_msgs REQUIRED)
find_package(diagnostic_msgs REQUIRED)
find_package(rosbag2_interfaces REQUIRED)
find_package(std_msgs REQUIRED)

add_library(ui_lib
  src/screen_model.cpp
  src/oled_display.cpp)
target_include_directories(ui_lib PUBLIC
  "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
  "$<INSTALL_INTERFACE:include>")

add_executable(ui_node src/ui_node.cpp)
target_link_libraries(ui_node ui_lib)
ament_target_dependencies(ui_node
  rclcpp
  edge_agent_msgs
  diagnostic_msgs
  rosbag2_interfaces
  std_msgs)

install(TARGETS ui_node DESTINATION lib/${PROJECT_NAME})

if(BUILD_TESTING)
  find_package(ament_lint_auto REQUIRED)
  # Lint 策略见 docs/代码规范与Lint策略.md
  set(ament_cmake_copyright_FOUND TRUE)
  set(ament_cmake_uncrustify_FOUND TRUE)
  set(ament_cmake_cpplint_FOUND TRUE)
  set(ament_cmake_pep257_FOUND TRUE)
  ament_lint_auto_find_test_dependencies()
  find_package(ament_cmake_gtest REQUIRED)

  ament_add_gtest(test_ui test/test_screen_model.cpp)
  target_link_libraries(test_ui ui_lib)
endif()

ament_package()
