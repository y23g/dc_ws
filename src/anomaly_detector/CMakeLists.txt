cmake_minimum_required(VERSION 3.8)
project(anomaly_detector)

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

add_library(anomaly_lib src/liveness_monitor.cpp src/backoff.cpp)
target_include_directories(anomaly_lib PUBLIC
  "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
  "$<INSTALL_INTERFACE:include>")

add_executable(anomaly_detector_node src/anomaly_detector_node.cpp)
target_link_libraries(anomaly_detector_node anomaly_lib)
ament_target_dependencies(anomaly_detector_node rclcpp edge_agent_msgs)

install(TARGETS anomaly_detector_node DESTINATION lib/${PROJECT_NAME})

if(BUILD_TESTING)
  find_package(ament_lint_auto REQUIRED)
  # Lint 策略见 docs/代码规范与Lint策略.md
  set(ament_cmake_copyright_FOUND TRUE)
  set(ament_cmake_uncrustify_FOUND TRUE)
  set(ament_cmake_cpplint_FOUND TRUE)
  set(ament_cmake_pep257_FOUND TRUE)
  ament_lint_auto_find_test_dependencies()
  find_package(ament_cmake_gtest REQUIRED)

  ament_add_gtest(test_anomaly
    test/test_liveness_monitor.cpp
    test/test_backoff.cpp)
  target_link_libraries(test_anomaly anomaly_lib)
endif()

ament_package()
