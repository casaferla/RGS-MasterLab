qt_add_executable(rgsml_tests
    test_bootstrap.cpp
    test_core_primitives.cpp
    unit/core/include_checked_integer.cpp
    unit/core/include_error.cpp
    unit/core/include_frame_time.cpp
    unit/core/include_processing_state.cpp
    unit/core/include_rational.cpp
    unit/core/include_result.cpp
    unit/core/include_strong_id.cpp
    unit/core/include_uuid.cpp
)

qt_add_executable(rgsml_m10_sha_tests spikes/l1_m10/test_sha256.cpp)

qt_add_executable(rgsml_project_value_tests unit/project/test_project_snapshot.cpp)

qt_add_executable(rgsml_master_output_rate_codec_tests
    unit/project/test_master_output_rate_codec.cpp)
target_link_libraries(rgsml_master_output_rate_codec_tests PRIVATE
    rgsml_project Qt6::Test)
rgsml_apply_project_warnings(rgsml_master_output_rate_codec_tests)
add_test(NAME rgsml_master_output_rate_codec_tests
    COMMAND rgsml_master_output_rate_codec_tests)
set_tests_properties(rgsml_master_output_rate_codec_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "project;master_rate;finalization;codec")

# M18 candidate preference: exact 64-bit dither seed and format.
# Draft-only, NOT a recognized .rgsmaster output field or release gate.
qt_add_executable(rgsml_m18_output_preference_candidate_tests
    unit/project/test_m18_output_preference_candidate.cpp)
target_link_libraries(rgsml_m18_output_preference_candidate_tests
    PRIVATE rgsml_project Qt6::Test)
rgsml_apply_project_warnings(rgsml_m18_output_preference_candidate_tests)
add_test(NAME rgsml_m18_output_preference_candidate_tests
    COMMAND rgsml_m18_output_preference_candidate_tests)
set_tests_properties(rgsml_m18_output_preference_candidate_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "project;m18;preproduction;seed;schema_candidate")

# M18 final Project OUTPUT format: stable keys and full uint64 TPDF
# persistence. Kept separate from the older experimental draft codec.
qt_add_executable(rgsml_m18_master_wav_preference_tests
    unit/project/test_m18_master_wav_preference.cpp)
target_link_libraries(rgsml_m18_master_wav_preference_tests
    PRIVATE rgsml_project Qt6::Test)
rgsml_apply_project_warnings(rgsml_m18_master_wav_preference_tests)
add_test(NAME rgsml_m18_master_wav_preference_tests
    COMMAND rgsml_m18_master_wav_preference_tests)
set_tests_properties(rgsml_m18_master_wav_preference_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "project;m18;output;seed;canonical")

