cmake_minimum_required(VERSION 3.8)
project(edge_agent_transport_http)

if(NOT CMAKE_CXX_STANDARD)
  set(CMAKE_CXX_STANDARD 17)
  set(CMAKE_CXX_STANDARD_REQUIRED ON)
endif()
if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

find_package(ament_cmake REQUIRED)
find_package(edge_agent_core REQUIRED)
find_package(uploader REQUIRED)
find_package(OpenSSL REQUIRED)
find_package(SQLite3 REQUIRED)
find_package(CURL REQUIRED)

add_library(${PROJECT_NAME} SHARED
  src/http_mtls_transport.cpp
  src/cert_manager.cpp
  src/jwt_cache.cpp
)
target_include_directories(${PROJECT_NAME} PUBLIC
  "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
  "$<INSTALL_INTERFACE:include>")

# 用 PUBLIC keyword 让 ament_target_dependencies 内部用 keyword 形式 target_link_libraries,
# 避免和 target_include_directories 的 PUBLIC keyword 形式冲突.
# 注意 PUBLIC 必须在 package names 之前!
ament_target_dependencies(${PROJECT_NAME} PUBLIC
  edge_agent_core uploader OpenSSL SQLite3)
target_link_libraries(${PROJECT_NAME}
  PUBLIC
    OpenSSL::SSL
    OpenSSL::Crypto
    SQLite::SQLite3
  PRIVATE
    CURL::libcurl)

install(DIRECTORY include/ DESTINATION include)
install(TARGETS ${PROJECT_NAME}
  EXPORT export_${PROJECT_NAME}
  ARCHIVE DESTINATION lib LIBRARY DESTINATION lib RUNTIME DESTINATION bin)
ament_export_targets(export_${PROJECT_NAME} HAS_LIBRARY_TARGET)
ament_export_dependencies(edge_agent_core uploader OpenSSL SQLite3)

ament_package()
