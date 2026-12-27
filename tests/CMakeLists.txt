# Die Vorlagen laufen in den Tests mit, damit sie immer funktionieren.
zockwerk_add_scene(template_scene "${PROJECT_SOURCE_DIR}/templates/scene")
zockwerk_add_sound(template_sound "${PROJECT_SOURCE_DIR}/templates/sound")
zockwerk_module_registry(zockwerk_test_modules
    SCENES ${ZOCKWERK_SCENES} template_scene
    SOUNDS ${ZOCKWERK_SOUNDS} template_sound)

add_executable(zockwerk_tests
    AllocationCounter.cpp
    MappingTests.cpp
    ModuleTests.cpp
    PresetTests.cpp
    SceneTests.cpp
    SessionTests.cpp
    SignalTests.cpp)
target_link_libraries(zockwerk_tests PRIVATE zockwerk_test_modules zockwerk_warnings Catch2::Catch2WithMain)
if(TARGET zockwerk_input)
    target_sources(zockwerk_tests PRIVATE GamepadTests.cpp)
    target_link_libraries(zockwerk_tests PRIVATE zockwerk_input SDL3::SDL3-static)
endif()
target_compile_definitions(zockwerk_tests PRIVATE ZOCKWERK_PRESET_DIR="${PROJECT_SOURCE_DIR}/presets")

list(APPEND CMAKE_MODULE_PATH "${catch2_SOURCE_DIR}/extras")
include(Catch)
catch_discover_tests(zockwerk_tests)
