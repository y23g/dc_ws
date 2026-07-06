cmake_minimum_required(VERSION 3.8)
project(session_manager)

if(NOT CMAKE_CXX_STANDARD)
  set(CMAKE_CXX_STANDARD 17)
  set(CMAKE_CXX_STANDARD_REQUIRED ON)
endif()
if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(rclcpp_action REQUIRED)
find_package(edge_agent_msgs REQUIRED)
find_package(edge_agent_core REQUIRED)

add_library(session_fsm src/session_fsm.cpp)
target_include_directories(session_fsm PUBLIC
  "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
  "$<INSTALL_INTERFACE:include>")

add_executable(session_manager_node src/session_manager_node.cpp)
target_link_libraries(session_manager_node session_fsm)
ament_target_dependencies(session_manager_node
  rclcpp rclcpp_action edge_agent_msgs edge_agent_core)

install(DIRECTORY include/ DESTINATION include)
install(TARGETS session_fsm
  EXPORT export_session_fsm
  ARCHIVE DESTINATION lib LIBRARY DESTINATION lib RUNTIME DESTINATION bin)
ament_export_targets(export_session_fsm HAS_LIBRARY_TARGET)
install(TARGETS session_manager_node DESTINATION lib/${PROJECT_NAME})

if(BUILD_TESTING)
  find_package(ament_lint_auto REQUIRED)
  # Lint 策略见 docs/代码规范与Lint策略.md
  set(ament_cmake_copyright_FOUND TRUE)
  set(ament_cmake_uncrustify_FOUND TRUE)
  set(ament_cmake_cpplint_FOUND TRUE)
  set(ament_cmake_pep257_FOUND TRUE)
  ament_lint_auto_find_test_dependencies()
  find_package(ament_cmake_gtest REQUIRED)

  ament_add_gtest(test_session_fsm test/test_session_fsm.cpp)
  target_link_libraries(test_session_fsm session_fsm)
  ament_target_dependencies(test_session_fsm edge_agent_msgs)
endif()

ament_package()
