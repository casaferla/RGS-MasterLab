cmake_minimum_required(VERSION 3.16)
project(rgsml_autoheal_m04_local_dry CXX)

set(REPO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../..")
get_filename_component(REPO_ROOT_ABS "${REPO_ROOT}" ABSOLUTE)

add_executable(rgsml_autoheal_local_dry src/local_dry.cpp)

if(TARGET rgsml_dsp AND TARGET rgsml_analysis AND TARGET rgsml_audio AND TARGET rgsml_core)
    target_link_libraries(rgsml_autoheal_local_dry PRIVATE
        rgsml_dsp rgsml_analysis rgsml_audio rgsml_core)
else()
    target_sources(rgsml_autoheal_local_dry PRIVATE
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
        "${REPO_ROOT_ABS}/dsp/src/dc_correction.cpp"
        "${REPO_ROOT_ABS}/dsp/src/dc_observation.cpp"
    )
endif()

target_include_directories(rgsml_autoheal_local_dry PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${REPO_ROOT_ABS}"
    "${REPO_ROOT_ABS}/analysis/include"
    "${REPO_ROOT_ABS}/audio/include"
    "${REPO_ROOT_ABS}/core/include"
    "${REPO_ROOT_ABS}/dsp/include"
    "${REPO_ROOT_ABS}/app/src/internal"
)

set_target_properties(rgsml_autoheal_local_dry PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
)
if(MSVC)
    target_compile_options(rgsml_autoheal_local_dry PRIVATE /W4 /fp:strict /bigobj)
else()
    target_compile_options(rgsml_autoheal_local_dry PRIVATE -O2 -Wall -Wextra -Wpedantic -fno-fast-math -ffp-contract=off)
endif()

if(COMMAND rgsml_apply_project_warnings)
    rgsml_apply_project_warnings(rgsml_autoheal_local_dry)
endif()
