cmake_minimum_required(VERSION 3.8)
project(storage_manager)

if(NOT CMAKE_CXX_STANDARD)
  set(CMAKE_CXX_STANDARD 17)
  set(CMAKE_CXX_STANDARD_REQUIRED ON)
endif()
if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

find_package(ament_cmake REQUIRED)
find_package(edge_agent_core REQUIRED)
find_package(Threads REQUIRED)

add_library(${PROJECT_NAME}
  src/resume_index.cpp
  src/buffered_recorder.cpp)
target_include_directories(${PROJECT_NAME} PUBLIC
  "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
  "$<INSTALL_INTERFACE:include>")
target_link_libraries(${PROJECT_NAME} Threads::Threads)
ament_target_dependencies(${PROJECT_NAME} edge_agent_core)

install(DIRECTORY include/ DESTINATION include)
install(TARGETS ${PROJECT_NAME}
  EXPORT export_${PROJECT_NAME}
  ARCHIVE DESTINATION lib LIBRARY DESTINATION lib RUNTIME DESTINATION bin)

ament_export_targets(export_${PROJECT_NAME} HAS_LIBRARY_TARGET)
ament_export_dependencies(edge_agent_core)

if(BUILD_TESTING)
  find_package(ament_lint_auto REQUIRED)
  # Lint 策略见 docs/代码规范与Lint策略.md
  set(ament_cmake_copyright_FOUND TRUE)
  set(ament_cmake_uncrustify_FOUND TRUE)
  set(ament_cmake_cpplint_FOUND TRUE)
  set(ament_cmake_pep257_FOUND TRUE)
  ament_lint_auto_find_test_dependencies()
  find_package(ament_cmake_gtest REQUIRED)

  ament_add_gtest(test_storage_manager
    test/test_frame_queue.cpp
    test/test_resume_index.cpp
    test/test_buffered_recorder.cpp)
  target_link_libraries(test_storage_manager ${PROJECT_NAME} Threads::Threads)
endif()

ament_package()
