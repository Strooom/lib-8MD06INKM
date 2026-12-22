cmake_minimum_required(VERSION 3.28)

# Unit tests on a board (-DBOARD=<board>) : selects the cross toolchain, so before project()
include(tests/target.cmake)

# The project() name is the library name, the CMake target name and the submodule folder name
project(lib-8MD06INKM CXX)

add_library(${PROJECT_NAME} STATIC src/md06inkm.cpp)
target_include_directories(${PROJECT_NAME} PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_features(${PROJECT_NAME} PUBLIC cxx_std_17)

# The library's own tests, only when it is the top-level project, not as a submodule of an application.
# Optional, see tests/CMakeLists.txt : TESTS_LINK_LIBRARIES, TESTS_TARGET_LINK_LIBRARIES
if(CMAKE_PROJECT_NAME STREQUAL PROJECT_NAME)
    enable_testing()
    add_subdirectory(tests)
endif()
