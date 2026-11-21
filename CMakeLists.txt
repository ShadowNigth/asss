cmake_minimum_required(VERSION 3.16)
project(cs15_cpp VERSION 1.5.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(ENABLE_SDL2 "Build with native desktop SDL2 frontend" OFF)
option(BUILD_TESTS "Build unit & integration test suite" ON)

set(CS15_CORE_SOURCES
    src/cvar.cpp
    src/pak_loader.cpp
    src/wad_loader.cpp
    src/bsp_loader.cpp
    src/mdl_loader.cpp
    src/model_manager.cpp
    src/map.cpp
    src/weapons.cpp
    src/player.cpp
    src/entities.cpp
    src/bot.cpp
    src/game.cpp
    src/renderer.cpp
    src/jpeg_encoder.cpp
    src/network.cpp
    src/web_server.cpp
    src/sdl_frontend.cpp
)

add_library(cs15_core STATIC ${CS15_CORE_SOURCES})
target_include_directories(cs15_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
if(NOT MSVC)
    target_compile_options(cs15_core PRIVATE -Wall -Wextra -O3)
endif()

find_package(Threads REQUIRED)
target_link_libraries(cs15_core PUBLIC Threads::Threads)

if(ENABLE_SDL2)
    find_package(SDL2 REQUIRED)
    target_compile_definitions(cs15_core PUBLIC CS15_USE_SDL2)
    target_include_directories(cs15_core PUBLIC ${SDL2_INCLUDE_DIRS})
    target_link_libraries(cs15_core PUBLIC ${SDL2_LIBRARIES})
endif()

add_executable(cs15_engine src/main.cpp)
target_link_libraries(cs15_engine PRIVATE cs15_core)

if(BUILD_TESTS)
    enable_testing()
    add_executable(cs15_tests tests/test_suite.cpp)
    target_link_libraries(cs15_tests PRIVATE cs15_core)
    add_test(NAME cs15_unit_tests COMMAND cs15_tests)
endif()
