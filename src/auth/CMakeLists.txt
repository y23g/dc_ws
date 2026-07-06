cmake_minimum_required(VERSION 3.8)
project(auth)

if(NOT CMAKE_CXX_STANDARD)
  set(CMAKE_CXX_STANDARD 17)
  set(CMAKE_CXX_STANDARD_REQUIRED ON)
endif()
if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

find_package(ament_cmake REQUIRED)
find_package(rosidl_default_generators REQUIRED)

rosidl_generate_interfaces(${PROJECT_NAME}
  "msg/FingerprintEnrollRequest.msg"
  "msg/FingerprintEnrollResponse.msg"
  "msg/FingerprintDeleteRequest.msg"
  "msg/FingerprintDeleteResponse.msg"
  "msg/FingerprintSearchRequest.msg"
  "msg/FingerprintSearchResponse.msg"
  "msg/FingerprintGetInfoRequest.msg"
  "msg/FingerprintGetInfoResponse.msg"
)

add_library(${PROJECT_NAME}
  src/operator_store.cpp
  src/audit_log.cpp
  src/auth_service.cpp
  src/zw101_uart.cpp
  src/zw101_driver.cpp
  src/zw101_fingerprint.cpp)
ament_target_dependencies(${PROJECT_NAME} rclcpp std_msgs)

add_executable(zw101_fingerprint_node src/zw101_fingerprint_node.cpp)
target_link_libraries(zw101_fingerprint_node ${PROJECT_NAME})
ament_target_dependencies(zw101_fingerprint_node rclcpp std_msgs std_srvs)
target_include_directories(${PROJECT_NAME} PUBLIC
  "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
  "$<INSTALL_INTERFACE:include>")

install(DIRECTORY include/ DESTINATION include)
install(DIRECTORY msg/ DESTINATION share/${PROJECT_NAME}/msg)
install(TARGETS ${PROJECT_NAME}
  EXPORT export_${PROJECT_NAME}
  ARCHIVE DESTINATION lib LIBRARY DESTINATION lib RUNTIME DESTINATION bin)
install(TARGETS
  zw101_fingerprint_node
  DESTINATION lib/${PROJECT_NAME})

ament_export_dependencies(rosidl_default_runtime)

ament_export_targets(export_${PROJECT_NAME} HAS_LIBRARY_TARGET)

if(BUILD_TESTING)
  find_package(ament_lint_auto REQUIRED)
  # Lint 策略见 docs/代码规范与Lint策略.md
  set(ament_cmake_copyright_FOUND TRUE)
  set(ament_cmake_uncrustify_FOUND TRUE)
  set(ament_cmake_cpplint_FOUND TRUE)
  set(ament_cmake_pep257_FOUND TRUE)
  ament_lint_auto_find_test_dependencies()
  find_package(ament_cmake_gtest REQUIRED)

  ament_add_gtest(test_auth
    test/test_operator_store.cpp
    test/test_auth_service.cpp)
  target_link_libraries(test_auth ${PROJECT_NAME})

  ament_add_gtest(test_zw101_driver test/test_zw101_driver.cpp)
  target_link_libraries(test_zw101_driver ${PROJECT_NAME})

  ament_add_gtest(test_zw101_fingerprint test/test_zw101_fingerprint.cpp)
  target_link_libraries(test_zw101_fingerprint ${PROJECT_NAME})

  ament_add_gtest(test_zw101_fingerprint_node test/test_zw101_fingerprint_node.cpp)
  target_link_libraries(test_zw101_fingerprint_node
    ${PROJECT_NAME} ${rosidl_interfaces__TARGETS})
  ament_target_dependencies(test_zw101_fingerprint_node rclcpp std_msgs std_srvs)
endif()

ament_package()
