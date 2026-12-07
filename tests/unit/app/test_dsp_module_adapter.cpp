#include "dsp_chain_adapter_model.hpp"
#include "internal/l3_canonical_ordinary_additions.hpp"
#include "terminal_limiter_state.hpp"
#include "terminal_limiter_view_model.hpp"
#include "dsp_module_adapter.hpp"
#include "eq_view_model.hpp"
#include "gain_view_model.hpp"
#include "mastering_chain_state.hpp"
#include "mastering_preview_controller.hpp"
#include "internal/l3_linked_activity_product_projection.hpp"

#include <rgsml/dsp/module_registry.hpp>

#include <QSignalSpy>
#include <QTest>
#include <QUuid>

#include <memory>
#include <limits>

namespace rgsml::app::tests {

class DspModuleAdapterTest final : public QObject {
    Q_OBJECT

private slots:
    void testAdapterInventoryAndOrder();
    void testAdditionalOrdinaryGainAndEqReuseIndependentEditors();
    void testRemoveAdditionalOrdinaryOnlyByExactIdentity();
    void testAdditionalFourOrdinaryFamiliesUseExactEditors();
    void testReadOnlyTruePeakAnalysisDoesNotEnterProcessingChain();
    void testRealTerminalLimiterInInventoryButNotAudible();
    void testMonitorUtilityHasNoDSPBypassOrAudioStage();
    void testProductAnalysisRowsAppearOnlyAfterLimiterBeforeMonitor();
    void testP2DuplicateCommandsDoNotScheduleRendering();
    void testManualTransientShaperEditsAndHistory();
    void testManualDynamicEqTypedEditsAndHistory();
    void testTransientActivityProjectionRejectsMalformedWindows();
    void testDynamicActivityProjectionRejectsMalformedBands();
    void testActivityProjectionPreservesPlaybackMetadata();
    void testActivityProjectionEnforcesResourceAndFrameLimits();
    void testActivityProjectionRejectsOutOfRangeGainAndReversedFrames();
    void testDynamicActivityProjectionRejectsGainOverflow();
    void testDynamicActivityProjectionPreservesBandOrder();
    void testActivityProjectionPreservesNativeGainValues();
    void testManualActivityDestroyedPreviewRetiresBinding();
    void testDynamicActivityCaptureRejectsInvalidObservation();
    void testDynamicActivityCaptureCapacityLimit();
    void testTransientActivityCaptureCapacityLimit();
    void testManualActivityRebindRetiresOldSignals();
    void testOptInStereoMsModuleSelection();
    void testStableInstanceIds();
    void testConfigurationStateRules();
    void testBypassOrthogonality();
    void testHistoryCapabilities();
    void testAbBypassDispatch();
    void testResetSemantics();
    void testLiveChangePolicy();
    void testSelectionSwitchingPreservesStateAndHistory();
    void testNewSourceResetAndRefreshSynchronization();
    void testSelectionByStableModuleInstanceId();
    void testSelectedIndexIsProjectionOfSelectedIdentity();
    void testAdapterOrderMatchesMasteringChainState();
    void testProjectOpenRehydrationReconcilesSelectedInstanceId();
    void testIndependentModuleHistories();
    void testWorkflowContextLabel();
};

void DspModuleAdapterTest::testTransientActivityProjectionRejectsMalformedWindows()
{
    namespace activity=render::linked_activity;
    activity::LinkedActivityWindow window;
    window.realization_id=core::RealizationId{7};
    window.audible_frame=1920U;
    window.sample_rate_hz=48000U;
    window.transient={{0U,960U,-2.0,2.0,1.0,-1.0,1.0,0.0},
                      {960U,1920U,-3.0,3.0,0.0,-2.0,2.0,1.0}};
    const auto project=[](const auto& value){return l3_automatch::project_linked_activity_qt(value);};
    const auto valid=project(window);
    QVERIFY(valid.value(QStringLiteral("available")).toBool());
    QCOMPARE(valid.value(QStringLiteral("buckets")).toList().size(),qsizetype{2});
    for(const auto rate:{44100U,48000U,88200U,96000U,176400U,192000U}){
        auto row=window;row.sample_rate_hz=rate;
        QVERIFY(!project(row).isEmpty());
    }
    for(const auto rate:{0U,22050U,47999U,192001U}){
        auto row=window;row.sample_rate_hz=rate;
        QVERIFY(project(row).isEmpty());
    }
    auto row=window;row.realization_id={};QVERIFY(project(row).isEmpty());
    row=window;row.transient[1].frame_begin=961U;QVERIFY(project(row).isEmpty());
    row=window;row.transient[1].frame_end_exclusive=1921U;QVERIFY(project(row).isEmpty());
    row=window;row.transient[0].attack_last_db=3.0;QVERIFY(project(row).isEmpty());
    row=window;row.transient[0].sustain_last_db=std::numeric_limits<double>::quiet_NaN();
    QVERIFY(project(row).isEmpty());
}

void DspModuleAdapterTest::testDynamicActivityProjectionRejectsMalformedBands()
{
    namespace activity=render::linked_activity;
    activity::LinkedActivityWindow window;
    window.realization_id=core::RealizationId{8};
    window.audible_frame=1920U;
    window.sample_rate_hz=48000U;
    activity::C01ActivityBucket first;
    first.frame_begin=0U;first.frame_end_exclusive=960U;first.band_count=1U;
    first.bands[0].band_id=*core::Uuid::parse("ae000000-0000-4000-8000-000000000001").value();
    first.bands[0].gain_min_db=-2.0;first.bands[0].gain_max_db=2.0;
    first.bands[0].gain_last_db=1.0;
    auto second=first;second.frame_begin=960U;second.frame_end_exclusive=1920U;
    window.dynamic={first,second};
    const auto project=[](const auto& value){return l3_automatch::project_linked_activity_qt(value);};
    const auto valid=project(window);
    QVERIFY(valid.value(QStringLiteral("available")).toBool());
    QCOMPARE(valid.value(QStringLiteral("bandCount")).toInt(),1);
    auto row=window;row.dynamic[1].band_count=0U;QVERIFY(project(row).isEmpty());
    row=window;row.dynamic[1].bands[0].band_id={};QVERIFY(project(row).isEmpty());
    row=window;row.dynamic[1].bands[0].routing=dsp::EqRouting::MID;QVERIFY(project(row).isEmpty());
    row=window;row.dynamic[1].bands[0].signed_target_last_db=std::numeric_limits<double>::infinity();
    QVERIFY(project(row).isEmpty());
    row=window;row.transient.push_back({0U,960U,0,0,0,0,0,0});QVERIFY(project(row).isEmpty());
}

void DspModuleAdapterTest::testActivityProjectionPreservesPlaybackMetadata()
{
    render::linked_activity::LinkedActivityWindow window;
    window.realization_id=core::RealizationId{9007199254740993ULL};
    window.audible_frame=1920U;
    window.sample_rate_hz=48000U;
    window.transient={{960U,1920U,-2.0,2.0,1.0,-1.0,1.0,0.0}};
    for(const bool paused:{false,true}) {
        window.paused=paused;
        const auto result=l3_automatch::project_linked_activity_qt(window);
        QVERIFY(result.value(QStringLiteral("available")).toBool());
        QCOMPARE(result.value(QStringLiteral("realizationId")).toString(),QStringLiteral("9007199254740993"));
        QCOMPARE(result.value(QStringLiteral("audibleFrame")).toDouble(),1920.0);
        QCOMPARE(result.value(QStringLiteral("sampleRateHz")).toInt(),48000);
        QCOMPARE(result.value(QStringLiteral("stateText")).toString(),
            paused?QStringLiteral("PAUSED"):QStringLiteral("PLAYBACK SYNCED"));
    }
}

void DspModuleAdapterTest::testActivityProjectionEnforcesResourceAndFrameLimits()
{
    render::linked_activity::LinkedActivityWindow window;
    window.realization_id=core::RealizationId{9};
    window.sample_rate_hz=48000U;
    window.audible_frame=4096U;
    for(std::uint64_t frame=0;frame<4096U;++frame)
        window.transient.push_back({frame,frame+1U,0,0,0,0,0,0});
    const auto project=[](const auto& value){return l3_automatch::project_linked_activity_qt(value);};
    QCOMPARE(project(window).value(QStringLiteral("buckets")).toList().size(),qsizetype{4096});
    window.transient.push_back({4096U,4097U,0,0,0,0,0,0});
    window.audible_frame=4097U;
    QVERIFY(project(window).isEmpty());
    window.transient.resize(1U);
    window.audible_frame=9007199254740992ULL;
    QVERIFY(project(window).isEmpty());
    window.audible_frame=0U;
    QVERIFY(project(window).isEmpty());
}

void DspModuleAdapterTest::testActivityProjectionRejectsOutOfRangeGainAndReversedFrames()
{
    render::linked_activity::LinkedActivityWindow window;
    window.realization_id=core::RealizationId{10};
    window.sample_rate_hz=48000U;
    window.audible_frame=1920U;
    window.transient={{960U,1920U,-12.0,12.0,0.0,-12.0,12.0,0.0}};
    const auto project=[](const auto& value){return l3_automatch::project_linked_activity_qt(value);};
    QVERIFY(!project(window).isEmpty());
    auto row=window;row.transient[0].attack_max_db=12.01;QVERIFY(project(row).isEmpty());
    row=window;row.transient[0].sustain_min_db=-12.01;QVERIFY(project(row).isEmpty());
    row=window;row.transient[0].frame_begin=1920U;QVERIFY(project(row).isEmpty());
    row=window;row.transient[0].frame_begin=1921U;QVERIFY(project(row).isEmpty());
    row=window;row.transient[0].attack_min_db=1.0;QVERIFY(project(row).isEmpty());
    row=window;row.transient[0].sustain_max_db=std::numeric_limits<double>::infinity();
    QVERIFY(project(row).isEmpty());
}

void DspModuleAdapterTest::testDynamicActivityProjectionRejectsGainOverflow()
{
    render::linked_activity::LinkedActivityWindow window;
    window.realization_id=core::RealizationId{11};
    window.audible_frame=960U;
    window.sample_rate_hz=48000U;
    render::linked_activity::C01ActivityBucket bucket;
    bucket.frame_end_exclusive=960U;
    bucket.band_count=1U;
    bucket.bands[0].band_id=*core::Uuid::parse("ae000000-0000-4000-8000-000000000011").value();
    bucket.bands[0].gain_min_db=-18.0;
    bucket.bands[0].gain_max_db=18.0;
    window.dynamic={bucket};
    const auto project=[](const auto& value){return l3_automatch::project_linked_activity_qt(value);};
    QVERIFY(!project(window).isEmpty());
    auto row=window;row.dynamic[0].bands[0].gain_max_db=18.01;QVERIFY(project(row).isEmpty());
    row=window;row.dynamic[0].bands[0].gain_min_db=-18.01;QVERIFY(project(row).isEmpty());
    row=window;row.dynamic[0].bands[0].effective_gain_last_db=18.01;QVERIFY(project(row).isEmpty());
    row=window;row.dynamic[0].bands[0].signed_target_last_db=-18.01;QVERIFY(project(row).isEmpty());
    row=window;row.dynamic[0].bands[0].effective_gain_last_db=std::numeric_limits<double>::quiet_NaN();
    QVERIFY(project(row).isEmpty());
}

void DspModuleAdapterTest::testDynamicActivityProjectionPreservesBandOrder()
{
    render::linked_activity::LinkedActivityWindow window;
    window.realization_id=core::RealizationId{12};
    window.audible_frame=1920U;
    window.sample_rate_hz=48000U;
    render::linked_activity::C01ActivityBucket first;
    first.frame_end_exclusive=960U;
    first.band_count=2U;
    first.bands[0].band_id=*core::Uuid::parse("ae000000-0000-4000-8000-000000000012").value();
    first.bands[1].band_id=*core::Uuid::parse("ae000000-0000-4000-8000-000000000013").value();
    first.bands[1].routing=dsp::EqRouting::MID;
    auto second=first;second.frame_begin=960U;second.frame_end_exclusive=1920U;
    window.dynamic={first,second};
    const auto project=[](const auto& value){return l3_automatch::project_linked_activity_qt(value);};
    const auto result=project(window);
    QCOMPARE(result.value(QStringLiteral("bandCount")).toInt(),2);
    const auto bands=result.value(QStringLiteral("buckets")).toList().back().toMap().value(QStringLiteral("bands")).toList();
    QCOMPARE(bands.size(),qsizetype{2});
    QCOMPARE(bands[0].toMap().value(QStringLiteral("bandId")).toString(),QString::fromStdString(first.bands[0].band_id.to_string()));
    QCOMPARE(bands[1].toMap().value(QStringLiteral("bandId")).toString(),QString::fromStdString(first.bands[1].band_id.to_string()));
    auto row=window;std::swap(row.dynamic[1].bands[0],row.dynamic[1].bands[1]);QVERIFY(project(row).isEmpty());
    row=window;row.dynamic[1].band_count=1U;QVERIFY(project(row).isEmpty());
    row=window;row.dynamic[1].band_count=7U;QVERIFY(project(row).isEmpty());
    row=window;
    for(auto& bucket:row.dynamic)bucket.bands[1].band_id=bucket.bands[0].band_id;
    QVERIFY(project(row).isEmpty());
    row=window;
    for(auto& bucket:row.dynamic)bucket.bands[1].routing=static_cast<dsp::EqRouting>(255);
    QVERIFY(project(row).isEmpty());
}

void DspModuleAdapterTest::testActivityProjectionPreservesNativeGainValues()
{
    render::linked_activity::LinkedActivityWindow window;
    window.realization_id=core::RealizationId{13};
    window.audible_frame=960U;
    window.sample_rate_hz=48000U;
    window.transient={{0U,960U,-2.5,3.25,1.125,-4.5,5.75,-1.25}};
    const auto bucket=l3_automatch::project_linked_activity_qt(window).value(QStringLiteral("buckets")).toList();
    QCOMPARE(bucket.size(),qsizetype{1});
    const auto values=bucket.front().toMap();
    QCOMPARE(values.value(QStringLiteral("frameBegin")).toDouble(),0.0);
    QCOMPARE(values.value(QStringLiteral("frameEndExclusive")).toDouble(),960.0);
    QCOMPARE(values.value(QStringLiteral("attackMinDb")).toDouble(),-2.5);
    QCOMPARE(values.value(QStringLiteral("attackMaxDb")).toDouble(),3.25);
    QCOMPARE(values.value(QStringLiteral("attackLastDb")).toDouble(),1.125);
    QCOMPARE(values.value(QStringLiteral("sustainMinDb")).toDouble(),-4.5);
    QCOMPARE(values.value(QStringLiteral("sustainMaxDb")).toDouble(),5.75);
    QCOMPARE(values.value(QStringLiteral("sustainLastDb")).toDouble(),-1.25);
}

void DspModuleAdapterTest::testManualActivityDestroyedPreviewRetiresBinding()
{
    InputGainModuleAdapter adapter(nullptr,nullptr);
    auto preview=std::make_unique<MasteringPreviewController>();
    QSignalSpy changes(&adapter,&DspModuleAdapter::activityChanged);
    adapter.bind_manual_activity(nullptr,preview.get(),nullptr,nullptr);
    emit preview->changed();
    QCOMPARE(changes.count(),1);
    preview.reset();
    QVERIFY(adapter.linked_activity().isEmpty());
    MasteringPreviewController replacement;
    adapter.bind_manual_activity(nullptr,&replacement,nullptr,nullptr);
    emit replacement.changed();
    QCOMPARE(changes.count(),2);
}

void DspModuleAdapterTest::testDynamicActivityCaptureRejectsInvalidObservation()
{
    namespace activity=render::linked_activity;
    activity::C01FrameActivitySample frame;
    frame.band_count=1U;
    frame.bands[0].band_id=*core::Uuid::parse("ae000000-0000-4000-8000-000000000014").value();
    const auto accepts=[](const auto& value){
        activity::C01ActivityHistoryCollector collector(48000U,0U,1U);
        collector.on_successful_block(0U,std::span<const activity::C01FrameActivitySample>{&value,1U});
        return collector.finish()&&!collector.visible_window(1U,1U).empty();
    };
    QVERIFY(accepts(frame));
    auto row=frame;row.band_count=2U;row.bands[1]=row.bands[0];
    QVERIFY(!accepts(row));
    row=frame;row.bands[0].routing=static_cast<dsp::EqRouting>(255);
    QVERIFY(!accepts(row));
    row=frame;row.bands[0].signed_target_dynamic_gain_db=-18.01;
    QVERIFY(!accepts(row));
}

void DspModuleAdapterTest::testDynamicActivityCaptureCapacityLimit()
{
    namespace activity=render::linked_activity;
    activity::C01FrameActivitySample frame;
    frame.band_count=1U;
    frame.bands[0].band_id=*core::Uuid::parse("ae000000-0000-4000-8000-000000000015").value();
    activity::C01ActivityHistoryCollector collector(48000U,0U,1U);
    for(std::uint64_t i=0;i<960U;++i)
        collector.on_successful_block(i,std::span<const activity::C01FrameActivitySample>{&frame,1U});
    QCOMPARE(collector.bucket_count(),std::size_t{1});
    QVERIFY(collector.visible_window(960U,960U).empty());
    collector.on_successful_block(960U,std::span<const activity::C01FrameActivitySample>{&frame,1U});
    QVERIFY(collector.status()==activity::C01HistoryStatus::CAPACITY_EXCEEDED);
    QVERIFY(!collector.finish());
    QVERIFY(collector.visible_window(961U,961U).empty());
}

void DspModuleAdapterTest::testTransientActivityCaptureCapacityLimit()
{
    namespace activity=render::linked_activity;
    activity::TransientActivityCollector collector(48000U,0U,1U);
    for(std::uint64_t i=0;i<960U;++i)
        QVERIFY(collector.push(i,1.0,-1.0));
    QCOMPARE(collector.completed_buckets(),std::size_t{1});
    QVERIFY(collector.visible_window(960U,960U).empty());
    QVERIFY(!collector.push(960U,1.0,-1.0));
    QVERIFY(collector.status()==activity::ObservationStatus::CAPACITY_EXCEEDED);
    QVERIFY(!collector.finish());
    QVERIFY(collector.visible_window(961U,961U).empty());
}

void DspModuleAdapterTest::testManualActivityRebindRetiresOldSignals()
{
    InputGainModuleAdapter adapter(nullptr,nullptr);
    MasteringPreviewController first;
    MasteringPreviewController second;
    QSignalSpy changes(&adapter,&DspModuleAdapter::activityChanged);
    adapter.bind_manual_activity(nullptr,&first,nullptr,nullptr);
    emit first.changed();
    QCOMPARE(changes.count(),1);
    adapter.bind_manual_activity(nullptr,&first,nullptr,nullptr);
    emit first.changed();
    QCOMPARE(changes.count(),2);
    adapter.bind_manual_activity(nullptr,&second,nullptr,nullptr);
    emit first.changed();
    QCOMPARE(changes.count(),2);
    emit second.changed();
    QCOMPARE(changes.count(),3);
    adapter.bind_manual_activity(nullptr,nullptr,nullptr,nullptr);
    emit second.changed();
    QCOMPARE(changes.count(),3);
    QVERIFY(adapter.linked_activity().isEmpty());
}

void DspModuleAdapterTest::testManualDynamicEqTypedEditsAndHistory()
{
    auto registry=dsp::ModuleRegistry::create_dsp_package_v1();
    QVERIFY(registry);
    auto deRegistry=dsp::ModuleRegistry::with_dynamic_eq_offline(std::move(*registry.value()));
    QVERIFY(deRegistry);
    auto full=dsp::ModuleRegistry::with_transient_shaper_offline(std::move(*deRegistry.value()));
    QVERIFY(full);
    const auto uuid=[](const char* s){return *core::Uuid::parse(s).value();};
    const auto id=[&](const char* s){return *dsp::ModuleInstanceId::from_uuid(uuid(s)).value();};
    auto baseline=MasteringChainState::create_default(*full.value(),
        uuid("ad320000-0000-4000-8000-000000000001"),
        id("ad320000-0000-4000-8000-000000000011"),
        id("ad320000-0000-4000-8000-000000000012"),
        id("ad320000-0000-4000-8000-000000000013"));
    QVERIFY(baseline);
    const auto bandId=uuid("ad320000-0000-4000-8000-000000000021");
    auto de=dsp::DynamicEqParameters::create_default(bandId);
    auto ts=dsp::TransientShaperParameters::create_default();
    QVERIFY(de&&ts);
    auto state=MasteringChainState::with_manual_match_dsps(std::move(*baseline.value()),
        id("ad320000-0000-4000-8000-000000000014"),*de.value(),
        id("ad320000-0000-4000-8000-000000000015"),*ts.value());
    QVERIFY(state);
    // The shared selector must enumerate both native processors in their
    // actual MANUAL order; no artificial UI-only row is inserted.
    GainViewModel gain(state.value());
    EqViewModel eq(state.value());
    CompressorViewModel comp(state.value());
    DspChainAdapterModel model{&gain,&eq,&comp,state.value()};
    const QStringList expected{QStringLiteral("INPUT_GAIN"),QStringLiteral("PARAMETRIC_EQ"),
        QStringLiteral("DYNAMIC_EQ"),QStringLiteral("TRANSIENT_SHAPER"),QStringLiteral("COMPRESSOR")};
    QCOMPARE(model.modules().size(),expected.size());
    for(qsizetype i=0;i<expected.size();++i) {
        auto* module=qobject_cast<DspModuleAdapter*>(model.modules().at(i).value<QObject*>());
        QVERIFY(module);
        QCOMPARE(module->editor_content_key(),expected.at(i));
        QVERIFY(!module->linked_read_only());
    }
    model.setSelectedIndex(2);
    QVERIFY(qobject_cast<ManualDynamicEqModuleAdapter*>(model.selected_module()));
    model.setSelectedIndex(3);
    QVERIFY(qobject_cast<ManualTransientShaperModuleAdapter*>(model.selected_module()));
    ManualDynamicEqModuleAdapter adapter(state.value(),nullptr,QStringLiteral("Mastering"));
    QVERIFY(adapter.manual_editable()&&adapter.bypass());
    const auto band=QString::fromStdString(bandId.to_string());
    const auto spec=[&]{return state.value()->dynamic_eq_parameters()->bands().front().spec();};
    QVERIFY(adapter.editBandText(band,"threshold","-47,5"));
    QCOMPARE(spec().control.threshold_dbfs,-47.5);
    QVERIFY(!adapter.editBandText(band,"threshold",""));
    QVERIFY(!adapter.validation_message().isEmpty());
    QCOMPARE(spec().control.threshold_dbfs,-47.5);
    QVERIFY(adapter.editBandNumber(band,"gain",4.0));
    QVERIFY(adapter.editBandNumber(band,"range",-3.0));
    QVERIFY(!adapter.editBandNumber(band,"range",18.0));
    QCOMPARE(spec().control.range_db,-3.0);
    QVERIFY(adapter.editBandFilter(band,"HIGH_SHELF"));
    QVERIFY(std::holds_alternative<dsp::DynamicEqShelfShape>(spec().shape));
    QVERIFY(!adapter.editBandNumber(band,"q",1.0));
    QVERIFY(adapter.editBandNumber(band,"shelfSlope",0.5));
    QVERIFY(adapter.appendBand());
    QCOMPARE(state.value()->dynamic_eq_parameters()->bands().size(),std::size_t{2});
    adapter.undo();
    QCOMPARE(state.value()->dynamic_eq_parameters()->bands().size(),std::size_t{1});
    adapter.redo();
    QCOMPARE(state.value()->dynamic_eq_parameters()->bands().size(),std::size_t{2});
    QVERIFY(adapter.deleteBand(band));
    QVERIFY(!adapter.editBandNumber(band,"gain",1.0));
    adapter.undo();
    QVERIFY(spec().band_id==bandId);
    adapter.resetToDefault();
    QCOMPARE(spec().control.base_gain_db,0.0);
    QCOMPARE(spec().control.range_db,0.0);
    adapter.undo();
    QCOMPARE(spec().control.base_gain_db,4.0);
    adapter.setBypass(false);
    QVERIFY(!adapter.bypass());
    // The actual shared epoch must refuse an edit without changing state.
    state.value()->set_private_m18_chain_mutation_admission([](const char*){
        return core::Status::failure(core::Error{core::ErrorCode::InvalidState,"TEST_REFUSED"});
    });
    QVERIFY(!adapter.editBandNumber(band,"gain",5.0));
    QCOMPARE(spec().control.base_gain_db,4.0);
    QVERIFY(adapter.preview_error().contains(QStringLiteral("TEST_REFUSED")));
}

void DspModuleAdapterTest::testManualTransientShaperEditsAndHistory()
{
    auto registry=dsp::ModuleRegistry::create_dsp_package_v1();
    QVERIFY(registry);
    auto deRegistry=dsp::ModuleRegistry::with_dynamic_eq_offline(std::move(*registry.value()));
    QVERIFY(deRegistry);
    auto full=dsp::ModuleRegistry::with_transient_shaper_offline(std::move(*deRegistry.value()));
    QVERIFY(full);
    const auto uuid=[](const char* s){return *core::Uuid::parse(s).value();};
    const auto id=[&](const char* s){return *dsp::ModuleInstanceId::from_uuid(uuid(s)).value();};
    auto baseline=MasteringChainState::create_default(*full.value(),
        uuid("ad310000-0000-4000-8000-000000000001"),
        id("ad310000-0000-4000-8000-000000000011"),
        id("ad310000-0000-4000-8000-000000000012"),
        id("ad310000-0000-4000-8000-000000000013"));
    QVERIFY(baseline);
    auto de=dsp::DynamicEqParameters::create_default(uuid("ad310000-0000-4000-8000-000000000021"));
    auto ts=dsp::TransientShaperParameters::create_default();
    QVERIFY(de&&ts);
    auto state=MasteringChainState::with_manual_match_dsps(std::move(*baseline.value()),
        id("ad310000-0000-4000-8000-000000000014"),*de.value(),
        id("ad310000-0000-4000-8000-000000000015"),*ts.value());
    QVERIFY(state);
    ManualTransientShaperModuleAdapter adapter(state.value(),nullptr,QStringLiteral("Mastering"));
    QVERIFY(adapter.manual_editable()&&adapter.bypass());
    QVERIFY(adapter.setAttackAmountDb(3.0));
    QVERIFY(adapter.setSustainAmountDb(-2.0));
    QCOMPARE(adapter.attack_amount_db(),3.0);
    QCOMPARE(adapter.sustain_amount_db(),-2.0);
    QVERIFY(!adapter.setAttackAmountDb(99.0));
    QVERIFY(!adapter.attack_validation_message().isEmpty());
    adapter.reportNumericValidation(QStringLiteral("Sustain"),QStringLiteral("Invalid"));
    QVERIFY(!adapter.sustain_validation_message().isEmpty());
    adapter.reportNumericValidation(QStringLiteral("Attack"),QString{});
    QVERIFY(adapter.attack_validation_message().isEmpty());
    QVERIFY(!adapter.sustain_validation_message().isEmpty());
    adapter.undo();
    QCOMPARE(adapter.sustain_amount_db(),0.0);
    adapter.redo();
    QCOMPARE(adapter.sustain_amount_db(),-2.0);
    adapter.setBypass(false);
    QVERIFY(!adapter.bypass());
    adapter.resetToDefault();
    QCOMPARE(adapter.attack_amount_db(),0.0);
    QCOMPARE(adapter.sustain_amount_db(),0.0);
    adapter.undo();
    QCOMPARE(adapter.attack_amount_db(),3.0);
    state.value()->set_private_m18_chain_mutation_admission([](const char*){
        return core::Status::failure(core::Error{core::ErrorCode::InvalidState,"TEST_REFUSED"});
    });
    QVERIFY(!adapter.setAttackAmountDb(4.0));
    QCOMPARE(adapter.attack_amount_db(),3.0);
    QVERIFY(adapter.preview_error().contains(QStringLiteral("TEST_REFUSED")));
    adapter.undo();
    QCOMPARE(adapter.attack_amount_db(),3.0);
}

void DspModuleAdapterTest::testP2DuplicateCommandsDoNotScheduleRendering()
{
    // Real fifth DSP and real preview controller. Duplicate accepted Qt
    // controls must not consume a Product epoch or request a full-chain
    // render. A genuine parameter or bypass edit still requests one.
    auto base = dsp::ModuleRegistry::create_dsp_package_v1();
    QVERIFY(base);
    auto registry = dsp::ModuleRegistry::with_streaming_true_peak_preview(
        std::move(*base.value()));
    QVERIFY(registry);
    const auto uuid=[](const char* value) {
        return *core::Uuid::parse(value).value();
    };
    const auto module=[](const char* value) {
        return *dsp::ModuleInstanceId::from_uuid(
            *core::Uuid::parse(value).value()).value();
    };
    auto four=MasteringChainState::create_product_default(
        *registry.value(),uuid("72900000-0000-4000-8000-000000000001"),
        module("72900000-0000-4000-8000-000000000011"),
        module("72900000-0000-4000-8000-000000000012"),
        module("72900000-0000-4000-8000-000000000013"),
        module("72900000-0000-4000-8000-000000000014"));
    QVERIFY(four);
    const auto p2Id=module("72900000-0000-4000-8000-000000000019");
    auto defaults=dsp::StreamingTruePeakLimiterParameters::create_default();
    QVERIFY(defaults);
    auto five=MasteringChainState::with_streaming_true_peak_preview(
        std::move(*four.value()),p2Id,*defaults.value(),false);
    QVERIFY(five);
    auto state=std::move(*five.value());
    MasteringPreviewController preview{&state};
    StreamingTruePeakPreviewModuleAdapter adapter{
        &state,&preview,QStringLiteral("Mastering")};
    QSignalSpy previewNotifications{&preview,&MasteringPreviewController::changed};
    QVERIFY(previewNotifications.isValid());
    const auto revision=state.chain().revision();
    QCOMPARE(state.module_count(),std::size_t{5});
    QVERIFY(!adapter.bypass());

    // Exactly equal typed values, including a RESET to defaults, must not
    // enqueue rendering or change authoritative parameters/chain revision.
    adapter.setCeilingDbTp(-1.0);
    adapter.setDriveDb(0.0);
    adapter.setMarginPercent(2);
    adapter.resetToDefault();
    adapter.setBypass(false);
    QCOMPARE(previewNotifications.count(),0);
    QCOMPARE(state.chain().revision(),revision);
    QCOMPARE(state.streaming_p2_preview_parameters(),
             std::optional{*defaults.value()});

    adapter.setDriveDb(3.0);
    QCOMPARE(previewNotifications.count(),1);
    const auto changed=dsp::StreamingTruePeakLimiterParameters::create(-1.0,3.0,2);
    QVERIFY(changed);
    QCOMPARE(state.streaming_p2_preview_parameters(),
             std::optional{*changed.value()});
    adapter.setDriveDb(3.0);
    adapter.setCeilingDbTp(-1.0);
    adapter.setMarginPercent(2);
    QCOMPARE(previewNotifications.count(),1);

    adapter.setBypass(true);
    QCOMPARE(previewNotifications.count(),2);
    QVERIFY(adapter.bypass());
    adapter.setBypass(true);
    QCOMPARE(previewNotifications.count(),2);
    adapter.resetToDefault();
    QCOMPARE(previewNotifications.count(),3);
    QCOMPARE(state.streaming_p2_preview_parameters(),
             std::optional{*defaults.value()});
    adapter.resetToDefault();
    QCOMPARE(previewNotifications.count(),3);
    // Restore audible P2 ON, then ensure duplicate ON is non-mutating.
    adapter.setBypass(false);
    QCOMPARE(previewNotifications.count(),4);
    adapter.setBypass(false);
    QCOMPARE(previewNotifications.count(),4);
    QVERIFY(!adapter.bypass());
    QVERIFY(state.chain().revision()>revision);
}

void DspModuleAdapterTest::testProductAnalysisRowsAppearOnlyAfterLimiterBeforeMonitor()
{
    // Physical PO gate: M19/M20/M21 belong between M17 and Master Audition
    // in the visual navigation; no extra DSP node or persisted module.
    auto registry=dsp::ModuleRegistry::create_dsp_package_v1();
    QVERIFY(registry);
    const auto uuid=[](const char* id) {
        return *core::Uuid::parse(id).value();
    };
    const auto chainId=uuid("79100000-0000-4000-8000-000000000001");
    const auto gainId=*dsp::ModuleInstanceId::from_uuid(
        uuid("79100000-0000-4000-8000-000000000011")).value();
    const auto eqId=*dsp::ModuleInstanceId::from_uuid(
        uuid("79100000-0000-4000-8000-000000000012")).value();
    const auto compId=*dsp::ModuleInstanceId::from_uuid(
        uuid("79100000-0000-4000-8000-000000000013")).value();
    const auto stereoId=*dsp::ModuleInstanceId::from_uuid(
        uuid("79100000-0000-4000-8000-000000000014")).value();
    const auto limiterId=*dsp::ModuleInstanceId::from_uuid(
        uuid("79100000-0000-4000-8000-000000000017")).value();
    auto manual=MasteringChainState::create_product_default(
        *registry.value(),chainId,gainId,eqId,compId,stereoId);
    QVERIFY(manual);
    auto terminal=TerminalLimiterState::create_default(*registry.value(),limiterId);
    QVERIFY(terminal);
    GainViewModel gain(manual.value());
    EqViewModel eq(manual.value());
    CompressorViewModel comp(manual.value());
    StereoMsViewModel stereo(manual.value());
    TerminalLimiterViewModel limiter(terminal.value());
    QObject monitoring;
    QObject genuineReadinessSlot;
    DspChainAdapterModel model{
        &gain,&eq,&comp,manual.value(),QStringLiteral("Mastering"),
        nullptr,&stereo,true,terminal.value(),&limiter,&monitoring};
    QCOMPARE(model.modules().size(),qsizetype{7});
    model.bindAnalysisStatusViewModel(&genuineReadinessSlot);
    QCOMPARE(model.modules().size(),qsizetype{10});
    const QStringList order{
        QStringLiteral("INPUT_GAIN"),QStringLiteral("PARAMETRIC_EQ"),
        QStringLiteral("COMPRESSOR"),QStringLiteral("STEREO_MS"),
        QStringLiteral("TRUE_PEAK_METER"),QStringLiteral("TRUE_PEAK_LIMITER"),
        QStringLiteral("M19_ANALYSIS"),QStringLiteral("M20_ANALYSIS"),
        QStringLiteral("M21_ANALYSIS"),QStringLiteral("MASTER_MONITOR")};
    QStringList stableIds;
    for(qsizetype i=0;i<order.size();++i) {
        auto* item=qobject_cast<DspModuleAdapter*>(
            model.modules().at(i).value<QObject*>());
        QVERIFY(item);
        QCOMPARE(item->editor_content_key(),order[i]);
        stableIds.append(item->instance_id());
        if(i>=6 && i<=8) {
            QVERIFY(item->non_processing_service());
            QVERIFY(!item->bypass_supported());
            QVERIFY(!item->bypass());
            QVERIFY(!item->preview_supported());
            QVERIFY(!item->reset_supported());
            QVERIFY(!item->history_supported());
            QVERIFY(!item->gain_view_model());
            QVERIFY(!item->eq_view_model());
            QVERIFY(!item->compressor_view_model());
            // Read-only analyzer rows are permanent non-DSP observers;
            // a missing measurement must not imply a qualification badge.
            QCOMPARE(item->state_text(),QStringLiteral("Read-only analysis"));
            item->setBypass(false);
            item->setBypass(true);
            item->resetToDefault();
            QVERIFY(!item->bypass());
        }
    }
    // M16 and M19-M21 are all permanent non-processing observers.
    // A missing or unqualified metric never creates a sonic bypass.
    const auto* m16=qobject_cast<DspModuleAdapter*>(
        model.modules().at(4).value<QObject*>());
    QVERIFY(m16);
    QVERIFY(m16->non_processing_service());
    QVERIFY(!m16->bypass_supported());
    QVERIFY(!m16->bypass());
    for(qsizetype n=6;n<=8;++n) {
        auto* observer=qobject_cast<DspModuleAdapter*>(
            model.modules().at(n).value<QObject*>());
        QVERIFY(observer);
        QCOMPARE(observer->non_processing_service(),
                 m16->non_processing_service());
        QCOMPARE(observer->bypass_supported(),m16->bypass_supported());
        QCOMPARE(observer->bypass(),m16->bypass());
        QCOMPARE(observer->configuration_state(),QStringLiteral("Read-only"));
        observer->setBypass(true);
        QVERIFY(!observer->bypass());
    }
    QCOMPARE(stableIds.at(6),QStringLiteral("analysis:rgsml.m19"));
    QCOMPARE(stableIds.at(7),QStringLiteral("analysis:rgsml.m20"));
    QCOMPARE(stableIds.at(8),QStringLiteral("analysis:rgsml.m21"));
    QCOMPARE(stableIds.at(9),QStringLiteral("utility:rgsml.monitor.master-device"));
    model.selectModuleByInstanceId(stableIds.at(8));
    QCOMPARE(model.selected_index(),8);
    model.refreshFromAuthority();
    QCOMPARE(model.selected_index(),8);
    QCOMPARE(model.selected_instance_id(),stableIds.at(8));
    // Shipping Product hides the legacy diagnostic row, even after rebuild.
    model.selectModuleByInstanceId(stableIds.at(9));
    model.setLegacyMonitorRowVisible(false);
    QCOMPARE(model.modules().size(),qsizetype{9});
    QVERIFY(model.selected_module());
    QVERIFY(model.selected_instance_id()!=stableIds.at(9));
    model.refreshFromAuthority();
    QCOMPARE(model.modules().size(),qsizetype{9});
    for(qsizetype i=0;i<9;++i) {
        auto* item=qobject_cast<DspModuleAdapter*>(model.modules().at(i).value<QObject*>());
        QVERIFY(item);
        QCOMPARE(item->instance_id(),stableIds.at(i));
    }
    model.setLegacyMonitorRowVisible(true);
    QCOMPARE(model.modules().size(),qsizetype{10});
    QCOMPARE(manual.value()->instances().size(),std::size_t{4});
    QCOMPARE(terminal.value()->chain().instances().size(),std::size_t{1});
}

void DspModuleAdapterTest::testMonitorUtilityHasNoDSPBypassOrAudioStage()
{
    // Presentation adapters must never advertise processing controls,
    // a sonic instance ID, editing history or a gain/limiter bridge.
    // The null-VM case remains safe in isolated model construction.
    MonitorServiceModuleAdapter adapter{
        nullptr, QStringLiteral("Mastering")};
    QCOMPARE(adapter.type_id(),QStringLiteral("rgsml.utility.master-monitor"));
    QCOMPARE(adapter.instance_id(),
        QStringLiteral("utility:rgsml.monitor.master-device"));
    QCOMPARE(adapter.editor_content_key(),QStringLiteral("MASTER_MONITOR"));
    QCOMPARE(adapter.family_accent(),QStringLiteral("#718092"));
    QCOMPARE(adapter.display_name(),QStringLiteral("Master Audition"));
    QVERIFY(!adapter.bypass_supported());
    QVERIFY(!adapter.bypass());
    QVERIFY(!adapter.preview_supported());
    QVERIFY(!adapter.history_supported());
    QVERIFY(!adapter.can_undo());
    QVERIFY(!adapter.can_redo());
    QVERIFY(!adapter.reset_supported());
    QVERIFY(!adapter.gain_view_model());
    QVERIFY(!adapter.eq_view_model());
    QVERIFY(!adapter.compressor_view_model());
    adapter.setBypass(true);
    QVERIFY(!adapter.bypass());
    QCOMPARE(adapter.configuration_state(),QStringLiteral("Default"));
    QCOMPARE(adapter.state_text(),QStringLiteral("Unavailable"));
}

void DspModuleAdapterTest::testOptInStereoMsModuleSelection()
{
    auto registry = dsp::ModuleRegistry::create_dsp_package_v1();
    QVERIFY(registry);
    const auto chainId = *core::Uuid::parse("61000000-0000-4000-8000-000000000001").value();
    const auto gainId = *dsp::ModuleInstanceId::from_uuid(
        *core::Uuid::parse("61000000-0000-4000-8000-000000000010").value()).value();
    const auto eqId = *dsp::ModuleInstanceId::from_uuid(
        *core::Uuid::parse("61000000-0000-4000-8000-000000000020").value()).value();
    const auto compId = *dsp::ModuleInstanceId::from_uuid(
        *core::Uuid::parse("61000000-0000-4000-8000-000000000030").value()).value();
    const auto msId = *dsp::ModuleInstanceId::from_uuid(
        *core::Uuid::parse("61000000-0000-4000-8000-000000000040").value()).value();
    auto legacy = MasteringChainState::create_default(
        *registry.value(), chainId, gainId, eqId, compId);
    QVERIFY(legacy);
    GainViewModel lg(legacy.value());
    EqViewModel le(legacy.value());
    CompressorViewModel lc(legacy.value());
    StereoMsViewModel absent(legacy.value());
    DspChainAdapterModel legacyModel(&lg, &le, &lc, legacy.value(),
        QStringLiteral("Mastering"), nullptr, &absent);
    QCOMPARE(legacyModel.modules().size(), 3);

    auto defaults = dsp::StereoMsParameters::create_default();
    QVERIFY(defaults);
    auto product = MasteringChainState::create_with_stereo_ms(
        *registry.value(), chainId, gainId, eqId, compId,
        msId, *defaults.value(), true);
    QVERIFY(product);
    GainViewModel gain(product.value());
    EqViewModel eq(product.value());
    CompressorViewModel comp(product.value());
    StereoMsViewModel stereo(product.value());
    DspChainAdapterModel model(&gain, &eq, &comp, product.value(),
        QStringLiteral("Mastering"), nullptr, &stereo);
    const auto modules = model.modules();
    QCOMPARE(modules.size(), 4);
    auto* adapter = qobject_cast<DspModuleAdapter*>(modules[3].value<QObject*>());
    QVERIFY(adapter);
    QCOMPARE(adapter->type_id(), QStringLiteral("rgsml.dsp.stereo-ms"));
    QCOMPARE(adapter->display_name(), QStringLiteral("Stereo Imager"));
    QCOMPARE(adapter->editor_content_key(), QStringLiteral("STEREO_MS"));
    QCOMPARE(adapter->family_accent(), QStringLiteral("#4A9A88"));
    QCOMPARE(adapter->instance_id(), QString::fromStdString(msId.to_string()));
    QCOMPARE(adapter->configuration_state(), QStringLiteral("Default"));
    QVERIFY(adapter->stereo_ms_view_model() == &stereo);
    QVERIFY(adapter->bypass());
    QVERIFY(!adapter->history_supported());
    QVERIFY(!adapter->can_undo());
    QVERIFY(!adapter->can_redo());
    model.selectModuleByInstanceId(adapter->instance_id());
    QCOMPARE(model.selected_index(), 3);
    QCOMPARE(model.active_module(), adapter);
    adapter->setBypass(false);
    QVERIFY(!adapter->bypass());
    QVERIFY(stereo.setDraftWidthPercent(140.0));
    QVERIFY(stereo.commitDraft());
    QCOMPARE(adapter->configuration_state(), QStringLiteral("Manual"));
    adapter->resetToDefault();
    QCOMPARE(adapter->configuration_state(), QStringLiteral("Default"));
    QVERIFY(!adapter->bypass());
    model.refreshFromAuthority();
    QCOMPARE(model.modules().size(), 4);
    QCOMPARE(model.selected_instance_id(), QString::fromStdString(msId.to_string()));
}

void DspModuleAdapterTest::testAdditionalFourOrdinaryFamiliesUseExactEditors()
{
    namespace can=l3_automatch::canonical;
    auto registry=dsp::ModuleRegistry::create_dsp_package_v1();QVERIFY(registry);
    auto c01=dsp::ModuleRegistry::with_dynamic_eq_offline(std::move(*registry.value()));QVERIFY(c01);
    auto c00=dsp::ModuleRegistry::with_transient_shaper_offline(std::move(*c01.value()));QVERIFY(c00);
    const auto uuid=[](const char* s){return *core::Uuid::parse(s).value();};
    const auto id=[&](const char* s){return *dsp::ModuleInstanceId::from_uuid(uuid(s)).value();};
    const auto gainId=id("ae420000-0000-4000-8000-000000000001");
    const auto eqId=id("ae420000-0000-4000-8000-000000000002");
    const auto compId=id("ae420000-0000-4000-8000-000000000003");
    const auto stereoId=id("ae420000-0000-4000-8000-000000000004");
    const auto deId=id("ae420000-0000-4000-8000-000000000005");
    const auto tsId=id("ae420000-0000-4000-8000-000000000006");
    const auto extraDE=id("ae420000-0000-4000-8000-000000000007");
    const auto extraTS=id("ae420000-0000-4000-8000-000000000008");
    const auto extraComp=id("ae420000-0000-4000-8000-000000000009");
    const auto extraStereo=id("ae420000-0000-4000-8000-000000000010");
    auto base=MasteringChainState::create_product_default(*c00.value(),
        uuid("ae420000-0000-4000-8000-000000000011"),gainId,eqId,compId,stereoId);
    QVERIFY(base);
    const auto de=dsp::DynamicEqParameters::create_default(uuid("ae420000-0000-4000-8000-000000000012"));
    const auto extraBand=uuid("ae420000-0000-4000-8000-000000000013");
    const auto secondDE=dsp::DynamicEqParameters::create_default(extraBand);
    const auto ts=dsp::TransientShaperParameters::create_default();
    const auto cp=dsp::CompressorParameters::create_default();
    const auto sm=dsp::StereoMsParameters::create_default();
    QVERIFY(de&&secondDE&&ts&&cp&&sm);
    auto primary=MasteringChainState::with_manual_match_dsps(std::move(*base.value()),deId,*de.value(),tsId,*ts.value());
    QVERIFY(primary);
    const auto originals=primary.value()->execution_bindings();
    const std::vector<can::OrdinaryAddition> additions{
        {3U,extraDE,"rgsml.dsp.dynamic-eq",*secondDE.value()},
        {4U,extraTS,"rgsml.dsp.transient-shaper",*ts.value()},
        {5U,extraComp,"rgsml.dsp.compressor",*cp.value()},
        {6U,extraStereo,"rgsml.dsp.stereo-ms",*sm.value()}};
    const auto staged=can::stage_ordinary_additions(primary.value()->registry_snapshot(),
        primary.value()->chain(),originals,additions);
    QVERIFY(staged);
    auto expanded=primary.value()->prepare_ordinary_additions_state(staged->chain,staged->bindings);
    QVERIFY(expanded);
    auto& state=*expanded.value();
    MasteringPreviewController preview(&state);
    GainViewModel gain(&state,&preview);
    EqViewModel eq(&state,&preview);
    CompressorViewModel comp(&state,&preview);
    StereoMsViewModel stereo(&state,&preview);
    DspChainAdapterModel model(&gain,&eq,&comp,&state,QStringLiteral("Mastering"),nullptr,
        &stereo,false,nullptr,nullptr,nullptr,&preview);
    QVERIFY(model.supports_expanded_ordinary_editors(state,&preview));
    QCOMPARE(model.modules().size(),10);
    const auto select=[&](const auto& module){
        model.selectModuleByInstanceId(QString::fromStdString(module.to_string()));
        return model.active_module();
    };
    auto* deEditor=qobject_cast<ManualDynamicEqModuleAdapter*>(select(extraDE));
    QVERIFY(deEditor&&deEditor->manual_editable()&&!deEditor->linked_read_only());
    QCOMPARE(deEditor->instance_id(),QString::fromStdString(extraDE.to_string()));
    const auto band=QString::fromStdString(extraBand.to_string());
    QVERIFY(deEditor->editBandNumber(band,"gain",2.0));
    deEditor->undo();QVERIFY(*state.parameters_for_instance<dsp::DynamicEqParameters>(extraDE)==*secondDE.value());
    deEditor->redo();
    QCOMPARE(state.parameters_for_instance<dsp::DynamicEqParameters>(extraDE)->bands().front().spec().control.base_gain_db,2.0);
    deEditor->setBypass(true);QVERIFY(deEditor->bypass());
    auto* tsEditor=qobject_cast<ManualTransientShaperModuleAdapter*>(select(extraTS));
    QVERIFY(tsEditor&&tsEditor->manual_editable()&&!tsEditor->linked_read_only());
    QVERIFY(tsEditor->setAttackAmountDb(3.0));
    tsEditor->undo();QCOMPARE(tsEditor->attack_amount_db(),0.0);
    tsEditor->redo();QCOMPARE(tsEditor->attack_amount_db(),3.0);
    tsEditor->setBypass(true);QVERIFY(tsEditor->bypass());

    auto* compAdapter=select(extraComp);QVERIFY(compAdapter);
    auto* compEditor=compAdapter->compressor_view_model();
    QVERIFY(compEditor&&compEditor!=&comp&&compEditor->instance_id()==extraComp);
    compEditor->setThresholdDbfs(-35.0);
    QCOMPARE(compEditor->threshold_dbfs(),-35.0);
    QCOMPARE(comp.threshold_dbfs(),cp.value()->threshold_dbfs());
    compEditor->undo();QCOMPARE(compEditor->threshold_dbfs(),cp.value()->threshold_dbfs());
    compEditor->redo();QCOMPARE(compEditor->threshold_dbfs(),-35.0);
    compAdapter->setBypass(true);QVERIFY(compAdapter->bypass());

    auto* stereoAdapter=select(extraStereo);QVERIFY(stereoAdapter);
    auto* stereoEditor=stereoAdapter->stereo_ms_view_model();
    QVERIFY(stereoEditor&&stereoEditor!=&stereo&&stereoEditor->instance_id()==extraStereo);
    QVERIFY(stereoEditor->setDraftSideGainDb(-3.0));QVERIFY(stereoEditor->commitDraft());
    QCOMPARE(stereoEditor->side_gain_db(),-3.0);QCOMPARE(stereo.side_gain_db(),sm.value()->side_gain_db());
    stereoAdapter->setBypass(true);QVERIFY(stereoAdapter->bypass());

    for(const auto& binding:originals)QVERIFY(state.execution_binding(binding.instance_id)==std::optional{binding});
    const auto before=state.execution_bindings();
    state.set_private_m18_chain_mutation_admission([](const char*){
        return core::Status::failure(core::Error{core::ErrorCode::InvalidState,"test owner deny"});
    });
    QVERIFY(!deEditor->editBandNumber(band,"gain",3.0));
    QVERIFY(!tsEditor->setAttackAmountDb(4.0));
    compEditor->setThresholdDbfs(-40.0);
    QVERIFY(stereoEditor->setDraftSideGainDb(-4.0));
    QVERIFY(!stereoEditor->commitDraft());
    QVERIFY(state.execution_bindings()==before);
}

void DspModuleAdapterTest::testRemoveAdditionalOrdinaryOnlyByExactIdentity()
{
    namespace can=l3_automatch::canonical;
    auto registry=dsp::ModuleRegistry::create_dsp_package_v1();QVERIFY(registry);
    const auto uuid=[](const char* value){return *core::Uuid::parse(value).value();};
    const auto id=[&](const char* value){return *dsp::ModuleInstanceId::from_uuid(uuid(value)).value();};
    const auto gainId=id("ae430000-0000-4000-8000-000000000001");
    const auto eqId=id("ae430000-0000-4000-8000-000000000002");
    const auto compId=id("ae430000-0000-4000-8000-000000000003");
    const auto extra1=id("ae430000-0000-4000-8000-000000000004");
    const auto extra2=id("ae430000-0000-4000-8000-000000000005");
    auto base=MasteringChainState::create_default(*registry.value(),
        uuid("ae430000-0000-4000-8000-000000000010"),gainId,eqId,compId);
    QVERIFY(base);
    const auto gain=dsp::GainParameters::create(4.0);QVERIFY(gain);
    const std::vector<can::OrdinaryAddition> additions{
        {2U,extra1,"rgsml.dsp.gain",*gain.value()},
        {3U,extra2,"rgsml.dsp.gain",*gain.value()}};
    const auto staged=can::stage_ordinary_additions(base.value()->registry_snapshot(),
        base.value()->chain(),base.value()->execution_bindings(),additions);QVERIFY(staged);
    auto expanded=base.value()->prepare_ordinary_additions_state(staged->chain,staged->bindings);QVERIFY(expanded);
    auto& state=*expanded.value();
    MasteringPreviewController preview(&state);
    GainViewModel gainVM(&state,&preview);
    EqViewModel eqVM(&state,&preview);
    CompressorViewModel compVM(&state,&preview);
    DspChainAdapterModel model(&gainVM,&eqVM,&compVM,&state);
    const auto str=[](const auto& value){return QString::fromStdString(value.to_string());};
    QVERIFY(!model.canRemoveOrdinaryModule(str(extra1))); // no installed Product owner
    QVERIFY(!state.prepare_ordinary_removal_state(gainId));
    QVERIFY(!state.prepare_ordinary_removal_state(eqId));
    QVERIFY(!state.prepare_ordinary_removal_state(compId));
    const auto before=state.execution_bindings();
    auto draft=state.prepare_ordinary_removal_state(extra1);QVERIFY(draft);
    QVERIFY(state.execution_bindings()==before); // stage is nonpublishing
    QVERIFY(draft.value()->execution_binding(extra2)==state.execution_binding(extra2));
    QVERIFY(!draft.value()->execution_binding(extra1));
    QCOMPARE(draft.value()->chain().revision(),state.chain().revision()+1U);
    int calls=0;
    bool admit=false;
    // Isolated qualification hook only: actual ProjectSession publication
    // and Undo/Redo must be separately installed and qualified.
    model.bindOrdinaryRemovalHandler([&](const dsp::ModuleInstanceId& requested){
        ++calls;
        if(!admit)return core::Status::failure(core::Error{core::ErrorCode::InvalidState,"test owner deny"});
        auto next=state.prepare_ordinary_removal_state(requested);
        if(!next)return core::Status::failure(*next.error());
        state.adopt_chain_after_authorized_project_open(std::move(*next.value()));
        model.refreshFromAuthority();
        return core::Status::success();
    });
    QVERIFY(model.canRemoveOrdinaryModule(str(extra1)));
    QVERIFY(model.canRemoveOrdinaryModule(str(extra2)));
    QVERIFY(!model.canRemoveOrdinaryModule(str(gainId)));
    QVERIFY(!model.requestRemoveOrdinaryModule(str(eqId)));
    QVERIFY(!model.requestRemoveOrdinaryModule(QStringLiteral("not-a-uuid")));
    QCOMPARE(calls,0);
    QSignalSpy rejected(&model,&DspChainAdapterModel::ordinaryRemovalRejected);
    QVERIFY(!model.requestRemoveOrdinaryModule(str(extra1)));
    QCOMPARE(rejected.size(),1);
    QVERIFY(state.execution_bindings()==before);
    admit=true;
    QVERIFY(model.requestRemoveOrdinaryModule(str(extra1)));
    QCOMPARE(calls,2);
    QVERIFY(!model.canRemoveOrdinaryModule(str(extra1)));
    QVERIFY(!model.requestRemoveOrdinaryModule(str(extra1))); // retired UUID
    QVERIFY(model.canRemoveOrdinaryModule(str(extra2)));
    QCOMPARE(model.modules().size(),4);
    QVERIFY(state.execution_binding(gainId)==base.value()->execution_binding(gainId));
    QVERIFY(state.execution_binding(extra2)==draft.value()->execution_binding(extra2));
    QVERIFY(model.requestRemoveOrdinaryModule(str(extra2)));
    QCOMPARE(model.modules().size(),3);
    QVERIFY(state.execution_bindings()==base.value()->execution_bindings());

    // Eight extra nodes are allowed; a ninth is rejected by the
    // persistent owner even if the private graph was structurally valid.
    std::vector<can::OrdinaryAddition> many;
    for(std::size_t i=0;i<can::kMaxAdditionalOrdinaryProcessors+1U;++i){
        core::Uuid::Bytes bytes{};bytes[0]=0xae;bytes[6]=0x40;bytes[8]=0x80;
        bytes[14]=2;bytes[15]=static_cast<std::uint8_t>(i+1U);
        const auto extra=dsp::ModuleInstanceId::from_uuid(core::Uuid{bytes});QVERIFY(extra);
        many.push_back({2U,*extra.value(),"rgsml.dsp.gain",*gain.value()});
    }
    const auto nine=can::stage_ordinary_additions(state.registry_snapshot(),
        state.chain(),state.execution_bindings(),many);QVERIFY(nine);
    QVERIFY(!state.prepare_ordinary_additions_state(nine->chain,nine->bindings));
    const auto ninth=many.back();many.pop_back();
    const auto eight=can::stage_ordinary_additions(state.registry_snapshot(),
        state.chain(),state.execution_bindings(),many);QVERIFY(eight);
    auto full=state.prepare_ordinary_additions_state(eight->chain,eight->bindings);QVERIFY(full);
    QCOMPARE(full.value()->additional_ordinary_bindings().size(),can::kMaxAdditionalOrdinaryProcessors);
    const auto extra=can::stage_ordinary_additions(full.value()->registry_snapshot(),
        full.value()->chain(),full.value()->execution_bindings(),
        std::span<const can::OrdinaryAddition>{&ninth,1});QVERIFY(extra);
    QVERIFY(!full.value()->prepare_ordinary_additions_state(extra->chain,extra->bindings));
    QVERIFY(full.value()->set_user_bypass(many.front().instance,true));
    const auto bypassed=can::stage_ordinary_additions(full.value()->registry_snapshot(),
        full.value()->chain(),full.value()->execution_bindings(),
        std::span<const can::OrdinaryAddition>{&ninth,1});QVERIFY(bypassed);
    QVERIFY(!full.value()->prepare_ordinary_additions_state(bypassed->chain,bypassed->bindings));
    const auto fewer=full.value()->prepare_ordinary_removal_state(many.front().instance);QVERIFY(fewer);
    const auto room=can::stage_ordinary_additions(fewer.value()->registry_snapshot(),
        fewer.value()->chain(),fewer.value()->execution_bindings(),
        std::span<const can::OrdinaryAddition>{&ninth,1});QVERIFY(room);
    QVERIFY(fewer.value()->prepare_ordinary_additions_state(room->chain,room->bindings));
}

void DspModuleAdapterTest::testAdditionalOrdinaryGainAndEqReuseIndependentEditors()
{
    namespace can=l3_automatch::canonical;
    auto registry=dsp::ModuleRegistry::create_dsp_package_v1();QVERIFY(registry);
    const auto uuid=[](const char* value){return *core::Uuid::parse(value).value();};
    const auto id=[&](const char* value){return *dsp::ModuleInstanceId::from_uuid(uuid(value)).value();};
    const auto gainId=id("ae410000-0000-4000-8000-000000000001");
    const auto eqId=id("ae410000-0000-4000-8000-000000000002");
    const auto compId=id("ae410000-0000-4000-8000-000000000003");
    const auto extraEq=id("ae410000-0000-4000-8000-000000000004");
    const auto extraGain=id("ae410000-0000-4000-8000-000000000005");
    auto base=MasteringChainState::create_default(*registry.value(),
        uuid("ae410000-0000-4000-8000-000000000010"),gainId,eqId,compId);
    QVERIFY(base);
    const auto band=dsp::EqBandParameters::create(uuid("ae410000-0000-4000-8000-000000000011"),true,
        dsp::EqFilterType::BELL,dsp::EqRouting::STEREO,dsp::BellPayload{1200.0,2.0,0.707});
    QVERIFY(band);
    const auto eq=dsp::ParametricEqParameters::create({*band.value()});
    const auto gain=dsp::GainParameters::create(4.0);QVERIFY(eq&&gain);
    const std::vector<can::OrdinaryAddition> additions{
        {2U,extraEq,"rgsml.dsp.parametric-eq",*eq.value()},
        {3U,extraGain,"rgsml.dsp.gain",*gain.value()}};
    const auto staged=can::stage_ordinary_additions(base.value()->registry_snapshot(),
        base.value()->chain(),base.value()->execution_bindings(),additions);
    QVERIFY(staged);
    auto next=base.value()->prepare_ordinary_additions_state(staged->chain,staged->bindings);QVERIFY(next);
    auto& state=*next.value();
    MasteringPreviewController preview(&state);
    GainViewModel gainVM(&state,&preview);
    EqViewModel eqVM(&state,&preview);
    CompressorViewModel compVM(&state,&preview);
    DspChainAdapterModel model(&gainVM,&eqVM,&compVM,&state);
    QCOMPARE(model.modules().size(),5);
    const auto original=state.execution_binding(eqId);
    model.selectModuleByInstanceId(QString::fromStdString(extraEq.to_string()));
    auto* eqAdapter=model.active_module();QVERIFY(eqAdapter);
    QCOMPARE(eqAdapter->instance_id(),QString::fromStdString(extraEq.to_string()));
    QCOMPARE(eqAdapter->editor_content_key(),QStringLiteral("PARAMETRIC_EQ"));
    auto* secondEq=eqAdapter->eq_view_model();
    QVERIFY(secondEq&&secondEq!=&eqVM&&secondEq->preview_controller()==&preview);
    QCOMPARE(secondEq->gain(),2.0);
    secondEq->setDraftGain(-3.0);
    QVERIFY(secondEq->commitDraft());
    QCOMPARE(secondEq->gain(),-3.0);
    QVERIFY(state.execution_binding(eqId)==original);
    QVERIFY(secondEq->can_undo());
    secondEq->undo();QCOMPARE(secondEq->gain(),2.0);
    secondEq->redo();QCOMPARE(secondEq->gain(),-3.0);
    eqAdapter->setBypass(true);
    QVERIFY(eqAdapter->bypass());QVERIFY(!eqVM.bypass());

    model.selectModuleByInstanceId(QString::fromStdString(extraGain.to_string()));
    auto* gainAdapter=model.active_module();QVERIFY(gainAdapter);
    QCOMPARE(gainAdapter->instance_id(),QString::fromStdString(extraGain.to_string()));
    QCOMPARE(gainAdapter->editor_content_key(),QStringLiteral("INPUT_GAIN"));
    auto* secondGain=gainAdapter->gain_view_model();
    QVERIFY(secondGain&&secondGain!=&gainVM&&secondGain->preview_controller()==&preview);
    QCOMPARE(secondGain->gain_db(),4.0);
    QVERIFY(secondGain->setGainDb(6.0));
    QCOMPARE(gainVM.gain_db(),0.0);
    secondGain->undo();QCOMPARE(secondGain->gain_db(),4.0);
    secondGain->redo();QCOMPARE(secondGain->gain_db(),6.0);
    gainAdapter->setBypass(true);
    QVERIFY(gainAdapter->bypass());QVERIFY(!gainVM.bypass());
    QVERIFY(secondEq->can_undo());

    // Denied owner edits must not alter local history, applied controls or PCM state.
    state.set_private_m18_chain_mutation_admission([](const char*){
        return core::Status::failure(core::Error{core::ErrorCode::InvalidState,"test owner deny"});
    });
    const auto before=state.execution_bindings();
    QVERIFY(!secondGain->setGainDb(8.0));
    QCOMPARE(secondGain->gain_db(),6.0);
    secondEq->setDraftGain(1.0);QVERIFY(!secondEq->commitDraft());
    QVERIFY(state.execution_bindings()==before);
    secondGain->undo();QCOMPARE(secondGain->gain_db(),6.0);
    secondEq->undo();QVERIFY(state.execution_bindings()==before);

    // An obsolete editor cannot redirect edits into a primary instance.
    state.adopt_chain_after_authorized_project_open(*base.value());
    QVERIFY(!secondGain->instance_current()&&!secondEq->instance_current());
    QVERIFY(!secondGain->setGainDb(9.0));QVERIFY(!secondEq->commitDraft());
    QVERIFY(state.execution_bindings()==base.value()->execution_bindings());
}

void DspModuleAdapterTest::testAdapterInventoryAndOrder()
{
    auto registry = dsp::ModuleRegistry::create_dsp_package_v1();
    QVERIFY(registry);

    const auto chainUuid = *core::Uuid::parse("11111111-1111-1111-1111-111111111111").value();
    const auto gainUuid = *core::Uuid::parse("22222222-2222-2222-2222-222222222222").value();
    const auto eqUuid = *core::Uuid::parse("33333333-3333-3333-3333-333333333333").value();
    const auto compUuid = *core::Uuid::parse("44444444-4444-4444-4444-444444444444").value();
    const auto gainId = *dsp::ModuleInstanceId::from_uuid(gainUuid).value();
    const auto eqId = *dsp::ModuleInstanceId::from_uuid(eqUuid).value();
    const auto compId = *dsp::ModuleInstanceId::from_uuid(compUuid).value();

    auto chainStateRes = MasteringChainState::create_default(*registry.value(), chainUuid, gainId, eqId, compId);
    QVERIFY(chainStateRes);
    auto chainState = std::move(*chainStateRes.value());

    GainViewModel gainVM{&chainState, nullptr};
    EqViewModel eqVM{&chainState, nullptr};
    CompressorViewModel compVM{&chainState, nullptr};

    DspChainAdapterModel chainModel{&gainVM, &eqVM, &compVM, &chainState};

    const auto modules = chainModel.modules();
    QCOMPARE(modules.size(), 3);

    auto* gainAdapter = qobject_cast<DspModuleAdapter*>(modules[0].value<QObject*>());
    auto* eqAdapter = qobject_cast<DspModuleAdapter*>(modules[1].value<QObject*>());
    auto* compAdapter = qobject_cast<DspModuleAdapter*>(modules[2].value<QObject*>());

    QVERIFY(gainAdapter != nullptr);
    QVERIFY(eqAdapter != nullptr);
    QVERIFY(compAdapter != nullptr);

    QCOMPARE(gainAdapter->type_id(), QStringLiteral("rgsml.dsp.gain"));
    QCOMPARE(gainAdapter->display_name(), QStringLiteral("Input Gain"));
    QCOMPARE(gainAdapter->editor_content_key(), QStringLiteral("INPUT_GAIN"));
    QCOMPARE(gainAdapter->family_accent(), QStringLiteral("#6F9FB3"));

    QCOMPARE(eqAdapter->type_id(), QStringLiteral("rgsml.dsp.parametric-eq"));
    QCOMPARE(eqAdapter->display_name(), QStringLiteral("Parametric EQ"));
    QCOMPARE(eqAdapter->editor_content_key(), QStringLiteral("PARAMETRIC_EQ"));
    QCOMPARE(eqAdapter->family_accent(), QStringLiteral("#4E86C6"));

    QCOMPARE(compAdapter->type_id(), QStringLiteral("rgsml.dsp.compressor"));
    QCOMPARE(compAdapter->display_name(), QStringLiteral("Compressor"));
    QCOMPARE(compAdapter->editor_content_key(), QStringLiteral("COMPRESSOR"));
    QCOMPARE(compAdapter->family_accent(), QStringLiteral("#C4774A"));
    QCOMPARE(compAdapter->live_change_policy(), QStringLiteral("PREPARED_REALIZATION_HOT_SWAP"));
}

void DspModuleAdapterTest::testRealTerminalLimiterInInventoryButNotAudible()
{
    auto registry = dsp::ModuleRegistry::create_dsp_package_v1();
    QVERIFY(registry);
    const auto chainId = *core::Uuid::parse(
        "79000000-0000-4000-8000-000000000001").value();
    const auto gainId = *dsp::ModuleInstanceId::from_uuid(
        *core::Uuid::parse("79000000-0000-4000-8000-000000000011").value()).value();
    const auto eqId = *dsp::ModuleInstanceId::from_uuid(
        *core::Uuid::parse("79000000-0000-4000-8000-000000000012").value()).value();
    const auto compId = *dsp::ModuleInstanceId::from_uuid(
        *core::Uuid::parse("79000000-0000-4000-8000-000000000013").value()).value();
    const auto stereoId = *dsp::ModuleInstanceId::from_uuid(
        *core::Uuid::parse("79000000-0000-4000-8000-000000000014").value()).value();
    const auto limiterId = *dsp::ModuleInstanceId::from_uuid(
        *core::Uuid::parse("79000000-0000-4000-8000-000000000017").value()).value();
    // Exactly the product's default FOUR manual DSPs + real terminal M17.
    auto manual = MasteringChainState::create_product_default(
        *registry.value(),chainId,gainId,eqId,compId,stereoId);
    QVERIFY(manual);
    auto terminal = TerminalLimiterState::create_default(*registry.value(),limiterId);
    QVERIFY(terminal);
    GainViewModel gain(manual.value());
    EqViewModel eq(manual.value());
    CompressorViewModel comp(manual.value());
    StereoMsViewModel stereo(manual.value());
    TerminalLimiterViewModel vm(terminal.value());
    DspChainAdapterModel model(
        &gain,&eq,&comp,manual.value(),QStringLiteral("Mastering"),
        nullptr,&stereo,false,terminal.value(),&vm);
    QCOMPARE(manual.value()->instances().size(),std::size_t{4});
    QCOMPARE(terminal.value()->chain().instances().size(),std::size_t{1});
    QCOMPARE(model.modules().size(),qsizetype{5});
    const QStringList expectedKeys{
        QStringLiteral("INPUT_GAIN"),
        QStringLiteral("PARAMETRIC_EQ"),
        QStringLiteral("COMPRESSOR"),
        QStringLiteral("STEREO_MS"),
        QStringLiteral("TRUE_PEAK_LIMITER")};
    for (qsizetype i=0; i<model.modules().size(); ++i) {
        auto* module=qobject_cast<DspModuleAdapter*>(
            model.modules()[i].value<QObject*>());
        QVERIFY(module);
        QCOMPARE(module->editor_content_key(),expectedKeys[i]);
        QVERIFY(module->editor_content_key()!=QStringLiteral("TRUE_PEAK_METER"));
    }
    auto* stereoAdapter=qobject_cast<DspModuleAdapter*>(
        model.modules()[3].value<QObject*>());
    auto* limiter=qobject_cast<DspModuleAdapter*>(
        model.modules()[4].value<QObject*>());
    QVERIFY(stereoAdapter && limiter);
    QVERIFY(stereoAdapter->bypass());
    QCOMPARE(stereoAdapter->instance_id(),
        QString::fromStdString(stereoId.to_string()));
    QCOMPARE(limiter->instance_id(),QString::fromStdString(limiterId.to_string()));
    QCOMPARE(limiter->type_id(),QStringLiteral("rgsml.dsp.true-peak-limiter"));
    QCOMPARE(limiter->editor_content_key(),QStringLiteral("TRUE_PEAK_LIMITER"));
    QCOMPARE(limiter->display_name(),QStringLiteral("Export TP Limiter"));
    QCOMPARE(limiter->live_change_policy(),
        QStringLiteral("OFFLINE_TERMINAL_RENDER_ON_ACCEPTED_CHANGE"));
    QCOMPARE(limiter->family_accent(),QStringLiteral("#6CBCCF"));
    QVERIFY(limiter->bypass());
    QVERIFY(limiter->bypass_supported());
    QVERIFY(!limiter->preview_supported());
    QVERIFY(limiter->reset_supported());
    QVERIFY(!limiter->can_undo());
    QVERIFY(!limiter->can_redo());
    QCOMPARE(vm.ceiling_db_tp(),0.0);
    const auto oldRevision=terminal.value()->chain().revision();
    QSignalSpy commits(&vm,&TerminalLimiterViewModel::acceptedStateChanged);
    QVERIFY(commits.isValid());
    limiter->setBypass(false);
    QVERIFY(!limiter->bypass());
    QVERIFY(!terminal.value()->bypassed());
    QCOMPARE(commits.size(),1);
    // This fixture has no coordinator/device: a VM change by itself is
    // NOT an audible M17 certification.
    QCOMPARE(vm.audio_status(),QStringLiteral("BYPASS"));
    vm.setAudioStatus(QStringLiteral("RENDERING · AUDITION ONLY"));
    QCOMPARE(limiter->state_text(),vm.audio_status());

    // ON: a changed Ceiling reset is one accepted edit/rerender request.
    QVERIFY(vm.setDraftFieldValue(QStringLiteral("ceilingDbTp"),-6.0));
    QVERIFY(vm.commitDraft());
    QCOMPARE(limiter->configuration_state(),QStringLiteral("Manual"));
    QCOMPARE(commits.size(),2);
    const auto revisionBeforeReset=terminal.value()->parameter_revision();
    limiter->resetToDefault();
    QCOMPARE(terminal.value()->parameters().ceiling_db_tp(),0.0);
    QCOMPARE(terminal.value()->parameter_revision(),revisionBeforeReset+1);
    QVERIFY(!limiter->bypass());
    QCOMPARE(limiter->configuration_state(),QStringLiteral("Default"));
    QCOMPARE(commits.size(),3);
    limiter->resetToDefault();
    QCOMPARE(commits.size(),3); // No-op must not request rendering.

    limiter->setBypass(true);
    QCOMPARE(commits.size(),4);
    // BYP: reset is still available, and cannot silently activate M17.
    QVERIFY(vm.setDraftFieldValue(QStringLiteral("ceilingDbTp"),-8.0));
    QVERIFY(vm.commitDraft());
    QCOMPARE(commits.size(),5);
    limiter->resetToDefault();
    QCOMPARE(commits.size(),6);
    QVERIFY(limiter->bypass());
    QCOMPARE(terminal.value()->parameters().ceiling_db_tp(),0.0);
    QVERIFY(!vm.setDraftFieldText(QStringLiteral("ceilingDbTp"),
        QStringLiteral("not-a-number")));
    QVERIFY(!vm.validation_message().isEmpty());
    limiter->resetToDefault(); // Also cancels an invalid uncommitted draft.
    QCOMPARE(vm.validation_message(),QString{});
    QCOMPARE(vm.draft_ceiling_db_tp(),0.0);
    QCOMPARE(commits.size(),6);
    limiter->undo();
    limiter->redo();
    QVERIFY(limiter->bypass());
    QVERIFY(terminal.value()->bypassed());
    QVERIFY(terminal.value()->chain().revision()>oldRevision);
    QCOMPARE(manual.value()->instances().size(),std::size_t{4});
    model.selectModuleByInstanceId(limiter->instance_id());
    QCOMPARE(model.selected_index(),4);
    QCOMPARE(model.active_module(),limiter);
    model.refreshFromAuthority();
    QCOMPARE(model.selected_instance_id(),
        QString::fromStdString(limiterId.to_string()));
    QCOMPARE(model.modules().size(),qsizetype{5});
    QCOMPARE(terminal.value()->chain().instances().size(),std::size_t{1});
    // The typed limiter adapter now forwards only the accepted DSP state.
    // Production must also pass the exact owned audio session coordinator;
    // this isolated adapter fixture does not install or claim audio.
    QCOMPARE(terminal.value()->parameters().ceiling_db_tp(),0.0);
}

void DspModuleAdapterTest::testReadOnlyTruePeakAnalysisDoesNotEnterProcessingChain()
{
    auto registry = dsp::ModuleRegistry::create_dsp_package_v1();
    QVERIFY(registry);
    const auto chainId = *core::Uuid::parse("66000000-0000-4000-8000-000000000001").value();
    const auto gainId = *dsp::ModuleInstanceId::from_uuid(
        *core::Uuid::parse("66000000-0000-4000-8000-000000000010").value()).value();
    const auto eqId = *dsp::ModuleInstanceId::from_uuid(
        *core::Uuid::parse("66000000-0000-4000-8000-000000000020").value()).value();
    const auto compId = *dsp::ModuleInstanceId::from_uuid(
        *core::Uuid::parse("66000000-0000-4000-8000-000000000030").value()).value();
    auto state = MasteringChainState::create_default(
        *registry.value(), chainId, gainId, eqId, compId);
    QVERIFY(state);
    GainViewModel gain(state.value());
    EqViewModel eq(state.value());
    CompressorViewModel comp(state.value());
    DspChainAdapterModel model(&gain, &eq, &comp, state.value(),
                              QStringLiteral("Mastering"), nullptr, nullptr, true);
    QCOMPARE(state.value()->instances().size(), 3U);
    QCOMPARE(model.modules().size(), 4);
    auto* meter = qobject_cast<DspModuleAdapter*>(
        model.modules()[3].value<QObject*>());
    QVERIFY(meter);
    QCOMPARE(meter->type_id(), QStringLiteral("rgsml.analysis.true-peak-meter"));
    QCOMPARE(meter->editor_content_key(), QStringLiteral("TRUE_PEAK_METER"));
    QCOMPARE(meter->live_change_policy(), QStringLiteral("OBSERVATION_ONLY"));
    QVERIFY(!meter->bypass_supported());
    QVERIFY(!meter->bypass());
    QVERIFY(!meter->preview_supported());
    QVERIFY(!meter->history_supported());
    QVERIFY(!meter->can_undo());
    QVERIFY(!meter->can_redo());
    QVERIFY(!meter->reset_supported());
    QVERIFY(meter->gain_view_model() == nullptr);
    QVERIFY(meter->eq_view_model() == nullptr);
    QVERIFY(meter->compressor_view_model() == nullptr);
    meter->setBypass(true);
    meter->undo();
    meter->redo();
    meter->resetToDefault();
    QVERIFY(!meter->bypass());
    QCOMPARE(state.value()->instances().size(), 3U);
    const QString id = meter->instance_id();
    model.selectModuleByInstanceId(id);
    QCOMPARE(model.selected_index(), 3);
    model.refreshFromAuthority();
    QCOMPARE(model.selected_instance_id(), id);
    QCOMPARE(model.modules().size(), 4);
    QCOMPARE(state.value()->instances().size(), 3U);
}

void DspModuleAdapterTest::testStableInstanceIds()
{
    auto registry = dsp::ModuleRegistry::create_dsp_package_v1();
    const auto chainUuid = *core::Uuid::parse("11111111-1111-1111-1111-111111111111").value();
    const auto gainUuid = *core::Uuid::parse("22222222-2222-2222-2222-222222222222").value();
    const auto eqUuid = *core::Uuid::parse("33333333-3333-3333-3333-333333333333").value();
    const auto gainId = *dsp::ModuleInstanceId::from_uuid(gainUuid).value();
    const auto eqId = *dsp::ModuleInstanceId::from_uuid(eqUuid).value();

    auto chainState = std::move(*MasteringChainState::create_default(*registry.value(), chainUuid, gainId, eqId).value());
    GainViewModel gainVM{&chainState, nullptr};
    EqViewModel eqVM{&chainState, nullptr};
    DspChainAdapterModel chainModel{&gainVM, &eqVM, &chainState};

    const auto modules = chainModel.modules();
    auto* gainAdapter = qobject_cast<DspModuleAdapter*>(modules[0].value<QObject*>());
    auto* eqAdapter = qobject_cast<DspModuleAdapter*>(modules[1].value<QObject*>());

    QCOMPARE(gainAdapter->instance_id(), QString::fromStdString(chainState.gain_instance_id().to_string()));
    QCOMPARE(eqAdapter->instance_id(), QString::fromStdString(chainState.eq_instance_id().to_string()));
}

void DspModuleAdapterTest::testConfigurationStateRules()
{
    auto registry = dsp::ModuleRegistry::create_dsp_package_v1();
    const auto chainUuid = *core::Uuid::parse("11111111-1111-1111-1111-111111111111").value();
    const auto gainUuid = *core::Uuid::parse("22222222-2222-2222-2222-222222222222").value();
    const auto eqUuid = *core::Uuid::parse("33333333-3333-3333-3333-333333333333").value();
    const auto gainId = *dsp::ModuleInstanceId::from_uuid(gainUuid).value();
    const auto eqId = *dsp::ModuleInstanceId::from_uuid(eqUuid).value();

    auto chainState = std::move(*MasteringChainState::create_default(*registry.value(), chainUuid, gainId, eqId).value());
    GainViewModel gainVM{&chainState, nullptr};
    EqViewModel eqVM{&chainState, nullptr};
    DspChainAdapterModel chainModel{&gainVM, &eqVM, &chainState};

    auto* gainAdapter = chainModel.active_module();
    chainModel.setSelectedIndex(1);
    auto* eqAdapter = chainModel.active_module();

    // Initial canonical default states
    QCOMPARE(gainAdapter->configuration_state(), QStringLiteral("Default"));
    QCOMPARE(eqAdapter->configuration_state(), QStringLiteral("Default"));

    // Modify gain -> Manual
    gainVM.setGainDb(2.5);
    QCOMPARE(gainAdapter->configuration_state(), QStringLiteral("Manual"));

    // Add EQ band -> Manual
    eqVM.addBand();
    QCOMPARE(eqAdapter->configuration_state(), QStringLiteral("Manual"));

    // Reset EQ -> Default
    eqVM.resetToFlat();
    QCOMPARE(eqAdapter->configuration_state(), QStringLiteral("Default"));

    // Reset Gain -> Default
    gainVM.resetToDefault();
    QCOMPARE(gainAdapter->configuration_state(), QStringLiteral("Default"));
}

void DspModuleAdapterTest::testBypassOrthogonality()
{
    auto registry = dsp::ModuleRegistry::create_dsp_package_v1();
    const auto chainUuid = *core::Uuid::parse("11111111-1111-1111-1111-111111111111").value();
    const auto gainUuid = *core::Uuid::parse("22222222-2222-2222-2222-222222222222").value();
    const auto eqUuid = *core::Uuid::parse("33333333-3333-3333-3333-333333333333").value();
    const auto gainId = *dsp::ModuleInstanceId::from_uuid(gainUuid).value();
    const auto eqId = *dsp::ModuleInstanceId::from_uuid(eqUuid).value();

    auto chainState = std::move(*MasteringChainState::create_default(*registry.value(), chainUuid, gainId, eqId).value());
    GainViewModel gainVM{&chainState, nullptr};
    EqViewModel eqVM{&chainState, nullptr};
    DspChainAdapterModel chainModel{&gainVM, &eqVM, &chainState};

    auto* gainAdapter = chainModel.active_module();
    chainModel.setSelectedIndex(1);
    auto* eqAdapter = chainModel.active_module();

    // Default configuration + bypass does NOT convert configuration state to Manual
    gainAdapter->setBypass(true);
    QVERIFY(gainAdapter->bypass());
    QCOMPARE(gainAdapter->configuration_state(), QStringLiteral("Default"));

    eqAdapter->setBypass(true);
    QVERIFY(eqAdapter->bypass());
    QCOMPARE(eqAdapter->configuration_state(), QStringLiteral("Default"));
}

void DspModuleAdapterTest::testHistoryCapabilities()
{
    auto registry = dsp::ModuleRegistry::create_dsp_package_v1();
    const auto chainUuid = *core::Uuid::parse("11111111-1111-1111-1111-111111111111").value();
    const auto gainUuid = *core::Uuid::parse("22222222-2222-2222-2222-222222222222").value();
    const auto eqUuid = *core::Uuid::parse("33333333-3333-3333-3333-333333333333").value();
    const auto gainId = *dsp::ModuleInstanceId::from_uuid(gainUuid).value();
    const auto eqId = *dsp::ModuleInstanceId::from_uuid(eqUuid).value();

    auto chainState = std::move(*MasteringChainState::create_default(*registry.value(), chainUuid, gainId, eqId).value());
    GainViewModel gainVM{&chainState, nullptr};
    EqViewModel eqVM{&chainState, nullptr};
    DspChainAdapterModel chainModel{&gainVM, &eqVM, &chainState};

    auto* gainAdapter = chainModel.active_module();
    chainModel.setSelectedIndex(1);
    auto* eqAdapter = chainModel.active_module();

    QVERIFY(gainAdapter->history_supported());
    QVERIFY(!gainAdapter->can_undo());
    QVERIFY(!gainAdapter->can_redo());

    QVERIFY(eqAdapter->history_supported());
    QVERIFY(!eqAdapter->can_undo());
    QVERIFY(!eqAdapter->can_redo());

    gainVM.setGainDb(3.0);
    QVERIFY(gainAdapter->can_undo());
    QVERIFY(!gainAdapter->can_redo());

    gainAdapter->undo();
    QCOMPARE(gainVM.gain_db(), 0.0);
    QVERIFY(!gainAdapter->can_undo());
    QVERIFY(gainAdapter->can_redo());

    gainAdapter->redo();
    QCOMPARE(gainVM.gain_db(), 3.0);

    eqVM.addBand();
    QVERIFY(eqAdapter->can_undo());
    QVERIFY(!eqAdapter->can_redo());

    eqAdapter->undo();
    QCOMPARE(eqVM.band_count(), 1);
    QVERIFY(!eqAdapter->can_undo());
    QVERIFY(eqAdapter->can_redo());

    eqAdapter->redo();
    QCOMPARE(eqVM.band_count(), 2);
    QVERIFY(eqAdapter->can_undo());
    QVERIFY(!eqAdapter->can_redo());
}

void DspModuleAdapterTest::testAbBypassDispatch()
{
    auto registry = dsp::ModuleRegistry::create_dsp_package_v1();
    const auto chainUuid = *core::Uuid::parse("11111111-1111-1111-1111-111111111111").value();
    const auto gainUuid = *core::Uuid::parse("22222222-2222-2222-2222-222222222222").value();
    const auto eqUuid = *core::Uuid::parse("33333333-3333-3333-3333-333333333333").value();
    const auto gainId = *dsp::ModuleInstanceId::from_uuid(gainUuid).value();
    const auto eqId = *dsp::ModuleInstanceId::from_uuid(eqUuid).value();

    auto chainState = std::move(*MasteringChainState::create_default(*registry.value(), chainUuid, gainId, eqId).value());
    GainViewModel gainVM{&chainState, nullptr};
    EqViewModel eqVM{&chainState, nullptr};
    DspChainAdapterModel chainModel{&gainVM, &eqVM, &chainState};

    auto* gainAdapter = chainModel.active_module();
    chainModel.setSelectedIndex(1);
    auto* eqAdapter = chainModel.active_module();

    gainAdapter->setBypass(true);
    QVERIFY(gainVM.bypass());
    QVERIFY(!eqVM.bypass());

    eqAdapter->setBypass(true);
    QVERIFY(gainVM.bypass());
    QVERIFY(eqVM.bypass());

    gainAdapter->setBypass(false);
    QVERIFY(!gainVM.bypass());
    QVERIFY(eqVM.bypass());
}

void DspModuleAdapterTest::testResetSemantics()
{
    auto registry = dsp::ModuleRegistry::create_dsp_package_v1();
    const auto chainUuid = *core::Uuid::parse("11111111-1111-1111-1111-111111111111").value();
    const auto gainUuid = *core::Uuid::parse("22222222-2222-2222-2222-222222222222").value();
    const auto eqUuid = *core::Uuid::parse("33333333-3333-3333-3333-333333333333").value();
    const auto gainId = *dsp::ModuleInstanceId::from_uuid(gainUuid).value();
    const auto eqId = *dsp::ModuleInstanceId::from_uuid(eqUuid).value();

    auto chainState = std::move(*MasteringChainState::create_default(*registry.value(), chainUuid, gainId, eqId).value());
    GainViewModel gainVM{&chainState, nullptr};
    EqViewModel eqVM{&chainState, nullptr};
    DspChainAdapterModel chainModel{&gainVM, &eqVM, &chainState};

    auto* gainAdapter = chainModel.active_module();
    chainModel.setSelectedIndex(1);
    auto* eqAdapter = chainModel.active_module();

    gainVM.setGainDb(-6.0);
    eqVM.addBand();

    gainAdapter->resetToDefault();
    QCOMPARE(gainVM.gain_db(), 0.0);
    QCOMPARE(eqVM.band_count(), 2);

    eqAdapter->resetToDefault();
    QCOMPARE(eqVM.band_count(), 1);
    QVERIFY(eqVM.is_default());
}

void DspModuleAdapterTest::testLiveChangePolicy()
{
    auto registry = dsp::ModuleRegistry::create_dsp_package_v1();
    const auto chainUuid = *core::Uuid::parse("11111111-1111-1111-1111-111111111111").value();
    const auto gainUuid = *core::Uuid::parse("22222222-2222-2222-2222-222222222222").value();
    const auto eqUuid = *core::Uuid::parse("33333333-3333-3333-3333-333333333333").value();
    const auto gainId = *dsp::ModuleInstanceId::from_uuid(gainUuid).value();
    const auto eqId = *dsp::ModuleInstanceId::from_uuid(eqUuid).value();

    auto chainState = std::move(*MasteringChainState::create_default(*registry.value(), chainUuid, gainId, eqId).value());
    GainViewModel gainVM{&chainState, nullptr};
    EqViewModel eqVM{&chainState, nullptr};
    DspChainAdapterModel chainModel{&gainVM, &eqVM, &chainState};

    const auto modules = chainModel.modules();
    auto* gainAdapter = qobject_cast<DspModuleAdapter*>(modules[0].value<QObject*>());
    auto* eqAdapter = qobject_cast<DspModuleAdapter*>(modules[1].value<QObject*>());

    QCOMPARE(gainAdapter->live_change_policy(), QStringLiteral("PREPARED_REALIZATION_HOT_SWAP"));
    QCOMPARE(eqAdapter->live_change_policy(), QStringLiteral("PREPARED_REALIZATION_HOT_SWAP"));
}

void DspModuleAdapterTest::testSelectionSwitchingPreservesStateAndHistory()
{
    auto registry = dsp::ModuleRegistry::create_dsp_package_v1();
    const auto chainUuid = *core::Uuid::parse("11111111-1111-1111-1111-111111111111").value();
    const auto gainUuid = *core::Uuid::parse("22222222-2222-2222-2222-222222222222").value();
    const auto eqUuid = *core::Uuid::parse("33333333-3333-3333-3333-333333333333").value();
    const auto gainId = *dsp::ModuleInstanceId::from_uuid(gainUuid).value();
    const auto eqId = *dsp::ModuleInstanceId::from_uuid(eqUuid).value();

    auto chainState = std::move(*MasteringChainState::create_default(*registry.value(), chainUuid, gainId, eqId).value());
    GainViewModel gainVM{&chainState, nullptr};
    EqViewModel eqVM{&chainState, nullptr};
    DspChainAdapterModel chainModel{&gainVM, &eqVM, &chainState};

    gainVM.setGainDb(1.5);
    eqVM.addBand();
    const quint64 gainGenBeforeSwitch = gainVM.preview_generation();
    const quint64 eqGenBeforeSwitch = eqVM.preview_generation();
    QVERIFY(gainVM.can_undo());
    QVERIFY(eqVM.can_undo());

    chainModel.setSelectedIndex(1);
    QCOMPARE(chainModel.selected_index(), 1);
    QCOMPARE(gainVM.gain_db(), 1.5);
    QCOMPARE(eqVM.band_count(), 2);
    QVERIFY(gainVM.can_undo());
    QVERIFY(eqVM.can_undo());
    QCOMPARE(gainVM.preview_generation(), gainGenBeforeSwitch);
    QCOMPARE(eqVM.preview_generation(), eqGenBeforeSwitch);

    chainModel.setSelectedIndex(0);
    QCOMPARE(chainModel.selected_index(), 0);
    QCOMPARE(gainVM.gain_db(), 1.5);
    QCOMPARE(eqVM.band_count(), 2);
    QVERIFY(gainVM.can_undo());
    QVERIFY(eqVM.can_undo());
    QCOMPARE(gainVM.preview_generation(), gainGenBeforeSwitch);
    QCOMPARE(eqVM.preview_generation(), eqGenBeforeSwitch);
}

void DspModuleAdapterTest::testNewSourceResetAndRefreshSynchronization()
{
    auto registry = dsp::ModuleRegistry::create_dsp_package_v1();
    const auto chainUuid = *core::Uuid::parse("11111111-1111-1111-1111-111111111111").value();
    const auto gainUuid = *core::Uuid::parse("22222222-2222-2222-2222-222222222222").value();
    const auto eqUuid = *core::Uuid::parse("33333333-3333-3333-3333-333333333333").value();
    const auto gainId = *dsp::ModuleInstanceId::from_uuid(gainUuid).value();
    const auto eqId = *dsp::ModuleInstanceId::from_uuid(eqUuid).value();

    auto chainState = std::move(*MasteringChainState::create_default(*registry.value(), chainUuid, gainId, eqId).value());
    GainViewModel gainVM{&chainState, nullptr};
    EqViewModel eqVM{&chainState, nullptr};
    DspChainAdapterModel chainModel{&gainVM, &eqVM, &chainState};

    gainVM.setGainDb(3.0);
    eqVM.addBand();

    chainModel.resetForNewSource();

    QCOMPARE(gainVM.gain_db(), 0.0);
    QCOMPARE(eqVM.band_count(), 1);
    QVERIFY(eqVM.is_default());

    const auto modules = chainModel.modules();
    auto* gainAdapter = qobject_cast<DspModuleAdapter*>(modules[0].value<QObject*>());
    auto* eqAdapter = qobject_cast<DspModuleAdapter*>(modules[1].value<QObject*>());

    QCOMPARE(gainAdapter->configuration_state(), QStringLiteral("Default"));
    QCOMPARE(eqAdapter->configuration_state(), QStringLiteral("Default"));
}

void DspModuleAdapterTest::testSelectionByStableModuleInstanceId()
{
    auto registry = dsp::ModuleRegistry::create_dsp_package_v1();
    const auto chainUuid = *core::Uuid::parse("11111111-1111-1111-1111-111111111111").value();
    const auto gainUuid = *core::Uuid::parse("22222222-2222-2222-2222-222222222222").value();
    const auto eqUuid = *core::Uuid::parse("33333333-3333-3333-3333-333333333333").value();
    const auto gainId = *dsp::ModuleInstanceId::from_uuid(gainUuid).value();
    const auto eqId = *dsp::ModuleInstanceId::from_uuid(eqUuid).value();

    auto chainState = std::move(*MasteringChainState::create_default(*registry.value(), chainUuid, gainId, eqId).value());
    GainViewModel gainVM{&chainState, nullptr};
    EqViewModel eqVM{&chainState, nullptr};
    DspChainAdapterModel chainModel{&gainVM, &eqVM, &chainState};

    const QString gainInstanceId = QString::fromStdString(gainId.to_string());
    const QString eqInstanceId = QString::fromStdString(eqId.to_string());

    // Selection defaults to gainInstanceId
    QCOMPARE(chainModel.selected_instance_id(), gainInstanceId);
    QCOMPARE(chainModel.active_module()->instance_id(), gainInstanceId);

    // Select EQ by stable instance ID
    chainModel.selectModuleByInstanceId(eqInstanceId);
    QCOMPARE(chainModel.selected_instance_id(), eqInstanceId);
    QCOMPARE(chainModel.active_module()->instance_id(), eqInstanceId);
}

void DspModuleAdapterTest::testSelectedIndexIsProjectionOfSelectedIdentity()
{
    auto registry = dsp::ModuleRegistry::create_dsp_package_v1();
    const auto chainUuid = *core::Uuid::parse("11111111-1111-1111-1111-111111111111").value();
    const auto gainUuid = *core::Uuid::parse("22222222-2222-2222-2222-222222222222").value();
    const auto eqUuid = *core::Uuid::parse("33333333-3333-3333-3333-333333333333").value();
    const auto gainId = *dsp::ModuleInstanceId::from_uuid(gainUuid).value();
    const auto eqId = *dsp::ModuleInstanceId::from_uuid(eqUuid).value();

    auto chainState = std::move(*MasteringChainState::create_default(*registry.value(), chainUuid, gainId, eqId).value());
    GainViewModel gainVM{&chainState, nullptr};
    EqViewModel eqVM{&chainState, nullptr};
    DspChainAdapterModel chainModel{&gainVM, &eqVM, &chainState};

    const QString eqInstanceId = QString::fromStdString(eqId.to_string());

    QCOMPARE(chainModel.selected_index(), 0);

    chainModel.selectModuleByInstanceId(eqInstanceId);
    QCOMPARE(chainModel.selected_index(), 1);
}

void DspModuleAdapterTest::testAdapterOrderMatchesMasteringChainState()
{
    auto registry = dsp::ModuleRegistry::create_dsp_package_v1();
    const auto chainUuid = *core::Uuid::parse("11111111-1111-1111-1111-111111111111").value();
    const auto gainUuid = *core::Uuid::parse("22222222-2222-2222-2222-222222222222").value();
    const auto eqUuid = *core::Uuid::parse("33333333-3333-3333-3333-333333333333").value();
    const auto gainId = *dsp::ModuleInstanceId::from_uuid(gainUuid).value();
    const auto eqId = *dsp::ModuleInstanceId::from_uuid(eqUuid).value();

    auto chainState = std::move(*MasteringChainState::create_default(*registry.value(), chainUuid, gainId, eqId).value());
    GainViewModel gainVM{&chainState, nullptr};
    EqViewModel eqVM{&chainState, nullptr};
    DspChainAdapterModel chainModel{&gainVM, &eqVM, &chainState};

    const auto instances = chainState.instances();
    const auto modules = chainModel.modules();

    QCOMPARE(modules.size(), static_cast<qsizetype>(instances.size()));
    for (std::size_t idx = 0; idx < instances.size(); ++idx) {
        auto* adapter = qobject_cast<DspModuleAdapter*>(modules[static_cast<qsizetype>(idx)].value<QObject*>());
        QVERIFY(adapter != nullptr);
        QCOMPARE(adapter->instance_id(), QString::fromStdString(instances[idx].instance_id().to_string()));
        QCOMPARE(adapter->type_id(), QString::fromStdString(std::string{instances[idx].module_type_id()}));
    }
}

void DspModuleAdapterTest::testProjectOpenRehydrationReconcilesSelectedInstanceId()
{
    auto registry = dsp::ModuleRegistry::create_dsp_package_v1();
    QVERIFY(registry);

    // Initial pre-open chain IDs
    const auto preChainUuid = *core::Uuid::parse("11111111-1111-1111-1111-111111111111").value();
    const auto preGainUuid = *core::Uuid::parse("22222222-2222-2222-2222-222222222222").value();
    const auto preEqUuid = *core::Uuid::parse("33333333-3333-3333-3333-333333333333").value();
    const auto preGainId = *dsp::ModuleInstanceId::from_uuid(preGainUuid).value();
    const auto preEqId = *dsp::ModuleInstanceId::from_uuid(preEqUuid).value();

    auto chainStateRes = MasteringChainState::create_default(*registry.value(), preChainUuid, preGainId, preEqId);
    QVERIFY(chainStateRes);
    auto chainState = std::move(*chainStateRes.value());

    GainViewModel gainVM{&chainState, nullptr};
    EqViewModel eqVM{&chainState, nullptr};
    DspChainAdapterModel chainModel{&gainVM, &eqVM, &chainState};

    // Select EQ in initial chain
    const QString preEqInstanceId = QString::fromStdString(preEqId.to_string());
    chainModel.selectModuleByInstanceId(preEqInstanceId);
    QCOMPARE(chainModel.selected_instance_id(), preEqInstanceId);
    QCOMPARE(chainModel.selected_index(), 1);

    // Rehydrate/replace chainState with new restored IDs (e.g. from Project Open)
    const auto restoredChainUuid = *core::Uuid::parse("aaaaaaaa-aaaa-aaaa-aaaa-aaaaaaaaaaaa").value();
    const auto restoredGainUuid = *core::Uuid::parse("bbbbbbbb-bbbb-bbbb-bbbb-bbbbbbbbbbbb").value();
    const auto restoredEqUuid = *core::Uuid::parse("cccccccc-cccc-cccc-cccc-cccccccccccc").value();
    const auto restoredGainId = *dsp::ModuleInstanceId::from_uuid(restoredGainUuid).value();
    const auto restoredEqId = *dsp::ModuleInstanceId::from_uuid(restoredEqUuid).value();

    auto restoredChainStateRes = MasteringChainState::create_default(*registry.value(), restoredChainUuid, restoredGainId, restoredEqId);
    QVERIFY(restoredChainStateRes);
    chainState = std::move(*restoredChainStateRes.value());

    // Refresh model from authority after Project Open
    chainModel.refreshFromAuthority();

    const QString restoredEqInstanceId = QString::fromStdString(restoredEqId.to_string());

    // Proves that selectedInstanceId_ reconciles to the restored EQ instance ID based on module type
    QCOMPARE(chainModel.selected_instance_id(), restoredEqInstanceId);
    QCOMPARE(chainModel.active_module()->instance_id(), restoredEqInstanceId);
    QCOMPARE(chainModel.selected_index(), 1);
    QCOMPARE(chainModel.active_module()->type_id(), QStringLiteral("rgsml.dsp.parametric-eq"));
}

void DspModuleAdapterTest::testIndependentModuleHistories()
{
    auto registry = dsp::ModuleRegistry::create_dsp_package_v1();
    const auto chainUuid = *core::Uuid::parse("11111111-1111-1111-1111-111111111111").value();
    const auto gainUuid = *core::Uuid::parse("22222222-2222-2222-2222-222222222222").value();
    const auto eqUuid = *core::Uuid::parse("33333333-3333-3333-3333-333333333333").value();
    const auto gainId = *dsp::ModuleInstanceId::from_uuid(gainUuid).value();
    const auto eqId = *dsp::ModuleInstanceId::from_uuid(eqUuid).value();

    auto chainState = std::move(*MasteringChainState::create_default(*registry.value(), chainUuid, gainId, eqId).value());
    GainViewModel gainVM{&chainState, nullptr};
    EqViewModel eqVM{&chainState, nullptr};
    DspChainAdapterModel chainModel{&gainVM, &eqVM, &chainState};

    auto* gainAdapter = chainModel.active_module();
    chainModel.selectModuleByInstanceId(QString::fromStdString(eqId.to_string()));
    auto* eqAdapter = chainModel.active_module();

    // Edit Gain then EQ
    gainVM.setGainDb(2.0);
    eqVM.addBand();

    QVERIFY(gainAdapter->can_undo());
    QVERIFY(eqAdapter->can_undo());

    // Select EQ: active-module Undo affects EQ only.
    chainModel.selectModuleByInstanceId(QString::fromStdString(eqId.to_string()));
    QCOMPARE(chainModel.active_module(), eqAdapter);
    chainModel.active_module()->undo();
    QCOMPARE(eqVM.band_count(), 1);
    QCOMPARE(gainVM.gain_db(), 2.0);
    QVERIFY(gainAdapter->can_undo());

    // Select Gain: active-module Undo affects Gain only.
    chainModel.selectModuleByInstanceId(QString::fromStdString(gainId.to_string()));
    QCOMPARE(chainModel.active_module(), gainAdapter);
    chainModel.active_module()->undo();
    QCOMPARE(gainVM.gain_db(), 0.0);
    QCOMPARE(eqVM.band_count(), 1);
}

void DspModuleAdapterTest::testWorkflowContextLabel()
{
    auto registry = dsp::ModuleRegistry::create_dsp_package_v1();
    const auto chainUuid = *core::Uuid::parse("11111111-1111-1111-1111-111111111111").value();
    const auto gainUuid = *core::Uuid::parse("22222222-2222-2222-2222-222222222222").value();
    const auto eqUuid = *core::Uuid::parse("33333333-3333-3333-3333-333333333333").value();
    const auto gainId = *dsp::ModuleInstanceId::from_uuid(gainUuid).value();
    const auto eqId = *dsp::ModuleInstanceId::from_uuid(eqUuid).value();

    auto chainState = std::move(*MasteringChainState::create_default(*registry.value(), chainUuid, gainId, eqId).value());
    GainViewModel gainVM{&chainState, nullptr};
    EqViewModel eqVM{&chainState, nullptr};
    DspChainAdapterModel chainModel{&gainVM, &eqVM, &chainState, QStringLiteral("Mastering")};

    QCOMPARE(chainModel.workflow_context(), QStringLiteral("Mastering"));

    const auto modules = chainModel.modules();
    auto* gainAdapter = qobject_cast<DspModuleAdapter*>(modules[0].value<QObject*>());
    auto* eqAdapter = qobject_cast<DspModuleAdapter*>(modules[1].value<QObject*>());

    QCOMPARE(gainAdapter->workspace_context_label(), QStringLiteral("Mastering"));
    QCOMPARE(eqAdapter->workspace_context_label(), QStringLiteral("Mastering"));

    // Same DSP types can receive a different owning-chain/workspace context.
    DspChainAdapterModel restorationContextModel{
        &gainVM, &eqVM, &chainState, QStringLiteral("Restoration / Preparation")};
    QCOMPARE(restorationContextModel.workflow_context(), QStringLiteral("Restoration / Preparation"));
    const auto restorationModules = restorationContextModel.modules();
    auto* restorationGain = qobject_cast<DspModuleAdapter*>(restorationModules[0].value<QObject*>());
    auto* restorationEq = qobject_cast<DspModuleAdapter*>(restorationModules[1].value<QObject*>());
    QCOMPARE(restorationGain->workspace_context_label(), QStringLiteral("Restoration / Preparation"));
    QCOMPARE(restorationEq->workspace_context_label(), QStringLiteral("Restoration / Preparation"));
}

}  // namespace rgsml::app::tests

int main(int argc, char* argv[])
{
    QCoreApplication app(argc, argv);
    rgsml::app::tests::DspModuleAdapterTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "test_dsp_module_adapter.moc"
