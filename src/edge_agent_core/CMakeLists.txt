cmake_minimum_required(VERSION 3.8)
project(edge_agent_core)

if(NOT CMAKE_CXX_STANDARD)
  set(CMAKE_CXX_STANDARD 17)
  set(CMAKE_CXX_STANDARD_REQUIRED ON)
endif()
if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

find_package(ament_cmake REQUIRED)
find_package(mcap_vendor REQUIRED)

add_library(${PROJECT_NAME}
  src/uuid.cpp
  src/plugin_registry.cpp
  src/mcap_writer.cpp
  src/device_agent.cpp
)
target_include_directories(${PROJECT_NAME} PUBLIC
  "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
  "$<INSTALL_INTERFACE:include>")
target_link_libraries(${PROJECT_NAME} mcap_vendor::mcap)
ament_target_dependencies(${PROJECT_NAME} mcap_vendor)

install(DIRECTORY include/ DESTINATION include)
install(TARGETS ${PROJECT_NAME}
  EXPORT export_${PROJECT_NAME}
  ARCHIVE DESTINATION lib
  LIBRARY DESTINATION lib
  RUNTIME DESTINATION bin)

ament_export_targets(export_${PROJECT_NAME} HAS_LIBRARY_TARGET)
ament_export_dependencies(mcap_vendor)

if(BUILD_TESTING)
  find_package(ament_lint_auto REQUIRED)
  # Lint 策略见 docs/代码规范与Lint策略.md: 关闭 copyright/uncrustify/cpplint,
  # 保留 cppcheck/lint_cmake/xmllint/flake8 + 编译器告警 + gtest。
  set(ament_cmake_copyright_FOUND TRUE)
  set(ament_cmake_uncrustify_FOUND TRUE)
  set(ament_cmake_cpplint_FOUND TRUE)
  ament_lint_auto_find_test_dependencies()
  find_package(ament_cmake_gtest REQUIRED)

  ament_add_gtest(test_${PROJECT_NAME}
    test/test_uuid.cpp
    test/test_plugin_registry.cpp
    test/test_mcap_writer.cpp
    test/test_device_agent.cpp)
  target_link_libraries(test_${PROJECT_NAME} ${PROJECT_NAME} mcap_vendor::mcap)
endif()

ament_package()
