# CMakeLists.txt
cmake_minimum_required(VERSION 3.20)
project(exp CXX)
set(CMAKE_CXX_STANDARD 20)
add_executable(exp exp.cpp)
target_compile_options(exp PRIVATE /EHsc /utf-8)
target_link_libraries(exp PRIVATE winmm user32 windowsapp)
