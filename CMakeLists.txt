cmake_minimum_required(VERSION 3.20)
project(gaikotu_new_arugo LANGUAGES CXX)
find_package(Threads REQUIRED)
find_program(NODE node REQUIRED)
set(cam ${CMAKE_CURRENT_SOURCE_DIR}/camera)
set(generated ${cam}/freecam_fast_generated.hpp ${cam}/freecam_class_generated.hpp ${cam}/freecam_paint_generated.hpp)
file(GLOB metadata CONFIGURE_DEPENDS ${cam}/*.csv ${cam}/*.bin)
add_custom_command(OUTPUT ${generated}
    COMMAND ${NODE} ${cam}/build_freecam_fast_generated.mjs
    DEPENDS ${metadata} ${cam}/build_freecam_fast_generated.mjs
    VERBATIM)
add_executable(gaikotu main.cpp WebApi.cpp Search.cpp BattleEmulator.cpp camera.cpp ${generated})
target_compile_features(gaikotu PRIVATE cxx_std_20)
target_link_libraries(gaikotu PRIVATE Threads::Threads)
if(MSVC)
    target_compile_options(gaikotu PRIVATE /utf-8 /fp:strict /bigobj)
else()
    target_compile_options(gaikotu PRIVATE -ffp-contract=off)
endif()
