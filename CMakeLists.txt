cmake_minimum_required(VERSION 3.24)
project(Zockwerk VERSION 0.1.0 LANGUAGES C CXX)

option(ZOCKWERK_BUILD_APP "Standalone-App und VST3 bauen (lädt JUCE)" ON)
option(ZOCKWERK_BUILD_TESTS "Tests bauen (lädt Catch2)" ON)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set_property(GLOBAL PROPERTY USE_FOLDERS ON)

include(cmake/Dependencies.cmake)
include(cmake/ZockwerkModules.cmake)

add_library(zockwerk_warnings INTERFACE)
if(MSVC)
    target_compile_options(zockwerk_warnings INTERFACE /W4 /utf-8)
else()
    target_compile_options(zockwerk_warnings INTERFACE -Wall -Wextra -Wpedantic -Wconversion -Wshadow)
endif()

add_library(zockwerk_core STATIC
    core/src/Input.cpp
    core/src/Mapping.cpp
    core/src/MappingEngine.cpp
    core/src/Preset.cpp
    core/src/Session.cpp
    core/src/SignalWriter.cpp)
target_include_directories(zockwerk_core PUBLIC core/include)
target_compile_features(zockwerk_core PUBLIC cxx_std_20)
target_link_libraries(zockwerk_core PRIVATE nlohmann_json::nlohmann_json zockwerk_warnings)
if(MSVC)
    target_compile_options(zockwerk_core PUBLIC /utf-8)
endif()

# Hier werden eigene Module angemeldet.
include(scenes/CMakeLists.txt)
include(sounds/CMakeLists.txt)

get_property(ZOCKWERK_SCENES GLOBAL PROPERTY ZOCKWERK_SCENES)
get_property(ZOCKWERK_SOUNDS GLOBAL PROPERTY ZOCKWERK_SOUNDS)
zockwerk_module_registry(zockwerk_modules SCENES ${ZOCKWERK_SCENES} SOUNDS ${ZOCKWERK_SOUNDS})

if(ZOCKWERK_BUILD_APP)
    add_subdirectory(input)
    add_subdirectory(app)
endif()

if(ZOCKWERK_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
