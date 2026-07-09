cmake_minimum_required(VERSION 3.8)
project(fake_device_plugin)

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

# ─── 假手套节点 (ROS2 可执行文件) ───
add_executable(fake_glove_node src/fake_glove_node.cpp)
ament_target_dependencies(fake_glove_node rclcpp edge_agent_msgs)
target_include_directories(fake_glove_node PUBLIC
  "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
  "$<INSTALL_INTERFACE:include/${PROJECT_NAME}>")
install(TARGETS fake_glove_node DESTINATION lib/${PROJECT_NAME})

# ─── 假眼镜节点 (1000Hz IMU + 30fps×2 摄像头 + 48kHz 音频) ───
add_executable(fake_glasses_node src/fake_glasses_node.cpp)
ament_target_dependencies(fake_glasses_node rclcpp edge_agent_msgs std_msgs)
target_include_directories(fake_glasses_node PUBLIC
  "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
  "$<INSTALL_INTERFACE:include/${PROJECT_NAME}>")
install(TARGETS fake_glasses_node DESTINATION lib/${PROJECT_NAME})

# ─── 假臂带节点 (2000Hz EMG × 2 臂) ───
add_executable(fake_band_node src/fake_band_node.cpp)
ament_target_dependencies(fake_band_node rclcpp std_msgs)
target_include_directories(fake_band_node PUBLIC
  "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
  "$<INSTALL_INTERFACE:include/${PROJECT_NAME}>")
install(TARGETS fake_band_node DESTINATION lib/${PROJECT_NAME})

# ─── 假设备状态节点 (GLASSES/GLOVE/BAND 在线、电量、信号质量) ───
add_executable(fake_device_status_node src/fake_device_status_node.cpp)
ament_target_dependencies(fake_device_status_node rclcpp edge_agent_msgs)
target_include_directories(fake_device_status_node PUBLIC
  "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
  "$<INSTALL_INTERFACE:include/${PROJECT_NAME}>")
install(TARGETS fake_device_status_node DESTINATION lib/${PROJECT_NAME})

# ─── 假手套插件库 (DevicePlugin 实现, 给 edge_agent_core 用) ───
# FIXME(Jazzy): rclcpp::SerializedMessage API 变更，待适配后重新启用
# add_library(fake_glove_plugin SHARED
#   src/fake_glove_plugin.cpp)
# ament_target_dependencies(fake_glove_plugin rclcpp edge_agent_msgs edge_agent_core)
# target_include_directories(fake_glove_plugin PUBLIC
#   "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
#   "$<INSTALL_INTERFACE:include/${PROJECT_NAME}>")
# install(TARGETS fake_glove_plugin
#   ARCHIVE DESTINATION lib
#   LIBRARY DESTINATION lib
#   RUNTIME DESTINATION bin)
# install(DIRECTORY include/ DESTINATION include/${PROJECT_NAME})

if(BUILD_TESTING)
  find_package(ament_lint_auto REQUIRED)
  set(ament_cmake_copyright_FOUND TRUE)
  set(ament_cmake_uncrustify_FOUND TRUE)
  set(ament_cmake_cpplint_FOUND TRUE)
  ament_lint_auto_find_test_dependencies()
endif()

ament_package()
