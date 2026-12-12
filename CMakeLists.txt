cmake_minimum_required(VERSION 3.20)

option(BUILD_UI "Build Qt user interface" ON)
option(BUILD_TESTS "Build tests" ON)

# The vcpkg toolchain reads manifest features during project().
if(BUILD_UI)
    list(APPEND VCPKG_MANIFEST_FEATURES ui)
endif()
if(BUILD_TESTS)
    list(APPEND VCPKG_MANIFEST_FEATURES tests)
endif()

project(RectQuantumWells VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(MSVC)
    add_compile_options(/utf-8)
endif()

add_subdirectory(CoreLib)

if(BUILD_UI)
    add_subdirectory(UI)
endif()

if(BUILD_TESTS)
    enable_testing()
    add_subdirectory(Tests)
endif()
