cmake_minimum_required(VERSION 3.8)
project(event_marker)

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
find_package(std_msgs REQUIRED)

add_library(event_marker_lib
  src/button_recognizer.cpp
  src/annotation_builder.cpp)
target_include_directories(event_marker_lib PUBLIC
  "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
  "$<INSTALL_INTERFACE:include>")

add_executable(event_marker_node src/event_marker_node.cpp)
target_link_libraries(event_marker_node event_marker_lib)
ament_target_dependencies(event_marker_node rclcpp edge_agent_msgs)

add_executable(button_input_node src/button_input_node.cpp)
target_link_libraries(button_input_node event_marker_lib)
ament_target_dependencies(button_input_node rclcpp edge_agent_msgs)

add_executable(flow_control_node src/flow_control_node.cpp)
ament_target_dependencies(flow_control_node rclcpp edge_agent_msgs std_msgs)

install(TARGETS event_marker_node button_input_node flow_control_node DESTINATION lib/${PROJECT_NAME})

if(BUILD_TESTING)
  find_package(ament_lint_auto REQUIRED)
  # Lint 策略见 docs/代码规范与Lint策略.md
  set(ament_cmake_copyright_FOUND TRUE)
  set(ament_cmake_uncrustify_FOUND TRUE)
  set(ament_cmake_cpplint_FOUND TRUE)
  set(ament_cmake_pep257_FOUND TRUE)
  ament_lint_auto_find_test_dependencies()
  find_package(ament_cmake_gtest REQUIRED)

  ament_add_gtest(test_event_marker
    test/test_button_recognizer.cpp
    test/test_annotation_builder.cpp)
  target_link_libraries(test_event_marker event_marker_lib)
  ament_target_dependencies(test_event_marker edge_agent_msgs)
endif()

ament_package()
