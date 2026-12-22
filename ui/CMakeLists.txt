qt_add_qml_module(rgsml_ui
    STATIC
    URI Rgsml.Ui
    VERSION 1.0
    OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/Rgsml/Ui"
    QML_FILES
        qml/AnalysisStatusEditor.qml
        qml/AuditionSourceSelector.qml
        qml/AutoHealEditor.qml
        qml/MathInsightTape.qml
        qml/AutoHealEventRibbon.qml
        qml/AutoHealReviewTrash.qml
        qml/AutoHealBulkReviewConfirmation.qml
        qml/AutoHealAuditionSelector.qml
        qml/AutoHealPrivateReview.qml
        qml/AutoHealPrivateOfflineRoster.qml
        qml/AutoHealPrivateReviewHost.qml
        qml/AutoHealOverviewHighlight.qml
        qml/AutoHealDiagram.qml
        qml/AutoHealDc02Scene.qml
        qml/AutoHealIndicator.qml
        qml/CompressorEditor.qml
        qml/DspChainSelector.qml
        qml/DspPresetHeaderActions.qml
        qml/DspEditorHost.qml
        qml/DspFloatingModuleWindow.qml
        qml/DspWorkspace.qml
        qml/InputGainEditor.qml
        qml/Main.qml
        qml/MasterMonitorPopup.qml
        qml/MonitorEditor.qml
        qml/ParametricEqEditor.qml
        qml/DynamicEqEditor.qml
        qml/DynamicEqActivityCompanion.qml
        qml/DynamicEqActivityHistoryGraph.qml
        qml/TransientActivityScope.qml
        qml/DynamicEqGraph.qml
        qml/DynamicEqDynamicsCompanion.qml
        qml/DynamicEqDynamicsStrip.qml
        qml/LinkedDynamicEqViewModel.qml
        qml/TransientShaperEditor.qml
        qml/ParametricEqEditorWindow.qml
        qml/ParametricEqGraph.qml
        qml/SegmentedTimeEditor.qml
        qml/StereoMsEditor.qml
        qml/StreamingTruePeakLimiterEditor.qml
        qml/StereoMsResponseGraph.qml
        qml/SignalPalette.qml
        qml/StudioButton.qml
        qml/StudioEditorPopup.qml
        qml/StudioProductDialog.qml
        qml/StudioEditorPopupClose.qml
        qml/StudioIcon.qml
        qml/StudioIconButton.qml
        qml/StudioRemoveButton.qml
        qml/StudioMatchKnob.qml
        qml/StudioNumericField.qml
        qml/StudioReadOnlyMeasurement.qml
        qml/AnalysisApprovedContent.qml
        qml/AnalysisModuleIcon.qml
        qml/StudioNumericSliderPair.qml
        qml/StudioParameterSlider.qml
        qml/StudioTooltipDwell.qml
        qml/StudioSegmentButton.qml
        qml/StudioWorkspaceButton.qml
        qml/StudioBrandLockup.qml
        qml/StudioToggle.qml
        qml/TruePeakMeterEditor.qml
        qml/TruePeakLimiterEditor.qml
        qml/TruePeakGrHistoryGraph.qml
        qml/TruePeakReadoutCard.qml
        qml/TruePeakSharedRail.qml
        qml/TruePeakStaticLane.qml
        qml/TruePeakStatusCard.qml
        qml/TransportButton.qml
    RESOURCES
        resources/autoheal/v1.5/DC-01.svg
        resources/autoheal/v1.5/DC-03.svg
        resources/autoheal/v1.5/DC-03-compact.svg
        resources/autoheal/v1.5/DH-01.svg
        resources/app_icon_canonical.jpg
        resources/RGS_ML_C_header_64.png
        resources/RGS_MasterLab_40x40.png
        resources/RGS_MasterLab_64x64.png
        resources/RGS_MasterLab_96x96.png
        resources/RGS_MasterLab_Wordmark_3x.png
    SOURCES
        src/internal/waveform_geometry.cpp
        src/internal/waveform_geometry.hpp
        src/internal/waveform_viewport.cpp
        src/internal/waveform_viewport.hpp
        src/waveform_item.cpp
        src/waveform_item.hpp
        src/waveform_presentation.cpp
        src/waveform_presentation.hpp
)

# Register only the immutable, native-mapped DC-02 static body references.
include("${CMAKE_CURRENT_LIST_DIR}/../cmake/RgsmlAhDc02Assets.cmake")
rgsml_prepare_ah_dc02_assets(ah_dc02_body_files)
qt_add_resources(rgsml_ui "rgsml_ah_dc02"
    PREFIX "/rgsml/autoheal/v2"
    FILES ${ah_dc02_body_files}
)

