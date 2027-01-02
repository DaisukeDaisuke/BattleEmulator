cmake_minimum_required(VERSION 3.20)
project(barabosu LANGUAGES CXX)
find_program(NODE node REQUIRED)

# The renderer generator writes next to its inputs. Keep those large headers
# out of the worktree and regenerate them when their source tables change.
file(GLOB tables CONFIGURE_DEPENDS camera/*.bin camera/*.csv camera/*.tsv camera/*.txt camera/*.mjs)
set(gen "${CMAKE_CURRENT_BINARY_DIR}/generated")
add_custom_command(OUTPUT "${gen}/freecam_fast_generated.hpp"
    BYPRODUCTS "${gen}/freecam_class_generated.hpp" "${gen}/freecam_paint_generated.hpp"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${gen}"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${tables} "${gen}"
    COMMAND ${NODE} "${gen}/build_freecam_fast_generated.mjs"
    DEPENDS ${tables} VERBATIM)
add_executable(barabosu main.cpp BattleEmulator.cpp BaramosSearch.cpp HeroActions.cpp
    EnemyActions.cpp lcg.cpp camera.cpp debug.cpp "${gen}/freecam_fast_generated.hpp")
target_include_directories(barabosu PRIVATE "${gen}")
target_compile_features(barabosu PRIVATE cxx_std_20)
target_compile_definitions(barabosu PRIVATE BARAMOS=1)
if(MSVC)
    target_compile_options(barabosu PRIVATE /utf-8 /fp:strict)
else()
    target_compile_options(barabosu PRIVATE -ffp-contract=off)
endif()
