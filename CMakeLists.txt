cmake_minimum_required(VERSION 3.22.1)
project(mindmesh_android LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
get_filename_component(PROJECT_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../../../" ABSOLUTE)
add_library(mindmesh_core STATIC
    ${PROJECT_ROOT}/src/knowledge_graph.cpp
    ${PROJECT_ROOT}/src/reasoning_engine.cpp
)
target_include_directories(mindmesh_core PUBLIC ${PROJECT_ROOT}/include)
target_compile_options(mindmesh_core PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow)
add_library(mindmesh_jni SHARED native_bridge.cpp)
target_include_directories(mindmesh_jni PRIVATE ${PROJECT_ROOT}/include)
target_link_libraries(mindmesh_jni PRIVATE mindmesh_core log)
target_compile_options(mindmesh_jni PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow)
