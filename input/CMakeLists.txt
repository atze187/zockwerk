add_library(zockwerk_input STATIC GamepadReader.cpp GamepadReader.h)
target_include_directories(zockwerk_input PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(zockwerk_input PUBLIC zockwerk_core PRIVATE SDL3::SDL3-static zockwerk_warnings)
