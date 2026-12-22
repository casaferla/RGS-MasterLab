# Avoid relying on fragile quoted -D compiler flags for binary identity.
# The installable EXE must contain the actual configured FQ/PR/SHA stamp.
file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/generated")
configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/src/rgsml_build_provenance.hpp.in"
    "${CMAKE_CURRENT_BINARY_DIR}/generated/rgsml_build_provenance.hpp"
    @ONLY
)
qt_add_executable(rgsml_app
    src/audition_source_selector.cpp
    src/audition_source_selector.hpp
    src/rp_dc_analysis_view_model.hpp
    src/rp_dehum_h1_readout_view_model.hpp
    src/rp_offline_scan_view_model.hpp
    src/rp_math_insight_diagnostic_view_model.hpp
    src/overtone_diagnostic_view_model.hpp
    src/internal/rp_private_review_product_port.hpp
    src/internal/rp_private_review_gui_binding.hpp
    src/internal/rp_private_review_gui_binding.cpp
    src/internal/rp_private_offline_gui_binding.hpp
    src/internal/rp_private_offline_gui_binding.cpp
    src/compressor_view_model.cpp
    src/compressor_view_model.hpp
    src/dsp_module_adapter.cpp
    src/dsp_module_adapter.hpp
    src/dsp_chain_adapter_model.cpp
    src/dsp_chain_adapter_model.hpp
    src/dsp_preset_controller.cpp
    src/dsp_preset_controller.hpp
    src/eq_view_model.cpp
    src/eq_view_model.hpp
    src/gain_view_model.cpp
    src/gain_view_model.hpp
    src/stereo_ms_view_model.cpp
    src/stereo_ms_view_model.hpp
    src/terminal_candidate_gate.cpp
    src/terminal_candidate_gate.hpp
    src/terminal_playback_frame_map.cpp
    src/terminal_playback_frame_map.hpp
    src/terminal_source_control_bridge.cpp
    src/terminal_source_control_bridge.hpp
    src/terminal_audio_session_gate.cpp
    src/terminal_audio_session_gate.hpp
    src/terminal_private_publication_coordinator.cpp
    src/terminal_private_publication_coordinator.hpp
    src/terminal_private_render_controller.cpp
    src/terminal_private_render_controller.hpp
    src/terminal_private_product_session.cpp
    src/m18_private_export_authority.cpp
    src/m18_product_export_view_model.cpp
    src/m18_product_export_view_model.hpp
    src/automatch_view_model.cpp
    src/automatch_view_model.hpp
    src/m21_product_status_view_model.cpp
    src/m21_product_status_view_model.hpp
    src/terminal_private_product_session.hpp
    src/terminal_monitor_view_model.cpp
    src/terminal_monitor_view_model.hpp
    src/terminal_product_activation_coordinator.cpp
    src/terminal_product_activation_coordinator.hpp
    src/terminal_consumed_output_binding.cpp
    src/terminal_consumed_output_binding.hpp
    src/terminal_private_gr_view_model.cpp
    src/terminal_private_gr_view_model.hpp
    src/terminal_post_limiter_true_peak_coordinator.cpp
    src/terminal_post_limiter_true_peak_coordinator.hpp
    src/terminal_limiter_state.cpp
    src/terminal_limiter_state.hpp
    src/terminal_limiter_view_model.cpp
    src/terminal_limiter_view_model.hpp
    src/master_output_rate_state.cpp
    src/master_output_rate_state.hpp
    src/mastering_preview_controller.cpp
    src/mastering_preview_controller.hpp
    src/audition_region_view_model.cpp
    src/audition_region_view_model.hpp
    src/gold_selection_view_model.cpp
    src/gold_selection_view_model.hpp
    src/live_spectrum_view_model.cpp
    src/live_spectrum_view_model.hpp
    src/mastering_chain_state.cpp
    src/mastering_chain_state.hpp
    src/main.cpp
    src/project_session_view_model.cpp
    src/project_session_view_model.hpp
    src/playback_transport_view_model.cpp
    src/playback_transport_view_model.hpp
    src/prepare_memory_advice_view_model.cpp
    src/prepare_memory_advice_view_model.hpp
    src/source_selection_view_model.cpp
    src/source_selection_view_model.hpp
    src/source_waveform_view_model.cpp
    src/source_waveform_view_model.hpp
    src/true_peak_static_binding.cpp
    src/true_peak_static_binding.hpp
    src/true_peak_static_coordinator.cpp
    src/true_peak_static_coordinator.hpp
    src/true_peak_live_input_binding.cpp
    src/true_peak_live_input_binding.hpp
    src/true_peak_live_coordinator.cpp
    src/true_peak_live_coordinator.hpp
    src/windows_window_chrome_helper.cpp
    src/windows_window_chrome_helper.hpp
)

