include(FetchContent)
set(FETCHCONTENT_QUIET OFF)

FetchContent_Declare(json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG v3.12.0
    GIT_SHALLOW ON
    SYSTEM)
FetchContent_MakeAvailable(json)

if(ZOCKWERK_BUILD_TESTS)
    FetchContent_Declare(Catch2
        GIT_REPOSITORY https://github.com/catchorg/Catch2.git
        GIT_TAG v3.16.1
        GIT_SHALLOW ON
        SYSTEM)
    FetchContent_MakeAvailable(Catch2)
endif()

if(ZOCKWERK_BUILD_APP)
    # Von SDL wird nur die Gamepad-Abfrage gebraucht.
    set(SDL_SHARED OFF CACHE BOOL "" FORCE)
    set(SDL_STATIC ON CACHE BOOL "" FORCE)
    foreach(part AUDIO GPU RENDER CAMERA DIALOG TRAY TEST_LIBRARY)
        set(SDL_${part} OFF CACHE BOOL "" FORCE)
    endforeach()
    FetchContent_Declare(SDL
        GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
        GIT_TAG release-3.4.22
        GIT_SHALLOW ON
        SYSTEM)
    FetchContent_MakeAvailable(SDL)

    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 9.0.7
        GIT_SHALLOW ON
        SYSTEM)
    FetchContent_MakeAvailable(JUCE)
endif()
