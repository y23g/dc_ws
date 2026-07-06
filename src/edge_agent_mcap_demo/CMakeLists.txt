cmake_minimum_required(VERSION 3.8)
project(edge_agent_mcap_demo)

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
find_package(mcap_vendor REQUIRED)

add_executable(mcap_roundtrip src/mcap_roundtrip.cpp)
ament_target_dependencies(mcap_roundtrip rclcpp edge_agent_msgs)
target_link_libraries(mcap_roundtrip mcap_vendor::mcap)

install(TARGETS mcap_roundtrip DESTINATION lib/${PROJECT_NAME})

if(BUILD_TESTING)
  find_package(ament_lint_auto REQUIRED)
  set(ament_cmake_copyright_FOUND TRUE)
  set(ament_cmake_uncrustify_FOUND TRUE)
  set(ament_cmake_cpplint_FOUND TRUE)
  ament_lint_auto_find_test_dependencies()

  # 把可执行文件本身注册为冒烟测试: 退出码 0 即封包/读回校验通过。
  add_test(
    NAME mcap_roundtrip_test
    COMMAND mcap_roundtrip "${CMAKE_BINARY_DIR}/test_roundtrip.mcap")
endif()

ament_package()
