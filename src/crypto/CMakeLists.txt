cmake_minimum_required(VERSION 3.8)
project(crypto)

if(NOT CMAKE_CXX_STANDARD)
  set(CMAKE_CXX_STANDARD 17)
  set(CMAKE_CXX_STANDARD_REQUIRED ON)
endif()
if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

find_package(ament_cmake REQUIRED)
find_package(OpenSSL REQUIRED)

add_library(${PROJECT_NAME} SHARED
  src/hex.cpp
  src/aes_gcm.cpp
  src/key_store.cpp
  src/sha256.cpp
  src/rsa.cpp)
target_include_directories(${PROJECT_NAME} PUBLIC
  "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
  "$<INSTALL_INTERFACE:include>")
target_link_libraries(${PROJECT_NAME} OpenSSL::Crypto)

add_executable(crypto_benchmark src/crypto_benchmark.cpp)
target_link_libraries(crypto_benchmark ${PROJECT_NAME})

install(DIRECTORY include/ DESTINATION include)
install(TARGETS ${PROJECT_NAME}
  EXPORT export_${PROJECT_NAME}
  ARCHIVE DESTINATION lib LIBRARY DESTINATION lib RUNTIME DESTINATION bin)
install(TARGETS crypto_benchmark DESTINATION lib/${PROJECT_NAME})

ament_export_targets(export_${PROJECT_NAME} HAS_LIBRARY_TARGET)
ament_export_dependencies(OpenSSL)

if(BUILD_TESTING)
  find_package(ament_lint_auto REQUIRED)
  # Lint 策略见 docs/代码规范与Lint策略.md
  set(ament_cmake_copyright_FOUND TRUE)
  set(ament_cmake_uncrustify_FOUND TRUE)
  set(ament_cmake_cpplint_FOUND TRUE)
  set(ament_cmake_pep257_FOUND TRUE)
  ament_lint_auto_find_test_dependencies()
  find_package(ament_cmake_gtest REQUIRED)

  ament_add_gtest(test_crypto
    test/test_aes_gcm.cpp
    test/test_key_store.cpp
    test/test_sha256.cpp
    test/test_rsa.cpp)
  target_link_libraries(test_crypto ${PROJECT_NAME})
endif()

ament_package()
