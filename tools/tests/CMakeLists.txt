# Standalone test project:  cmake -S tools/tests -B build-input-test && cmake --build build-input-test && ctest --test-dir build-input-test
cmake_minimum_required(VERSION 3.24)
project(OpenPlanetInputTest LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
find_package(SDL3 REQUIRED CONFIG)
set(ROOT ${CMAKE_CURRENT_LIST_DIR}/../..)
add_executable(input_test
  input_test.cpp
  ${ROOT}/port/src/PlatformInput.cpp
  ${ROOT}/standard/src/DInputX.cpp
  ${ROOT}/standard/src/StdJoystick.cpp)
target_include_directories(input_test PRIVATE ${ROOT}/port/include ${ROOT}/standard/inc)
target_link_libraries(input_test PRIVATE SDL3::SDL3)
target_compile_options(input_test PRIVATE -Wno-invalid-source-encoding -Wno-write-strings)
enable_testing()
add_test(NAME input_test COMMAND input_test)
