cmake_minimum_required(VERSION 3.8)
project(edge_agent_msgs)

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

find_package(ament_cmake REQUIRED)
find_package(rosidl_default_generators REQUIRED)

rosidl_generate_interfaces(${PROJECT_NAME}
  "msg/ForceMatrix.msg"
  "msg/FlexData.msg"
  "msg/AudioData.msg"
  "msg/Annotation.msg"
  "msg/SessionState.msg"
  "msg/DeviceStatus.msg"
  "msg/SystemAlert.msg"
  "msg/ButtonEvent.msg"
  "msg/ClockSync.msg"
  "srv/TimeSync.srv"
  "srv/SetSampleRate.srv"
  "action/CaptureSession.action"
)

if(BUILD_TESTING)
  find_package(ament_lint_auto REQUIRED)
  # Lint 策略见 docs/代码规范与Lint策略.md
  set(ament_cmake_copyright_FOUND TRUE)
  set(ament_cmake_uncrustify_FOUND TRUE)
  set(ament_cmake_cpplint_FOUND TRUE)
  set(ament_cmake_pep257_FOUND TRUE)
  ament_lint_auto_find_test_dependencies()
endif()

ament_package()
