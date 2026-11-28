cmake_minimum_required(VERSION 3.20)
project(MINDMESH VERSION 1.1.0 LANGUAGES CXX)

find_package(SQLite3 REQUIRED)

option(MINDMESH_ENABLE_SANITIZERS "Enable AddressSanitizer and UndefinedBehaviorSanitizer (GCC/Clang)" OFF)
option(MINDMESH_BUILD_TESTS "Build the automated test suite" ON)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(mindmesh_core
    src/knowledge_graph.cpp
    src/reasoning_engine.cpp
    src/storage.cpp
)
target_include_directories(mindmesh_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(mindmesh_core PUBLIC SQLite::SQLite3)
target_compile_features(mindmesh_core PUBLIC cxx_std_20)

if(MSVC)
    target_compile_options(mindmesh_core PRIVATE /W4 /permissive- /EHsc)
else()
    target_compile_options(mindmesh_core PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Wformat=2)
endif()

if(MINDMESH_ENABLE_SANITIZERS AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(mindmesh_core PUBLIC -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(mindmesh_core PUBLIC -fsanitize=address,undefined)
endif()

add_executable(mindmesh app.cpp)
target_link_libraries(mindmesh PRIVATE mindmesh_core)
if(MSVC)
    target_compile_options(mindmesh PRIVATE /W4 /permissive- /EHsc)
else()
    target_compile_options(mindmesh PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Wformat=2)
endif()

if(MINDMESH_BUILD_TESTS)
    include(CTest)
    enable_testing()
    add_executable(mindmesh_tests tests/test_main.cpp)
    target_link_libraries(mindmesh_tests PRIVATE mindmesh_core)
    if(MSVC)
        target_compile_options(mindmesh_tests PRIVATE /W4 /permissive- /EHsc)
    else()
        target_compile_options(mindmesh_tests PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Wformat=2)
    endif()
    add_test(NAME mindmesh_tests COMMAND mindmesh_tests)
endif()
