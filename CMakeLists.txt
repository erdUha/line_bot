cmake_minimum_required(VERSION 3.15)

project(shadows VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(INJA_USE_EMBEDDED_JSON OFF CACHE BOOL "" FORCE)

find_package(OpenSSL REQUIRED)

file(GLOB_RECURSE SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
)

add_executable(line_bot ${SOURCES})

#target_compile_definitions(line_bot PRIVATE DEBUG=1)

add_subdirectory(deps/libpqxx build-pqxx)
add_subdirectory(deps/json build-json)
add_subdirectory(deps/inja build-inja)
add_subdirectory(deps/cpp-httplib build-httplib)

target_include_directories(line_bot PRIVATE
  "${CMAKE_CURRENT_SOURCE_DIR}/include"
  "${CMAKE_BINARY_DIR}/generated"
  )

target_link_libraries(line_bot PRIVATE
  pqxx
  httplib::httplib
  pantor::inja
  OpenSSL::Crypto
  crypt
)
