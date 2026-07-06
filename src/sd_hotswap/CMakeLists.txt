cmake_minimum_required(VERSION 3.8)
project(sd_hotswap)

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

add_library(sd_hotswap_lib src/hotswap_fsm.cpp src/block_device.cpp)
target_include_directories(sd_hotswap_lib PUBLIC
  "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
  "$<INSTALL_INTERFACE:include>")

add_executable(sd_hotswap_node src/sd_hotswap_node.cpp)
target_link_libraries(sd_hotswap_node sd_hotswap_lib)
ament_target_dependencies(sd_hotswap_node rclcpp edge_agent_msgs)

install(TARGETS sd_hotswap_node DESTINATION lib/${PROJECT_NAME})

if(BUILD_TESTING)
  find_package(ament_lint_auto REQUIRED)
  # Lint 策略见 docs/代码规范与Lint策略.md
  set(ament_cmake_copyright_FOUND TRUE)
  set(ament_cmake_uncrustify_FOUND TRUE)
  set(ament_cmake_cpplint_FOUND TRUE)
  set(ament_cmake_pep257_FOUND TRUE)
  ament_lint_auto_find_test_dependencies()
  find_package(ament_cmake_gtest REQUIRED)

  ament_add_gtest(test_sd_hotswap test/test_hotswap_fsm.cpp)
  target_link_libraries(test_sd_hotswap sd_hotswap_lib)
endif()

ament_package()