# Developer-only engine choice. No setting, hot swap or project migration.
set(RGSML_PRODUCT_AUTOMATCH_ENGINE "V2" CACHE STRING "AutoMatch Product engine: V1 or V2")
set_property(CACHE RGSML_PRODUCT_AUTOMATCH_ENGINE PROPERTY STRINGS V1 V2)
if(RGSML_PRODUCT_AUTOMATCH_ENGINE STREQUAL "V2")
    target_compile_definitions(rgsml_app PRIVATE RGSML_PRODUCT_AUTOMATCH_V2=1)
elseif(NOT RGSML_PRODUCT_AUTOMATCH_ENGINE STREQUAL "V1")
    message(FATAL_ERROR "Unsupported RGSML_PRODUCT_AUTOMATCH_ENGINE")
endif()

set_target_properties(rgsml_app PROPERTIES
    OUTPUT_NAME RGSMasterLab
    WIN32_EXECUTABLE TRUE
)

# Approved RGS–ML C branding only: embed the application Explorer/taskbar
# icon in the Windows PE executable without replacing other metadata.
if(WIN32)
    target_sources(rgsml_app PRIVATE resources/rgsml_app_icon.rc)
endif()

# Same native Windows artwork for Qt application/window chrome.
qt_add_resources(rgsml_app "rgsml_window_icon" PREFIX "/rgsml"
    FILES resources/RGS_MasterLab_optimized.ico
)

target_include_directories(rgsml_app PRIVATE
    # Private Qt review TU lives under src/internal; its existing M18
    # headers use app-root quoted includes, like the ProjectSession target.
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    # M12's post-publication audit uses the ONE canonical Project writer.
    # No duplicate JSON serializer or second reference-match carrier.
    ${CMAKE_SOURCE_DIR}/project/src/internal
    ${CMAKE_SOURCE_DIR}/audio/src
    # M18 Product's private worker bridge consumes the same Windows
    # internal epoch ticket header as its already qualified QtTest target.
    ${CMAKE_SOURCE_DIR}/platform/windows/src
    ${CMAKE_SOURCE_DIR}/analysis/src
    ${CMAKE_CURRENT_BINARY_DIR}/generated
)

target_link_libraries(rgsml_app
    PRIVATE
        rgsml_core
        rgsml_project
        rgsml_audio
        rgsml_analysis
        rgsml_dsp
        rgsml_platform
        rgsml_render
        rgsml_ui
        rgsml_uiplugin
        Qt6::Core
        Qt6::Gui
        Qt6::Qml
        Qt6::Quick
)

# CI339: the template-heavy AutoMatch TU exceeds ordinary COFF section
# limits under Ninja/MSVC. Use the same extended object format as the
# existing native integration targets. No floating-point or DSP changes.
if(MSVC)
    target_compile_options(rgsml_app PRIVATE /bigobj)
endif()
rgsml_apply_project_warnings(rgsml_app)

# Developer-run and FQ binaries must receive the same verified external
# FIR asset pack as the deployable executable. No coefficient is in the PE.
add_custom_command(TARGET rgsml_app POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E make_directory
        "$<TARGET_FILE_DIR:rgsml_app>/resources/fir"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        ${RGSML_FIR_INSTALL_FILES}
        "$<TARGET_FILE_DIR:rgsml_app>/resources/fir"
    VERBATIM
)
