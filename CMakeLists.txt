cmake_minimum_required(VERSION 3.21)

project(D2CosmeticManager
    VERSION 1.0.0
    DESCRIPTION "Cosmetic library, VPK tools and performance optimizer for Dota 2"
    LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

option(D2CM_BUILD_TESTS "Build unit tests" ON)

find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Widgets Sql Network Concurrent)

if(MSVC)
    add_compile_options(/W4 /permissive- /utf-8)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

add_compile_definitions(
    QT_DISABLE_DEPRECATED_BEFORE=0x060400
    D2CM_VERSION="${PROJECT_VERSION}")

add_subdirectory(src)

if(D2CM_BUILD_TESTS)
    enable_testing()
    find_package(Qt6 REQUIRED COMPONENTS Test)
    add_subdirectory(tests)
endif()