# Immutable v2.0 reference plates for the two actual preserved RAW-shape
# observation mappings. Bytes are exact archive members (SHA verified by
# tools/qualification/verify_ah02_math_insight.py); no header/art edit.
set(rgsml_ui_ah_v2_insight_files
    resources/autoheal/v2/CL-01_413x168.svg
    resources/autoheal/v2/CL-01_511x326.svg
    resources/autoheal/v2/IM-01_413x168.svg
    resources/autoheal/v2/IM-01_511x326.svg
    resources/autoheal/v2/DC-04_413x168.svg
    resources/autoheal/v2/DC-04_511x326.svg
    resources/autoheal/v2/DC-05_413x168.svg
    resources/autoheal/v2/DC-05_511x326.svg
    resources/autoheal/v2/DC-06_413x168.svg
    resources/autoheal/v2/DC-06_511x326.svg
    resources/autoheal/v2/DC-07_413x168.svg
    resources/autoheal/v2/DC-07_511x326.svg
    resources/autoheal/v2/DC-08_413x168.svg
    resources/autoheal/v2/DC-08_511x326.svg
    resources/autoheal/v2/DC-09_413x168.svg
    resources/autoheal/v2/DC-09_511x326.svg
    resources/autoheal/v2/DH-02_413x168.svg
    resources/autoheal/v2/DH-02_511x326.svg
    resources/autoheal/v2/DH-03_413x168.svg
    resources/autoheal/v2/DH-03_511x326.svg
    resources/autoheal/v2/DH-04_413x168.svg
    resources/autoheal/v2/DH-04_511x326.svg
    resources/autoheal/v2/DH-05_413x168.svg
    resources/autoheal/v2/DH-05_511x326.svg
    resources/autoheal/v2/DH-06_413x168.svg
    resources/autoheal/v2/DH-06_511x326.svg
    resources/autoheal/v2/DH-07_413x168.svg
    resources/autoheal/v2/DH-07_511x326.svg
    resources/autoheal/v2/DH-08_413x168.svg
    resources/autoheal/v2/DH-08_511x326.svg
    resources/autoheal/v2/DH-09_413x168.svg
    resources/autoheal/v2/DH-09_511x326.svg
    resources/autoheal/v2/DH-10_413x168.svg
    resources/autoheal/v2/DH-10_511x326.svg
    resources/autoheal/v2/DH-11_413x168.svg
    resources/autoheal/v2/DH-11_511x326.svg
    resources/autoheal/v2/DH-12_413x168.svg
    resources/autoheal/v2/DH-12_511x326.svg
    resources/autoheal/v2/DH-13_413x168.svg
    resources/autoheal/v2/DH-13_511x326.svg
    resources/autoheal/v2/DH-14_413x168.svg
    resources/autoheal/v2/DH-14_511x326.svg
    resources/autoheal/v2/DH-15_413x168.svg
    resources/autoheal/v2/DH-15_511x326.svg
    resources/autoheal/v2/DH-16_413x168.svg
    resources/autoheal/v2/DH-16_511x326.svg
    resources/autoheal/v2/DH-17_413x168.svg
    resources/autoheal/v2/DH-17_511x326.svg
    resources/autoheal/v2/DH-18_413x168.svg
    resources/autoheal/v2/DH-18_511x326.svg
    resources/autoheal/v2/CL-02_413x168.svg
    resources/autoheal/v2/CL-02_511x326.svg
    resources/autoheal/v2/CL-03_413x168.svg
    resources/autoheal/v2/CL-03_511x326.svg
    resources/autoheal/v2/CL-04_413x168.svg
    resources/autoheal/v2/CL-04_511x326.svg
    resources/autoheal/v2/CL-05_413x168.svg
    resources/autoheal/v2/CL-05_511x326.svg
    resources/autoheal/v2/CL-06_413x168.svg
    resources/autoheal/v2/CL-06_511x326.svg
    resources/autoheal/v2/CL-07_413x168.svg
    resources/autoheal/v2/CL-07_511x326.svg
    resources/autoheal/v2/CL-09_413x168.svg
    resources/autoheal/v2/CL-09_511x326.svg
    resources/autoheal/v2/CL-10_413x168.svg
    resources/autoheal/v2/CL-10_511x326.svg
    resources/autoheal/v2/CL-11_413x168.svg
    resources/autoheal/v2/CL-11_511x326.svg
    resources/autoheal/v2/CL-12_413x168.svg
    resources/autoheal/v2/CL-12_511x326.svg
    resources/autoheal/v2/CL-13_413x168.svg
    resources/autoheal/v2/CL-13_511x326.svg
    resources/autoheal/v2/CL-14_413x168.svg
    resources/autoheal/v2/CL-14_511x326.svg
    resources/autoheal/v2/CL-15_413x168.svg
    resources/autoheal/v2/CL-15_511x326.svg
    resources/autoheal/v2/NO-01_413x168.svg
    resources/autoheal/v2/NO-01_511x326.svg
    resources/autoheal/v2/NO-02_413x168.svg
    resources/autoheal/v2/NO-02_511x326.svg
    resources/autoheal/v2/NO-03_413x168.svg
    resources/autoheal/v2/NO-03_511x326.svg
    resources/autoheal/v2/NO-04_413x168.svg
    resources/autoheal/v2/NO-04_511x326.svg
    resources/autoheal/v2/NO-05_413x168.svg
    resources/autoheal/v2/NO-05_511x326.svg
    resources/autoheal/v2/NO-06_413x168.svg
    resources/autoheal/v2/NO-06_511x326.svg
    resources/autoheal/v2/NO-07_413x168.svg
    resources/autoheal/v2/NO-07_511x326.svg
    resources/autoheal/v2/NO-08_413x168.svg
    resources/autoheal/v2/NO-08_511x326.svg
    resources/autoheal/v2/NO-09_413x168.svg
    resources/autoheal/v2/NO-09_511x326.svg
    resources/autoheal/v2/NO-10_413x168.svg
    resources/autoheal/v2/NO-10_511x326.svg
    resources/autoheal/v2/NO-11_413x168.svg
    resources/autoheal/v2/NO-11_511x326.svg
    resources/autoheal/v2/NO-12_413x168.svg
    resources/autoheal/v2/NO-12_511x326.svg
    resources/autoheal/v2/NO-13_413x168.svg
    resources/autoheal/v2/NO-13_511x326.svg
    resources/autoheal/v2/NO-14_413x168.svg
    resources/autoheal/v2/NO-14_511x326.svg
    resources/autoheal/v2/NO-15_413x168.svg
    resources/autoheal/v2/NO-15_511x326.svg
    resources/autoheal/v2/IM-02_413x168.svg
    resources/autoheal/v2/IM-02_511x326.svg
    resources/autoheal/v2/IM-03_413x168.svg
    resources/autoheal/v2/IM-03_511x326.svg
    resources/autoheal/v2/IM-04_413x168.svg
    resources/autoheal/v2/IM-04_511x326.svg
    resources/autoheal/v2/IM-05_413x168.svg
    resources/autoheal/v2/IM-05_511x326.svg
    resources/autoheal/v2/IM-06_413x168.svg
    resources/autoheal/v2/IM-06_511x326.svg
    resources/autoheal/v2/IM-07_413x168.svg
    resources/autoheal/v2/IM-07_511x326.svg
    resources/autoheal/v2/IM-08_413x168.svg
    resources/autoheal/v2/IM-08_511x326.svg
    resources/autoheal/v2/IM-09_413x168.svg
    resources/autoheal/v2/IM-09_511x326.svg
    resources/autoheal/v2/IM-10_413x168.svg
    resources/autoheal/v2/IM-10_511x326.svg
)
foreach(file IN LISTS rgsml_ui_ah_v2_insight_files)
    get_filename_component(name "${file}" NAME)
    set_source_files_properties("${file}" PROPERTIES QT_RESOURCE_ALIAS "${name}")
endforeach()
qt_add_resources(rgsml_ui "rgsml_ah_v2_insight"
    PREFIX "/rgsml/autoheal/v2"
    FILES ${rgsml_ui_ah_v2_insight_files}
)

target_include_directories(rgsml_ui
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(rgsml_ui
    PUBLIC
        Qt6::Quick
        Qt6::QuickControls2
        Qt6::QuickDialogs2
        rgsml_audio
)

set_property(TARGET rgsml_ui PROPERTY RGSML_DEPENDENCY_LAYER UI)

rgsml_apply_project_warnings(rgsml_ui)

if(MSVC)
    target_compile_options(rgsml_ui PRIVATE /wd4702)
endif()

include("${CMAKE_CURRENT_LIST_DIR}/../cmake/RgsmlDependencyRules.cmake")
rgsml_assert_target_dependencies(TARGET rgsml_ui FORBIDDEN_LAYERS PROJECT)
