cmake_minimum_required(VERSION 3.16)
project(rgsml_autoheal_m03_experiment CXX)

# Standalone experimental build. Does NOT include or modify the productive
# CMake graph. The candidate suite itself is C++17. The tiny baseline bridge
# library is compiled as C++20 solely because the unmodified repository
# headers referenced by the baseline adapter require std::span/std::numbers.

set(REPO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../..")
get_filename_component(REPO_ROOT_ABS "${REPO_ROOT}" ABSOLUTE)

add_library(autoheal_m03_baseline_bridge STATIC
    src/baseline.cpp
    "${REPO_ROOT_ABS}/analysis/src/dehum_h1.cpp"
    "${REPO_ROOT_ABS}/analysis/src/fft.cpp"
    "${REPO_ROOT_ABS}/analysis/src/hann.cpp"
    "${REPO_ROOT_ABS}/audio/src/audio_buffer.cpp"
    "${REPO_ROOT_ABS}/audio/src/audio_format.cpp"
    "${REPO_ROOT_ABS}/core/src/checked_integer.cpp"
    "${REPO_ROOT_ABS}/core/src/error.cpp"
    "${REPO_ROOT_ABS}/core/src/frame_time.cpp"
    "${REPO_ROOT_ABS}/core/src/rational.cpp"
    "${REPO_ROOT_ABS}/core/src/resource_reference.cpp"
    "${REPO_ROOT_ABS}/dsp/src/dc_observation.cpp"
)

set_target_properties(autoheal_m03_baseline_bridge PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
)

target_include_directories(autoheal_m03_baseline_bridge PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${REPO_ROOT_ABS}/analysis/include"
    "${REPO_ROOT_ABS}/audio/include"
    "${REPO_ROOT_ABS}/core/include"
    "${REPO_ROOT_ABS}/dsp/include"
    "${REPO_ROOT_ABS}/app/src/internal"
)

if(MSVC)
    target_compile_options(autoheal_m03_baseline_bridge PRIVATE /W4 /fp:strict)
else()
    target_compile_options(autoheal_m03_baseline_bridge PRIVATE -O2 -fno-fast-math)
endif()

add_executable(autoheal_m03_experiment
    src/main.cpp
)
set_target_properties(autoheal_m03_experiment PROPERTIES
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
)
target_link_libraries(autoheal_m03_experiment PRIVATE autoheal_m03_baseline_bridge)
if(MSVC)
    target_compile_options(autoheal_m03_experiment PRIVATE /W4 /fp:strict)
else()
    target_compile_options(autoheal_m03_experiment PRIVATE
        -O2 -Wall -Wextra -Wpedantic -fno-fast-math)
endif()

add_executable(autoheal_m03_independent_findings src/independent_findings.cpp)
set_target_properties(autoheal_m03_independent_findings PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
if(MSVC)
    target_compile_options(autoheal_m03_independent_findings PRIVATE /fp:strict)
else()
    target_compile_options(autoheal_m03_independent_findings PRIVATE -fno-fast-math -ffp-contract=off)
endif()
add_test(NAME autoheal_m03_independent_findings COMMAND autoheal_m03_independent_findings)
set_tests_properties(autoheal_m03_independent_findings PROPERTIES LABELS "experimental;autoheal;m03;non_fq;nonrelease")
