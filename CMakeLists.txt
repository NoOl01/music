cmake_minimum_required(VERSION 4.2)
project(music)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_SYSTEM_VERSION 10.0.26100.0)

add_library(music SHARED
        src/exports.hpp
        src/media_session.cpp)

target_include_directories(music PRIVATE src)

target_link_libraries(music PRIVATE WindowsApp.lib)

target_compile_options(music PRIVATE /EHsc)