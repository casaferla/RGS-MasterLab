cmake_minimum_required(VERSION 3.16)

# AutoHeal M05 experimental end-to-end validation suite.
#
# Standalone build:
#   cmake -S tests/experimental/autoheal_m05 -B <build-dir> -DCMAKE_BUILD_TYPE=Release
#   cmake --build <build-dir> --target rgsml_autoheal_m05_e2e
#
# Subproject integration (owned by M04; not modified here):
#   add_subdirectory(tests/experimental/autoheal_m05)
# The executable target is always rgsml_autoheal_m05_e2e. This directory does
# not modify the productive CMake graph, workflow, packaging or GUI.

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(rgsml_autoheal_m05_experiment CXX)
    enable_testing()
endif()

set(REPO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../..")
get_filename_component(REPO_ROOT_ABS "${REPO_ROOT}" ABSOLUTE)

# The unmodified productive headers and private reference kernels use C++20
# (std::span/std::numbers). The M05 suite itself targets C++17. No Qt, FFmpeg,
# ONNX Runtime or network dependency is introduced.
add_library(autoheal_m05_bridge STATIC
    src/bridge.cpp
    "${REPO_ROOT_ABS}/core/src/checked_integer.cpp"
    "${REPO_ROOT_ABS}/core/src/error.cpp"
    "${REPO_ROOT_ABS}/core/src/frame_time.cpp"
    "${REPO_ROOT_ABS}/core/src/rational.cpp"
    "${REPO_ROOT_ABS}/core/src/resource_reference.cpp"
    "${REPO_ROOT_ABS}/core/src/sha256.cpp"
    "${REPO_ROOT_ABS}/core/src/uuid.cpp"
    "${REPO_ROOT_ABS}/audio/src/audio_buffer.cpp"
    "${REPO_ROOT_ABS}/audio/src/audio_format.cpp"
    "${REPO_ROOT_ABS}/analysis/src/dehum_h1.cpp"
    "${REPO_ROOT_ABS}/analysis/src/fft.cpp"
    "${REPO_ROOT_ABS}/analysis/src/hann.cpp"
    "${REPO_ROOT_ABS}/analysis/src/true_peak_measurement.cpp"
    "${REPO_ROOT_ABS}/analysis/src/true_peak_full_resource.cpp"
    "${REPO_ROOT_ABS}/analysis/src/true_peak_itu4x_channel_stream.cpp"
    "${REPO_ROOT_ABS}/dsp/src/dc_observation.cpp"
    "${REPO_ROOT_ABS}/dsp/src/dc_correction.cpp"
    "${REPO_ROOT_ABS}/dsp/src/parametric_eq_parameters.cpp"
    "${REPO_ROOT_ABS}/dsp/src/internal/dehum_reference_kernel.cpp"
    "${REPO_ROOT_ABS}/dsp/src/internal/parametric_eq_coefficients.cpp"
    "${REPO_ROOT_ABS}/dsp/src/internal/noise_reference_kernel.cpp"
    "${REPO_ROOT_ABS}/dsp/src/internal/noise_reference_gain.cpp"
    "${REPO_ROOT_ABS}/dsp/src/internal/impulse_reference_kernel.cpp"
    "${REPO_ROOT_ABS}/dsp/src/internal/impulse_reference_ls.cpp"
    "${REPO_ROOT_ABS}/dsp/src/internal/declip_burg_reference.cpp"
    "${REPO_ROOT_ABS}/dsp/src/internal/declip_checked_rn.cpp"
)
set_target_properties(autoheal_m05_bridge PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
)
target_include_directories(autoheal_m05_bridge PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${REPO_ROOT_ABS}"
    "${REPO_ROOT_ABS}/analysis/include"
    "${REPO_ROOT_ABS}/audio/include"
    "${REPO_ROOT_ABS}/core/include"
    "${REPO_ROOT_ABS}/dsp/include"
    "${REPO_ROOT_ABS}/app/src/internal"
)
if(MSVC)
    target_compile_options(autoheal_m05_bridge PRIVATE /W4 /fp:strict)
else()
    target_compile_options(autoheal_m05_bridge PRIVATE -O2 -Wall -Wextra -Wpedantic -fno-fast-math -ffp-contract=off)
endif()

add_executable(rgsml_autoheal_m05_e2e
    src/main.cpp
    src/corpus.cpp
    src/policies.cpp
    src/evaluation.cpp
)
set_target_properties(rgsml_autoheal_m05_e2e PROPERTIES
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
)
target_include_directories(rgsml_autoheal_m05_e2e PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${CMAKE_CURRENT_SOURCE_DIR}/../autoheal_m03/src"
)
target_link_libraries(rgsml_autoheal_m05_e2e PRIVATE autoheal_m05_bridge)
target_compile_definitions(rgsml_autoheal_m05_e2e PRIVATE
    RGSML_M05_BASELINE_SHA="8d1330079d215b24fdfbf7bce34fc953c95da9a3"
)
if(MSVC)
    target_compile_options(rgsml_autoheal_m05_e2e PRIVATE /W4 /fp:strict /bigobj)
else()
    target_compile_options(rgsml_autoheal_m05_e2e PRIVATE -O2 -Wall -Wextra -Wpedantic -fno-fast-math -ffp-contract=off)
endif()

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    add_test(NAME rgsml_autoheal_m05_e2e_smoke
        COMMAND rgsml_autoheal_m05_e2e --mode standard --output-dir "${CMAKE_CURRENT_BINARY_DIR}/m05_smoke" --seed 709)
    set_tests_properties(rgsml_autoheal_m05_e2e_smoke PROPERTIES
        LABELS "experimental;autoheal;m05;non_fq;nonrelease")
endif()