add_test(NAME rgsml_project_dependency_contract_tests
    COMMAND "${CMAKE_COMMAND}"
        "-DRGSML_SOURCE_DIR=${CMAKE_SOURCE_DIR}"
        "-DRGSML_TEST_BINARY_DIR=${CMAKE_CURRENT_BINARY_DIR}"
        "-DTEST_GENERATOR=${CMAKE_GENERATOR}"
        "-DTEST_PLATFORM=${CMAKE_GENERATOR_PLATFORM}"
        "-DTEST_CONFIG=$<CONFIG>"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/dependency_rules_fixture/test_project_dependency_rules.cmake")
set_tests_properties(rgsml_project_dependency_contract_tests PROPERTIES
    RUN_SERIAL TRUE LABELS "dependency_contract;project")

# M23 nonrelease diagnostic projection consumes only real core ErrorCode/Status.
# It never grants a Product export ticket, physical acceptance or I+P+M PASS.
# AH-02 Math Insight 80-schema inventory and presentation projection.
# Pure native C++20, no Qt/DSP/PCM mutation or productive admission.
add_executable(rgsml_ah02_math_insight_tests
    unit/app/test_ah_math_insight_registry.cpp)
target_include_directories(rgsml_ah02_math_insight_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/app/src)
rgsml_apply_project_warnings(rgsml_ah02_math_insight_tests)
add_test(NAME rgsml_ah02_math_insight_tests
    COMMAND rgsml_ah02_math_insight_tests)
set_tests_properties(rgsml_ah02_math_insight_tests PROPERTIES
    LABELS "autoheal;ah02;math_insight;non_fq")

# AH-03 native diagnostic carriers for all 60 IMPLEMENTABLE schemas.
# Pure C++20, no Qt/PCM publication/DSP mutation or productive admission.
add_executable(rgsml_ah03_math_insight_diagnostic_tests
    unit/app/test_ah_math_insight_diagnostic.cpp
    ${CMAKE_SOURCE_DIR}/dsp/src/internal/dehum_reference_kernel.cpp
    ${CMAKE_SOURCE_DIR}/dsp/src/internal/declip_burg_reference.cpp
    ${CMAKE_SOURCE_DIR}/dsp/src/internal/declip_checked_rn.cpp
    ${CMAKE_SOURCE_DIR}/dsp/src/internal/noise_reference_kernel.cpp
    ${CMAKE_SOURCE_DIR}/dsp/src/internal/noise_reference_gain.cpp
    ${CMAKE_SOURCE_DIR}/dsp/src/internal/impulse_reference_kernel.cpp
    ${CMAKE_SOURCE_DIR}/dsp/src/internal/impulse_reference_ls.cpp
    ${CMAKE_SOURCE_DIR}/dsp/src/internal/parametric_eq_coefficients.cpp
    ${CMAKE_SOURCE_DIR}/dsp/src/parametric_eq_parameters.cpp
    ${CMAKE_SOURCE_DIR}/core/src/error.cpp
    ${CMAKE_SOURCE_DIR}/core/src/checked_integer.cpp
    ${CMAKE_SOURCE_DIR}/core/src/uuid.cpp
    ${CMAKE_SOURCE_DIR}/core/src/rational.cpp
    ${CMAKE_SOURCE_DIR}/core/src/frame_time.cpp)
target_include_directories(rgsml_ah03_math_insight_diagnostic_tests PRIVATE
    ${CMAKE_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/app/src
    ${CMAKE_SOURCE_DIR}/dsp/include
    ${CMAKE_SOURCE_DIR}/core/include
    ${CMAKE_SOURCE_DIR}/audio/include
    ${CMAKE_SOURCE_DIR}/analysis/include)
rgsml_apply_project_warnings(rgsml_ah03_math_insight_diagnostic_tests)
add_test(NAME rgsml_ah03_math_insight_diagnostic_tests
    COMMAND rgsml_ah03_math_insight_diagnostic_tests)
set_tests_properties(rgsml_ah03_math_insight_diagnostic_tests PROPERTIES
    LABELS "autoheal;ah03;math_insight;diagnostic;non_fq")

# AH-03R native Product capture/build/job path (same builder used by the Qt
# ViewModel; pure C++20, no Qt/Product admission/PCM mutation).
add_executable(rgsml_ah03r_math_insight_product_path_tests
    unit/app/test_ah_math_insight_product_path.cpp
    ${CMAKE_SOURCE_DIR}/audio/src/audio_buffer.cpp
    ${CMAKE_SOURCE_DIR}/audio/src/audio_format.cpp
    ${CMAKE_SOURCE_DIR}/core/src/resource_reference.cpp
    ${CMAKE_SOURCE_DIR}/core/src/error.cpp
    ${CMAKE_SOURCE_DIR}/core/src/checked_integer.cpp
    ${CMAKE_SOURCE_DIR}/core/src/uuid.cpp
    ${CMAKE_SOURCE_DIR}/core/src/rational.cpp
    ${CMAKE_SOURCE_DIR}/core/src/frame_time.cpp)
target_include_directories(rgsml_ah03r_math_insight_product_path_tests PRIVATE
    ${CMAKE_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/app/src
    ${CMAKE_SOURCE_DIR}/dsp/include
    ${CMAKE_SOURCE_DIR}/core/include
    ${CMAKE_SOURCE_DIR}/audio/include
    ${CMAKE_SOURCE_DIR}/analysis/include)
rgsml_apply_project_warnings(rgsml_ah03r_math_insight_product_path_tests)
add_test(NAME rgsml_ah03r_math_insight_product_path_tests
    COMMAND rgsml_ah03r_math_insight_product_path_tests)
set_tests_properties(rgsml_ah03r_math_insight_product_path_tests PROPERTIES
    LABELS "autoheal;ah03r;math_insight;product;diagnostic;non_fq")

# AH-03R F3 independent clipping-audit counterexample and classification test.
add_executable(rgsml_ah03r_clip_audit_tests
    unit/app/test_ah03r_clip_audit.cpp)
target_include_directories(rgsml_ah03r_clip_audit_tests PRIVATE
    ${CMAKE_SOURCE_DIR})
rgsml_apply_project_warnings(rgsml_ah03r_clip_audit_tests)
add_test(NAME rgsml_ah03r_clip_audit_tests
    COMMAND rgsml_ah03r_clip_audit_tests)
set_tests_properties(rgsml_ah03r_clip_audit_tests PROPERTIES
    LABELS "autoheal;ah03r;clip_audit;non_fq")

# AH-03R Qt/Windows real Product ViewModel path (CI714 only; Qt unavailable
# in the local Linux audit environment). Uses real audio::AudioBuffer captures
# and the actual RpMathInsightDiagnosticViewModel worker/provider boundary.
qt_add_executable(rgsml_ah03r_math_insight_product_tests
    integration/app/test_ah03r_math_insight_product_wiring.cpp
    ${CMAKE_SOURCE_DIR}/app/src/rp_math_insight_diagnostic_view_model.hpp)
target_include_directories(rgsml_ah03r_math_insight_product_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/app/src
    ${CMAKE_SOURCE_DIR}/dsp/include
    ${CMAKE_SOURCE_DIR}/core/include
    ${CMAKE_SOURCE_DIR}/audio/include
    ${CMAKE_SOURCE_DIR}/analysis/include)
target_link_libraries(rgsml_ah03r_math_insight_product_tests PRIVATE
    rgsml_core rgsml_audio Qt6::Core Qt6::Test)
rgsml_apply_project_warnings(rgsml_ah03r_math_insight_product_tests)
add_test(NAME rgsml_ah03r_math_insight_product_tests
    COMMAND rgsml_ah03r_math_insight_product_tests)
set_tests_properties(rgsml_ah03r_math_insight_product_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "autoheal;ah03r;math_insight;product;qt;non_fq")

qt_add_executable(rgsml_m23_alpha_diagnostic_tests
    unit/app/test_m23_alpha_diagnostic_report.cpp)
target_include_directories(rgsml_m23_alpha_diagnostic_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/app/src)
target_link_libraries(rgsml_m23_alpha_diagnostic_tests PRIVATE
    rgsml_core Qt6::Test)
rgsml_apply_project_warnings(rgsml_m23_alpha_diagnostic_tests)
add_test(NAME rgsml_m23_alpha_diagnostic_tests
    COMMAND rgsml_m23_alpha_diagnostic_tests)
set_tests_properties(rgsml_m23_alpha_diagnostic_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "m23;diagnostic;nonrelease")

qt_add_executable(rgsml_project_json_tests unit/project/test_project_json.cpp)

qt_add_executable(rgsml_project_roundtrip_tests unit/project/test_project_json.cpp)
target_include_directories(rgsml_project_roundtrip_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/project/src/internal)
target_link_libraries(rgsml_project_roundtrip_tests PRIVATE rgsml_project Qt6::Test)
rgsml_apply_project_warnings(rgsml_project_roundtrip_tests)
add_test(NAME rgsml_project_roundtrip_tests COMMAND rgsml_project_roundtrip_tests)
set_tests_properties(rgsml_project_roundtrip_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "project;roundtrip")

qt_add_executable(rgsml_project_package_tests unit/project/test_project_package.cpp)
target_include_directories(rgsml_project_package_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/project/src/internal)

qt_add_executable(rgsml_project_security_tests unit/project/test_project_package.cpp)
target_include_directories(rgsml_project_security_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/project/src/internal)
target_link_libraries(rgsml_project_security_tests PRIVATE rgsml_project Qt6::Test)
rgsml_apply_project_warnings(rgsml_project_security_tests)
add_test(NAME rgsml_project_security_tests COMMAND rgsml_project_security_tests)
set_tests_properties(rgsml_project_security_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "project;security")

# PO M17 finalization: DEVICE-independent target rate preference contract.
qt_add_executable(rgsml_master_output_rate_state_tests
    unit/app/test_master_output_rate_state.cpp
    ${CMAKE_SOURCE_DIR}/app/src/master_output_rate_state.cpp
    ${CMAKE_SOURCE_DIR}/app/src/master_output_rate_state.hpp)
target_include_directories(rgsml_master_output_rate_state_tests
    PRIVATE ${CMAKE_SOURCE_DIR}/app/src)
# The source/MASTER-rate test also exercises the read-only six-rate RAM
# projection contract. PUBLIC audio headers depend on rgsml_core; link
# the real library, never add filesystem-specific include directories.
target_link_libraries(rgsml_master_output_rate_state_tests
    PRIVATE rgsml_audio Qt6::Core Qt6::Test)
rgsml_apply_project_warnings(rgsml_master_output_rate_state_tests)
add_test(NAME rgsml_master_output_rate_state_tests
    COMMAND rgsml_master_output_rate_state_tests)
set_tests_properties(rgsml_master_output_rate_state_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "app;project;master_rate;finalization")

qt_add_executable(rgsml_project_session_tests
    integration/app/test_project_session.cpp
    ${CMAKE_SOURCE_DIR}/app/src/rp_offline_scan_view_model.hpp
    ${CMAKE_SOURCE_DIR}/app/src/internal/rp_private_review_product_port.hpp
    ${CMAKE_SOURCE_DIR}/app/src/internal/rp_private_review_gui_binding.hpp
    ${CMAKE_SOURCE_DIR}/app/src/internal/rp_private_review_gui_binding.cpp
    ${CMAKE_SOURCE_DIR}/app/src/internal/rp_private_offline_gui_binding.hpp
    ${CMAKE_SOURCE_DIR}/app/src/internal/rp_private_offline_gui_binding.cpp
    ${CMAKE_SOURCE_DIR}/app/src/automatch_view_model.cpp
    ${CMAKE_SOURCE_DIR}/app/src/automatch_view_model.hpp
    ${CMAKE_SOURCE_DIR}/app/src/project_session_view_model.cpp
    ${CMAKE_SOURCE_DIR}/app/src/project_session_view_model.hpp
    ${CMAKE_SOURCE_DIR}/app/src/master_output_rate_state.cpp
    ${CMAKE_SOURCE_DIR}/app/src/master_output_rate_state.hpp
    ${CMAKE_SOURCE_DIR}/app/src/mastering_chain_state.cpp
    ${CMAKE_SOURCE_DIR}/app/src/mastering_chain_state.hpp
    ${CMAKE_SOURCE_DIR}/app/src/mastering_preview_controller.cpp
    ${CMAKE_SOURCE_DIR}/app/src/mastering_preview_controller.hpp
    ${CMAKE_SOURCE_DIR}/app/src/gain_view_model.cpp
    ${CMAKE_SOURCE_DIR}/app/src/gain_view_model.hpp
    ${CMAKE_SOURCE_DIR}/app/src/eq_view_model.cpp
    ${CMAKE_SOURCE_DIR}/app/src/eq_view_model.hpp
    ${CMAKE_SOURCE_DIR}/app/src/compressor_view_model.cpp
    ${CMAKE_SOURCE_DIR}/app/src/compressor_view_model.hpp
    ${CMAKE_SOURCE_DIR}/app/src/dsp_module_adapter.cpp
    ${CMAKE_SOURCE_DIR}/app/src/dsp_module_adapter.hpp
    ${CMAKE_SOURCE_DIR}/app/src/stereo_ms_view_model.cpp
    ${CMAKE_SOURCE_DIR}/app/src/stereo_ms_view_model.hpp
    ${CMAKE_SOURCE_DIR}/app/src/dsp_chain_adapter_model.cpp
    ${CMAKE_SOURCE_DIR}/app/src/dsp_chain_adapter_model.hpp
    ${CMAKE_SOURCE_DIR}/app/src/terminal_limiter_state.cpp
    ${CMAKE_SOURCE_DIR}/app/src/terminal_limiter_state.hpp
    ${CMAKE_SOURCE_DIR}/app/src/terminal_limiter_view_model.cpp
    ${CMAKE_SOURCE_DIR}/app/src/terminal_limiter_view_model.hpp
    ${CMAKE_SOURCE_DIR}/app/src/source_selection_view_model.cpp
    ${CMAKE_SOURCE_DIR}/app/src/source_selection_view_model.hpp
    ${CMAKE_SOURCE_DIR}/app/src/gold_selection_view_model.cpp
    ${CMAKE_SOURCE_DIR}/app/src/gold_selection_view_model.hpp
    ${CMAKE_SOURCE_DIR}/app/src/audition_source_selector.cpp
    ${CMAKE_SOURCE_DIR}/app/src/audition_source_selector.hpp
    ${CMAKE_SOURCE_DIR}/app/src/audition_region_view_model.cpp
    ${CMAKE_SOURCE_DIR}/app/src/audition_region_view_model.hpp
    ${CMAKE_SOURCE_DIR}/app/src/playback_transport_view_model.cpp
    ${CMAKE_SOURCE_DIR}/app/src/playback_transport_view_model.hpp)
# M19–M21 real Product owners use the original M20 canonical spectral
# geometry through the private, non-GUI implementation adapter.
target_include_directories(rgsml_project_session_tests PRIVATE
    # Internal isolated worker factory is test-only; no Product registration.
    ${CMAKE_SOURCE_DIR}/platform/windows/src/internal
    # Match the actual Product target's canonical M12 readback dependency.
    ${CMAKE_SOURCE_DIR}/project/src/internal
    ${CMAKE_SOURCE_DIR}/app/src
    ${CMAKE_SOURCE_DIR}/analysis/src
    ${CMAKE_SOURCE_DIR}/audio/src/internal)
# The native Product Q0 integration test reads the existing SHA-pinned
# coefficient files from the checkout; production does not gain a test root.
target_compile_definitions(rgsml_project_session_tests PRIVATE
    RGSML_M22_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
)
target_link_libraries(rgsml_project_session_tests PRIVATE
    rgsml_project rgsml_render rgsml_platform rgsml_ui rgsml_uiplugin
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::Test)
# Native integration is a large template-heavy translation unit.
# MSVC's ordinary COFF section limit is insufficient (CI #49 C1128).
# This is a test-only object format switch, not a DSP or FP option.
if(MSVC)
    target_compile_options(rgsml_project_session_tests PRIVATE /bigobj)
    # CI209 QtTest exception 0xc00000fd during full-track setup.
    # Reserve 8 MiB for the large integration harness, not the Product.
    # Keep compiler warnings, native gates and DSP options unchanged.
    target_link_options(rgsml_project_session_tests PRIVATE /STACK:8388608)
endif()
rgsml_apply_project_warnings(rgsml_project_session_tests)
add_test(NAME rgsml_project_session_tests COMMAND rgsml_project_session_tests
    -o "${CMAKE_CURRENT_BINARY_DIR}/project-session-qtest.txt,txt")
set_tests_properties(rgsml_project_session_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "project;app")
target_link_libraries(rgsml_project_package_tests PRIVATE rgsml_project Qt6::Test)
rgsml_apply_project_warnings(rgsml_project_package_tests)
add_test(NAME rgsml_project_package_tests COMMAND rgsml_project_package_tests)
set_tests_properties(rgsml_project_package_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "project;package;security")
target_include_directories(rgsml_project_json_tests PRIVATE ${CMAKE_SOURCE_DIR}/project/src/internal)
target_link_libraries(rgsml_project_json_tests PRIVATE rgsml_project Qt6::Test)
rgsml_apply_project_warnings(rgsml_project_json_tests)
add_test(NAME rgsml_project_json_tests COMMAND rgsml_project_json_tests)
set_tests_properties(rgsml_project_json_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "project;json")
target_link_libraries(rgsml_project_value_tests PRIVATE rgsml_project Qt6::Test)
rgsml_apply_project_warnings(rgsml_project_value_tests)
add_test(NAME rgsml_project_value_tests COMMAND rgsml_project_value_tests)
set_tests_properties(rgsml_project_value_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "project;project_value")
target_link_libraries(rgsml_m10_sha_tests PRIVATE rgsml_core Qt6::Test)
rgsml_apply_project_warnings(rgsml_m10_sha_tests)
add_test(NAME rgsml_m10_sha_tests COMMAND rgsml_m10_sha_tests)
set_tests_properties(rgsml_m10_sha_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "l1_m10;sha256")

qt_add_executable(rgsml_m10_json_tests spikes/l1_m10/test_strict_json.cpp)
target_link_libraries(rgsml_m10_json_tests PRIVATE rgsml_vendor_json Qt6::Test)
if(MSVC)
    target_compile_options(rgsml_m10_json_tests PRIVATE /EHsc)
endif()
rgsml_apply_project_warnings(rgsml_m10_json_tests)
add_test(NAME rgsml_m10_json_tests COMMAND rgsml_m10_json_tests)
set_tests_properties(rgsml_m10_json_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "l1_m10;json")

qt_add_executable(rgsml_m10_store_tests spikes/l1_m10/test_store_stream.cpp)
target_link_libraries(rgsml_m10_store_tests PRIVATE rgsml_core MINIZIP::minizip Qt6::Test)
rgsml_apply_project_warnings(rgsml_m10_store_tests)
add_test(NAME rgsml_m10_store_tests COMMAND rgsml_m10_store_tests)
set_tests_properties(rgsml_m10_store_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "l1_m10;minizip;store")

target_link_libraries(rgsml_tests
    PRIVATE
        rgsml_core
        Qt6::Test
)

rgsml_apply_project_warnings(rgsml_tests)

add_test(NAME rgsml_tests COMMAND rgsml_tests)
set_tests_properties(rgsml_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
)

qt_add_executable(rgsml_platform_contract_tests
    test_platform_contracts.cpp
)

target_link_libraries(rgsml_platform_contract_tests
    PRIVATE
        rgsml_core
        Qt6::Test
)

rgsml_apply_project_warnings(rgsml_platform_contract_tests)

add_test(NAME rgsml_platform_contract_tests COMMAND rgsml_platform_contract_tests)
set_tests_properties(rgsml_platform_contract_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
)

foreach(audio_test IN ITEMS format buffer wav_reader)
    if(audio_test STREQUAL "wav_reader")
        set(audio_test_source test_wav_reader.cpp)
    else()
        set(audio_test_source "test_audio_${audio_test}.cpp")
    endif()
    qt_add_executable("rgsml_audio_${audio_test}_tests"
        "${CMAKE_CURRENT_SOURCE_DIR}/unit/audio/${audio_test_source}"
    )
    target_link_libraries("rgsml_audio_${audio_test}_tests"
        PRIVATE
            rgsml_audio
            Qt6::Test
    )
    rgsml_apply_project_warnings("rgsml_audio_${audio_test}_tests")
    add_test(
        NAME "rgsml_audio_${audio_test}_tests"
        COMMAND "rgsml_audio_${audio_test}_tests"
    )
    set_tests_properties("rgsml_audio_${audio_test}_tests" PROPERTIES
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
        LABELS "audio"
    )
endforeach()
set_tests_properties(rgsml_audio_wav_reader_tests PROPERTIES
    LABELS "audio;audio_golden"
)

qt_add_executable(rgsml_audio_wav_writer_tests
    unit/audio/test_wav_writer.cpp
)

qt_add_executable(rgsml_export_checksum_tests
    unit/platform/test_export_checksums.cpp
)

# M18 PREPRODUCTION Windows candidate evidence gate: real WAV decode,
# exact PCM24/Float32 quantized match, canonical decoded SHA and frozen
# M16 full-programme True Peak, WITHOUT any filesystem commit.
if(WIN32)
    qt_add_executable(rgsml_m18_windows_candidate_delivery_tests
        integration/platform/test_m18_candidate_delivery_validation.cpp
    )
    target_include_directories(rgsml_m18_windows_candidate_delivery_tests
        PRIVATE
            ${CMAKE_SOURCE_DIR}/platform/windows/src
            ${CMAKE_SOURCE_DIR}/audio/src/internal
            ${CMAKE_SOURCE_DIR}/tests/unit/audio
    )
    target_link_libraries(rgsml_m18_windows_candidate_delivery_tests
        PRIVATE rgsml_platform rgsml_audio rgsml_analysis Qt6::Core Qt6::Test
    )
    rgsml_apply_project_warnings(rgsml_m18_windows_candidate_delivery_tests)
    add_test(NAME rgsml_m18_windows_candidate_delivery_tests
        COMMAND rgsml_m18_windows_candidate_delivery_tests
    )
    set_tests_properties(rgsml_m18_windows_candidate_delivery_tests PROPERTIES
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
        LABELS "m18;windows;delivered_wav;true_peak;preproduction"
    )
endif()

qt_add_executable(rgsml_transactional_audio_export_tests
    integration/platform/test_transactional_audio_exporter.cpp
)
target_include_directories(rgsml_transactional_audio_export_tests
    PRIVATE
        ${CMAKE_SOURCE_DIR}/platform/windows/src
        ${CMAKE_SOURCE_DIR}/app/src
)
target_compile_definitions(rgsml_transactional_audio_export_tests
    PRIVATE
        RGSML_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
)
target_link_libraries(rgsml_transactional_audio_export_tests
    PRIVATE
        rgsml_render
        rgsml_platform
        Qt6::Core
        Qt6::Test
)
rgsml_apply_project_warnings(rgsml_transactional_audio_export_tests)
add_test(NAME rgsml_transactional_audio_export_tests COMMAND rgsml_transactional_audio_export_tests)
set_tests_properties(rgsml_transactional_audio_export_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "audio;audio_golden;render;platform;export;transaction"
)
target_include_directories(rgsml_export_checksum_tests
    PRIVATE
        ${CMAKE_SOURCE_DIR}/platform/windows/src
)
target_link_libraries(rgsml_export_checksum_tests
    PRIVATE
        rgsml_platform
        Qt6::Test
)
rgsml_apply_project_warnings(rgsml_export_checksum_tests)
add_test(NAME rgsml_export_checksum_tests COMMAND rgsml_export_checksum_tests)
set_tests_properties(rgsml_export_checksum_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "audio;platform;checksum;export"
)
target_link_libraries(rgsml_audio_wav_writer_tests
    PRIVATE
        rgsml_audio
        Qt6::Test
)
rgsml_apply_project_warnings(rgsml_audio_wav_writer_tests)
add_test(NAME rgsml_audio_wav_writer_tests COMMAND rgsml_audio_wav_writer_tests)
set_tests_properties(rgsml_audio_wav_writer_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "audio;audio_golden;wav_writer;export"
)

qt_add_executable(rgsml_waveform_summary_tests
    unit/audio/test_waveform_summary.cpp
)
target_include_directories(rgsml_waveform_summary_tests
    PRIVATE
        ${CMAKE_SOURCE_DIR}/audio/src
)
target_link_libraries(rgsml_waveform_summary_tests
    PRIVATE
        rgsml_audio
        Qt6::Test
)
rgsml_apply_project_warnings(rgsml_waveform_summary_tests)
add_test(NAME rgsml_waveform_summary_tests COMMAND rgsml_waveform_summary_tests)
set_tests_properties(rgsml_waveform_summary_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "audio;waveform"
)

qt_add_executable(rgsml_waveform_wav_tests
    integration/audio/test_waveform_wav.cpp
)
target_link_libraries(rgsml_waveform_wav_tests
    PRIVATE
        rgsml_audio
        Qt6::Test
)
rgsml_apply_project_warnings(rgsml_waveform_wav_tests)
add_test(NAME rgsml_waveform_wav_tests COMMAND rgsml_waveform_wav_tests)
set_tests_properties(rgsml_waveform_wav_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "audio;audio_golden;waveform;waveform_golden;source_resource"
)

# External coefficients are bit-exact copies of the frozen constexpr
# words, validated at build configuration. This native regression exercises
# SHA pins, corrupt/missing files and owned callback-safe lifetimes.
qt_add_executable(rgsml_external_playback_fir_assets_tests
    unit/audio/test_external_playback_fir_assets.cpp
)
target_link_libraries(rgsml_external_playback_fir_assets_tests PRIVATE
    rgsml_audio Qt6::Test)
rgsml_apply_project_warnings(rgsml_external_playback_fir_assets_tests)
add_test(NAME rgsml_external_playback_fir_assets_tests
    COMMAND rgsml_external_playback_fir_assets_tests)
set_tests_properties(rgsml_external_playback_fir_assets_tests PROPERTIES
    # Isolated VS Debug CTest does NOT inherit Qt PATH from other workflow
    # steps. Without Qt6Cored.dll, this test exits instantly with zero output.
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "audio;playback_src;external_fir;frozen_kernel")

qt_add_executable(rgsml_playback_src_tests
    unit/audio/test_playback_sample_rate_adapter.cpp
)
target_link_libraries(rgsml_playback_src_tests
    PRIVATE
        rgsml_audio
        rgsml_render # genuine Q0 SOURCE->MASTER -> one M17/M16 -> DEVICE rehearsal
        Qt6::Test
)
# The genuine original-Q0 loader is private to the app/offline-FQ
# boundary. This test is explicitly allowed to exercise that helper.
target_include_directories(rgsml_playback_src_tests PRIVATE
    "${CMAKE_SOURCE_DIR}/app/src")
rgsml_apply_project_warnings(rgsml_playback_src_tests)
# The supplemental Phase-11 polyphase C++ oracle is STRICT binary64:
# forbid FMA contraction/fast-math in BOTH OS Focused qualification runs.
# This applies to the test TU only; the frozen playback/DSP libraries and
# production compile oracles are NOT changed here.
if(MSVC)
    target_compile_options(rgsml_playback_src_tests PRIVATE /fp:strict)
else()
    target_compile_options(rgsml_playback_src_tests PRIVATE
        -fno-fast-math -ffp-contract=off)
endif()
add_test(NAME rgsml_playback_src_tests COMMAND rgsml_playback_src_tests)
set_tests_properties(rgsml_playback_src_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "audio;audio_golden;playback;playback_src"
)

qt_add_executable(rgsml_source_resource_tests
    unit/audio/test_source_resource.cpp
)
target_link_libraries(rgsml_source_resource_tests
    PRIVATE
        rgsml_audio
        Qt6::Test
)
rgsml_apply_project_warnings(rgsml_source_resource_tests)
add_test(NAME rgsml_source_resource_tests COMMAND rgsml_source_resource_tests)
set_tests_properties(rgsml_source_resource_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "audio;source_resource"
)

qt_add_executable(rgsml_windows_resource_reader_tests
    integration/platform/test_windows_resource_reader.cpp
)
target_link_libraries(rgsml_windows_resource_reader_tests
    PRIVATE
        rgsml_platform
        Qt6::Test
)
rgsml_apply_project_warnings(rgsml_windows_resource_reader_tests)
add_test(
    NAME rgsml_windows_resource_reader_tests
    COMMAND rgsml_windows_resource_reader_tests
)
set_tests_properties(rgsml_windows_resource_reader_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "platform"
)

qt_add_executable(rgsml_source_selection_tests
    integration/platform/test_source_selection.cpp
    ${CMAKE_SOURCE_DIR}/app/src/playback_transport_view_model.cpp
    ${CMAKE_SOURCE_DIR}/app/src/playback_transport_view_model.hpp
    ${CMAKE_SOURCE_DIR}/app/src/source_selection_view_model.cpp
    ${CMAKE_SOURCE_DIR}/app/src/source_selection_view_model.hpp
)
target_include_directories(rgsml_source_selection_tests
    PRIVATE
        ${CMAKE_SOURCE_DIR}/app/src
)
target_link_libraries(rgsml_source_selection_tests
    PRIVATE
        rgsml_audio
        rgsml_platform
        Qt6::Core
        Qt6::Test
)
rgsml_apply_project_warnings(rgsml_source_selection_tests)
add_test(NAME rgsml_source_selection_tests COMMAND rgsml_source_selection_tests)
set_tests_properties(rgsml_source_selection_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "platform;source_resource"
)

# Isolated interaction regression, using the genuine shared QML controls.
qt_add_executable(rgsml_numeric_focus_tests
    ui_smoke/test_numeric_focus.cpp)
target_link_libraries(rgsml_numeric_focus_tests PRIVATE
    rgsml_ui rgsml_uiplugin Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::Test)
rgsml_apply_project_warnings(rgsml_numeric_focus_tests)
add_test(NAME rgsml_numeric_focus_tests COMMAND rgsml_numeric_focus_tests)
set_tests_properties(rgsml_numeric_focus_tests PROPERTIES
    ENVIRONMENT_MODIFICATION
        "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>;QML2_IMPORT_PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>/../qml"
    LABELS "ui_smoke;numeric_focus")

qt_add_executable(rgsml_source_metadata_panel_smoke
    ui_smoke/test_source_metadata_panel.cpp
    ${CMAKE_SOURCE_DIR}/app/src/prepare_memory_advice_view_model.cpp
    ${CMAKE_SOURCE_DIR}/app/src/prepare_memory_advice_view_model.hpp
    ${CMAKE_SOURCE_DIR}/app/src/project_session_view_model.cpp
    ${CMAKE_SOURCE_DIR}/app/src/project_session_view_model.hpp
    ${CMAKE_SOURCE_DIR}/app/src/master_output_rate_state.cpp
    ${CMAKE_SOURCE_DIR}/app/src/master_output_rate_state.hpp
    ${CMAKE_SOURCE_DIR}/app/src/audition_source_selector.cpp
    ${CMAKE_SOURCE_DIR}/app/src/audition_source_selector.hpp
    ${CMAKE_SOURCE_DIR}/app/src/audition_region_view_model.cpp
    ${CMAKE_SOURCE_DIR}/app/src/audition_region_view_model.hpp
    ${CMAKE_SOURCE_DIR}/app/src/gold_selection_view_model.cpp
    ${CMAKE_SOURCE_DIR}/app/src/gold_selection_view_model.hpp
    ${CMAKE_SOURCE_DIR}/app/src/live_spectrum_view_model.cpp
    ${CMAKE_SOURCE_DIR}/app/src/live_spectrum_view_model.hpp
    ${CMAKE_SOURCE_DIR}/app/src/playback_transport_view_model.cpp
    ${CMAKE_SOURCE_DIR}/app/src/playback_transport_view_model.hpp
    ${CMAKE_SOURCE_DIR}/app/src/source_selection_view_model.cpp
    ${CMAKE_SOURCE_DIR}/app/src/source_selection_view_model.hpp
    ${CMAKE_SOURCE_DIR}/app/src/eq_view_model.cpp
    ${CMAKE_SOURCE_DIR}/app/src/eq_view_model.hpp
    ${CMAKE_SOURCE_DIR}/app/src/gain_view_model.cpp
    ${CMAKE_SOURCE_DIR}/app/src/gain_view_model.hpp
    ${CMAKE_SOURCE_DIR}/app/src/compressor_view_model.cpp
    ${CMAKE_SOURCE_DIR}/app/src/compressor_view_model.hpp
    ${CMAKE_SOURCE_DIR}/app/src/dsp_module_adapter.cpp
    ${CMAKE_SOURCE_DIR}/app/src/dsp_module_adapter.hpp
    ${CMAKE_SOURCE_DIR}/app/src/stereo_ms_view_model.cpp
    ${CMAKE_SOURCE_DIR}/app/src/stereo_ms_view_model.hpp
    ${CMAKE_SOURCE_DIR}/app/src/dsp_chain_adapter_model.cpp
    ${CMAKE_SOURCE_DIR}/app/src/dsp_chain_adapter_model.hpp
    ${CMAKE_SOURCE_DIR}/app/src/terminal_limiter_state.cpp
    ${CMAKE_SOURCE_DIR}/app/src/terminal_limiter_state.hpp
    ${CMAKE_SOURCE_DIR}/app/src/terminal_limiter_view_model.cpp
    ${CMAKE_SOURCE_DIR}/app/src/terminal_limiter_view_model.hpp
    ${CMAKE_SOURCE_DIR}/app/src/true_peak_static_binding.cpp
    ${CMAKE_SOURCE_DIR}/app/src/true_peak_static_binding.hpp
    ${CMAKE_SOURCE_DIR}/app/src/true_peak_live_input_binding.cpp
    ${CMAKE_SOURCE_DIR}/app/src/true_peak_live_input_binding.hpp
    ${CMAKE_SOURCE_DIR}/app/src/true_peak_static_coordinator.cpp
    ${CMAKE_SOURCE_DIR}/app/src/true_peak_static_coordinator.hpp
    ${CMAKE_SOURCE_DIR}/app/src/mastering_chain_state.cpp
    ${CMAKE_SOURCE_DIR}/app/src/mastering_chain_state.hpp
    ${CMAKE_SOURCE_DIR}/app/src/mastering_preview_controller.cpp
    ${CMAKE_SOURCE_DIR}/app/src/mastering_preview_controller.hpp
    ${CMAKE_SOURCE_DIR}/app/src/windows_window_chrome_helper.cpp
    ${CMAKE_SOURCE_DIR}/app/src/windows_window_chrome_helper.hpp
)
target_include_directories(rgsml_source_metadata_panel_smoke
    PRIVATE
        ${CMAKE_SOURCE_DIR}/app/src
        # The M21 *read-only* frame tests include the authentic Product
        # owner header, whose private dependencies are already compiled
        # in rgsml_app. Mirror only that target's private search paths;
        # no new library, DSP algorithm or UI production dependency.
        ${CMAKE_SOURCE_DIR}/audio/src
        ${CMAKE_SOURCE_DIR}/platform/windows/src
        ${CMAKE_SOURCE_DIR}/analysis/src
        ${CMAKE_BINARY_DIR}/app/generated
)
target_link_libraries(rgsml_source_metadata_panel_smoke
    PRIVATE
        rgsml_audio
        rgsml_analysis
        rgsml_platform
        rgsml_project
        rgsml_render
        rgsml_ui
        rgsml_uiplugin
        Qt6::Core
        Qt6::Gui
        Qt6::Qml
        Qt6::Quick
        Qt6::Test
)
rgsml_apply_project_warnings(rgsml_source_metadata_panel_smoke)
if(MSVC)
    target_compile_options(rgsml_source_metadata_panel_smoke PRIVATE /wd4702)
endif()
add_test(
    NAME rgsml_source_metadata_panel_smoke
    COMMAND "${CMAKE_COMMAND}"
        "-DRGSML_SMOKE_EXE=$<TARGET_FILE:rgsml_source_metadata_panel_smoke>"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/m16_c2_smoke_ctest_diagnostic.cmake"
)
set_tests_properties(rgsml_source_metadata_panel_smoke PROPERTIES
    ENVIRONMENT_MODIFICATION
        "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>;QML2_IMPORT_PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>/../qml"
    LABELS "ui_smoke;waveform_navigation;audition_region;playback;source_resource"
)

qt_add_executable(rgsml_playback_support_tests
    unit/platform/test_playback_support.cpp
)

qt_add_executable(rgsml_audition_source_selector_tests
    unit/app/test_audition_source_selector.cpp
    ${CMAKE_SOURCE_DIR}/app/src/source_selection_view_model.cpp
    ${CMAKE_SOURCE_DIR}/app/src/source_selection_view_model.hpp
    ${CMAKE_SOURCE_DIR}/app/src/audition_source_selector.cpp
    ${CMAKE_SOURCE_DIR}/app/src/audition_source_selector.hpp
    ${CMAKE_SOURCE_DIR}/app/src/audition_region_view_model.cpp
    ${CMAKE_SOURCE_DIR}/app/src/audition_region_view_model.hpp
    ${CMAKE_SOURCE_DIR}/app/src/gold_selection_view_model.cpp
    ${CMAKE_SOURCE_DIR}/app/src/gold_selection_view_model.hpp
    ${CMAKE_SOURCE_DIR}/app/src/playback_transport_view_model.cpp
    ${CMAKE_SOURCE_DIR}/app/src/playback_transport_view_model.hpp
)
target_include_directories(rgsml_audition_source_selector_tests
    PRIVATE
        ${CMAKE_SOURCE_DIR}/app/src
)
target_link_libraries(rgsml_audition_source_selector_tests
    PRIVATE
        rgsml_render
        rgsml_project
        rgsml_platform
        Qt6::Core
        Qt6::Test
)
# Large private native owner fixtures exceed the standard MSVC COFF section limit.
if(MSVC)
    target_compile_options(rgsml_audition_source_selector_tests PRIVATE /bigobj)
endif()
rgsml_apply_project_warnings(rgsml_audition_source_selector_tests)
add_test(
    NAME rgsml_audition_source_selector_tests
    COMMAND rgsml_audition_source_selector_tests
)
set_tests_properties(rgsml_audition_source_selector_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "app;gold_audition;playback;render"
)

qt_add_executable(rgsml_windows_resource_identity_tests
    integration/platform/test_windows_resource_identity.cpp
)
target_link_libraries(rgsml_windows_resource_identity_tests
    PRIVATE
        rgsml_platform
        Qt6::Test
)
rgsml_apply_project_warnings(rgsml_windows_resource_identity_tests)
add_test(
    NAME rgsml_windows_resource_identity_tests
    COMMAND rgsml_windows_resource_identity_tests
)
set_tests_properties(rgsml_windows_resource_identity_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "platform;resource_identity;gold_audition"
)

qt_add_executable(rgsml_pcm_playback_tests
    integration/platform/test_pcm_playback.cpp
)
target_include_directories(rgsml_pcm_playback_tests
    PRIVATE
        ${CMAKE_SOURCE_DIR}/platform/windows/src/internal
)
target_link_libraries(rgsml_pcm_playback_tests
    PRIVATE
        rgsml_audio
        rgsml_platform
        Qt6::Test
)
rgsml_apply_project_warnings(rgsml_pcm_playback_tests)
add_test(NAME rgsml_pcm_playback_tests COMMAND rgsml_pcm_playback_tests)
set_tests_properties(rgsml_pcm_playback_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "platform;playback;gold_audition"
)
target_include_directories(rgsml_playback_support_tests
    PRIVATE
        ${CMAKE_SOURCE_DIR}/platform/windows/src/internal
        ${CMAKE_SOURCE_DIR}/analysis/src
)
target_link_libraries(rgsml_playback_support_tests
    PRIVATE
        rgsml_audio
        rgsml_analysis
        rgsml_platform
        Qt6::Test
)
rgsml_apply_project_warnings(rgsml_playback_support_tests)
add_test(NAME rgsml_playback_support_tests COMMAND rgsml_playback_support_tests)
set_tests_properties(rgsml_playback_support_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "platform;playback"
)

# Exercise the same pure PlaybackEngine and FakeOutput tests on Linux without
# pulling rgsml_platform's Windows-only resource/export backends into the link.
if(NOT WIN32)
    qt_add_executable(rgsml_playback_engine_portable_tests
        unit/platform/test_playback_support.cpp
        ${CMAKE_SOURCE_DIR}/platform/windows/src/internal/playback_support.cpp
    )
    target_include_directories(rgsml_playback_engine_portable_tests PRIVATE
        ${CMAKE_SOURCE_DIR}/platform/windows/src/internal
        ${CMAKE_SOURCE_DIR}/platform/windows/include
        ${CMAKE_SOURCE_DIR}/audio/src/internal
        ${CMAKE_SOURCE_DIR}/analysis/src
    )
    target_link_libraries(rgsml_playback_engine_portable_tests PRIVATE
        rgsml_audio
        rgsml_analysis
        Qt6::Test
    )
    rgsml_apply_project_warnings(rgsml_playback_engine_portable_tests)
    add_test(NAME rgsml_playback_engine_portable_tests
        COMMAND rgsml_playback_engine_portable_tests)
    set_tests_properties(rgsml_playback_engine_portable_tests PROPERTIES
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
        LABELS "platform;playback;portable"
    )
endif()

qt_add_executable(rgsml_playback_composition_tests
    integration/platform/test_playback_composition.cpp
    ${CMAKE_SOURCE_DIR}/app/src/playback_transport_view_model.cpp
    ${CMAKE_SOURCE_DIR}/app/src/playback_transport_view_model.hpp
    ${CMAKE_SOURCE_DIR}/app/src/source_selection_view_model.cpp
    ${CMAKE_SOURCE_DIR}/app/src/source_selection_view_model.hpp
)
target_include_directories(rgsml_playback_composition_tests
    PRIVATE
        ${CMAKE_SOURCE_DIR}/app/src
)
target_link_libraries(rgsml_playback_composition_tests
    PRIVATE
        rgsml_audio
        rgsml_platform
        Qt6::Core
        Qt6::Test
)
rgsml_apply_project_warnings(rgsml_playback_composition_tests)
add_test(
    NAME rgsml_playback_composition_tests
    COMMAND rgsml_playback_composition_tests
)
set_tests_properties(rgsml_playback_composition_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "platform;source_resource;playback"
)

qt_add_executable(rgsml_waveform_geometry_tests
    unit/ui/test_waveform_geometry.cpp
)
target_include_directories(rgsml_waveform_geometry_tests
    PRIVATE
        ${CMAKE_SOURCE_DIR}/ui/src
)
target_link_libraries(rgsml_waveform_geometry_tests
    PRIVATE
        rgsml_audio
        rgsml_ui
        Qt6::Test
)
rgsml_apply_project_warnings(rgsml_waveform_geometry_tests)
add_test(NAME rgsml_waveform_geometry_tests COMMAND rgsml_waveform_geometry_tests)
set_tests_properties(rgsml_waveform_geometry_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "waveform;waveform_navigation;ui_smoke"
)

qt_add_executable(rgsml_waveform_viewport_tests
    unit/ui/test_waveform_viewport.cpp
)
target_include_directories(rgsml_waveform_viewport_tests
    PRIVATE
        ${CMAKE_SOURCE_DIR}/ui/src
)
target_link_libraries(rgsml_waveform_viewport_tests
    PRIVATE
        rgsml_audio
        rgsml_ui
        Qt6::Test
)
rgsml_apply_project_warnings(rgsml_waveform_viewport_tests)
add_test(NAME rgsml_waveform_viewport_tests COMMAND rgsml_waveform_viewport_tests)
set_tests_properties(rgsml_waveform_viewport_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "waveform;waveform_navigation"
)

qt_add_executable(rgsml_waveform_interaction_tests
    unit/ui/test_waveform_item_interaction.cpp
)
target_include_directories(rgsml_waveform_interaction_tests
    PRIVATE
        ${CMAKE_SOURCE_DIR}/ui/src
)
target_link_libraries(rgsml_waveform_interaction_tests
    PRIVATE
        rgsml_audio
        rgsml_ui
        rgsml_uiplugin
        Qt6::Gui
        Qt6::Quick
        Qt6::Test
)
rgsml_apply_project_warnings(rgsml_waveform_interaction_tests)
add_test(NAME rgsml_waveform_interaction_tests COMMAND rgsml_waveform_interaction_tests)
set_tests_properties(rgsml_waveform_interaction_tests PROPERTIES
    ENVIRONMENT_MODIFICATION
        "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>;QML2_IMPORT_PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>/../qml"
    LABELS "waveform;waveform_navigation;audition_region;ui_smoke"
)

qt_add_executable(rgsml_audition_region_tests
    integration/app/test_audition_region_view_model.cpp
    ${CMAKE_SOURCE_DIR}/app/src/audition_region_view_model.cpp
    ${CMAKE_SOURCE_DIR}/app/src/audition_region_view_model.hpp
    ${CMAKE_SOURCE_DIR}/app/src/playback_transport_view_model.cpp
    ${CMAKE_SOURCE_DIR}/app/src/playback_transport_view_model.hpp
)
target_include_directories(rgsml_audition_region_tests
    PRIVATE
        ${CMAKE_SOURCE_DIR}/app/src
        ${CMAKE_SOURCE_DIR}/ui/src
)
target_link_libraries(rgsml_audition_region_tests
    PRIVATE
        rgsml_core
        rgsml_ui
        Qt6::Core
        Qt6::Test
)
rgsml_apply_project_warnings(rgsml_audition_region_tests)
add_test(NAME rgsml_audition_region_tests COMMAND rgsml_audition_region_tests)
set_tests_properties(rgsml_audition_region_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "audition_region;playback;waveform_navigation"
)

qt_add_executable(rgsml_source_waveform_view_model_tests
    integration/app/test_source_waveform_view_model.cpp
    ${CMAKE_SOURCE_DIR}/app/src/playback_transport_view_model.cpp
    ${CMAKE_SOURCE_DIR}/app/src/playback_transport_view_model.hpp
    ${CMAKE_SOURCE_DIR}/app/src/source_waveform_view_model.cpp
    ${CMAKE_SOURCE_DIR}/app/src/source_waveform_view_model.hpp
)
target_include_directories(rgsml_source_waveform_view_model_tests
    PRIVATE
        ${CMAKE_SOURCE_DIR}/app/src
        ${CMAKE_SOURCE_DIR}/ui/src
)
target_link_libraries(rgsml_source_waveform_view_model_tests
    PRIVATE
        rgsml_audio
        rgsml_platform
        rgsml_ui
        Qt6::Core
        Qt6::Test
)
rgsml_apply_project_warnings(rgsml_source_waveform_view_model_tests)
add_test(
    NAME rgsml_source_waveform_view_model_tests
    COMMAND rgsml_source_waveform_view_model_tests
)
set_tests_properties(rgsml_source_waveform_view_model_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "waveform;source_resource;playback"
)

qt_add_executable(rgsml_playback_device_probe
    integration/platform/test_playback_device_probe.cpp
)
target_link_libraries(rgsml_playback_device_probe
    PRIVATE
        Qt6::Core
        Qt6::Multimedia
)
rgsml_apply_project_warnings(rgsml_playback_device_probe)
add_test(NAME rgsml_playback_device_probe COMMAND rgsml_playback_device_probe)
set_tests_properties(rgsml_playback_device_probe PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Multimedia>"
    LABELS "playback_device"
)

foreach(dsp_test IN ITEMS
    dynamic_eq_parameters
    dynamic_eq_c01_coefficients
    dynamic_eq_c01_engine
    dynamic_eq_imodule
    transient_shaper_imodule
    dynamic_eq_static_equivalence
    dynamic_eq_perf_measure
    module_descriptor
    module_registry
    processing_chain
    structural_integration)
    qt_add_executable("rgsml_dsp_${dsp_test}_tests"
        "${CMAKE_CURRENT_SOURCE_DIR}/unit/dsp/test_${dsp_test}.cpp"
    )
    target_include_directories("rgsml_dsp_${dsp_test}_tests"
        PRIVATE
            ${CMAKE_SOURCE_DIR}/dsp/src
    )
    target_link_libraries("rgsml_dsp_${dsp_test}_tests"
        PRIVATE
            rgsml_dsp
            Qt6::Test
    )
    rgsml_apply_project_warnings("rgsml_dsp_${dsp_test}_tests")
    add_test(
        NAME "rgsml_dsp_${dsp_test}_tests"
        COMMAND "rgsml_dsp_${dsp_test}_tests"
    )
    set(dsp_test_labels "dsp")
    if(dsp_test STREQUAL "module_registry")
        list(APPEND dsp_test_labels module_registry)
    elseif(dsp_test STREQUAL "processing_chain")
        list(APPEND dsp_test_labels processing_chain)
    elseif(dsp_test STREQUAL "structural_integration")
        list(APPEND dsp_test_labels module_registry processing_chain)
    endif()
    set_tests_properties("rgsml_dsp_${dsp_test}_tests" PROPERTIES
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
        LABELS "${dsp_test_labels}"
    )
endforeach()

# M17 Core-first focused test carrier. New M17 suites have their own
# named CTest entries; the pre-existing Windows and Linux focused workflows
# build rgsml_dsp_structural_integration_tests and execute ^rgsml_dsp_.
# Keep the workflow immutable and make new tests explicit build dependencies.
foreach(m17_test IN ITEMS parameters core checkpoint verification)
    qt_add_executable("rgsml_dsp_true_peak_limiter_${m17_test}_tests"
        "unit/dsp/test_true_peak_limiter_${m17_test}.cpp"
    )
    target_include_directories("rgsml_dsp_true_peak_limiter_${m17_test}_tests"
        PRIVATE
            ${CMAKE_SOURCE_DIR}/dsp/src
            ${CMAKE_SOURCE_DIR}/analysis/src
    )
    target_link_libraries("rgsml_dsp_true_peak_limiter_${m17_test}_tests"
        PRIVATE
            rgsml_dsp
            Qt6::Test
    )
    # M16 is referenced strictly from the TEST-ONLY verification executable,
    # not as a reverse dependency of the M17 production DSP library.
    if(m17_test STREQUAL "verification" OR m17_test STREQUAL "checkpoint")
        # M16/whole-resource binding stays test-only, never linked by DSP.
        target_link_libraries("rgsml_dsp_true_peak_limiter_${m17_test}_tests"
            PRIVATE rgsml_analysis)
    endif()
    if(m17_test STREQUAL "verification")
        # The optional stage-timing regression invokes the actual terminal
        # candidate renderer. Link ONLY its test executable to render;
        # never introduce production rgsml_dsp -> rgsml_render coupling.
        target_link_libraries("rgsml_dsp_true_peak_limiter_${m17_test}_tests"
            PRIVATE rgsml_render)
    endif()
    # Detector signed-grid tests share the protected M16 strict arithmetic
    # requirement; source-file-scoped flags, no global DSP semantic changes.
    if(MSVC)
        target_compile_options("rgsml_dsp_true_peak_limiter_${m17_test}_tests"
            PRIVATE /fp:strict)
    elseif(CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang|AppleClang)$")
        target_compile_options("rgsml_dsp_true_peak_limiter_${m17_test}_tests"
            PRIVATE -fno-fast-math -ffp-contract=off)
    else()
        message(FATAL_ERROR "M17 true peak tests require audited strict FP")
    endif()
    rgsml_apply_project_warnings("rgsml_dsp_true_peak_limiter_${m17_test}_tests")
    add_test(
        NAME "rgsml_dsp_true_peak_limiter_${m17_test}_tests"
        COMMAND "rgsml_dsp_true_peak_limiter_${m17_test}_tests"
    )
    set_tests_properties("rgsml_dsp_true_peak_limiter_${m17_test}_tests"
        PROPERTIES
            ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
            LABELS "dsp;m17;true_peak;core_first"
    )
    add_dependencies(rgsml_dsp_structural_integration_tests
        "rgsml_dsp_true_peak_limiter_${m17_test}_tests")
endforeach()

qt_add_executable(rgsml_stereo_ms_crossover_runtime_tests
    unit/dsp/test_stereo_ms_crossover_runtime.cpp
)
target_link_libraries(rgsml_stereo_ms_crossover_runtime_tests
    PRIVATE
        rgsml_dsp
        Qt6::Test
)
rgsml_apply_project_warnings(rgsml_stereo_ms_crossover_runtime_tests)
add_test(NAME rgsml_stereo_ms_crossover_runtime_tests
    COMMAND rgsml_stereo_ms_crossover_runtime_tests)
set_tests_properties(rgsml_stereo_ms_crossover_runtime_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "dsp;stereo_ms;lr12;lr24;recursive"
)

qt_add_executable(rgsml_stereo_ms_crossover_tests
    unit/dsp/test_stereo_ms_crossover.cpp
)
target_link_libraries(rgsml_stereo_ms_crossover_tests
    PRIVATE
        rgsml_dsp
        Qt6::Test
)
rgsml_apply_project_warnings(rgsml_stereo_ms_crossover_tests)
add_test(NAME rgsml_stereo_ms_crossover_tests
    COMMAND rgsml_stereo_ms_crossover_tests)
set_tests_properties(rgsml_stereo_ms_crossover_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "dsp;stereo_ms;lr12;lr24;coefficients"
)

qt_add_executable(rgsml_stereo_ms_width_response_tests
    unit/dsp/test_stereo_ms_width_response.cpp
)
target_link_libraries(rgsml_stereo_ms_width_response_tests
    PRIVATE rgsml_dsp rgsml_core Qt6::Test)
rgsml_apply_project_warnings(rgsml_stereo_ms_width_response_tests)
add_test(NAME rgsml_stereo_ms_width_response_tests
    COMMAND rgsml_stereo_ms_width_response_tests)
set_tests_properties(rgsml_stereo_ms_width_response_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "dsp;stereo_ms;observational_response"
)

qt_add_executable(rgsml_stereo_ms_width_tests
    unit/dsp/test_stereo_ms_width.cpp
)
target_link_libraries(rgsml_stereo_ms_width_tests
    PRIVATE
        rgsml_dsp
        Qt6::Test
)
rgsml_apply_project_warnings(rgsml_stereo_ms_width_tests)
add_test(NAME rgsml_stereo_ms_width_tests
    COMMAND rgsml_stereo_ms_width_tests)
set_tests_properties(rgsml_stereo_ms_width_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "dsp;stereo_ms;gate_g;width"
)

qt_add_executable(rgsml_stereo_ms_no_alloc_tests
    unit/dsp/test_stereo_ms_no_alloc.cpp
)
target_link_libraries(rgsml_stereo_ms_no_alloc_tests
    PRIVATE
        rgsml_dsp
        Qt6::Test
)
rgsml_apply_project_warnings(rgsml_stereo_ms_no_alloc_tests)
add_test(NAME rgsml_stereo_ms_no_alloc_tests
    COMMAND rgsml_stereo_ms_no_alloc_tests)
set_tests_properties(rgsml_stereo_ms_no_alloc_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "dsp;stereo_ms;gate_g;no_alloc"
)

qt_add_executable(rgsml_stereo_ms_gate_g_spatial_evidence_tests
    unit/dsp/test_stereo_ms_gate_g_spatial_evidence.cpp
)
target_link_libraries(rgsml_stereo_ms_gate_g_spatial_evidence_tests
    PRIVATE
        rgsml_dsp
        Qt6::Test
)
rgsml_apply_project_warnings(rgsml_stereo_ms_gate_g_spatial_evidence_tests)
add_test(NAME rgsml_stereo_ms_gate_g_spatial_evidence_tests
    COMMAND rgsml_stereo_ms_gate_g_spatial_evidence_tests)
set_tests_properties(rgsml_stereo_ms_gate_g_spatial_evidence_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "dsp;stereo_ms;gate_g;spatial_evidence"
)

qt_add_executable(rgsml_stereo_ms_independent_math_tests
    unit/dsp/test_stereo_ms_independent_math.cpp
)
target_link_libraries(rgsml_stereo_ms_independent_math_tests
    PRIVATE
        rgsml_dsp
        Qt6::Test
)
rgsml_apply_project_warnings(rgsml_stereo_ms_independent_math_tests)
add_test(NAME rgsml_stereo_ms_independent_math_tests
    COMMAND rgsml_stereo_ms_independent_math_tests)
set_tests_properties(rgsml_stereo_ms_independent_math_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "dsp;stereo_ms;independent_oracle;runtime"
)

qt_add_executable(rgsml_stereo_ms_long_resume_tests
    unit/dsp/test_stereo_ms_long_resume.cpp
)
target_link_libraries(rgsml_stereo_ms_long_resume_tests
    PRIVATE
        rgsml_dsp
        Qt6::Test
)
rgsml_apply_project_warnings(rgsml_stereo_ms_long_resume_tests)
add_test(NAME rgsml_stereo_ms_long_resume_tests
    COMMAND rgsml_stereo_ms_long_resume_tests)
set_tests_properties(rgsml_stereo_ms_long_resume_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "dsp;stereo_ms;independent_oracle;runtime"
)

qt_add_executable(rgsml_stereo_ms_checkpoint_tests
    unit/dsp/test_stereo_ms_checkpoint.cpp
)
target_link_libraries(rgsml_stereo_ms_checkpoint_tests
    PRIVATE
        rgsml_dsp
        Qt6::Test
)
rgsml_apply_project_warnings(rgsml_stereo_ms_checkpoint_tests)
add_test(NAME rgsml_stereo_ms_checkpoint_tests
    COMMAND rgsml_stereo_ms_checkpoint_tests)
set_tests_properties(rgsml_stereo_ms_checkpoint_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "dsp;stereo_ms;lr12;lr24;checkpoint"
)

qt_add_executable(rgsml_stereo_ms_module_streaming_tests
    unit/dsp/test_stereo_ms_module_streaming.cpp
)
target_link_libraries(rgsml_stereo_ms_module_streaming_tests
    PRIVATE
        rgsml_dsp
        Qt6::Test
)
rgsml_apply_project_warnings(rgsml_stereo_ms_module_streaming_tests)
add_test(NAME rgsml_stereo_ms_module_streaming_tests
    COMMAND rgsml_stereo_ms_module_streaming_tests)
set_tests_properties(rgsml_stereo_ms_module_streaming_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "dsp;stereo_ms;lr12;lr24;streaming;atomicity"
)

qt_add_executable(rgsml_stereo_ms_module_tests
    unit/dsp/test_stereo_ms_module.cpp
)
target_link_libraries(rgsml_stereo_ms_module_tests
    PRIVATE
        rgsml_dsp
        Qt6::Test
)
rgsml_apply_project_warnings(rgsml_stereo_ms_module_tests)
add_test(NAME rgsml_stereo_ms_module_tests
    COMMAND rgsml_stereo_ms_module_tests)
set_tests_properties(rgsml_stereo_ms_module_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "dsp;stereo_ms;runtime"
)

qt_add_executable(rgsml_stereo_ms_parameters_tests
    unit/dsp/test_stereo_ms_parameters.cpp
)
target_link_libraries(rgsml_stereo_ms_parameters_tests
    PRIVATE
        rgsml_dsp
        Qt6::Test
)
rgsml_apply_project_warnings(rgsml_stereo_ms_parameters_tests)
add_test(NAME rgsml_stereo_ms_parameters_tests
    COMMAND rgsml_stereo_ms_parameters_tests)
set_tests_properties(rgsml_stereo_ms_parameters_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "dsp;stereo_ms;parameters"
)

qt_add_executable(rgsml_dc_observation_tests
    unit/dsp/test_dc_observation.cpp
)
target_link_libraries(rgsml_dc_observation_tests PRIVATE rgsml_dsp Qt6::Test)
rgsml_apply_project_warnings(rgsml_dc_observation_tests)
add_test(NAME rgsml_dc_observation_tests COMMAND rgsml_dc_observation_tests)
set_tests_properties(rgsml_dc_observation_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "dsp;rp;dc"
)

qt_add_executable(rgsml_dc_correction_tests
    unit/dsp/test_dc_correction.cpp
)
target_link_libraries(rgsml_dc_correction_tests PRIVATE rgsml_dsp Qt6::Test)
rgsml_apply_project_warnings(rgsml_dc_correction_tests)
add_test(NAME rgsml_dc_correction_tests COMMAND rgsml_dc_correction_tests)
set_tests_properties(rgsml_dc_correction_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "dsp;rp;dc"
)

qt_add_executable(rgsml_gain_tests
    unit/dsp/test_gain.cpp
)
target_link_libraries(rgsml_gain_tests
    PRIVATE
        rgsml_dsp
        Qt6::Test
)
rgsml_apply_project_warnings(rgsml_gain_tests)
add_test(NAME rgsml_gain_tests COMMAND rgsml_gain_tests)
set_tests_properties(rgsml_gain_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "dsp;gain"
)

qt_add_executable(rgsml_compressor_tests
    unit/dsp/test_compressor.cpp
)
target_link_libraries(rgsml_compressor_tests
    PRIVATE
        rgsml_dsp
        rgsml_render
        Qt6::Test
)
rgsml_apply_project_warnings(rgsml_compressor_tests)
add_test(NAME rgsml_compressor_tests COMMAND rgsml_compressor_tests)
set_tests_properties(rgsml_compressor_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "dsp;compressor"
)

qt_add_executable(rgsml_compressor_gate_g_tests
    unit/dsp/test_compressor_gate_g.cpp
)
target_include_directories(rgsml_compressor_gate_g_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/oracles/compressor)
target_link_libraries(rgsml_compressor_gate_g_tests
    PRIVATE
        rgsml_dsp
        rgsml_render
        Qt6::Test
)
rgsml_apply_project_warnings(rgsml_compressor_gate_g_tests)
add_test(NAME rgsml_compressor_gate_g_tests COMMAND rgsml_compressor_gate_g_tests)
set_tests_properties(rgsml_compressor_gate_g_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "dsp;compressor;oracle;gate_g"
)

qt_add_executable(rgsml_compressor_no_alloc_tests
    unit/dsp/test_compressor_no_alloc.cpp
)
target_link_libraries(rgsml_compressor_no_alloc_tests
    PRIVATE
        rgsml_dsp
        rgsml_render
        Qt6::Test
)
rgsml_apply_project_warnings(rgsml_compressor_no_alloc_tests)
add_test(NAME rgsml_compressor_no_alloc_tests COMMAND rgsml_compressor_no_alloc_tests)
set_tests_properties(rgsml_compressor_no_alloc_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "dsp;compressor;no_alloc"
)

qt_add_executable(rgsml_parametric_eq_tests
    unit/dsp/test_parametric_eq.cpp
)
target_link_libraries(rgsml_parametric_eq_tests
    PRIVATE
        rgsml_dsp
        Qt6::Test
)
rgsml_apply_project_warnings(rgsml_parametric_eq_tests)
# AutoHeal private header-only references are instantiated in this TU.
# Qualify them under the same explicit strict FP policy on both OS.
# This changes test compilation only, not product kernel flags.
if(MSVC)
    target_compile_options(rgsml_parametric_eq_tests PRIVATE /fp:strict)
elseif(CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang|AppleClang)$")
    target_compile_options(rgsml_parametric_eq_tests PRIVATE -fno-fast-math -ffp-contract=off)
endif()
add_test(NAME rgsml_parametric_eq_tests COMMAND rgsml_parametric_eq_tests)
set_tests_properties(rgsml_parametric_eq_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "dsp;parametric_eq"
)

qt_add_executable(rgsml_parametric_eq_response_tests
    unit/dsp/test_parametric_eq_response.cpp
)
target_link_libraries(rgsml_parametric_eq_response_tests
    PRIVATE
        rgsml_dsp
        Qt6::Test
)
rgsml_apply_project_warnings(rgsml_parametric_eq_response_tests)
add_test(NAME rgsml_parametric_eq_response_tests COMMAND rgsml_parametric_eq_response_tests)
set_tests_properties(rgsml_parametric_eq_response_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "dsp;parametric_eq;response"
)

qt_add_executable(rgsml_module_parameter_codec_tests
    unit/dsp/test_module_parameter_codec.cpp
)
target_link_libraries(rgsml_module_parameter_codec_tests
    PRIVATE
        rgsml_dsp
        Qt6::Test
)
rgsml_apply_project_warnings(rgsml_module_parameter_codec_tests)
add_test(NAME rgsml_module_parameter_codec_tests COMMAND rgsml_module_parameter_codec_tests)
set_tests_properties(rgsml_module_parameter_codec_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "dsp;codec"
)

qt_add_executable(rgsml_mastering_chain_state_tests
    unit/app/test_mastering_chain_state.cpp
    ${CMAKE_SOURCE_DIR}/app/src/terminal_candidate_gate.cpp
    ${CMAKE_SOURCE_DIR}/app/src/terminal_candidate_gate.hpp
    ${CMAKE_SOURCE_DIR}/app/src/terminal_playback_frame_map.cpp
    ${CMAKE_SOURCE_DIR}/app/src/terminal_playback_frame_map.hpp
    ${CMAKE_SOURCE_DIR}/app/src/terminal_source_control_bridge.cpp
    ${CMAKE_SOURCE_DIR}/app/src/terminal_source_control_bridge.hpp
    ${CMAKE_SOURCE_DIR}/app/src/terminal_audio_session_gate.cpp
    ${CMAKE_SOURCE_DIR}/app/src/terminal_audio_session_gate.hpp
    ${CMAKE_SOURCE_DIR}/app/src/terminal_private_publication_coordinator.cpp
    ${CMAKE_SOURCE_DIR}/app/src/terminal_private_publication_coordinator.hpp
    ${CMAKE_SOURCE_DIR}/app/src/terminal_private_render_controller.cpp
    ${CMAKE_SOURCE_DIR}/app/src/terminal_private_render_controller.hpp
    ${CMAKE_SOURCE_DIR}/app/src/terminal_private_product_session.cpp
    ${CMAKE_SOURCE_DIR}/app/src/terminal_private_product_session.hpp
    ${CMAKE_SOURCE_DIR}/app/src/terminal_consumed_output_binding.cpp
    ${CMAKE_SOURCE_DIR}/app/src/terminal_consumed_output_binding.hpp
    ${CMAKE_SOURCE_DIR}/app/src/playback_transport_view_model.cpp
    ${CMAKE_SOURCE_DIR}/app/src/playback_transport_view_model.hpp
    ${CMAKE_SOURCE_DIR}/app/src/mastering_chain_state.cpp
    ${CMAKE_SOURCE_DIR}/app/src/mastering_chain_state.hpp
    ${CMAKE_SOURCE_DIR}/app/src/terminal_limiter_state.cpp
    ${CMAKE_SOURCE_DIR}/app/src/terminal_limiter_state.hpp
    ${CMAKE_SOURCE_DIR}/app/src/terminal_limiter_view_model.cpp
    ${CMAKE_SOURCE_DIR}/app/src/terminal_limiter_view_model.hpp
)
target_include_directories(rgsml_mastering_chain_state_tests
    PRIVATE
        ${CMAKE_SOURCE_DIR}/app/src
        ${CMAKE_SOURCE_DIR}/audio/src
        ${CMAKE_SOURCE_DIR}/platform/windows/include
)
target_link_libraries(rgsml_mastering_chain_state_tests
    PRIVATE
        rgsml_project
        rgsml_dsp
        rgsml_core
        rgsml_render
        Qt6::Test
)
rgsml_apply_project_warnings(rgsml_mastering_chain_state_tests)
add_test(NAME rgsml_mastering_chain_state_tests COMMAND rgsml_mastering_chain_state_tests)
set_tests_properties(rgsml_mastering_chain_state_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "app;mastering_chain"
)

# M18 isolated Product composition: reuse the EXACT M17 Qt implementation
# closure in the real ProjectSession test. No parallel duplicate source,
# synthetic M17 class, GUI export activation or additional CI run.
get_target_property(_m18_m17_closure rgsml_mastering_chain_state_tests SOURCES)
get_target_property(_m18_project_closure rgsml_project_session_tests SOURCES)
set(_m18_full_product_extras)
foreach(_m18_source IN LISTS _m18_m17_closure)
    if(_m18_source MATCHES "test_mastering_chain_state\\.cpp$")
        continue()
    endif()
    if(NOT _m18_source IN_LIST _m18_project_closure)
        list(APPEND _m18_full_product_extras "${_m18_source}")
    endif()
endforeach()
list(REMOVE_DUPLICATES _m18_full_product_extras)
target_sources(rgsml_project_session_tests
    PRIVATE ${_m18_full_product_extras}
    ${CMAKE_SOURCE_DIR}/app/src/m18_product_export_view_model.cpp
    ${CMAKE_SOURCE_DIR}/app/src/m18_product_export_view_model.hpp)
target_include_directories(rgsml_project_session_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/audio/src
    ${CMAKE_SOURCE_DIR}/platform/windows/include
    ${CMAKE_SOURCE_DIR}/platform/windows/src)
target_link_libraries(rgsml_project_session_tests PRIVATE
    rgsml_audio rgsml_dsp)
unset(_m18_source)
unset(_m18_m17_closure)
unset(_m18_project_closure)
unset(_m18_full_product_extras)

qt_add_executable(rgsml_eq_view_model_tests
    unit/app/test_eq_view_model.cpp
    ${CMAKE_SOURCE_DIR}/app/src/eq_view_model.cpp
    ${CMAKE_SOURCE_DIR}/app/src/eq_view_model.hpp
    ${CMAKE_SOURCE_DIR}/app/src/mastering_chain_state.cpp
    ${CMAKE_SOURCE_DIR}/app/src/mastering_chain_state.hpp
    ${CMAKE_SOURCE_DIR}/app/src/mastering_preview_controller.cpp
    ${CMAKE_SOURCE_DIR}/app/src/mastering_preview_controller.hpp
)
target_include_directories(rgsml_eq_view_model_tests
    PRIVATE
        ${CMAKE_SOURCE_DIR}/app/src
)
target_link_libraries(rgsml_eq_view_model_tests
    PRIVATE
        rgsml_project
        rgsml_render
        rgsml_dsp
        rgsml_audio
        rgsml_core
        Qt6::Core
        Qt6::Test
)
rgsml_apply_project_warnings(rgsml_eq_view_model_tests)
add_test(NAME rgsml_eq_view_model_tests COMMAND rgsml_eq_view_model_tests)
set_tests_properties(rgsml_eq_view_model_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "app;parametric_eq;view_model;render"
)

qt_add_executable(rgsml_gain_view_model_tests
    unit/app/test_gain_view_model.cpp
    ${CMAKE_SOURCE_DIR}/app/src/gain_view_model.cpp
    ${CMAKE_SOURCE_DIR}/app/src/gain_view_model.hpp
    ${CMAKE_SOURCE_DIR}/app/src/mastering_chain_state.cpp
    ${CMAKE_SOURCE_DIR}/app/src/mastering_chain_state.hpp
    ${CMAKE_SOURCE_DIR}/app/src/mastering_preview_controller.cpp
    ${CMAKE_SOURCE_DIR}/app/src/mastering_preview_controller.hpp
)
target_include_directories(rgsml_gain_view_model_tests
    PRIVATE
        ${CMAKE_SOURCE_DIR}/app/src
)
target_link_libraries(rgsml_gain_view_model_tests
    PRIVATE
        rgsml_project
        rgsml_render
        rgsml_dsp
        rgsml_audio
        rgsml_core
        Qt6::Core
        Qt6::Test
)
rgsml_apply_project_warnings(rgsml_gain_view_model_tests)
add_test(NAME rgsml_gain_view_model_tests COMMAND rgsml_gain_view_model_tests)
set_tests_properties(rgsml_gain_view_model_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "app;gain;view_model;render"
)

qt_add_executable(rgsml_mastering_preview_controller_tests
    unit/app/test_mastering_preview_controller.cpp
    ${CMAKE_SOURCE_DIR}/app/src/mastering_chain_state.cpp
    ${CMAKE_SOURCE_DIR}/app/src/mastering_chain_state.hpp
    ${CMAKE_SOURCE_DIR}/app/src/mastering_preview_controller.cpp
    ${CMAKE_SOURCE_DIR}/app/src/mastering_preview_controller.hpp
)
target_include_directories(rgsml_mastering_preview_controller_tests
    PRIVATE
        ${CMAKE_SOURCE_DIR}/app/src
)
target_link_libraries(rgsml_mastering_preview_controller_tests
    PRIVATE
        rgsml_project
        rgsml_render
        rgsml_dsp
        rgsml_audio
        rgsml_core
        Qt6::Core
        Qt6::Test
)
rgsml_apply_project_warnings(rgsml_mastering_preview_controller_tests)
add_test(NAME rgsml_mastering_preview_controller_tests COMMAND rgsml_mastering_preview_controller_tests)
set_tests_properties(rgsml_mastering_preview_controller_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "app;mastering_chain;render"
)

qt_add_executable(rgsml_stereo_ms_view_model_tests
    unit/app/test_stereo_ms_view_model.cpp
    ${CMAKE_SOURCE_DIR}/app/src/stereo_ms_view_model.cpp
    ${CMAKE_SOURCE_DIR}/app/src/stereo_ms_view_model.hpp
    ${CMAKE_SOURCE_DIR}/app/src/mastering_chain_state.cpp
    ${CMAKE_SOURCE_DIR}/app/src/mastering_chain_state.hpp
    ${CMAKE_SOURCE_DIR}/app/src/mastering_preview_controller.cpp
    ${CMAKE_SOURCE_DIR}/app/src/mastering_preview_controller.hpp
)
target_include_directories(rgsml_stereo_ms_view_model_tests
    PRIVATE
        ${CMAKE_SOURCE_DIR}/app/src
)
target_link_libraries(rgsml_stereo_ms_view_model_tests
    PRIVATE
        rgsml_project
        rgsml_render
        rgsml_dsp
        rgsml_audio
        rgsml_core
        Qt6::Core
        Qt6::Test
)
rgsml_apply_project_warnings(rgsml_stereo_ms_view_model_tests)
add_test(NAME rgsml_stereo_ms_view_model_tests COMMAND rgsml_stereo_ms_view_model_tests)
set_tests_properties(rgsml_stereo_ms_view_model_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "app;stereo_ms;editor_draft"
)

qt_add_executable(rgsml_stereo_ms_signature_tests
    unit/render/test_stereo_ms_execution_signature.cpp
)
target_link_libraries(rgsml_stereo_ms_signature_tests
    PRIVATE
        rgsml_render
        Qt6::Test
)
rgsml_apply_project_warnings(rgsml_stereo_ms_signature_tests)
add_test(NAME rgsml_stereo_ms_signature_tests
    COMMAND rgsml_stereo_ms_signature_tests)
set_tests_properties(rgsml_stereo_ms_signature_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "dsp;stereo_ms;render;semantic_signature"
)

qt_add_executable(rgsml_stereo_ms_audible_resolver_tests
    unit/render/test_audible_stereo_ms_telemetry_resolver.cpp
)
target_link_libraries(rgsml_stereo_ms_audible_resolver_tests
    PRIVATE
        rgsml_render
        Qt6::Test
)
rgsml_apply_project_warnings(rgsml_stereo_ms_audible_resolver_tests)
add_test(NAME rgsml_stereo_ms_audible_resolver_tests
    COMMAND rgsml_stereo_ms_audible_resolver_tests)
set_tests_properties(rgsml_stereo_ms_audible_resolver_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "dsp;stereo_ms;render;audible_telemetry"
)

# Strictly nonrelease M22 output-rate timeline preflight. It takes
# EXTERNALLY DECLARED verified-master frame counts and cannot publish
# a FIR, True Peak, dither or Phase-6 product status.
# Authentic frozen-Q0 source-conversion pre-terminal test; no RELEASE.
# Reads only two genuine repository FIR binaries, verifies real output PCM.
qt_add_executable(rgsml_m22_authentic_q0_candidate_tests
    unit/render/test_m22_authentic_q0_candidate.cpp
)
target_include_directories(rgsml_m22_authentic_q0_candidate_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/render/src/internal
)
target_compile_definitions(rgsml_m22_authentic_q0_candidate_tests PRIVATE
    RGSML_M22_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
)
target_link_libraries(rgsml_m22_authentic_q0_candidate_tests
    PRIVATE rgsml_audio Qt6::Test
)
rgsml_apply_project_warnings(rgsml_m22_authentic_q0_candidate_tests)
add_test(NAME rgsml_m22_authentic_q0_candidate_tests
    COMMAND rgsml_m22_authentic_q0_candidate_tests)
set_tests_properties(rgsml_m22_authentic_q0_candidate_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "render;m22;real_pcm;original_q0;non_fq"
)

# M22 nonrelease actual Product-DSP integration regression:
# authentic manual Gain RenderResult -> original Q0 Final SRC -> bound M17/M16.
# Exercise all 30 conversions and tamper/stale refusal on both OSes.
# M22 true Qt Product owner-epoch type contract, non-FQ/nonrelease.
# This compiles the existing M18 binding against the new chain witness.
qt_add_executable(rgsml_m22_product_chain_epoch_capture_tests
    unit/app/test_m22_product_chain_epoch_capture_contract.cpp
)
target_include_directories(rgsml_m22_product_chain_epoch_capture_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/app/src
    ${CMAKE_SOURCE_DIR}/platform/windows/include
    ${CMAKE_SOURCE_DIR}/platform/windows/src
)
# Linux compiles the typed native Product interface without building
# Windows-only transactional_audio_exporter.cpp (<Windows.h>).
# This test never calls the Windows platform implementation or export job.
target_link_libraries(rgsml_m22_product_chain_epoch_capture_tests PRIVATE
    rgsml_project rgsml_render
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::Test
)
rgsml_apply_project_warnings(rgsml_m22_product_chain_epoch_capture_tests)
add_test(NAME rgsml_m22_product_chain_epoch_capture_tests
    COMMAND rgsml_m22_product_chain_epoch_capture_tests)
set_tests_properties(rgsml_m22_product_chain_epoch_capture_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "app;m22;product_epoch;full_master;non_fq"
)

qt_add_executable(rgsml_m22_real_manual_q0_m17_chain_candidate_tests
    unit/render/test_m22_real_manual_q0_m17_chain_candidate.cpp
)
target_include_directories(rgsml_m22_real_manual_q0_m17_chain_candidate_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/render/src/internal
    ${CMAKE_SOURCE_DIR}/audio/src/internal
)
target_compile_definitions(rgsml_m22_real_manual_q0_m17_chain_candidate_tests PRIVATE
    RGSML_M22_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
)
target_link_libraries(rgsml_m22_real_manual_q0_m17_chain_candidate_tests
    PRIVATE rgsml_render Qt6::Test
)
rgsml_apply_project_warnings(rgsml_m22_real_manual_q0_m17_chain_candidate_tests)
add_test(NAME rgsml_m22_real_manual_q0_m17_chain_candidate_tests
    COMMAND rgsml_m22_real_manual_q0_m17_chain_candidate_tests)
set_tests_properties(rgsml_m22_real_manual_q0_m17_chain_candidate_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "render;m22;real_manual;original_q0;real_m17;non_fq"
)

qt_add_executable(rgsml_m22_checked_output_clock_candidate_tests
    unit/render/test_m22_checked_output_clock_candidate.cpp
)
target_include_directories(rgsml_m22_checked_output_clock_candidate_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/render/src/internal
)
target_link_libraries(rgsml_m22_checked_output_clock_candidate_tests
    PRIVATE rgsml_audio Qt6::Test
)
rgsml_apply_project_warnings(rgsml_m22_checked_output_clock_candidate_tests)
add_test(NAME rgsml_m22_checked_output_clock_candidate_tests
    COMMAND rgsml_m22_checked_output_clock_candidate_tests)
set_tests_properties(rgsml_m22_checked_output_clock_candidate_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "render;m22;clock;absolute_frames;non_fq"
)

qt_add_executable(rgsml_render_preview_tests
    unit/render/test_render_preview.cpp
)
target_link_libraries(rgsml_render_preview_tests
    PRIVATE
        rgsml_render
        Qt6::Test
)
rgsml_apply_project_warnings(rgsml_render_preview_tests)
add_test(NAME rgsml_render_preview_tests COMMAND rgsml_render_preview_tests)
set_tests_properties(rgsml_render_preview_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "dsp;gain;render"
)

qt_add_executable(rgsml_gain_golden_tests
    audio_golden/gain/test_gain_golden.cpp
)
target_link_libraries(rgsml_gain_golden_tests
    PRIVATE
        rgsml_dsp
        Qt6::Test
)
rgsml_apply_project_warnings(rgsml_gain_golden_tests)
add_test(NAME rgsml_gain_golden_tests COMMAND rgsml_gain_golden_tests)
set_tests_properties(rgsml_gain_golden_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "dsp;gain;audio_golden"
)

qt_add_executable(rgsml_parametric_eq_golden_tests
    audio_golden/parametric_eq/test_parametric_eq_golden.cpp
)
target_link_libraries(rgsml_parametric_eq_golden_tests
    PRIVATE
        rgsml_dsp
        Qt6::Test
)
rgsml_apply_project_warnings(rgsml_parametric_eq_golden_tests)
add_test(NAME rgsml_parametric_eq_golden_tests COMMAND rgsml_parametric_eq_golden_tests)
set_tests_properties(rgsml_parametric_eq_golden_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "dsp;parametric_eq;audio_golden"
)

qt_add_executable(rgsml_render_wav_tests
    integration/render/test_render_wav.cpp
)
target_link_libraries(rgsml_render_wav_tests
    PRIVATE
        rgsml_render
        Qt6::Test
)
rgsml_apply_project_warnings(rgsml_render_wav_tests)
add_test(NAME rgsml_render_wav_tests COMMAND rgsml_render_wav_tests)
set_tests_properties(rgsml_render_wav_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "audio;audio_golden;dsp;gain;render"
)

if(WIN32)
    qt_add_executable(rgsml_export_functional_gate
        manual/export/export_functional_gate.cpp
    )
    target_include_directories(rgsml_export_functional_gate
        PRIVATE
            ${CMAKE_SOURCE_DIR}/platform/windows/src
    )
    target_link_libraries(rgsml_export_functional_gate
        PRIVATE
            rgsml_render
            rgsml_platform
            Qt6::Core
    )
    set_target_properties(rgsml_export_functional_gate PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    )
    rgsml_apply_project_warnings(rgsml_export_functional_gate)

    qt_add_executable(rgsml_gain_listening_gate
        manual/gain_preview/gain_listening_gate.cpp
    )
    target_link_libraries(rgsml_gain_listening_gate
        PRIVATE
            rgsml_render
            rgsml_platform
            Qt6::Core
            Qt6::Multimedia
    )
    set_target_properties(rgsml_gain_listening_gate PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    )
    rgsml_apply_project_warnings(rgsml_gain_listening_gate)

    qt_add_executable(rgsml_compressor_listening_gate
        manual/compressor_preview/compressor_listening_gate.cpp
    )
    target_link_libraries(rgsml_compressor_listening_gate
        PRIVATE
            rgsml_render
            rgsml_platform
            Qt6::Core
            Qt6::Multimedia
    )
    set_target_properties(rgsml_compressor_listening_gate PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    )
    rgsml_apply_project_warnings(rgsml_compressor_listening_gate)
endif()

foreach(dependency_case
    core_dependency_graph_allowed
    core_public_headers_standalone
    core_forbidden_include_contract
    dependency_rule_negative_fixture
    dependency_rule_positive_fixture
    audio_dependency_graph_allowed
    audio_public_headers_standalone
    audio_forbidden_include_contract
    audio_dependency_rule_negative_fixture
    audio_dependency_rule_positive_fixture
    platform_dependency_graph_allowed
    platform_public_headers_standalone
    platform_forbidden_public_contract
    platform_dependency_rule_negative_fixture
    platform_dependency_rule_positive_fixture
    platform_multimedia_link_contract
    audio_multimedia_dependency_rule_negative_fixture)
    add_test(
        NAME "${dependency_case}"
        COMMAND
            "${CMAKE_COMMAND}"
            "-DCASE=${dependency_case}"
            "-DRGSML_SOURCE_DIR=${CMAKE_SOURCE_DIR}"
            "-DRGSML_TEST_BINARY_DIR=${CMAKE_CURRENT_BINARY_DIR}"
            "-DTEST_GENERATOR=${CMAKE_GENERATOR}"
            "-DTEST_PLATFORM=${CMAKE_GENERATOR_PLATFORM}"
            "-DTEST_CONFIG=$<CONFIG>"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/test_dependency_rules.cmake"
    )
    set_tests_properties("${dependency_case}" PROPERTIES
        RUN_SERIAL TRUE
        LABELS "dependency_contract"
    )
endforeach()

foreach(dependency_case
    render_dependency_graph_allowed
    render_public_headers_standalone
    render_forbidden_public_contract
    render_dependency_rule_negative_fixture
    render_dependency_rule_positive_fixture)
    add_test(
        NAME "${dependency_case}"
        COMMAND
            "${CMAKE_COMMAND}"
            "-DCASE=${dependency_case}"
            "-DRGSML_SOURCE_DIR=${CMAKE_SOURCE_DIR}"
            "-DRGSML_TEST_BINARY_DIR=${CMAKE_CURRENT_BINARY_DIR}"
            "-DTEST_GENERATOR=${CMAKE_GENERATOR}"
            "-DTEST_PLATFORM=${CMAKE_GENERATOR_PLATFORM}"
            "-DTEST_CONFIG=$<CONFIG>"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/dependency_rules_fixture/test_render_dependency_rules.cmake"
    )
    set_tests_properties("${dependency_case}" PROPERTIES
        RUN_SERIAL TRUE
        LABELS "dependency_contract;render"
    )
endforeach()

foreach(dependency_case
    dsp_dependency_graph_allowed
    dsp_public_headers_standalone
    dsp_forbidden_public_contract
    dsp_dependency_rule_negative_fixture
    dsp_dependency_rule_positive_fixture)
    add_test(
        NAME "${dependency_case}"
        COMMAND
            "${CMAKE_COMMAND}"
            "-DCASE=${dependency_case}"
            "-DRGSML_SOURCE_DIR=${CMAKE_SOURCE_DIR}"
            "-DRGSML_TEST_BINARY_DIR=${CMAKE_CURRENT_BINARY_DIR}"
            "-DTEST_GENERATOR=${CMAKE_GENERATOR}"
            "-DTEST_PLATFORM=${CMAKE_GENERATOR_PLATFORM}"
            "-DTEST_CONFIG=$<CONFIG>"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/dependency_rules_fixture/test_dsp_dependency_rules.cmake"
    )
    set_tests_properties("${dependency_case}" PROPERTIES
        RUN_SERIAL TRUE
        LABELS "dependency_contract"
    )
endforeach()

add_test(
    NAME toolchain_manifest_synthetic_contract
    COMMAND
        "${CMAKE_COMMAND}"
        "-DRGSML_SOURCE_DIR=${CMAKE_SOURCE_DIR}"
        "-DRGSML_TEST_BINARY_DIR=${CMAKE_CURRENT_BINARY_DIR}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/test_toolchain_manifest.cmake"
)

set(expected_manifest_architecture "${CMAKE_GENERATOR_PLATFORM}")
if(expected_manifest_architecture STREQUAL "Win32")
    set(expected_manifest_architecture "x86")
elseif(expected_manifest_architecture STREQUAL "ARM64")
    set(expected_manifest_architecture "arm64")
elseif(expected_manifest_architecture STREQUAL "")
    set(expected_manifest_architecture "${CMAKE_SYSTEM_PROCESSOR}")
endif()

set(expected_manifest_windows_sdk "${CMAKE_VS_WINDOWS_TARGET_PLATFORM_VERSION}")
if(expected_manifest_windows_sdk STREQUAL "")
    set(expected_manifest_windows_sdk "not-applicable")
endif()

set(expected_manifest_generator_platform "${CMAKE_GENERATOR_PLATFORM}")
if(expected_manifest_generator_platform STREQUAL "")
    set(expected_manifest_generator_platform "not-applicable")
endif()

set(expected_manifest_toolset "${CMAKE_VS_PLATFORM_TOOLSET}")
if(expected_manifest_toolset STREQUAL "")
    set(expected_manifest_toolset "not-applicable")
endif()

add_test(
    NAME toolchain_manifest_current_contract
    COMMAND
        "${CMAKE_COMMAND}"
        "-DMANIFEST=${RGSML_TOOLCHAIN_MANIFEST}"
        "-DEXPECTED_SYSTEM=${CMAKE_SYSTEM_NAME}"
        "-DEXPECTED_ARCHITECTURE=${expected_manifest_architecture}"
        "-DEXPECTED_SDK=${expected_manifest_windows_sdk}"
        "-DEXPECTED_CMAKE=${CMAKE_VERSION}"
        "-DEXPECTED_GENERATOR=${CMAKE_GENERATOR}"
        "-DEXPECTED_PLATFORM=${expected_manifest_generator_platform}"
        "-DEXPECTED_COMPILER_ID=${CMAKE_CXX_COMPILER_ID}"
        "-DEXPECTED_COMPILER_VERSION=${CMAKE_CXX_COMPILER_VERSION}"
        "-DEXPECTED_TOOLSET=${expected_manifest_toolset}"
        "-DEXPECTED_QT=${Qt6_VERSION}"
        "-DEXPECTED_GIT=${RGSML_DETECTED_GIT_VERSION}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/test_current_toolchain_manifest.cmake"
)

add_test(
    NAME warnings_policy_contract
    COMMAND
        "${CMAKE_COMMAND}"
        "-DRGSML_SOURCE_DIR=${CMAKE_SOURCE_DIR}"
        "-DRGSML_TEST_BINARY_DIR=${CMAKE_CURRENT_BINARY_DIR}"
        "-DTEST_GENERATOR=${CMAKE_GENERATOR}"
        "-DTEST_PLATFORM=${CMAKE_GENERATOR_PLATFORM}"
        "-DTEST_MSVC=${MSVC}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/test_warnings_policy.cmake"
)

add_test(
    NAME install_deploy_smoke
    COMMAND
        "${CMAKE_COMMAND}"
        "-DBINARY_DIR=${CMAKE_BINARY_DIR}"
        "-DBUILD_CONFIG=$<CONFIG>"
        "-DBUILD_MANIFEST=${RGSML_TOOLCHAIN_MANIFEST}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/run_install_deploy_smoke.cmake"
)
set_tests_properties(install_deploy_smoke PROPERTIES RUN_SERIAL TRUE)

qt_add_executable(rgsml_analysis_tests
    unit/analysis/rgsml_analysis_test.cpp
)
target_link_libraries(rgsml_analysis_tests
    PRIVATE
        rgsml_analysis
        Qt6::Test
)
rgsml_apply_project_warnings(rgsml_analysis_tests)
add_test(NAME rgsml_analysis_tests COMMAND rgsml_analysis_tests)
set_tests_properties(rgsml_analysis_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "analysis;unit"
)

qt_add_executable(rgsml_true_peak_itu4x_coefficients_tests
    unit/analysis/test_true_peak_itu4x_coefficients.cpp
)
target_include_directories(rgsml_true_peak_itu4x_coefficients_tests
    PRIVATE ${CMAKE_SOURCE_DIR}/analysis/src
)
target_link_libraries(rgsml_true_peak_itu4x_coefficients_tests
    PRIVATE rgsml_analysis Qt6::Test
)
rgsml_apply_project_warnings(rgsml_true_peak_itu4x_coefficients_tests)
add_test(NAME rgsml_true_peak_itu4x_coefficients_tests
    COMMAND rgsml_true_peak_itu4x_coefficients_tests)
set_tests_properties(rgsml_true_peak_itu4x_coefficients_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "analysis;true_peak;coefficients;unit"
)

qt_add_executable(rgsml_true_peak_itu4x_channel_stream_tests
    unit/analysis/test_true_peak_itu4x_channel_stream.cpp
)
target_include_directories(rgsml_true_peak_itu4x_channel_stream_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/analysis/src
)
target_link_libraries(rgsml_true_peak_itu4x_channel_stream_tests
    PRIVATE rgsml_analysis Qt6::Test
)
rgsml_apply_project_warnings(rgsml_true_peak_itu4x_channel_stream_tests)
add_test(NAME rgsml_true_peak_itu4x_channel_stream_tests COMMAND rgsml_true_peak_itu4x_channel_stream_tests)
set_tests_properties(rgsml_true_peak_itu4x_channel_stream_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "analysis;true_peak;stream;unit"
)

qt_add_executable(rgsml_true_peak_full_resource_tests
    unit/analysis/test_true_peak_full_resource.cpp
)
target_include_directories(rgsml_true_peak_full_resource_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/analysis/src
)
target_link_libraries(rgsml_true_peak_full_resource_tests PRIVATE
    rgsml_analysis Qt6::Test
)
rgsml_apply_project_warnings(rgsml_true_peak_full_resource_tests)
add_test(NAME rgsml_true_peak_full_resource_tests COMMAND rgsml_true_peak_full_resource_tests)
set_tests_properties(rgsml_true_peak_full_resource_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "analysis;true_peak;full_resource;unit"
)

# M16 B3: deliberately non-qualifying public full-resource result adapter.
qt_add_executable(rgsml_true_peak_static_binding_tests
    unit/app/test_true_peak_static_binding.cpp
    ${CMAKE_SOURCE_DIR}/app/src/true_peak_static_binding.cpp
    ${CMAKE_SOURCE_DIR}/app/src/true_peak_live_input_binding.cpp
    ${CMAKE_SOURCE_DIR}/app/src/true_peak_live_coordinator.cpp
    ${CMAKE_SOURCE_DIR}/app/src/true_peak_live_coordinator.hpp
    ${CMAKE_SOURCE_DIR}/app/src/true_peak_static_coordinator.cpp
    ${CMAKE_SOURCE_DIR}/app/src/true_peak_static_coordinator.hpp
)
target_include_directories(rgsml_true_peak_static_binding_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/app/src
    ${CMAKE_SOURCE_DIR}/tests/unit/render
    ${CMAKE_SOURCE_DIR}/platform/windows/include
    ${CMAKE_SOURCE_DIR}/analysis/src
)
target_link_libraries(rgsml_true_peak_static_binding_tests PRIVATE
    rgsml_analysis rgsml_render Qt6::Test
)
rgsml_apply_project_warnings(rgsml_true_peak_static_binding_tests)
add_test(NAME rgsml_true_peak_static_binding_tests
    COMMAND rgsml_true_peak_static_binding_tests)
set_tests_properties(rgsml_true_peak_static_binding_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "analysis;true_peak;app;static_binding;source_coverage;unit"
)

qt_add_executable(rgsml_true_peak_measurement_tests
    unit/analysis/test_true_peak_measurement.cpp
)
target_include_directories(rgsml_true_peak_measurement_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/analysis/src
)
target_link_libraries(rgsml_true_peak_measurement_tests PRIVATE
    rgsml_analysis Qt6::Test
)
rgsml_apply_project_warnings(rgsml_true_peak_measurement_tests)
add_test(NAME rgsml_true_peak_measurement_tests
    COMMAND rgsml_true_peak_measurement_tests)
set_tests_properties(rgsml_true_peak_measurement_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "analysis;true_peak;public_result;unqualified;unit"
)

# L1-M21 typed real M19/M20 producer port into Gold-minus-Current
# comparison, with no fabricated Phase-6 owner or canonical Gold alignment.
# L3 opt-in exact full-prefix canonical RenderPreview with Dynamic EQ.
# C01 is not silently added to the GUI/production DSP package.
qt_add_executable(rgsml_l3_dynamic_eq_canonical_render_tests
    unit/app/test_l3_dynamic_eq_canonical_render.cpp)
target_include_directories(rgsml_l3_dynamic_eq_canonical_render_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/app/src ${CMAKE_SOURCE_DIR}/analysis/src)
target_link_libraries(rgsml_l3_dynamic_eq_canonical_render_tests PRIVATE
    rgsml_render rgsml_analysis Qt6::Test)
rgsml_apply_project_warnings(rgsml_l3_dynamic_eq_canonical_render_tests)
add_test(NAME rgsml_l3_dynamic_eq_canonical_render_tests
    COMMAND rgsml_l3_dynamic_eq_canonical_render_tests)
set_tests_properties(rgsml_l3_dynamic_eq_canonical_render_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "l3;dynamic_eq;full_prefix;real_pcm;unit")

# L3-M03 frozen C00 Transient Shaper causal/transactional native oracle.
qt_add_executable(rgsml_dsp_transient_shaper_c00_tests
    unit/dsp/test_transient_shaper_c00_engine.cpp)
target_include_directories(rgsml_dsp_transient_shaper_c00_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/dsp/src)
target_link_libraries(rgsml_dsp_transient_shaper_c00_tests PRIVATE
    rgsml_dsp Qt6::Test)
rgsml_apply_project_warnings(rgsml_dsp_transient_shaper_c00_tests)
add_test(NAME rgsml_dsp_transient_shaper_c00_tests
    COMMAND rgsml_dsp_transient_shaper_c00_tests)
set_tests_properties(rgsml_dsp_transient_shaper_c00_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "l3;transient_shaper;math;state;rollback;nonrelease")

# L3-M03 opt-in Product RenderPreview and no-mutation offline trial.
qt_add_executable(rgsml_l3_transient_shaper_product_tests
    unit/app/test_l3_transient_shaper_product.cpp)
target_include_directories(rgsml_l3_transient_shaper_product_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/app/src ${CMAKE_SOURCE_DIR}/analysis/src)
target_link_libraries(rgsml_l3_transient_shaper_product_tests PRIVATE
    rgsml_render rgsml_analysis Qt6::Test)
rgsml_apply_project_warnings(rgsml_l3_transient_shaper_product_tests)
add_test(NAME rgsml_l3_transient_shaper_product_tests
    COMMAND rgsml_l3_transient_shaper_product_tests)
set_tests_properties(rgsml_l3_transient_shaper_product_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "l3;transient_shaper;full_prefix;typed;nonrelease")

# L3-M10 native frozen coordinate/tie-order budget policy (not
# the not-yet-complete 27-feature objective, topology or M13 verification).
# M05/M06 native read-only REAL M19/M16/M20 feature carrier; no
# invented Phase6 authoritativeness or complete 27-feature objective.
qt_add_executable(rgsml_l3_m05m06_real_analysis_port_tests
    unit/app/test_l3_m05m06_real_analysis_port.cpp)
target_include_directories(rgsml_l3_m05m06_real_analysis_port_tests
    PRIVATE ${CMAKE_SOURCE_DIR}/app/src ${CMAKE_SOURCE_DIR}/analysis/src)
target_link_libraries(rgsml_l3_m05m06_real_analysis_port_tests
    PRIVATE rgsml_analysis Qt6::Test)
rgsml_apply_project_warnings(rgsml_l3_m05m06_real_analysis_port_tests)
add_test(NAME rgsml_l3_m05m06_real_analysis_port_tests
    COMMAND rgsml_l3_m05m06_real_analysis_port_tests)
set_tests_properties(rgsml_l3_m05m06_real_analysis_port_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "l3;m05;m06;real_pcm;support;nonrelease")

# L3-M07 ACCEPTED_FROZEN static 27-slot rational registry and actual
# one-ModuleRegistry availability snapshot. M08/M10 fail-closed bridge.
# L3-M08 frozen numeric Global×Domain Amount and DesiredTarget law,
# source-independent, no QML or Project persistence.
qt_add_executable(rgsml_l3_m08_frozen_amount_tests
    unit/app/test_l3_m08_frozen_amount.cpp)
target_include_directories(rgsml_l3_m08_frozen_amount_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/app/src)
target_link_libraries(rgsml_l3_m08_frozen_amount_tests PRIVATE
    rgsml_dsp Qt6::Test)
rgsml_apply_project_warnings(rgsml_l3_m08_frozen_amount_tests)
add_test(NAME rgsml_l3_m08_frozen_amount_tests
    COMMAND rgsml_l3_m08_frozen_amount_tests)
set_tests_properties(rgsml_l3_m08_frozen_amount_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "l3;m08;amount;target;binary64;nonrelease")

qt_add_executable(rgsml_l3_m07_frozen_registry_tests
    unit/app/test_l3_m07_frozen_registry.cpp)
target_include_directories(rgsml_l3_m07_frozen_registry_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/app/src)
target_link_libraries(rgsml_l3_m07_frozen_registry_tests PRIVATE
    rgsml_dsp Qt6::Test)
rgsml_apply_project_warnings(rgsml_l3_m07_frozen_registry_tests)
add_test(NAME rgsml_l3_m07_frozen_registry_tests
    COMMAND rgsml_l3_m07_frozen_registry_tests)
set_tests_properties(rgsml_l3_m07_frozen_registry_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "l3;m07;frozen_registry;availability;m10;nonrelease")

qt_add_executable(rgsml_l3_m10_frozen_coordinate_refiner_tests
    unit/app/test_l3_m10_frozen_coordinate_refiner.cpp)
target_include_directories(rgsml_l3_m10_frozen_coordinate_refiner_tests
    PRIVATE ${CMAKE_SOURCE_DIR}/app/src)
target_link_libraries(rgsml_l3_m10_frozen_coordinate_refiner_tests
    PRIVATE Qt6::Test)
rgsml_apply_project_warnings(rgsml_l3_m10_frozen_coordinate_refiner_tests)
add_test(NAME rgsml_l3_m10_frozen_coordinate_refiner_tests
    COMMAND rgsml_l3_m10_frozen_coordinate_refiner_tests)
set_tests_properties(rgsml_l3_m10_frozen_coordinate_refiner_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "l3;m10;determinism;budget;tie;nonrelease")

qt_add_executable(rgsml_m21_real_product_metrics_port_tests
    unit/app/test_m21_real_product_metrics_port.cpp)
target_include_directories(rgsml_m21_real_product_metrics_port_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/app/src ${CMAKE_SOURCE_DIR}/analysis/src)
target_link_libraries(rgsml_m21_real_product_metrics_port_tests PRIVATE
    rgsml_analysis rgsml_render Qt6::Test)
rgsml_apply_project_warnings(rgsml_m21_real_product_metrics_port_tests)
add_test(NAME rgsml_m21_real_product_metrics_port_tests
    COMMAND rgsml_m21_real_product_metrics_port_tests)
set_tests_properties(rgsml_m21_real_product_metrics_port_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "app;analysis;m21;gold_delta;real_product_port;unit")

# L1-M19/M20/M21 preproduction read-only typed UI envelope.
# Never registered with Main.qml, no canonical Product authorization.
qt_add_executable(rgsml_m21_ui_readonly_projection_candidate_tests
    unit/app/test_m21_ui_readonly_projection_candidate.cpp)
target_include_directories(rgsml_m21_ui_readonly_projection_candidate_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/app/src ${CMAKE_SOURCE_DIR}/analysis/src)
target_link_libraries(rgsml_m21_ui_readonly_projection_candidate_tests PRIVATE
    rgsml_analysis Qt6::Test)
rgsml_apply_project_warnings(rgsml_m21_ui_readonly_projection_candidate_tests)
add_test(NAME rgsml_m21_ui_readonly_projection_candidate_tests
    COMMAND rgsml_m21_ui_readonly_projection_candidate_tests)
set_tests_properties(rgsml_m21_ui_readonly_projection_candidate_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "app;analysis;m21;ui_candidate;owner;non_fq")

# Preproduction convergence: genuine QtQuick visual objects receive
# M19/M20 typed PCM results through review-only M21 QVariant maps.
# Not registered with Main.qml and NOT canonical Product publication.
qt_add_executable(rgsml_m21_qml_typed_convergence_tests
    unit/app/test_m21_qml_typed_convergence.cpp)
target_include_directories(rgsml_m21_qml_typed_convergence_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/app/src ${CMAKE_SOURCE_DIR}/analysis/src)
target_compile_definitions(rgsml_m21_qml_typed_convergence_tests PRIVATE
    RGSML_CONVERGENCE_QML_SOURCE="${CMAKE_SOURCE_DIR}/ui/qml/M19M21AnalysisWorkbenchPreview.qml")
target_link_libraries(rgsml_m21_qml_typed_convergence_tests PRIVATE
    rgsml_analysis Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::Test)
rgsml_apply_project_warnings(rgsml_m21_qml_typed_convergence_tests)
add_test(NAME rgsml_m21_qml_typed_convergence_tests
    COMMAND rgsml_m21_qml_typed_convergence_tests)
set_tests_properties(rgsml_m21_qml_typed_convergence_tests PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software"
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "app;analysis;m19;m20;m21;qml_convergence;non_fq")

# The real ProductSession Windows integration test also links the
# native Q_OBJECT M21 status ViewModel, not a QML fixture or imitation.
target_sources(rgsml_project_session_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/app/src/m21_product_status_view_model.cpp
    ${CMAKE_SOURCE_DIR}/app/src/m21_product_status_view_model.hpp)

# L1-M20 read-only real AudioBuffer spectral/stereo analysis. Reuses
# canonical rgsml_analysis FFT/PSD; scope/authority tested without QML.
qt_add_executable(rgsml_tonal_stereo_analyzer_tests
    unit/analysis/test_tonal_stereo_analyzer.cpp)
target_link_libraries(rgsml_tonal_stereo_analyzer_tests PRIVATE
    rgsml_analysis Qt6::Test)
rgsml_apply_project_warnings(rgsml_tonal_stereo_analyzer_tests)
add_test(NAME rgsml_tonal_stereo_analyzer_tests
    COMMAND rgsml_tonal_stereo_analyzer_tests)
set_tests_properties(rgsml_tonal_stereo_analyzer_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "analysis;m20;tonal;stereo;scope;unit")

# L1-M19 public Product-facing numerical bridge. Whole owning resource
# invokes the existing M16 measurement, regional scopes fail closed on TP.
qt_add_executable(rgsml_basic_level_analyzer_tests
    unit/analysis/test_basic_level_analyzer.cpp)
target_link_libraries(rgsml_basic_level_analyzer_tests PRIVATE
    rgsml_analysis Qt6::Test)
rgsml_apply_project_warnings(rgsml_basic_level_analyzer_tests)
add_test(NAME rgsml_basic_level_analyzer_tests
    COMMAND rgsml_basic_level_analyzer_tests)
set_tests_properties(rgsml_basic_level_analyzer_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "analysis;m19;basic_level;real_m16;scope;unit")

# M21 independent long REFERENCE WAV streaming. Native real decoder, all
# six Fs, mono/stereo and whole-scope M19/M20 numerical equivalence.
# This is not the official Phase-6 Gate G or M16 qualification.
qt_add_executable(rgsml_streamed_reference_analyzer_tests
    unit/analysis/test_streamed_reference_analyzer.cpp)
target_link_libraries(rgsml_streamed_reference_analyzer_tests PRIVATE
    rgsml_analysis Qt6::Test)
rgsml_apply_project_warnings(rgsml_streamed_reference_analyzer_tests)
add_test(NAME rgsml_streamed_reference_analyzer_tests
    COMMAND rgsml_streamed_reference_analyzer_tests)
set_tests_properties(rgsml_streamed_reference_analyzer_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "analysis;m19;m20;m21;reference;streaming;real_wav;nonrelease")

qt_add_executable(rgsml_true_peak_gate_g_edge_tests
    unit/analysis/test_true_peak_gate_g_edges.cpp
)
target_include_directories(rgsml_true_peak_gate_g_edge_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/analysis/src
)
target_link_libraries(rgsml_true_peak_gate_g_edge_tests PRIVATE
    rgsml_analysis Qt6::Test
)
rgsml_apply_project_warnings(rgsml_true_peak_gate_g_edge_tests)
add_test(NAME rgsml_true_peak_gate_g_edge_tests COMMAND rgsml_true_peak_gate_g_edge_tests)
set_tests_properties(rgsml_true_peak_gate_g_edge_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "analysis;true_peak;gate_g;edge_prequalification"
)

qt_add_executable(rgsml_true_peak_chunk_invariance_tests
    unit/analysis/test_true_peak_chunk_invariance.cpp
)
target_include_directories(rgsml_true_peak_chunk_invariance_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/analysis/src
)
target_link_libraries(rgsml_true_peak_chunk_invariance_tests PRIVATE
    rgsml_analysis Qt6::Test
)
rgsml_apply_project_warnings(rgsml_true_peak_chunk_invariance_tests)
add_test(NAME rgsml_true_peak_chunk_invariance_tests COMMAND rgsml_true_peak_chunk_invariance_tests)
set_tests_properties(rgsml_true_peak_chunk_invariance_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "analysis;true_peak;chunk_invariance;unit"
)

# B2b is an INTERNAL C++ probe of the real M16 estimator, not official Gate G.
# The self-test is synthetic and can run in normal CI without EBU audio bytes.
add_executable(rgsml_true_peak_b2b_probe
    ../tools/qualification/true_peak/true_peak_cpp_probe.cpp
)
target_include_directories(rgsml_true_peak_b2b_probe PRIVATE
    ${CMAKE_SOURCE_DIR}/analysis/src
)
target_link_libraries(rgsml_true_peak_b2b_probe PRIVATE rgsml_analysis)
rgsml_apply_project_warnings(rgsml_true_peak_b2b_probe)
add_test(NAME rgsml_true_peak_b2b_probe_selftest
    COMMAND rgsml_true_peak_b2b_probe --selftest
)
set_tests_properties(rgsml_true_peak_b2b_probe_selftest PROPERTIES
    LABELS "analysis;true_peak;gate_g;synthetic_prequalification"
)

qt_add_executable(rgsml_live_spectrum_oracle_tests
    unit/analysis/live_spectrum_oracle_test.cpp
)
target_link_libraries(rgsml_live_spectrum_oracle_tests
    PRIVATE
        rgsml_analysis
        Qt6::Test
)
rgsml_apply_project_warnings(rgsml_live_spectrum_oracle_tests)
add_test(NAME rgsml_live_spectrum_oracle_tests COMMAND rgsml_live_spectrum_oracle_tests)
set_tests_properties(rgsml_live_spectrum_oracle_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "analysis;oracle"
)

qt_add_executable(rgsml_live_spectrum_stress_tests
    unit/analysis/live_spectrum_stress_test.cpp
)
target_link_libraries(rgsml_live_spectrum_stress_tests
    PRIVATE
        rgsml_analysis
        Qt6::Test
)
rgsml_apply_project_warnings(rgsml_live_spectrum_stress_tests)
add_test(NAME rgsml_live_spectrum_stress_tests COMMAND rgsml_live_spectrum_stress_tests)
set_tests_properties(rgsml_live_spectrum_stress_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "analysis;stress"
)

qt_add_executable(rgsml_dsp_module_adapter_tests
    unit/app/test_dsp_module_adapter.cpp
    ${CMAKE_SOURCE_DIR}/app/src/audition_source_selector.cpp
    ${CMAKE_SOURCE_DIR}/app/src/audition_source_selector.hpp
    ${CMAKE_SOURCE_DIR}/app/src/audition_region_view_model.cpp
    ${CMAKE_SOURCE_DIR}/app/src/audition_region_view_model.hpp
    ${CMAKE_SOURCE_DIR}/app/src/gold_selection_view_model.cpp
    ${CMAKE_SOURCE_DIR}/app/src/gold_selection_view_model.hpp
    ${CMAKE_SOURCE_DIR}/app/src/playback_transport_view_model.cpp
    ${CMAKE_SOURCE_DIR}/app/src/playback_transport_view_model.hpp
    ${CMAKE_SOURCE_DIR}/app/src/dsp_module_adapter.cpp
    ${CMAKE_SOURCE_DIR}/app/src/dsp_module_adapter.hpp
    ${CMAKE_SOURCE_DIR}/app/src/terminal_limiter_state.cpp
    ${CMAKE_SOURCE_DIR}/app/src/terminal_limiter_state.hpp
    ${CMAKE_SOURCE_DIR}/app/src/terminal_limiter_view_model.cpp
    ${CMAKE_SOURCE_DIR}/app/src/terminal_limiter_view_model.hpp
    ${CMAKE_SOURCE_DIR}/app/src/stereo_ms_view_model.cpp
    ${CMAKE_SOURCE_DIR}/app/src/stereo_ms_view_model.hpp
    ${CMAKE_SOURCE_DIR}/app/src/dsp_chain_adapter_model.cpp
    ${CMAKE_SOURCE_DIR}/app/src/dsp_chain_adapter_model.hpp
    ${CMAKE_SOURCE_DIR}/app/src/gain_view_model.cpp
    ${CMAKE_SOURCE_DIR}/app/src/gain_view_model.hpp
    ${CMAKE_SOURCE_DIR}/app/src/eq_view_model.cpp
    ${CMAKE_SOURCE_DIR}/app/src/eq_view_model.hpp
    ${CMAKE_SOURCE_DIR}/app/src/compressor_view_model.cpp
    ${CMAKE_SOURCE_DIR}/app/src/compressor_view_model.hpp
    ${CMAKE_SOURCE_DIR}/app/src/mastering_chain_state.cpp
    ${CMAKE_SOURCE_DIR}/app/src/mastering_chain_state.hpp
    ${CMAKE_SOURCE_DIR}/app/src/mastering_preview_controller.cpp
    ${CMAKE_SOURCE_DIR}/app/src/mastering_preview_controller.hpp
)

qt_add_executable(rgsml_compressor_view_model_tests
    unit/app/test_compressor_view_model.cpp
    ${CMAKE_SOURCE_DIR}/app/src/compressor_view_model.cpp
    ${CMAKE_SOURCE_DIR}/app/src/compressor_view_model.hpp
    ${CMAKE_SOURCE_DIR}/app/src/mastering_chain_state.cpp
    ${CMAKE_SOURCE_DIR}/app/src/mastering_chain_state.hpp
    ${CMAKE_SOURCE_DIR}/app/src/mastering_preview_controller.cpp
    ${CMAKE_SOURCE_DIR}/app/src/mastering_preview_controller.hpp
)
target_include_directories(rgsml_compressor_view_model_tests
    PRIVATE
        ${CMAKE_SOURCE_DIR}/app/src
)
target_link_libraries(rgsml_compressor_view_model_tests
    PRIVATE
        rgsml_project
        rgsml_render
        rgsml_dsp
        rgsml_audio
        rgsml_core
        Qt6::Core
        Qt6::Test
)
rgsml_apply_project_warnings(rgsml_compressor_view_model_tests)
add_test(NAME rgsml_compressor_view_model_tests COMMAND rgsml_compressor_view_model_tests)
set_tests_properties(rgsml_compressor_view_model_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "app;compressor;view_model;render"
)
target_include_directories(rgsml_dsp_module_adapter_tests
    PRIVATE
        ${CMAKE_SOURCE_DIR}/app/src
)
target_link_libraries(rgsml_dsp_module_adapter_tests
    PRIVATE
        rgsml_platform
        rgsml_project
        rgsml_render
        rgsml_dsp
        rgsml_audio
        rgsml_core
        Qt6::Core
        Qt6::Test
)
rgsml_apply_project_warnings(rgsml_dsp_module_adapter_tests)
add_test(NAME rgsml_dsp_module_adapter_tests COMMAND rgsml_dsp_module_adapter_tests)
set_tests_properties(rgsml_dsp_module_adapter_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "app;dsp_adapter;view_model"
)

# M16 C2: stdlib-only TEST-ONLY interval observation model.
# This test does not use the Windows audio callback or authoritative M16 FIR.
# The Focused CI regex selects the existing channel_stream_tests prefix.
find_package(Python3 COMPONENTS Interpreter REQUIRED)
add_test(
    NAME rgsml_true_peak_itu4x_channel_stream_tests_c2_coverage_contract
    COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/unit/analysis/test_m16_c2_interval_observer.py"
)
set_tests_properties(rgsml_true_peak_itu4x_channel_stream_tests_c2_coverage_contract PROPERTIES
    LABELS "analysis;true_peak;c2;test_only"
)

# The terminal limiter adapter connects to the Q_OBJECT ViewModel from
# the header. Qt AUTOMOC must compile that ViewModel in EVERY executable
# that compiles DspChainAdapterModel, including smoke and project tests.
# This configure-time contract prevents another Windows LNK2019/LNK2001
# on a future non-core consumer while leaving M16 DSP/FP untouched.
foreach(_rgsml_m17_consumer IN ITEMS
        rgsml_project_session_tests
        rgsml_source_metadata_panel_smoke
        rgsml_dsp_module_adapter_tests)
    get_target_property(_rgsml_m17_sources
        ${_rgsml_m17_consumer} SOURCES)
    foreach(_rgsml_m17_required IN ITEMS
            "${CMAKE_SOURCE_DIR}/app/src/terminal_limiter_state.cpp"
            "${CMAKE_SOURCE_DIR}/app/src/terminal_limiter_state.hpp"
            "${CMAKE_SOURCE_DIR}/app/src/terminal_limiter_view_model.cpp"
            "${CMAKE_SOURCE_DIR}/app/src/terminal_limiter_view_model.hpp")
        if(NOT _rgsml_m17_required IN_LIST _rgsml_m17_sources)
            message(FATAL_ERROR
                "${_rgsml_m17_consumer} missing M17 Qt/MOC dependency: "
                "${_rgsml_m17_required}")
        endif()
    endforeach()
endforeach()

# M18 PREPRODUCTION only: corrected Philox RNG and counter-addressed
# TPDF tests. This new standalone QtTest target links no M17, Windows
# DEVICE, WavWriter or final delivery pipeline. Gate G remains pending.
qt_add_executable(rgsml_m18_counter_dither_philox_tests
    unit/audio/test_m18_counter_dither_philox.cpp
)
target_include_directories(rgsml_m18_counter_dither_philox_tests
    PRIVATE ${CMAKE_SOURCE_DIR}/audio/src
)
target_link_libraries(rgsml_m18_counter_dither_philox_tests
    PRIVATE Qt6::Core Qt6::Test
)
rgsml_apply_project_warnings(rgsml_m18_counter_dither_philox_tests)
add_test(NAME rgsml_m18_counter_dither_philox_tests
    COMMAND rgsml_m18_counter_dither_philox_tests
)
set_tests_properties(rgsml_m18_counter_dither_philox_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "audio;m18;preproduction;dither;philox"
)

# M18 delivered decoded-WAV True Peak: same M16 frozen FIR, 11 EOS.
# New wrapper is explicitly SUPPORTED_UNQUALIFIED until Gate G/FQ.
qt_add_executable(rgsml_m18_delivered_true_peak_candidate_tests
    unit/analysis/test_m18_delivered_true_peak_candidate.cpp
)
target_include_directories(rgsml_m18_delivered_true_peak_candidate_tests
    PRIVATE ${CMAKE_SOURCE_DIR}/analysis/src
)
target_link_libraries(rgsml_m18_delivered_true_peak_candidate_tests
    PRIVATE rgsml_analysis rgsml_audio Qt6::Core Qt6::Test
)
rgsml_apply_project_warnings(rgsml_m18_delivered_true_peak_candidate_tests)
add_test(NAME rgsml_m18_delivered_true_peak_candidate_tests
    COMMAND rgsml_m18_delivered_true_peak_candidate_tests
)
set_tests_properties(rgsml_m18_delivered_true_peak_candidate_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "analysis;m18;decoded_delivery;true_peak;nonqualifying"
)

# M18 bounded real WAV readback: canonical WavWriter -> WavReader
# -> exact decoded POST-QUANT comparison; no platform publisher.
qt_add_executable(rgsml_m18_decoded_wav_candidate_tests
    unit/audio/test_m18_decoded_wav_candidate.cpp
)
target_include_directories(rgsml_m18_decoded_wav_candidate_tests
    PRIVATE ${CMAKE_SOURCE_DIR}/audio/src
)
target_link_libraries(rgsml_m18_decoded_wav_candidate_tests
    PRIVATE rgsml_audio Qt6::Core Qt6::Test
)
rgsml_apply_project_warnings(rgsml_m18_decoded_wav_candidate_tests)
add_test(NAME rgsml_m18_decoded_wav_candidate_tests
    COMMAND rgsml_m18_decoded_wav_candidate_tests
)
set_tests_properties(rgsml_m18_decoded_wav_candidate_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "audio;m18;real_wav_readback;decoded_delivery;preproduction"
)

# M18 true delivered-PCM oracle: compare decoded PCM against post-quant
# deterministic samples, not the former immutable binary64 master.
qt_add_executable(rgsml_m18_decoded_delivery_verifier_tests
    unit/audio/test_m18_decoded_delivery_verifier.cpp
)
target_include_directories(rgsml_m18_decoded_delivery_verifier_tests
    PRIVATE ${CMAKE_SOURCE_DIR}/audio/src
)
target_link_libraries(rgsml_m18_decoded_delivery_verifier_tests
    PRIVATE rgsml_audio Qt6::Core Qt6::Test
)
rgsml_apply_project_warnings(rgsml_m18_decoded_delivery_verifier_tests)
add_test(NAME rgsml_m18_decoded_delivery_verifier_tests
    COMMAND rgsml_m18_decoded_delivery_verifier_tests
)
set_tests_properties(rgsml_m18_decoded_delivery_verifier_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "audio;m18;decoded_delivery;pcm24;float32;preproduction"
)

# M18 canonical WavWriter opt-in: 6 rates x 2 layouts x 2 encodings,
# exact whole-byte oracle, partition invariance, seed, RF64 and failures.
# Existing WavWriter::open() and Windows export remain F64-only.
qt_add_executable(rgsml_m18_canonical_wav_writer_tests
    unit/audio/test_m18_canonical_wav_writer.cpp
)
target_include_directories(rgsml_m18_canonical_wav_writer_tests
    PRIVATE ${CMAKE_SOURCE_DIR}/audio/src
)
target_link_libraries(rgsml_m18_canonical_wav_writer_tests
    PRIVATE rgsml_audio Qt6::Core Qt6::Test
)
rgsml_apply_project_warnings(rgsml_m18_canonical_wav_writer_tests)
add_test(NAME rgsml_m18_canonical_wav_writer_tests
    COMMAND rgsml_m18_canonical_wav_writer_tests
)
set_tests_properties(rgsml_m18_canonical_wav_writer_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "audio;m18;canonical_writer;pcm24;float32;preproduction"
)

# M18 core ResourceWriter seam: short-write and failure regression,
# plus actual PCM24 WAV bytes through the canonical byte port.
# Windows' TransactionalAudioExporter still owns all publication policy.
qt_add_executable(rgsml_m18_core_resource_sink_tests
    unit/audio/test_m18_core_resource_byte_sink.cpp
)
target_include_directories(rgsml_m18_core_resource_sink_tests
    PRIVATE ${CMAKE_SOURCE_DIR}/audio/src
)
target_link_libraries(rgsml_m18_core_resource_sink_tests
    PRIVATE rgsml_core rgsml_audio Qt6::Core Qt6::Test
)
rgsml_apply_project_warnings(rgsml_m18_core_resource_sink_tests)
add_test(NAME rgsml_m18_core_resource_sink_tests
    COMMAND rgsml_m18_core_resource_sink_tests
)
set_tests_properties(rgsml_m18_core_resource_sink_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "audio;m18;streaming;resource_writer;preproduction"
)

# M18 exact binary64 Master-owner bridge: real AudioBuffer, no publisher.
qt_add_executable(rgsml_m18_master_owner_bridge_tests
    unit/audio/test_m18_owned_master_frame_provider.cpp
)
target_include_directories(rgsml_m18_master_owner_bridge_tests
    PRIVATE ${CMAKE_SOURCE_DIR}/audio/src
)
target_link_libraries(rgsml_m18_master_owner_bridge_tests
    PRIVATE rgsml_audio Qt6::Core Qt6::Test
)
rgsml_apply_project_warnings(rgsml_m18_master_owner_bridge_tests)
add_test(NAME rgsml_m18_master_owner_bridge_tests
    COMMAND rgsml_m18_master_owner_bridge_tests
)
set_tests_properties(rgsml_m18_master_owner_bridge_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "audio;m18;owner_bridge;preproduction"
)

# External playback FIR assets must be available to every existing native
# SRC/Windows/Qt test, not only the newly introduced negative tests.
# CTest injects this explicit build directory; no end-user environment setup.
get_property(_rgsml_fir_ctests DIRECTORY PROPERTY TESTS)
foreach(_rgsml_fir_ctest IN LISTS _rgsml_fir_ctests)
    set_property(TEST "${_rgsml_fir_ctest}" APPEND PROPERTY
        ENVIRONMENT_MODIFICATION
        "RGSML_PLAYBACK_FIR_ROOT=set:${RGSML_PLAYBACK_FIR_BUILD_ROOT}")
endforeach()

# L3-M09 P04 exact candidate/seed/dependency generation identity.
# This is pure nonrelease topology evidence, not REF_LINKED/persistence.
qt_add_executable(rgsml_l3_m09_exact_candidate_dedup_tests
    unit/app/test_l3_m09_exact_candidate_dedup.cpp)
target_include_directories(rgsml_l3_m09_exact_candidate_dedup_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/app/src)
target_link_libraries(rgsml_l3_m09_exact_candidate_dedup_tests PRIVATE
    Qt6::Test)
rgsml_apply_project_warnings(rgsml_l3_m09_exact_candidate_dedup_tests)
add_test(NAME rgsml_l3_m09_exact_candidate_dedup_tests
    COMMAND rgsml_l3_m09_exact_candidate_dedup_tests)
set_tests_properties(rgsml_l3_m09_exact_candidate_dedup_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "l3;m09;exact_identity;nonrelease")

# L3-M09 P01 frozen selected-grid Gaussian/contiguous-action seed helpers.
qt_add_executable(rgsml_l3_m09_frozen_gaussian_grid_tests
    unit/app/test_l3_m09_frozen_gaussian_grid.cpp)
target_include_directories(rgsml_l3_m09_frozen_gaussian_grid_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/app/src)
target_link_libraries(rgsml_l3_m09_frozen_gaussian_grid_tests PRIVATE
    Qt6::Test)
rgsml_apply_project_warnings(rgsml_l3_m09_frozen_gaussian_grid_tests)
add_test(NAME rgsml_l3_m09_frozen_gaussian_grid_tests
    COMMAND rgsml_l3_m09_frozen_gaussian_grid_tests)
set_tests_properties(rgsml_l3_m09_frozen_gaussian_grid_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "l3;m09;gaussian;nonrelease")

# L3-M09 P02 frozen Macro compressor reduction and native Type7 seed.
qt_add_executable(rgsml_l3_m09_p02_macro_reduction_tests
    unit/app/test_l3_m09_p02_macro_reduction.cpp)
target_include_directories(rgsml_l3_m09_p02_macro_reduction_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/app/src)
target_link_libraries(rgsml_l3_m09_p02_macro_reduction_tests PRIVATE
    Qt6::Test)
rgsml_apply_project_warnings(rgsml_l3_m09_p02_macro_reduction_tests)
add_test(NAME rgsml_l3_m09_p02_macro_reduction_tests
    COMMAND rgsml_l3_m09_p02_macro_reduction_tests)
set_tests_properties(rgsml_l3_m09_p02_macro_reduction_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "l3;m09;macro;nonrelease")

# L3-M09 P03 frozen Stereo/Mono-Bass structural modes and low seed.
qt_add_executable(rgsml_l3_m09_p03_stereo_low_seed_tests
    unit/app/test_l3_m09_p03_stereo_low_seed.cpp)
target_include_directories(rgsml_l3_m09_p03_stereo_low_seed_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/app/src)
target_link_libraries(rgsml_l3_m09_p03_stereo_low_seed_tests PRIVATE
    Qt6::Test)
rgsml_apply_project_warnings(rgsml_l3_m09_p03_stereo_low_seed_tests)
add_test(NAME rgsml_l3_m09_p03_stereo_low_seed_tests
    COMMAND rgsml_l3_m09_p03_stereo_low_seed_tests)
set_tests_properties(rgsml_l3_m09_p03_stereo_low_seed_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "l3;m09;stereo;nonrelease")

# L3-M09 P02 exact D07/D08/D09 micro-vector seed and ambiguity protection.
qt_add_executable(rgsml_l3_m09_p02_micro_seed_tests
    unit/app/test_l3_m09_p02_micro_seed.cpp)
target_include_directories(rgsml_l3_m09_p02_micro_seed_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/app/src)
target_link_libraries(rgsml_l3_m09_p02_micro_seed_tests PRIVATE Qt6::Test)
rgsml_apply_project_warnings(rgsml_l3_m09_p02_micro_seed_tests)
add_test(NAME rgsml_l3_m09_p02_micro_seed_tests
    COMMAND rgsml_l3_m09_p02_micro_seed_tests)
set_tests_properties(rgsml_l3_m09_p02_micro_seed_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "l3;m09;micro;nonrelease")

# L3-M09 P02 D10/D11/D12 cluster seed and exact native E[t,b] Type7.
qt_add_executable(rgsml_l3_m09_p02_spectral_seed_tests
    unit/app/test_l3_m09_p02_spectral_seed.cpp)
target_include_directories(rgsml_l3_m09_p02_spectral_seed_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/app/src)
target_link_libraries(rgsml_l3_m09_p02_spectral_seed_tests PRIVATE Qt6::Test)
rgsml_apply_project_warnings(rgsml_l3_m09_p02_spectral_seed_tests)
add_test(NAME rgsml_l3_m09_p02_spectral_seed_tests
    COMMAND rgsml_l3_m09_p02_spectral_seed_tests)
set_tests_properties(rgsml_l3_m09_p02_spectral_seed_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "l3;m09;spectral;nonrelease")

# L3-M09 P01 unweighted atom projection, real-response weighted fit and tie.
qt_add_executable(rgsml_l3_m09_p01_weighted_atom_fit_tests
    unit/app/test_l3_m09_p01_weighted_atom_fit.cpp)
target_include_directories(rgsml_l3_m09_p01_weighted_atom_fit_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/app/src)
target_link_libraries(rgsml_l3_m09_p01_weighted_atom_fit_tests PRIVATE Qt6::Test)
rgsml_apply_project_warnings(rgsml_l3_m09_p01_weighted_atom_fit_tests)
add_test(NAME rgsml_l3_m09_p01_weighted_atom_fit_tests
    COMMAND rgsml_l3_m09_p01_weighted_atom_fit_tests)
set_tests_properties(rgsml_l3_m09_p01_weighted_atom_fit_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "l3;m09;eq;nonrelease")

# L3-M09 frozen structural family alternatives, no M10 consumer truncation.
qt_add_executable(rgsml_l3_m09_abstract_family_tests
    unit/app/test_l3_m09_abstract_family_enumeration.cpp)
target_include_directories(rgsml_l3_m09_abstract_family_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/app/src)
target_link_libraries(rgsml_l3_m09_abstract_family_tests PRIVATE Qt6::Test)
rgsml_apply_project_warnings(rgsml_l3_m09_abstract_family_tests)
add_test(NAME rgsml_l3_m09_abstract_family_tests
    COMMAND rgsml_l3_m09_abstract_family_tests)
set_tests_properties(rgsml_l3_m09_abstract_family_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "l3;m09;family_enumeration;nonrelease")

# L3-M09 proxy ordered only when supplied authentic M10 cost operands.
qt_add_executable(rgsml_l3_m09_pre_render_proxy_tests
    unit/app/test_l3_m09_pre_render_proxy.cpp)
target_include_directories(rgsml_l3_m09_pre_render_proxy_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/app/src)
target_link_libraries(rgsml_l3_m09_pre_render_proxy_tests PRIVATE Qt6::Test)
rgsml_apply_project_warnings(rgsml_l3_m09_pre_render_proxy_tests)
add_test(NAME rgsml_l3_m09_pre_render_proxy_tests
    COMMAND rgsml_l3_m09_pre_render_proxy_tests)
set_tests_properties(rgsml_l3_m09_pre_render_proxy_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "l3;m09;proxy;nonrelease")

# L3-M10 P04: numeric domain top8 only with complete frozen proxy population.
qt_add_executable(rgsml_l3_m10_p04_numeric_domain_tests
    unit/app/test_l3_m10_p04_numeric_domain_consumer.cpp)
target_include_directories(rgsml_l3_m10_p04_numeric_domain_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/app/src)
target_link_libraries(rgsml_l3_m10_p04_numeric_domain_tests PRIVATE Qt6::Test)
rgsml_apply_project_warnings(rgsml_l3_m10_p04_numeric_domain_tests)
add_test(NAME rgsml_l3_m10_p04_numeric_domain_tests
    COMMAND rgsml_l3_m10_p04_numeric_domain_tests)
set_tests_properties(rgsml_l3_m10_p04_numeric_domain_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "l3;m10;topology_consumer;nonrelease")

# L3-M10 P04: full combined top32 numeric consumer, coordinate48 gate.
qt_add_executable(rgsml_l3_m10_p04_numeric_combined_tests
    unit/app/test_l3_m10_p04_numeric_combined_consumer.cpp)
target_include_directories(rgsml_l3_m10_p04_numeric_combined_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/app/src)
target_link_libraries(rgsml_l3_m10_p04_numeric_combined_tests PRIVATE Qt6::Test)
rgsml_apply_project_warnings(rgsml_l3_m10_p04_numeric_combined_tests)
add_test(NAME rgsml_l3_m10_p04_numeric_combined_tests
    COMMAND rgsml_l3_m10_p04_numeric_combined_tests)
set_tests_properties(rgsml_l3_m10_p04_numeric_combined_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "l3;m10;topology_consumer;nonrelease")

# L3 M07/M08 authoritative 27-slot current candidate to M10 measured J.
qt_add_executable(rgsml_l3_m10_authoritative_candidate_cost_tests
    unit/app/test_l3_m10_authoritative_candidate_cost.cpp)
target_include_directories(rgsml_l3_m10_authoritative_candidate_cost_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/app/src)
target_link_libraries(rgsml_l3_m10_authoritative_candidate_cost_tests PRIVATE
    rgsml_dsp Qt6::Test)
rgsml_apply_project_warnings(rgsml_l3_m10_authoritative_candidate_cost_tests)
add_test(NAME rgsml_l3_m10_authoritative_candidate_cost_tests
    COMMAND rgsml_l3_m10_authoritative_candidate_cost_tests)
set_tests_properties(rgsml_l3_m10_authoritative_candidate_cost_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "l3;m10;authoritative_features;nonrelease")

# L3-M11 P03 protected component exact transformed-coordinate hard veto.
qt_add_executable(rgsml_l3_m11_p03_protected_guard_tests
    unit/app/test_l3_m11_p03_protected_no_regression.cpp)
target_include_directories(rgsml_l3_m11_p03_protected_guard_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/app/src)
target_link_libraries(rgsml_l3_m11_p03_protected_guard_tests PRIVATE Qt6::Test)
rgsml_apply_project_warnings(rgsml_l3_m11_p03_protected_guard_tests)
add_test(NAME rgsml_l3_m11_p03_protected_guard_tests
    COMMAND rgsml_l3_m11_p03_protected_guard_tests)
set_tests_properties(rgsml_l3_m11_p03_protected_guard_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "l3;m11;protected;nonrelease")

# L3-M10 P04/P05 measured top2 seed trial selection, exact 800 attempts.
qt_add_executable(rgsml_l3_m10_measured_seed_shortlist_tests
    unit/app/test_l3_m10_measured_seed_shortlist.cpp)
target_include_directories(rgsml_l3_m10_measured_seed_shortlist_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/app/src)
target_link_libraries(rgsml_l3_m10_measured_seed_shortlist_tests PRIVATE Qt6::Test)
rgsml_apply_project_warnings(rgsml_l3_m10_measured_seed_shortlist_tests)
add_test(NAME rgsml_l3_m10_measured_seed_shortlist_tests
    COMMAND rgsml_l3_m10_measured_seed_shortlist_tests)
set_tests_properties(rgsml_l3_m10_measured_seed_shortlist_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "l3;m10;measured_shortlist;nonrelease")

# L3 M09 exact-carrier dedup -> M10 combined-top32 binding.
qt_add_executable(rgsml_l3_m10_exact_combined_binding_tests
    unit/app/test_l3_m10_p04_exact_combined_binding.cpp)
target_include_directories(rgsml_l3_m10_exact_combined_binding_tests
    PRIVATE ${CMAKE_SOURCE_DIR}/app/src)
target_link_libraries(rgsml_l3_m10_exact_combined_binding_tests
    PRIVATE Qt6::Test)
rgsml_apply_project_warnings(rgsml_l3_m10_exact_combined_binding_tests)
add_test(NAME rgsml_l3_m10_exact_combined_binding_tests
    COMMAND rgsml_l3_m10_exact_combined_binding_tests)
set_tests_properties(rgsml_l3_m10_exact_combined_binding_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "l3;m09;m10;exact_combined;nonrelease")

# L3 M10 measured seed top2 -> four frozen coordinate-descent sweeps.
qt_add_executable(rgsml_l3_m10_refinement_batch_tests
    unit/app/test_l3_m10_frozen_refinement_batch.cpp)
target_include_directories(rgsml_l3_m10_refinement_batch_tests
    PRIVATE ${CMAKE_SOURCE_DIR}/app/src)
target_link_libraries(rgsml_l3_m10_refinement_batch_tests PRIVATE rgsml_dsp Qt6::Test)
rgsml_apply_project_warnings(rgsml_l3_m10_refinement_batch_tests)
add_test(NAME rgsml_l3_m10_refinement_batch_tests
    COMMAND rgsml_l3_m10_refinement_batch_tests)
set_tests_properties(rgsml_l3_m10_refinement_batch_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "l3;m10;refinement;nonrelease")

# L3-M10 full authentic exact completed result reuse, cap800, collision poison.
qt_add_executable(rgsml_l3_m10_exact_cache_tests
    unit/app/test_l3_m10_exact_completed_result_cache.cpp)
target_include_directories(rgsml_l3_m10_exact_cache_tests
    PRIVATE ${CMAKE_SOURCE_DIR}/app/src)
target_link_libraries(rgsml_l3_m10_exact_cache_tests PRIVATE rgsml_dsp Qt6::Test)
rgsml_apply_project_warnings(rgsml_l3_m10_exact_cache_tests)
add_test(NAME rgsml_l3_m10_exact_cache_tests
    COMMAND rgsml_l3_m10_exact_cache_tests)
set_tests_properties(rgsml_l3_m10_exact_cache_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "l3;m10;exact_cache;nonrelease")

# L3 M10 real-attempt adapter: exact cache hits vs budgeted full render.
qt_add_executable(rgsml_l3_m10_cache_evaluator_tests
    unit/app/test_l3_m10_cache_aware_evaluator.cpp)
target_include_directories(rgsml_l3_m10_cache_evaluator_tests
    PRIVATE ${CMAKE_SOURCE_DIR}/app/src)
target_link_libraries(rgsml_l3_m10_cache_evaluator_tests PRIVATE rgsml_dsp Qt6::Test)
rgsml_apply_project_warnings(rgsml_l3_m10_cache_evaluator_tests)
add_test(NAME rgsml_l3_m10_cache_evaluator_tests
    COMMAND rgsml_l3_m10_cache_evaluator_tests)
set_tests_properties(rgsml_l3_m10_cache_evaluator_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "l3;m10;exact_cache;attempt_accounting;nonrelease")

# L3-M06 real D03/D04 400ms/Grid100 RMS and same-window crest PCM.
qt_add_executable(rgsml_l3_m06_native_rms_crest_tests
    unit/app/test_l3_m06_real_windowed_rms_crest.cpp)
target_include_directories(rgsml_l3_m06_native_rms_crest_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/app/src)
target_link_libraries(rgsml_l3_m06_native_rms_crest_tests
    PRIVATE rgsml_audio rgsml_analysis Qt6::Test)
rgsml_apply_project_warnings(rgsml_l3_m06_native_rms_crest_tests)
add_test(NAME rgsml_l3_m06_native_rms_crest_tests
    COMMAND rgsml_l3_m06_native_rms_crest_tests)
set_tests_properties(rgsml_l3_m06_native_rms_crest_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "l3;m06;native_rms;native_crest;nonrelease")

# L3 M06 D03/D04 authentic native PCM to frozen M07/M08 feature slots.
qt_add_executable(rgsml_l3_m06_d03d04_binding_tests
    unit/app/test_l3_m06_d03d04_to_m07_m08.cpp)
target_include_directories(rgsml_l3_m06_d03d04_binding_tests
    PRIVATE ${CMAKE_SOURCE_DIR}/app/src)
target_link_libraries(rgsml_l3_m06_d03d04_binding_tests
    PRIVATE rgsml_audio rgsml_analysis rgsml_dsp Qt6::Test)
rgsml_apply_project_warnings(rgsml_l3_m06_d03d04_binding_tests)
add_test(NAME rgsml_l3_m06_d03d04_binding_tests
    COMMAND rgsml_l3_m06_d03d04_binding_tests)
set_tests_properties(rgsml_l3_m06_d03d04_binding_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "l3;m06;m07;m08;native_pcm;nonrelease")

# L3 M06 D02 discrete EBU LRA from existing real M19 ungated ST native grid.
qt_add_executable(rgsml_l3_m06_lra_native_tests
    unit/app/test_l3_m06_real_lra_native.cpp)
target_include_directories(rgsml_l3_m06_lra_native_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/app/src)
target_link_libraries(rgsml_l3_m06_lra_native_tests
    PRIVATE rgsml_analysis rgsml_audio Qt6::Test)
rgsml_apply_project_warnings(rgsml_l3_m06_lra_native_tests)
add_test(NAME rgsml_l3_m06_lra_native_tests
    COMMAND rgsml_l3_m06_lra_native_tests)
set_tests_properties(rgsml_l3_m06_lra_native_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "l3;m06;lra;ebu_discrete;nonrelease")

# L3 M06 D02 real EBU LRA exact M07/M08 frozen scalar binding.
qt_add_executable(rgsml_l3_m06_d02_lra_binding_tests
    unit/app/test_l3_m06_d02_lra_binding.cpp)
target_include_directories(rgsml_l3_m06_d02_lra_binding_tests
    PRIVATE ${CMAKE_SOURCE_DIR}/app/src)
target_link_libraries(rgsml_l3_m06_d02_lra_binding_tests
    PRIVATE rgsml_audio rgsml_analysis rgsml_dsp Qt6::Test)
rgsml_apply_project_warnings(rgsml_l3_m06_d02_lra_binding_tests)
add_test(NAME rgsml_l3_m06_d02_lra_binding_tests
    COMMAND rgsml_l3_m06_d02_lra_binding_tests)
set_tests_properties(rgsml_l3_m06_d02_lra_binding_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "l3;m06;d02;lra;exact_binding;nonrelease")

# L3 M05/M06 authentic M19 feature reuse into five M07/M08 slots.
qt_add_executable(rgsml_l3_m19_macro_loudness_binding_tests
    unit/app/test_l3_m19_native_macro_loudness_bindings.cpp)
target_include_directories(rgsml_l3_m19_macro_loudness_binding_tests
    PRIVATE ${CMAKE_SOURCE_DIR}/app/src)
target_link_libraries(rgsml_l3_m19_macro_loudness_binding_tests
    PRIVATE rgsml_audio rgsml_analysis rgsml_dsp Qt6::Test)
rgsml_apply_project_warnings(rgsml_l3_m19_macro_loudness_binding_tests)
add_test(NAME rgsml_l3_m19_macro_loudness_binding_tests
    COMMAND rgsml_l3_m19_macro_loudness_binding_tests)
set_tests_properties(rgsml_l3_m19_macro_loudness_binding_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "l3;m05;m06;m07;m08;native_m19;nonrelease")

# L3 M06 real M20 native broadband width and local correlation -> M07.
qt_add_executable(rgsml_l3_m20_native_stereo_binding_tests
    unit/app/test_l3_m20_native_stereo_bindings.cpp)
target_include_directories(rgsml_l3_m20_native_stereo_binding_tests
    PRIVATE ${CMAKE_SOURCE_DIR}/app/src)
target_link_libraries(rgsml_l3_m20_native_stereo_binding_tests
    PRIVATE rgsml_audio rgsml_analysis rgsml_dsp Qt6::Test)
rgsml_apply_project_warnings(rgsml_l3_m20_native_stereo_binding_tests)
add_test(NAME rgsml_l3_m20_native_stereo_binding_tests
    COMMAND rgsml_l3_m20_native_stereo_binding_tests)
set_tests_properties(rgsml_l3_m20_native_stereo_binding_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "l3;m06;m07;m08;native_m20;nonrelease")

# L3 M05 real M20 PSD/OLS to original T02–T06 scalar bindings.
qt_add_executable(rgsml_l3_m20_tonal_scalar_binding_tests
    unit/app/test_l3_m20_tonal_scalar_bindings.cpp)
target_include_directories(rgsml_l3_m20_tonal_scalar_binding_tests
    PRIVATE ${CMAKE_SOURCE_DIR}/app/src)
target_link_libraries(rgsml_l3_m20_tonal_scalar_binding_tests
    PRIVATE rgsml_audio rgsml_analysis rgsml_dsp Qt6::Test)
rgsml_apply_project_warnings(rgsml_l3_m20_tonal_scalar_binding_tests)
add_test(NAME rgsml_l3_m20_tonal_scalar_binding_tests
    COMMAND rgsml_l3_m20_tonal_scalar_binding_tests)
set_tests_properties(rgsml_l3_m20_tonal_scalar_binding_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "l3;m05;m07;m08;native_m20;tonal;nonrelease")

# L3 M05 T01 exact primary M20 full configured normalized profile.
qt_add_executable(rgsml_l3_m20_t01_primary_binding_tests
    unit/app/test_l3_m20_t01_primary_binding.cpp)
target_include_directories(rgsml_l3_m20_t01_primary_binding_tests
    PRIVATE ${CMAKE_SOURCE_DIR}/app/src)
target_link_libraries(rgsml_l3_m20_t01_primary_binding_tests
    PRIVATE rgsml_audio rgsml_analysis rgsml_dsp Qt6::Test)
rgsml_apply_project_warnings(rgsml_l3_m20_t01_primary_binding_tests)
add_test(NAME rgsml_l3_m20_t01_primary_binding_tests
    COMMAND rgsml_l3_m20_t01_primary_binding_tests)
set_tests_properties(rgsml_l3_m20_t01_primary_binding_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "l3;m05;m07;m08;primary_t01;nonrelease")

# L3 M07 full twenty-seven-source population assembly, fail-closed.
qt_add_executable(rgsml_l3_m07_exact_27_assembler_tests
    unit/app/test_l3_m07_exact_27_feature_assembler.cpp)
target_include_directories(rgsml_l3_m07_exact_27_assembler_tests
    PRIVATE ${CMAKE_SOURCE_DIR}/app/src)
target_link_libraries(rgsml_l3_m07_exact_27_assembler_tests
    PRIVATE rgsml_dsp Qt6::Test)
rgsml_apply_project_warnings(rgsml_l3_m07_exact_27_assembler_tests)
add_test(NAME rgsml_l3_m07_exact_27_assembler_tests
    COMMAND rgsml_l3_m07_exact_27_assembler_tests)
set_tests_properties(rgsml_l3_m07_exact_27_assembler_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "l3;m07;exact_27_feature;nonrelease")

# L3 M07 real M05/M06 native fragment collection without missing fake slots.
qt_add_executable(rgsml_l3_m07_native_fragment_collector_tests
    unit/app/test_l3_m07_existing_native_fragment_collector.cpp)
target_include_directories(rgsml_l3_m07_native_fragment_collector_tests
    PRIVATE ${CMAKE_SOURCE_DIR}/app/src)
target_link_libraries(rgsml_l3_m07_native_fragment_collector_tests
    PRIVATE rgsml_audio rgsml_analysis rgsml_dsp Qt6::Test)
rgsml_apply_project_warnings(rgsml_l3_m07_native_fragment_collector_tests)
add_test(NAME rgsml_l3_m07_native_fragment_collector_tests
    COMMAND rgsml_l3_m07_native_fragment_collector_tests)
set_tests_properties(rgsml_l3_m07_native_fragment_collector_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "l3;m07;feature_sources;nonrelease")

# L3 M06 D01 real M19 native 3s distribution centered Type7 binding.
qt_add_executable(rgsml_l3_m06_d01_native_binding_tests
    unit/app/test_l3_m06_d01_native_binding.cpp)
target_include_directories(rgsml_l3_m06_d01_native_binding_tests
    PRIVATE ${CMAKE_SOURCE_DIR}/app/src)
target_link_libraries(rgsml_l3_m06_d01_native_binding_tests
    PRIVATE rgsml_audio rgsml_analysis rgsml_dsp Qt6::Test)
rgsml_apply_project_warnings(rgsml_l3_m06_d01_native_binding_tests)
add_test(NAME rgsml_l3_m06_d01_native_binding_tests
    COMMAND rgsml_l3_m06_d01_native_binding_tests)
set_tests_properties(rgsml_l3_m06_d01_native_binding_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "l3;m06;d01;m07;m08;nonrelease")

# L3 Product actual same PCM/M19/M20 M05/M06 native evidence bundle.
qt_add_executable(rgsml_l3_m05m06_real_source_bundle_tests
    unit/app/test_l3_m05m06_real_source_bundle.cpp)
target_include_directories(rgsml_l3_m05m06_real_source_bundle_tests
    PRIVATE ${CMAKE_SOURCE_DIR}/app/src)
target_link_libraries(rgsml_l3_m05m06_real_source_bundle_tests
    PRIVATE rgsml_audio rgsml_analysis rgsml_dsp Qt6::Test)
rgsml_apply_project_warnings(rgsml_l3_m05m06_real_source_bundle_tests)
add_test(NAME rgsml_l3_m05m06_real_source_bundle_tests
    COMMAND rgsml_l3_m05m06_real_source_bundle_tests)
set_tests_properties(rgsml_l3_m05m06_real_source_bundle_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "l3;m05;m06;real_product;nonrelease")

# L3 M06 D07-D09 authentic Phase6 P04 event descriptor aggregation.
qt_add_executable(rgsml_l3_m06_native_transient_tests
    unit/app/test_l3_m06_native_transient_descriptors.cpp)
target_include_directories(rgsml_l3_m06_native_transient_tests
    PRIVATE ${CMAKE_SOURCE_DIR}/app/src)
target_link_libraries(rgsml_l3_m06_native_transient_tests
    PRIVATE rgsml_audio rgsml_analysis Qt6::Test)
rgsml_apply_project_warnings(rgsml_l3_m06_native_transient_tests)
add_test(NAME rgsml_l3_m06_native_transient_tests
    COMMAND rgsml_l3_m06_native_transient_tests)
set_tests_properties(rgsml_l3_m06_native_transient_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "l3;m06;transient;native_descriptors;nonrelease")

# L3 M06 D07-D09 canonical Phase6 P04 -> original M07 3x3 binding.
qt_add_executable(rgsml_l3_m06_transient_binding_tests
    unit/app/test_l3_m06_d07_d09_native_binding.cpp)
target_include_directories(rgsml_l3_m06_transient_binding_tests
    PRIVATE ${CMAKE_SOURCE_DIR}/app/src)
target_link_libraries(rgsml_l3_m06_transient_binding_tests
    PRIVATE rgsml_audio rgsml_analysis rgsml_dsp Qt6::Test)
rgsml_apply_project_warnings(rgsml_l3_m06_transient_binding_tests)
add_test(NAME rgsml_l3_m06_transient_binding_tests
    COMMAND rgsml_l3_m06_transient_binding_tests)
set_tests_properties(rgsml_l3_m06_transient_binding_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "l3;m06;m07;transient_binding;nonrelease")

# L3-M06 D10-D12 exact native E[t,b] STFT spectral dynamics reducer.
qt_add_executable(rgsml_l3_m06_native_spectral_d10_d12_tests
    unit/app/test_l3_m06_native_spectral_d10_d12.cpp)
target_include_directories(rgsml_l3_m06_native_spectral_d10_d12_tests
    PRIVATE ${CMAKE_SOURCE_DIR}/app/src)
target_link_libraries(rgsml_l3_m06_native_spectral_d10_d12_tests
    PRIVATE rgsml_audio rgsml_analysis Qt6::Test)
rgsml_apply_project_warnings(rgsml_l3_m06_native_spectral_d10_d12_tests)
add_test(NAME rgsml_l3_m06_native_spectral_d10_d12_tests
    COMMAND rgsml_l3_m06_native_spectral_d10_d12_tests)
set_tests_properties(rgsml_l3_m06_native_spectral_d10_d12_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "l3;m06;spectral_dynamics;native_energy;nonrelease")

# L3 M06 canonical D10-D12 native per-frame spectral binding -> M07.
qt_add_executable(rgsml_l3_m06_d10_d12_native_binding_tests
    unit/app/test_l3_m06_d10_d12_native_binding.cpp)
target_include_directories(rgsml_l3_m06_d10_d12_native_binding_tests
    PRIVATE ${CMAKE_SOURCE_DIR}/app/src)
target_link_libraries(rgsml_l3_m06_d10_d12_native_binding_tests
    PRIVATE rgsml_audio rgsml_analysis rgsml_dsp Qt6::Test)
rgsml_apply_project_warnings(rgsml_l3_m06_d10_d12_native_binding_tests)
add_test(NAME rgsml_l3_m06_d10_d12_native_binding_tests
    COMMAND rgsml_l3_m06_d10_d12_native_binding_tests)
set_tests_properties(rgsml_l3_m06_d10_d12_native_binding_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "l3;m06;spectral_dynamics;binding;nonrelease")

# L3 native M20 one-pass FFT PSD selected-frame emission without L1 change.
qt_add_executable(rgsml_l3_m06_m20_native_frame_sink_tests
    unit/app/test_l3_m06_m20_native_frame_energy_sink.cpp)
target_include_directories(rgsml_l3_m06_m20_native_frame_sink_tests
    PRIVATE ${CMAKE_SOURCE_DIR}/app/src)
target_link_libraries(rgsml_l3_m06_m20_native_frame_sink_tests
    PRIVATE rgsml_audio rgsml_analysis Qt6::Test)
rgsml_apply_project_warnings(rgsml_l3_m06_m20_native_frame_sink_tests)
add_test(NAME rgsml_l3_m06_m20_native_frame_sink_tests
    COMMAND rgsml_l3_m06_m20_native_frame_sink_tests)
set_tests_properties(rgsml_l3_m06_m20_native_frame_sink_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "l3;m06;native_stft;single_fft;nonrelease")

# L3 M06 exact M20 coherent L/R/cross PSD opt-in; M20 numerical identity.
qt_add_executable(rgsml_l3_m06_m20_coherent_psd_tests
    unit/app/test_l3_m06_m20_coherent_stereo_psd_tap.cpp)
target_link_libraries(rgsml_l3_m06_m20_coherent_psd_tests
    PRIVATE rgsml_audio rgsml_analysis Qt6::Test)
rgsml_apply_project_warnings(rgsml_l3_m06_m20_coherent_psd_tests)
add_test(NAME rgsml_l3_m06_m20_coherent_psd_tests
    COMMAND rgsml_l3_m06_m20_coherent_psd_tests)
set_tests_properties(rgsml_l3_m06_m20_coherent_psd_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "l3;m06;m20;real_stereo;coherent_psd;nonrelease")

# L3 M06 actual native M20 S03-S06 coherent band and cumulative low-end.
qt_add_executable(rgsml_l3_m06_native_stereo_band_tests
    unit/app/test_l3_m06_native_coherent_stereo_band_sink.cpp)
target_include_directories(rgsml_l3_m06_native_stereo_band_tests
    PRIVATE ${CMAKE_SOURCE_DIR}/app/src)
target_link_libraries(rgsml_l3_m06_native_stereo_band_tests
    PRIVATE rgsml_audio rgsml_analysis Qt6::Test)
rgsml_apply_project_warnings(rgsml_l3_m06_native_stereo_band_tests)
add_test(NAME rgsml_l3_m06_native_stereo_band_tests
    COMMAND rgsml_l3_m06_native_stereo_band_tests)
set_tests_properties(rgsml_l3_m06_native_stereo_band_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "l3;m06;native_stereo;s03_s06;nonrelease")

# L3 M06 exact original Stereo S03-S06 native M07/M08 four bindings.
qt_add_executable(rgsml_l3_m06_s03_s06_binding_tests
    unit/app/test_l3_m06_s03_s06_native_binding.cpp)
target_include_directories(rgsml_l3_m06_s03_s06_binding_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/app/src)
target_link_libraries(rgsml_l3_m06_s03_s06_binding_tests
    PRIVATE rgsml_audio rgsml_analysis rgsml_dsp Qt6::Test)
rgsml_apply_project_warnings(rgsml_l3_m06_s03_s06_binding_tests)
add_test(NAME rgsml_l3_m06_s03_s06_binding_tests
    COMMAND rgsml_l3_m06_s03_s06_binding_tests)
set_tests_properties(rgsml_l3_m06_s03_s06_binding_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "l3;m06;m07;s03_s06;native_stereo;nonrelease")

# L3 actual Product gain trial: signed M20 FFT -> S03-S06 native observations.
qt_add_executable(rgsml_l3_product_native_stereo_candidate_tests
    unit/app/test_l3_product_native_stereo_candidate.cpp)
target_include_directories(rgsml_l3_product_native_stereo_candidate_tests
    PRIVATE ${CMAKE_SOURCE_DIR}/app/src)
target_link_libraries(rgsml_l3_product_native_stereo_candidate_tests
    PRIVATE rgsml_audio rgsml_analysis rgsml_dsp rgsml_render Qt6::Test)
rgsml_apply_project_warnings(rgsml_l3_product_native_stereo_candidate_tests)
add_test(NAME rgsml_l3_product_native_stereo_candidate_tests
    COMMAND rgsml_l3_product_native_stereo_candidate_tests)
set_tests_properties(rgsml_l3_product_native_stereo_candidate_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "l3;real_product;s03_s06;single_fft;nonrelease")

# L3 M11 independent native Stereo raw hard safety (S02/S05/S06).
qt_add_executable(rgsml_l3_m11_native_stereo_safety_tests
    unit/app/test_l3_m11_native_stereo_hard_safety.cpp)
target_include_directories(rgsml_l3_m11_native_stereo_safety_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/app/src)
target_link_libraries(rgsml_l3_m11_native_stereo_safety_tests
    PRIVATE rgsml_dsp Qt6::Test)
rgsml_apply_project_warnings(rgsml_l3_m11_native_stereo_safety_tests)
add_test(NAME rgsml_l3_m11_native_stereo_safety_tests
    COMMAND rgsml_l3_m11_native_stereo_safety_tests)
set_tests_properties(rgsml_l3_m11_native_stereo_safety_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "l3;m11;native_stereo;safety;nonrelease")

# L3 true M20/Native S05-S06 raw safety -> original M11 hard veto.
qt_add_executable(rgsml_l3_m11_native_stereo_bridge_tests
    unit/app/test_l3_m06_m20_stereo_to_m11_raw_safety.cpp)
target_include_directories(rgsml_l3_m11_native_stereo_bridge_tests
    PRIVATE ${CMAKE_SOURCE_DIR}/app/src)
target_link_libraries(rgsml_l3_m11_native_stereo_bridge_tests
    PRIVATE rgsml_audio rgsml_analysis rgsml_dsp Qt6::Test)
rgsml_apply_project_warnings(rgsml_l3_m11_native_stereo_bridge_tests)
add_test(NAME rgsml_l3_m11_native_stereo_bridge_tests
    COMMAND rgsml_l3_m11_native_stereo_bridge_tests)
set_tests_properties(rgsml_l3_m11_native_stereo_bridge_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "l3;m11;native_stereo;safety_bridge;nonrelease")

# L3 M06 Phase6 P04 real raw positive spectral flux native FFT.
qt_add_executable(rgsml_l3_m06_p04_native_flux_tests
    unit/app/test_l3_m06_p04_native_flux.cpp)
target_include_directories(rgsml_l3_m06_p04_native_flux_tests
    PRIVATE ${CMAKE_SOURCE_DIR}/app/src)
target_link_libraries(rgsml_l3_m06_p04_native_flux_tests
    PRIVATE rgsml_audio rgsml_analysis Qt6::Test)
rgsml_apply_project_warnings(rgsml_l3_m06_p04_native_flux_tests)
add_test(NAME rgsml_l3_m06_p04_native_flux_tests
    COMMAND rgsml_l3_m06_p04_native_flux_tests)
set_tests_properties(rgsml_l3_m06_p04_native_flux_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "l3;m06;p04;native_flux;nonrelease")

# L3 M06 Phase6 P04 exact robust-MAD and canonical local/NMS selection.
qt_add_executable(rgsml_l3_m06_p04_native_event_tests
    unit/app/test_l3_m06_p04_native_event_selection.cpp)
target_include_directories(rgsml_l3_m06_p04_native_event_tests
    PRIVATE ${CMAKE_SOURCE_DIR}/app/src)
target_link_libraries(rgsml_l3_m06_p04_native_event_tests
    PRIVATE rgsml_audio rgsml_analysis Qt6::Test)
rgsml_apply_project_warnings(rgsml_l3_m06_p04_native_event_tests)
add_test(NAME rgsml_l3_m06_p04_native_event_tests
    COMMAND rgsml_l3_m06_p04_native_event_tests)
set_tests_properties(rgsml_l3_m06_p04_native_event_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "l3;m06;p04;robust_mad;nms;nonrelease")

# L3 M06 actual P04 native selected events -> real D07/D08 PCM contexts.
qt_add_executable(rgsml_l3_m06_p04_native_descriptors_tests
    unit/app/test_l3_m06_p04_real_event_descriptors.cpp)
target_include_directories(rgsml_l3_m06_p04_native_descriptors_tests
    PRIVATE ${CMAKE_SOURCE_DIR}/app/src)
target_link_libraries(rgsml_l3_m06_p04_native_descriptors_tests
    PRIVATE rgsml_audio rgsml_analysis Qt6::Test)
rgsml_apply_project_warnings(rgsml_l3_m06_p04_native_descriptors_tests)
add_test(NAME rgsml_l3_m06_p04_native_descriptors_tests
    COMMAND rgsml_l3_m06_p04_native_descriptors_tests)
set_tests_properties(rgsml_l3_m06_p04_native_descriptors_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "l3;m06;p04;native_d07_d08;nonrelease")

# L3 M06 P04 real 1-ms causal attack rise D09 independent of TS knob.
qt_add_executable(rgsml_l3_m06_p04_native_attack_rise_tests
    unit/app/test_l3_m06_p04_native_attack_rise.cpp)
target_include_directories(rgsml_l3_m06_p04_native_attack_rise_tests
    PRIVATE ${CMAKE_SOURCE_DIR}/app/src)
target_link_libraries(rgsml_l3_m06_p04_native_attack_rise_tests
    PRIVATE rgsml_audio rgsml_analysis Qt6::Test)
rgsml_apply_project_warnings(rgsml_l3_m06_p04_native_attack_rise_tests)
add_test(NAME rgsml_l3_m06_p04_native_attack_rise_tests
    COMMAND rgsml_l3_m06_p04_native_attack_rise_tests)
set_tests_properties(rgsml_l3_m06_p04_native_attack_rise_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "l3;m06;p04;native_attack_rise;nonrelease")

# L3 M06 one actual P04 PCM source from raw detector to three M07 selectors.
qt_add_executable(rgsml_l3_m06_p04_real_product_observation_tests
    unit/app/test_l3_m06_p04_real_product_observation.cpp)
target_include_directories(rgsml_l3_m06_p04_real_product_observation_tests
    PRIVATE ${CMAKE_SOURCE_DIR}/app/src)
target_link_libraries(rgsml_l3_m06_p04_real_product_observation_tests
    PRIVATE rgsml_audio rgsml_analysis Qt6::Test)
rgsml_apply_project_warnings(rgsml_l3_m06_p04_real_product_observation_tests)
add_test(NAME rgsml_l3_m06_p04_real_product_observation_tests
    COMMAND rgsml_l3_m06_p04_real_product_observation_tests)
set_tests_properties(rgsml_l3_m06_p04_real_product_observation_tests
    PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "l3;m06;p04;real_product_observation;nonrelease")

# L3 M06 P04 real Product native transient sources -> M07 exact D07-D09.
qt_add_executable(rgsml_l3_m06_p04_product_to_m07_tests
    unit/app/test_l3_m06_p04_real_product_to_m07.cpp)
target_include_directories(rgsml_l3_m06_p04_product_to_m07_tests
    PRIVATE ${CMAKE_SOURCE_DIR}/app/src)
target_link_libraries(rgsml_l3_m06_p04_product_to_m07_tests
    PRIVATE rgsml_audio rgsml_analysis rgsml_dsp Qt6::Test)
rgsml_apply_project_warnings(rgsml_l3_m06_p04_product_to_m07_tests)
add_test(NAME rgsml_l3_m06_p04_product_to_m07_tests
    COMMAND rgsml_l3_m06_p04_product_to_m07_tests)
set_tests_properties(rgsml_l3_m06_p04_product_to_m07_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "l3;m06;p04;m07;native_product;nonrelease")

# L3 M12 native REF_LINKED module provenance, true Product factory and
# protected MANUAL/USER unchanged; staged only, not project publication.
qt_add_executable(rgsml_l3_m12_ref_linked_native_stage_tests
    unit/app/test_l3_m12_ref_linked_native_stage.cpp)
target_include_directories(rgsml_l3_m12_ref_linked_native_stage_tests
    PRIVATE ${CMAKE_SOURCE_DIR}/app/src)
target_link_libraries(rgsml_l3_m12_ref_linked_native_stage_tests
    PRIVATE rgsml_dsp Qt6::Test)
rgsml_apply_project_warnings(rgsml_l3_m12_ref_linked_native_stage_tests)
add_test(NAME rgsml_l3_m12_ref_linked_native_stage_tests
    COMMAND rgsml_l3_m12_ref_linked_native_stage_tests)
set_tests_properties(rgsml_l3_m12_ref_linked_native_stage_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "l3;m12;real_dsp;ref_linked;protected;nonrelease")

# L3 M12 exact native project carrier serialization; no Product commit.
qt_add_executable(rgsml_l3_m12_project_carrier_tests
    unit/app/test_l3_m12_ref_linked_project_carrier.cpp
    ${CMAKE_SOURCE_DIR}/app/src/mastering_chain_state.cpp
    ${CMAKE_SOURCE_DIR}/app/src/mastering_chain_state.hpp)
target_include_directories(rgsml_l3_m12_project_carrier_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/app/src
    ${CMAKE_SOURCE_DIR}/project/src/internal)
target_link_libraries(rgsml_l3_m12_project_carrier_tests
    PRIVATE rgsml_render rgsml_audio rgsml_dsp rgsml_project Qt6::Test)
rgsml_apply_project_warnings(rgsml_l3_m12_project_carrier_tests)
add_test(NAME rgsml_l3_m12_project_carrier_tests
    COMMAND rgsml_l3_m12_project_carrier_tests)
set_tests_properties(rgsml_l3_m12_project_carrier_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "l3;m12;native_project;ref_linked;nonrelease")

# L3 M13 fresh post-M12 native RenderPreview+M19/M20 only; not VERIFIED.
qt_add_executable(rgsml_l3_m13_fresh_native_probe_tests
    unit/app/test_l3_m13_fresh_native_verification_probe.cpp)
target_include_directories(rgsml_l3_m13_fresh_native_probe_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/app/src)
target_link_libraries(rgsml_l3_m13_fresh_native_probe_tests
    PRIVATE rgsml_project rgsml_render rgsml_analysis rgsml_audio rgsml_dsp Qt6::Test)
rgsml_apply_project_warnings(rgsml_l3_m13_fresh_native_probe_tests)
add_test(NAME rgsml_l3_m13_fresh_native_probe_tests
    COMMAND rgsml_l3_m13_fresh_native_probe_tests)
set_tests_properties(rgsml_l3_m13_fresh_native_probe_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "l3;m13;new_render;real_m19m20;nonrelease")

# L3 M12 original terminal TruePeak compositional hard veto.
qt_add_executable(rgsml_l3_m12_terminal_hard_preflight_tests
    unit/app/test_l3_m12_terminal_native_hard_preflight.cpp)
target_include_directories(rgsml_l3_m12_terminal_hard_preflight_tests
    PRIVATE ${CMAKE_SOURCE_DIR}/app/src)
target_link_libraries(rgsml_l3_m12_terminal_hard_preflight_tests
    PRIVATE rgsml_dsp Qt6::Test)
rgsml_apply_project_warnings(rgsml_l3_m12_terminal_hard_preflight_tests)
add_test(NAME rgsml_l3_m12_terminal_hard_preflight_tests
    COMMAND rgsml_l3_m12_terminal_hard_preflight_tests)
set_tests_properties(rgsml_l3_m12_terminal_hard_preflight_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "l3;m12;terminal_tp;nonrelease")

# L3 P2 explicit Product-owned Ceiling/Drive coordinate trial.
# Nonrelease: this tests authentic typed bindings and fail-closed epochs,
# not a completed M10 worker or Product M13 qualification.
qt_add_executable(rgsml_l3_p2_typed_trial_tests
    unit/app/test_l3_p2_typed_trial.cpp)
target_include_directories(rgsml_l3_p2_typed_trial_tests
    PRIVATE ${CMAKE_SOURCE_DIR}/app/src)
target_link_libraries(rgsml_l3_p2_typed_trial_tests
    PRIVATE rgsml_dsp Qt6::Test)
rgsml_apply_project_warnings(rgsml_l3_p2_typed_trial_tests)
add_test(NAME rgsml_l3_p2_typed_trial_tests
    COMMAND rgsml_l3_p2_typed_trial_tests)
set_tests_properties(rgsml_l3_p2_typed_trial_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "l3;m10;p2;typed_parameters;nonrelease")

# Portable Engine diagnostics and Gold decomposition contracts; nonrelease.
add_executable(rgsml_l3_engine_attempt_trace_tests
    unit/app/test_l3_engine_attempt_trace.cpp)
target_include_directories(rgsml_l3_engine_attempt_trace_tests
    PRIVATE
        ${CMAKE_SOURCE_DIR}/app/src
        ${CMAKE_SOURCE_DIR}/analysis/include
        ${CMAKE_SOURCE_DIR}/audio/include
        ${CMAKE_SOURCE_DIR}/dsp/include)
target_link_libraries(rgsml_l3_engine_attempt_trace_tests PRIVATE rgsml_core)
rgsml_apply_project_warnings(rgsml_l3_engine_attempt_trace_tests)
add_test(NAME rgsml_l3_engine_attempt_trace_tests
    COMMAND rgsml_l3_engine_attempt_trace_tests)
set_tests_properties(rgsml_l3_engine_attempt_trace_tests PROPERTIES
    LABELS "l3;engine;diagnostics;nonrelease")

# L3 M10 P2 one real Product 3-segment render and native M05/M06 observation.
qt_add_executable(rgsml_l3_m10_p2_real_native_product_tests
    unit/app/test_l3_m10_p2_real_native_product_job.cpp
    ${CMAKE_SOURCE_DIR}/app/src/mastering_chain_state.cpp
    ${CMAKE_SOURCE_DIR}/app/src/mastering_chain_state.hpp)
target_include_directories(rgsml_l3_m10_p2_real_native_product_tests
    PRIVATE
        ${CMAKE_SOURCE_DIR}/app/src
        ${CMAKE_SOURCE_DIR}/analysis/src
        ${CMAKE_SOURCE_DIR}/platform/windows/src
        # M18 Product owner interfaces reference public Win-platform
        # declarations even on Linux; only their implementation is Win32.
        # Expose headers WITHOUT linking the Windows-only platform target.
        ${CMAKE_SOURCE_DIR}/platform/windows/include)
target_link_libraries(rgsml_l3_m10_p2_real_native_product_tests
    PRIVATE rgsml_project rgsml_audio rgsml_analysis
            rgsml_dsp rgsml_render Qt6::Test)
# The Qt owner admission header references the Windows resource reader
# interface, but this native compile gate does NOT execute that reader.
# Never pull the Windows-only rgsml_platform library into a Linux test:
# transactional_audio_exporter.cpp requires <Windows.h>.
if(WIN32)
    target_link_libraries(rgsml_l3_m10_p2_real_native_product_tests
        PRIVATE rgsml_platform)
endif()
# CI #103: template-heavy native regression TU exceeds standard COFF
# section count (MSVC C1128). Test target only, no DSP/FP option change.
if(MSVC)
    target_compile_options(rgsml_l3_m10_p2_real_native_product_tests PRIVATE /bigobj)
    # Native qualification intentionally retains several complete evidence
    # graphs in one regression. Match the project-session test stack reserve;
    # leave production executables and every assertion unchanged.
    target_link_options(rgsml_l3_m10_p2_real_native_product_tests PRIVATE /STACK:8388608)
endif()
rgsml_apply_project_warnings(rgsml_l3_m10_p2_real_native_product_tests)
add_test(NAME rgsml_l3_m10_p2_real_native_product_tests
    COMMAND rgsml_l3_m10_p2_real_native_product_tests
    -o "${CMAKE_CURRENT_BINARY_DIR}/native-product-qtest.txt,txt")
set_tests_properties(rgsml_l3_m10_p2_real_native_product_tests PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    LABELS "l3;m10;p2;real_product;native_analysis;nonrelease")

# Opt-in NON-FQ research only; never included in the Product qualification gate.
option(RGSML_BUILD_AUTOHEAL_EXTERNAL_EXPERIMENTS "Build external M02/M03 experiments" OFF)
if(RGSML_BUILD_AUTOHEAL_EXTERNAL_EXPERIMENTS)
    add_executable(rgsml_autoheal_m02_experimental experimental/autoheal_m02/test_autoheal_m02.cpp)
    target_include_directories(rgsml_autoheal_m02_experimental PRIVATE ${CMAKE_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/experimental/autoheal_m02)
    target_link_libraries(rgsml_autoheal_m02_experimental PRIVATE rgsml_dsp rgsml_analysis rgsml_audio rgsml_core)
    if(MSVC)
        target_compile_options(rgsml_autoheal_m02_experimental PRIVATE /fp:strict /bigobj)
    else()
        target_compile_options(rgsml_autoheal_m02_experimental PRIVATE -fno-fast-math -ffp-contract=off)
    endif()
    add_test(NAME rgsml_autoheal_m02_experimental
        COMMAND rgsml_autoheal_m02_experimental "${CMAKE_CURRENT_BINARY_DIR}")
    set_tests_properties(rgsml_autoheal_m02_experimental PROPERTIES LABELS "experimental;autoheal;m02;non_fq;nonrelease")
    add_executable(rgsml_autoheal_m02_fixture_bounds experimental/autoheal_m02/test_autoheal_m02_fixture_bounds.cpp)
    target_include_directories(rgsml_autoheal_m02_fixture_bounds PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/experimental/autoheal_m02)
    set_target_properties(rgsml_autoheal_m02_fixture_bounds PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
    if(MSVC)
        target_compile_options(rgsml_autoheal_m02_fixture_bounds PRIVATE /W4 /fp:strict)
    else()
        target_compile_options(rgsml_autoheal_m02_fixture_bounds PRIVATE -fno-fast-math -ffp-contract=off)
    endif()
    add_test(NAME rgsml_autoheal_m02_fixture_bounds COMMAND rgsml_autoheal_m02_fixture_bounds)
    set_tests_properties(rgsml_autoheal_m02_fixture_bounds PROPERTIES LABELS "experimental;autoheal;m02;regression;non_fq;nonrelease")
    add_subdirectory(experimental/autoheal_m03)
    add_subdirectory(experimental/autoheal_m04)
    add_subdirectory(experimental/autoheal_m05)
    if(NOT TARGET rgsml_autoheal_m05_e2e)
        message(FATAL_ERROR "Mandatory M05 experiment target absent")
    endif()
endif()
