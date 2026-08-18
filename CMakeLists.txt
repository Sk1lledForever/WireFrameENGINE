cmake_minimum_required(VERSION 3.24)

project(WireFrameEngine LANGUAGES CXX C)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE "Debug" CACHE STRING "Build type" FORCE)
endif()

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)

# Multi-config generators (Visual Studio) put each config in its own subfolder;
# normalize so runtime assets/DLLs land next to the exe regardless of generator.
foreach(OUTPUTCONFIG DEBUG RELEASE RELWITHDEBINFO MINSIZEREL)
    string(TOUPPER ${OUTPUTCONFIG} OUTPUTCONFIG_UPPER)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_${OUTPUTCONFIG_UPPER} ${CMAKE_BINARY_DIR}/bin/${OUTPUTCONFIG})
    set(CMAKE_LIBRARY_OUTPUT_DIRECTORY_${OUTPUTCONFIG_UPPER} ${CMAKE_BINARY_DIR}/bin/${OUTPUTCONFIG})
    set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY_${OUTPUTCONFIG_UPPER} ${CMAKE_BINARY_DIR}/lib/${OUTPUTCONFIG})
endforeach()

option(WIREFRAME_ENABLE_D3D12 "Build the Direct3D 12 render backend" ON)
option(WIREFRAME_ENABLE_VULKAN "Build the Vulkan render backend" ON)
option(WIREFRAME_BUILD_EDITOR "Build the WireFrame Editor application" ON)

if(NOT WIN32)
    set(WIREFRAME_ENABLE_D3D12 OFF)
endif()

if(MSVC)
    add_compile_options(/MP /W4 /permissive-)
    add_compile_definitions(_CRT_SECURE_NO_WARNINGS NOMINMAX WIN32_LEAN_AND_MEAN)
endif()

message(STATUS "WireFrame :: D3D12 backend  = ${WIREFRAME_ENABLE_D3D12}")
message(STATUS "WireFrame :: Vulkan backend = ${WIREFRAME_ENABLE_VULKAN}")
message(STATUS "WireFrame :: Build editor   = ${WIREFRAME_BUILD_EDITOR}")

include(cmake/ThirdParty.cmake)

add_subdirectory(Engine)

if(WIREFRAME_BUILD_EDITOR)
    add_subdirectory(Editor)
endif()
