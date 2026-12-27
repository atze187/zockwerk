# zockwerk_add_scene(name [ordner]) und zockwerk_add_sound(name [ordner]) melden ein Modul an.
# Ohne Ordner gilt scenes/<name> bzw. sounds/<name>. Alle .cpp-Dateien darin werden gebaut.
function(_zockwerk_add_module kind name dir)
    if(NOT name MATCHES "^[a-z][a-z0-9_]*$")
        message(FATAL_ERROR "Modulname '${name}': nur Kleinbuchstaben, Ziffern und Unterstrich")
    endif()
    file(GLOB sources CONFIGURE_DEPENDS "${dir}/*.cpp" "${dir}/*.h")
    if(NOT sources)
        message(FATAL_ERROR "Keine Quelldateien in ${dir}")
    endif()
    add_library(zockwerk_${kind}_${name} STATIC ${sources})
    # Module sehen nur den Kern, nie einander, JUCE oder SDL.
    target_link_libraries(zockwerk_${kind}_${name} PUBLIC zockwerk_core PRIVATE zockwerk_warnings)
    set_target_properties(zockwerk_${kind}_${name} PROPERTIES FOLDER modules)
endfunction()

function(zockwerk_add_scene name)
    set(dir "${PROJECT_SOURCE_DIR}/scenes/${name}")
    if(ARGC GREATER 1)
        set(dir "${ARGV1}")
    endif()
    _zockwerk_add_module(scene ${name} "${dir}")
    set_property(GLOBAL APPEND PROPERTY ZOCKWERK_SCENES ${name})
endfunction()

function(zockwerk_add_sound name)
    set(dir "${PROJECT_SOURCE_DIR}/sounds/${name}")
    if(ARGC GREATER 1)
        set(dir "${ARGV1}")
    endif()
    _zockwerk_add_module(sound ${name} "${dir}")
    set_property(GLOBAL APPEND PROPERTY ZOCKWERK_SOUNDS ${name})
endfunction()

# Erzeugt die Modulliste als Quelldatei. So bleibt jedes Modul sicher im Programm enthalten.
function(zockwerk_module_registry target)
    cmake_parse_arguments(ARG "" "" "SCENES;SOUNDS" ${ARGN})
    set(declarations "")
    set(scene_list "")
    set(sound_list "")
    set(libraries "")
    foreach(name IN LISTS ARG_SCENES)
        string(APPEND declarations "std::unique_ptr<zockwerk::IScene> zockwerkCreateScene_${name}();\n")
        string(APPEND scene_list " &zockwerkCreateScene_${name},")
        list(APPEND libraries zockwerk_scene_${name})
    endforeach()
    foreach(name IN LISTS ARG_SOUNDS)
        string(APPEND declarations "std::unique_ptr<zockwerk::ISoundModule> zockwerkCreateSound_${name}();\n")
        string(APPEND sound_list " &zockwerkCreateSound_${name},")
        list(APPEND libraries zockwerk_sound_${name})
    endforeach()
    set(file "${CMAKE_CURRENT_BINARY_DIR}/${target}.cpp")
    file(CONFIGURE OUTPUT "${file}" CONTENT [=[
// Von CMake erzeugt, nicht bearbeiten.
#include <zockwerk/Registry.h>

@declarations@
namespace zockwerk {

const std::vector<SceneFactory>& sceneFactories()
{
    static const std::vector<SceneFactory> list {@scene_list@ };
    return list;
}

const std::vector<SoundFactory>& soundFactories()
{
    static const std::vector<SoundFactory> list {@sound_list@ };
    return list;
}

} // namespace zockwerk
]=] @ONLY)
    add_library(${target} STATIC "${file}")
    target_link_libraries(${target} PUBLIC zockwerk_core ${libraries})
endfunction()
