cmake_minimum_required(VERSION 3.28)
project(nusisama2)

set(CMAKE_CXX_STANDARD 20)

if(MSVC)
    # ポリシーの設定
    if(POLICY CMP0091)
        cmake_policy(SET CMP0091 NEW)  # ポリシーをNEWに設定
    endif()
endif()

# MinGWビルドかMSVCビルドかを判別するフラグを定義
if(MINGW)
    add_definitions(-DMINGW_BUILD)
elseif(MSVC)
    add_definitions(-DMSVC_BUILD)
endif()

#if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
#    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Wextra -pedantic -Werror -Wshadow -Wstrict-aliasing -Wunreachable-code -Wnull-dereference -Winit-self -Wfloat-equal -Wconversion -Wstrict-overflow=5 -fsanitize=undefined")
#endif()


if (MSVC AND CMAKE_BUILD_TYPE STREQUAL "Debug")
    message(STATUS "AddressSanitizer (ASan) is enabled for Debug build")

    # AddressSanitizer を有効化
    add_compile_options(/fsanitize=address)
    add_link_options(/INCREMENTAL:NO /DEBUG)  # INCREMENTAL LINKING は無効化
endif ()

set(SOURCES
        main.cpp
        lcg.cpp
        lcg.h
        BattleEmulator.cpp
        BattleEmulator.h
        Player.h
        camera.cpp
        camera.h
        debug.cpp
        debug.h
        BattleResult.h
        Equipment.h
        ActionOptimizer.cpp
        ActionOptimizer.h
        NusisamaSearch.cpp
        NusisamaSearch.h
        Genome.h
        EnhancedCostCalculator.h
        EnhancedCostCalculator.cpp
        EnhancedHashCalculator.h
        EnhancedHeapQueue.h
        EnhancedHeapQueue.cpp
        EnhancedHashCalculator.cpp
        SimpleParameterOptimizer.cpp
        SimpleParameterOptimizer.h
        LinearIdPool.h
)

add_executable(nusisama2 ${SOURCES})
target_compile_definitions(nusisama2 PRIVATE NUSISAMA2=1)

option(NUSISAMA_BUILD_EVALUATION "Build the fixed-budget search benchmark" OFF)
if(NUSISAMA_BUILD_EVALUATION)
    set(EVALUATION_SOURCES ${SOURCES})
    list(REMOVE_ITEM EVALUATION_SOURCES main.cpp)
    add_executable(nusisama_benchmark evaluation/Benchmark.cpp
        evaluation/BaselineTimed.cpp ${EVALUATION_SOURCES})
    target_include_directories(nusisama_benchmark PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_compile_definitions(nusisama_benchmark PRIVATE NUSISAMA2=1)
    if(MSVC)
        target_compile_options(nusisama_benchmark PRIVATE /utf-8)
    endif()
endif()


string(TIMESTAMP BUILD_DATE "%Y-%m-%d" UTC)
string(TIMESTAMP BUILD_TIME "%H:%M:%S" UTC)
add_definitions(-DBUILD_DATE="${BUILD_DATE}" -DBUILD_TIME="${BUILD_TIME}")

if(MINGW)
    set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -O3 -march=x86-64 -mtune=generic -ffunction-sections -fdata-sections")
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -O3 -march=x86-64 -mtune=generic -ffunction-sections -fdata-sections -fno-inline-small-functions")
    set(CMAKE_EXE_LINKER_FLAGS " -Wl,--gc-sections")
elseif(MSVC)
    set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} /Zi /O2")
    set(CMAKE_EXE_LINKER_FLAGS_RELEASE "${CMAKE_EXE_LINKER_FLAGS_RELEASE} /DEBUG /OPT:REF /OPT:ICF")
    target_compile_options(nusisama2 PRIVATE /utf-8)
endif()

# MinGWの最適化フラグに応じたマクロ設定
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    if(CMAKE_CXX_FLAGS MATCHES "-O3")
        add_definitions(-DOPTIMIZATION_O3_ENABLED)
    elseif(CMAKE_CXX_FLAGS MATCHES "-O2")
        add_definitions(-DOPTIMIZATION_O2_ENABLED)
    else()
        add_definitions(-DNO_OPTIMIZATION)
    endif()
endif()

# MSVCの最適化フラグに応じたマクロ設定
if(MSVC)
    if(CMAKE_CXX_FLAGS_RELEASE MATCHES "/O2")
        add_definitions(-DOPTIMIZATION_O2_ENABLED)
    elseif(CMAKE_CXX_FLAGS_RELEASE MATCHES "/Od")
        add_definitions(-DNO_OPTIMIZATION)
    endif()
endif()
