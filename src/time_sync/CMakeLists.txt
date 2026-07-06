cmake_minimum_required(VERSION 3.8)
project(time_sync)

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

# 纯逻辑库 (不依赖 rclcpp, 便于单测)。
add_library(time_sync_lib
  src/sync_monitor.cpp
  src/simulated_clock_source.cpp
  src/ptp_clock_source.cpp)
target_include_directories(time_sync_lib PUBLIC
  "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
  "$<INSTALL_INTERFACE:include>")

add_executable(time_sync_node src/time_sync_node.cpp)
target_link_libraries(time_sync_node time_sync_lib)
ament_target_dependencies(time_sync_node rclcpp edge_agent_msgs)

install(TARGETS time_sync_node DESTINATION lib/${PROJECT_NAME})
install(DIRECTORY launch DESTINATION share/${PROJECT_NAME})

if(BUILD_TESTING)
  find_package(ament_lint_auto REQUIRED)
  # Lint 策略见 docs/代码规范与Lint策略.md
  set(ament_cmake_copyright_FOUND TRUE)
  set(ament_cmake_uncrustify_FOUND TRUE)
  set(ament_cmake_cpplint_FOUND TRUE)
  set(ament_cmake_pep257_FOUND TRUE)
  ament_lint_auto_find_test_dependencies()
  find_package(ament_cmake_gtest REQUIRED)

  ament_add_gtest(test_time_sync
    test/test_sync_monitor.cpp
    test/test_ptp_parse.cpp)
  target_link_libraries(test_time_sync time_sync_lib)
endif()

ament_package()
