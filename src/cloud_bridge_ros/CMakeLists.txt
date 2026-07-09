cmake_minimum_required(VERSION 3.8)
project(cloud_bridge_ros)

if(NOT CMAKE_CXX_STANDARD)
  set(CMAKE_CXX_STANDARD 17)
  set(CMAKE_CXX_STANDARD_REQUIRED ON)
endif()
if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(std_msgs REQUIRED)
find_package(edge_agent_msgs REQUIRED)
find_package(edge_agent_core REQUIRED)
find_package(uploader REQUIRED)
find_package(crypto REQUIRED)

# edge_agent_transport_http 的 INTERFACE_LINK_LIBRARIES 引用了 OpenSSL/CURL/SQLite 外部 target，
# 必须先 find_package 它们, 否则 transport_httpConfig.cmake 加载时 cmake 报
# "Target 'CURL::libcurl' not found".
find_package(OpenSSL REQUIRED)
find_package(SQLite3 REQUIRED)
find_package(CURL REQUIRED)

# edge_agent_transport_http 是 header-only 的接口消费方，
# 但我们直接 link transport_http 的库以保证 HttpMtlsTransport 运行时可见
find_package(edge_agent_transport_http REQUIRED)

add_library(${PROJECT_NAME} SHARED
  src/cloud_bridge_config.cpp
  src/heartbeat_bridge_node.cpp
  src/session_bridge_node.cpp
  src/alert_bridge_node.cpp
  src/operator_sync_node.cpp
)
target_include_directories(${PROJECT_NAME} PUBLIC
  "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
  "$<INSTALL_INTERFACE:include>")
ament_target_dependencies(${PROJECT_NAME}
  rclcpp std_msgs edge_agent_msgs edge_agent_core uploader crypto edge_agent_transport_http)
target_link_libraries(${PROJECT_NAME} SQLite::SQLite3)

# 3 个 node executable, 共享一个 main.cpp, 通过 argv[0] 区分
foreach(node heartbeat session alert)
  add_executable(${node}_bridge_node src/main.cpp)
  ament_target_dependencies(${node}_bridge_node
    rclcpp std_msgs edge_agent_msgs edge_agent_core uploader crypto edge_agent_transport_http)
  target_link_libraries(${node}_bridge_node ${PROJECT_NAME})
  install(TARGETS ${node}_bridge_node
    RUNTIME DESTINATION lib/${PROJECT_NAME})
endforeach()

add_executable(operator_sync_node src/main.cpp)
ament_target_dependencies(operator_sync_node
  rclcpp std_msgs edge_agent_msgs edge_agent_core uploader crypto edge_agent_transport_http)
target_link_libraries(operator_sync_node ${PROJECT_NAME})
install(TARGETS operator_sync_node
  RUNTIME DESTINATION lib/${PROJECT_NAME})

install(DIRECTORY include/ DESTINATION include)
install(DIRECTORY launch/ DESTINATION share/${PROJECT_NAME}/launch)
install(TARGETS ${PROJECT_NAME}
  EXPORT export_${PROJECT_NAME}
  ARCHIVE DESTINATION lib LIBRARY DESTINATION lib RUNTIME DESTINATION bin)
ament_export_targets(export_${PROJECT_NAME} HAS_LIBRARY_TARGET)
ament_export_dependencies(rclcpp std_msgs edge_agent_msgs edge_agent_core uploader crypto edge_agent_transport_http)

if(BUILD_TESTING)
  find_package(ament_lint_auto REQUIRED)
  ament_lint_auto_find_test_dependencies()
endif()

ament_package()
