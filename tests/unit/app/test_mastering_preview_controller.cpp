#include "mastering_preview_controller.hpp"
#include "internal/l3_m12_product_preview_worker_ticket.hpp"
#include "internal/l3_linked_editor_parameter_projection.hpp"

#include <rgsml/audio/audio_buffer.hpp>
#include <rgsml/dsp/module_registry.hpp>
#include <rgsml/dsp/transient_shaper_parameters.hpp>
#include <rgsml/render/render_preview.hpp>
#include <rgsml/render/render_request.hpp>
#include <rgsml/render/linked_activity_render_capture.hpp>
#include <rgsml/dsp/dynamic_eq_parameters.hpp>

#include <QFile>
#include <QTemporaryDir>
#include <QUuid>
#include <QtTest/QTest>

#include <atomic>
#include <bit>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>
#include <vector>

namespace rgsml::tests {
namespace {

using namespace rgsml::app;

[[nodiscard]] std::shared_ptr<render::RenderResult> make_unit_prepared_result(
    core::SampleRate rate = *core::SampleRate::create(48000).value(),
    double initialVal = 0.5,
    std::int64_t frames = 100)
{
    auto format = audio::AudioFormat::create(rate, audio::ChannelLayout::STEREO_LR);
    auto count = core::FrameCount::create(frames);
    auto buffer = std::move(*audio::AudioBuffer::create(
        *format.value(), audio::FrameDomainId::SOURCE_PROCESSING_RATE,
        core::FrameIndex{0}, *count.value()).value());

    auto mutView = buffer.mutable_view();
    auto leftSpan = *mutView.channel(0).value();
    auto rightSpan = *mutView.channel(1).value();
    for (std::size_t i = 0; i < leftSpan.size(); ++i) {
        leftSpan[i] = initialVal;
        rightSpan[i] = initialVal;
    }

    auto registry = dsp::ModuleRegistry::create_dsp_package_v1();
    auto chain = dsp::ProcessingChain::create(
        *registry.value(),
        dsp::ProcessingChainContext{dsp::ProcessingStage::MASTER, dsp::ChainSegment::MANUAL});
    auto request = render::RenderRequest::create(
        buffer.view(), buffer.view().absolute_range(),
        *chain.value(), {}, *core::FrameCount::create(7).value());
    auto result = render::render_preview(*request.value(), *registry.value());
    Q_ASSERT(result);
    return std::make_shared<render::RenderResult>(std::move(*result.value()));
}

// Deterministic high-dynamic-range stereo programme, not a static DC-only
// fixture: transients, contrasting channels and a periodic near-peak sample.
[[nodiscard]] std::shared_ptr<render::RenderResult> make_transient_prepared_result(
    core::SampleRate rate,std::int64_t frames)
{
    auto fmt=audio::AudioFormat::create(rate,audio::ChannelLayout::STEREO_LR);
    auto count=core::FrameCount::create(frames);
    Q_ASSERT(fmt&&count);
    auto buffer=audio::AudioBuffer::create(
        *fmt.value(),audio::FrameDomainId::SOURCE_PROCESSING_RATE,
        core::FrameIndex{0},*count.value());
    Q_ASSERT(buffer);
    const auto left=buffer.value()->mutable_view().channel(0);
    const auto right=buffer.value()->mutable_view().channel(1);
    Q_ASSERT(left&&right);
    for(std::size_t i=0;i<left.value()->size();++i) {
        const auto x=static_cast<double>(i);
        (*left.value())[i]=(i%127U==0U)?0.96:
            0.55*std::sin(0.21*x)+0.17*std::cos(0.013*x);
        (*right.value())[i]=(i%193U==0U)?-0.88:
            0.40*std::sin(0.23*x+1.2)-0.24*std::cos(0.021*x);
    }
    const auto registry=dsp::ModuleRegistry::create_dsp_package_v1();
    Q_ASSERT(registry);
    auto chain=dsp::ProcessingChain::create(
        *registry.value(),{dsp::ProcessingStage::MASTER,
                           dsp::ChainSegment::MANUAL});
    Q_ASSERT(chain);
    auto req=render::RenderRequest::create(
        buffer.value()->view(),buffer.value()->view().absolute_range(),
        *chain.value(),{},*core::FrameCount::create(4096).value());
    Q_ASSERT(req);
    auto out=render::render_preview(*req.value(),*registry.value());
    Q_ASSERT(out);
    return std::make_shared<render::RenderResult>(std::move(*out.value()));
}

class MasteringPreviewControllerTest final : public QObject {
    Q_OBJECT

private slots:
    void testFullChainBindingsAndOrder();
    void testManualActivityCapturesOnlyActiveCurrentPreview();
    void testStereoMsOptInProductPreview();
    void testStreamingP2PreviewSnapshotAndFailClosedRestore();
    void testStreamingP2IncrementalPrefixCacheExactnessAndInvalidation();
    void testNumericEvidenceFullChainGainAndEq();
    void testFourDispositionPermutations();
    void testStaleJobRejection();
    void testStaleSourceSwitchRejectedEvenWithoutNewGeneration();
    void testRpRetiresPreviousPreparedPreviewOnly();
    void testStaleManualEditRejectedWithoutNewGeneration();
    void testPreviewDestructionDrainsWorkerWithoutPublishing();
    void testPreviewExecutorReplacementDuringRender();
    void testRenderFailurePreservesLastGoodAudio();
    void testPublisherFailureReportsErrorWithoutCorruptingState();
    void testPreparedInputRemainsImmutable();
    void testM12OptInTicketFencesAcceptedPCM();
    void testM12ExtendedRefRegistryPreservesProductManualOwner();
};

void MasteringPreviewControllerTest::testManualActivityCapturesOnlyActiveCurrentPreview()
{
    const auto uuid=[](const char* x){return *core::Uuid::parse(x).value();};
    const auto id=[&](const char* x){return *dsp::ModuleInstanceId::from_uuid(uuid(x)).value();};
    auto base=dsp::ModuleRegistry::create_dsp_package_v1();
    QVERIFY(base);
    auto dyn=dsp::ModuleRegistry::with_dynamic_eq_offline(std::move(*base.value()));
    QVERIFY(dyn);
    auto registry=dsp::ModuleRegistry::with_transient_shaper_offline(std::move(*dyn.value()));
    QVERIFY(registry);
    const auto deId=id("ad350000-0000-4000-8000-000000000014");
    const auto tsId=id("ad350000-0000-4000-8000-000000000015");
    auto baseline=MasteringChainState::create_default(*registry.value(),
        uuid("ad350000-0000-4000-8000-000000000001"),
        id("ad350000-0000-4000-8000-000000000011"),
        id("ad350000-0000-4000-8000-000000000012"),
        id("ad350000-0000-4000-8000-000000000013"));
    QVERIFY(baseline);
    auto de=dsp::DynamicEqParameters::create_default(uuid("ad350000-0000-4000-8000-000000000021"));
    auto ts=dsp::TransientShaperParameters::create_default();
    QVERIFY(de&&ts);
    auto state=MasteringChainState::with_manual_match_dsps(std::move(*baseline.value()),
        deId,*de.value(),tsId,*ts.value());
    QVERIFY(state);
    QVERIFY(state.value()->set_user_bypass(deId,false));
    QVERIFY(state.value()->set_user_bypass(tsId,false));
    auto prepared=make_transient_prepared_result(*core::SampleRate::create(44100).value(),44100);
    std::shared_ptr<render::RenderResult> published;
    MasteringPreviewController controller{state.value(),[&prepared]{return prepared;},
        [&published](render::RenderResult result){
            published=std::make_shared<render::RenderResult>(std::move(result));
            return core::Status::success();
        }};
    controller.set_accepted_processed_provider([&published]{return published;});
    controller.request_preview();
    QTRY_COMPARE_WITH_TIMEOUT(controller.preview_status(),QStringLiteral("READY"),10000);
    QVERIFY(published&&published->linked_activity_sidecar());
    QVERIFY(controller.published_preview_is_exact_owner(published));
    const auto first=published;
    const auto& evidence=*first->linked_activity_sidecar();
    QCOMPARE(evidence.exact_plan_checksum,std::string(render::linked_activity::kManualPreviewActivityIdentity));
    QVERIFY(evidence.capture&&evidence.capture->sealed());
    QVERIFY(!evidence.capture->dynamic_history(deId).empty());
    QVERIFY(!evidence.capture->transient_history(tsId).empty());
    QVERIFY(state.value()->set_user_bypass(deId,true));
    QVERIFY(!controller.published_preview_is_exact_owner(first));
    controller.request_preview();
    QTRY_COMPARE_WITH_TIMEOUT(controller.preview_status(),QStringLiteral("READY"),10000);
    QVERIFY(published&&published!=first&&published->linked_activity_sidecar());
    QVERIFY(published->linked_activity_sidecar()->capture->dynamic_history(deId).empty());
    QVERIFY(!published->linked_activity_sidecar()->capture->transient_history(tsId).empty());
    QVERIFY(!controller.published_preview_is_exact_owner(first));
    QVERIFY(controller.published_preview_is_exact_owner(published));
    // Holding the older PCM is legal, but its captured history must not be
    // relabelled, rewritten or exposed as the new accepted owner's activity.
    QVERIFY(!evidence.capture->dynamic_history(deId).empty());
    QVERIFY(!evidence.capture->transient_history(tsId).empty());
    QVERIFY(evidence.capture!=published->linked_activity_sidecar()->capture);
    const auto current=published;
    published=first;
    QVERIFY(!controller.published_preview_is_exact_owner(first));
    QVERIFY(!controller.published_preview_is_exact_owner(current));
    published.reset();
    QVERIFY(!controller.published_preview_is_exact_owner(current));
    published=current;
    QVERIFY(controller.published_preview_is_exact_owner(current));
    const auto originalPrepared=prepared;
    prepared=make_transient_prepared_result(*core::SampleRate::create(44100).value(),44100);
    // Numerically identical source data is not the same accepted source owner.
    QVERIFY(!controller.published_preview_is_exact_owner(current));
    prepared=originalPrepared;
    QVERIFY(controller.published_preview_is_exact_owner(current));

    // Mixed replay: active manual Transient Shaper plus an independently
    // owned Dynamic EQ, with the original manual Dynamic EQ bypassed.
    namespace m=l3_automatch::m12_frozen;
    const auto linkedId=id("ad350000-0000-4000-8000-000000000031");
    const m::AcceptedPlanAndOwner plan{
        uuid("ad350000-0000-4000-8000-000000000032"),
        uuid("ad350000-0000-4000-8000-000000000033"),
        "mixed-plan","mixed-winner","mixed-fixed","mixed-scope",7U,
        true,true,true,false};
    const m::ExactLinkedNode linkedNode{
        linkedId,uuid("ad350000-0000-4000-8000-000000000034"),
        "rgsml.dsp.dynamic-eq",*de.value()};
    const auto bindings=state.value()->execution_bindings();
    auto staged=m::stage_exact_m12_native_ref_linked(plan,state.value()->chain(),
        bindings,state.value()->registry_snapshot(),{linkedNode});
    QVERIFY(staged);
    const m::M12NativeExecutionGraphView graph{state.value()->registry_snapshot(),
        state.value()->chain(),bindings,staged.value()->chain,
        staged.value()->exact_bindings,std::nullopt,{}};
    const auto block=*core::FrameCount::create(4096).value();
    std::unique_ptr<render::linked_activity::LinkedActivityRenderCapture> mixed;
    const auto observed=m::render_m12_native_graph_pcm_once(graph,*prepared,block,nullptr,nullptr,&mixed);
    const auto cold=m::render_m12_native_graph_pcm_once(graph,*prepared,block);
    QVERIFY(observed&&cold&&mixed&&mixed->sealed());
    QVERIFY(mixed->dynamic_history(deId).empty());
    QVERIFY(!mixed->dynamic_history(linkedId).empty());
    QVERIFY(!mixed->transient_history(tsId).empty());
    for(std::size_t ch=0;ch<observed.value()->view().format().channel_count();++ch) {
        const auto a=observed.value()->view().channel(ch);
        const auto b=cold.value()->view().channel(ch);
        QVERIFY(a&&b&&a.value()->size()==b.value()->size());
        for(std::size_t i=0;i<a.value()->size();++i)
            QCOMPARE(std::bit_cast<std::uint64_t>((*a.value())[i]),
                     std::bit_cast<std::uint64_t>((*b.value())[i]));
    }
}

void MasteringPreviewControllerTest::testFullChainBindingsAndOrder()
{
    auto registry = dsp::ModuleRegistry::create_dsp_package_v1();
    auto chain_id = *core::Uuid::parse("10000000-0000-4000-8000-000000000001").value();
    auto gain_id = *dsp::ModuleInstanceId::from_uuid(*core::Uuid::parse("10000000-0000-4000-8000-000000000010").value()).value();
    auto eq_id = *dsp::ModuleInstanceId::from_uuid(*core::Uuid::parse("10000000-0000-4000-8000-000000000020").value()).value();
    auto state = MasteringChainState::create_default(*registry.value(), chain_id, gain_id, eq_id);
    QVERIFY(state);

    auto prepared = make_unit_prepared_result();
    std::shared_ptr<render::RenderResult> publishedResult;

    MasteringPreviewController controller{
        state.value(),
        [prepared] { return prepared; },
        [&publishedResult](render::RenderResult res) {
            publishedResult = std::make_shared<render::RenderResult>(std::move(res));
            return core::Status::success();
        }
    };

    controller.set_accepted_processed_provider([&publishedResult] {
        return publishedResult;
    });
    controller.request_preview();

    for (int i = 0; i < 100 && controller.preview_status() == QStringLiteral("RENDERING"); ++i) {
        QTest::qWait(10);
    }

    QCOMPARE(controller.preview_status(), QStringLiteral("READY"));
    QVERIFY(publishedResult != nullptr);

    const auto& sigs = publishedResult->signatures();
    QCOMPARE(sigs.size(), std::size_t{3});

    // Binding 0: Input Gain
    QCOMPARE(sigs[0].instance_id, gain_id);
    QCOMPARE(sigs[0].type_id, std::string("rgsml.dsp.gain"));

    // Binding 1: Parametric EQ
    QCOMPARE(sigs[1].instance_id, eq_id);
    QCOMPARE(sigs[1].type_id, std::string("rgsml.dsp.parametric-eq"));

    // Binding 2: Compressor
    QCOMPARE(sigs[2].type_id, std::string("rgsml.dsp.compressor"));

    // A READY status and identical settings are insufficient: the
    // Product must still retain the exact accepted immutable PCM.
    QVERIFY(controller.published_preview_matches_current_bindings());
    const auto acceptedOwner=publishedResult;
    publishedResult=make_unit_prepared_result();
    QVERIFY(!controller.published_preview_matches_current_bindings());
    publishedResult=acceptedOwner;
    QVERIFY(controller.published_preview_matches_current_bindings());

    // A parameter-only edit leaves the structural chain revision
    // unchanged, but must invalidate the old PROCESSED acceptance.
    const auto oldRevision=state.value()->chain().revision();
    const auto changedGain=dsp::GainParameters::create(-1.75);
    QVERIFY(changedGain);
    QVERIFY(state.value()->set_gain_parameters(*changedGain.value()));
    QCOMPARE(state.value()->chain().revision(),oldRevision);
    QVERIFY(!controller.published_preview_matches_current_bindings());
}

void MasteringPreviewControllerTest::testStereoMsOptInProductPreview()
{
    auto registry = dsp::ModuleRegistry::create_dsp_package_v1();
    QVERIFY(registry);
    const auto chain_id = *core::Uuid::parse(
        "11000000-0000-4000-8000-000000000001").value();
    const auto gain_id = *dsp::ModuleInstanceId::from_uuid(*core::Uuid::parse(
        "11000000-0000-4000-8000-000000000010").value()).value();
    const auto eq_id = *dsp::ModuleInstanceId::from_uuid(*core::Uuid::parse(
        "11000000-0000-4000-8000-000000000020").value()).value();
    const auto comp_id = *dsp::ModuleInstanceId::from_uuid(*core::Uuid::parse(
        "11000000-0000-4000-8000-000000000030").value()).value();
    const auto ms_id = *dsp::ModuleInstanceId::from_uuid(*core::Uuid::parse(
        "11000000-0000-4000-8000-000000000040").value()).value();
    auto ms = dsp::StereoMsParameters::create(
        -6.0, 8.0, false, dsp::MonoBassMode::OFF, 240.0, 25.0);
    QVERIFY(ms);
    auto state = MasteringChainState::create_with_stereo_ms(
        *registry.value(), chain_id, gain_id, eq_id, comp_id,
        ms_id, *ms.value(), false);
    QVERIFY(state);
    auto prepared = make_unit_prepared_result(
        *core::SampleRate::create(48000).value(), 0.25);
    const auto original = *prepared->view().channel(0).value();
    const std::vector<double> before{original.begin(), original.end()};
    std::shared_ptr<render::RenderResult> published;
    MasteringPreviewController controller{
        state.value(), [prepared] { return prepared; },
        [&published](render::RenderResult result) {
            published = std::make_shared<render::RenderResult>(std::move(result));
            return core::Status::success();
        }
    };
    controller.request_preview();
    for (int i = 0; i < 100 && controller.preview_status() == QStringLiteral("RENDERING"); ++i) {
        QTest::qWait(10);
    }
    QCOMPARE(controller.preview_status(), QStringLiteral("READY"));
    QVERIFY(published);
    QCOMPARE(published->signatures().size(), std::size_t{4});
    QCOMPARE(published->signatures()[3].instance_id, ms_id);
    QCOMPARE(published->signatures()[3].disposition,
             render::ModuleExecutionDisposition::PROCESSED);
    const auto* signature = std::get_if<render::StereoMsExecutionSignaturePayload>(
        &published->signatures()[3].payload);
    QVERIFY(signature != nullptr);
    QCOMPARE(signature->mid_gain_db, std::optional<double>{-6.0});
    QCOMPARE(signature->side_gain_db, std::optional<double>{8.0});
    QVERIFY(!signature->mono_bass_cutoff_hz);
    const auto left = *published->view().channel(0).value();
    const auto right = *published->view().channel(1).value();
    for (std::size_t i = 0; i < left.size(); ++i) {
        QVERIFY(std::abs(left[i] - 0.25 * std::pow(10.0, -6.0 / 20.0)) < 1e-12);
        QVERIFY(std::abs(right[i] - left[i]) < 1e-12);
    }
    const auto source_after = *prepared->view().channel(0).value();
    for (std::size_t i = 0; i < before.size(); ++i) {
        QCOMPARE(source_after[i], before[i]);
    }

    QVERIFY(state.value()->set_user_bypass(ms_id, true));
    controller.request_preview();
    for (int i = 0; i < 100 && controller.preview_status() == QStringLiteral("RENDERING"); ++i) {
        QTest::qWait(10);
    }
    QCOMPARE(controller.preview_status(), QStringLiteral("READY"));
    QVERIFY(published);
    QCOMPARE(published->signatures()[3].disposition,
             render::ModuleExecutionDisposition::BYPASS_IDENTITY);
    const auto* bypass_signature = std::get_if<render::StereoMsExecutionSignaturePayload>(
        &published->signatures()[3].payload);
    QVERIFY(bypass_signature != nullptr);
    QVERIFY(!bypass_signature->mid_gain_db && !bypass_signature->side_gain_db);
    const auto bypass_left = *published->view().channel(0).value();
    for (const auto sample : bypass_left) {
        QVERIFY(std::abs(sample - 0.25) < 1e-12);
    }
}

void MasteringPreviewControllerTest::testStreamingP2PreviewSnapshotAndFailClosedRestore()
{
    auto base=dsp::ModuleRegistry::create_dsp_package_v1();
    QVERIFY(base);
    auto optIn=dsp::ModuleRegistry::with_streaming_true_peak_preview(
        std::move(*base.value()));
    QVERIFY(optIn);
    auto uuid=[](const char* text) {
        return *core::Uuid::parse(text).value();
    };
    auto id=[&](const char* text) {
        return *dsp::ModuleInstanceId::from_uuid(uuid(text)).value();
    };
    const auto chain_id=uuid("33000000-0000-4000-8000-000000000001");
    const auto gain_id=id("33000000-0000-4000-8000-000000000010");
    const auto eq_id=id("33000000-0000-4000-8000-000000000020");
    const auto comp_id=id("33000000-0000-4000-8000-000000000030");
    const auto ms_id=id("33000000-0000-4000-8000-000000000040");
    const auto p2_id=id("33000000-0000-4000-8000-000000000050");
    auto state=MasteringChainState::create_product_default(
        *optIn.value(),chain_id,gain_id,eq_id,comp_id,ms_id);
    QVERIFY(state);
    auto controls=dsp::StreamingTruePeakLimiterParameters::create(-1.0,5.0,2);
    QVERIFY(controls);
    auto preview=MasteringChainState::with_streaming_true_peak_preview(
        std::move(*state.value()),p2_id,*controls.value(),false);
    QVERIFY(preview);
    QCOMPARE(preview.value()->module_count(),std::size_t{5});
    QCOMPARE(preview.value()->instances().back().module_type_id(),
             std::string_view("rgsml.dsp.streaming-true-peak-limiter"));
    QCOMPARE(preview.value()->execution_bindings().size(),std::size_t{5});
    QVERIFY(preview.value()->registry_snapshot()->has_factory(
        "rgsml.dsp.streaming-true-peak-limiter"));
    // The historical restore contract must reject five nodes, not silently
    // save or restore a project with an unversioned P2 preview instance.
    auto notRestorable=MasteringChainState::restore(
        preview.value()->registry_snapshot(),preview.value()->chain_id(),
        preview.value()->chain(),gain_id,preview.value()->gain_parameters(),
        eq_id,preview.value()->parametric_eq_parameters(),
        comp_id,preview.value()->compressor_parameters(),
        ms_id,preview.value()->stereo_ms_parameters());
    QVERIFY(!notRestorable);
    auto prepared=make_unit_prepared_result(
        *core::SampleRate::create(48000).value(),0.83,2048);
    std::shared_ptr<render::RenderResult> rendered;
    MasteringPreviewController controller{
        preview.value(),[prepared]{return prepared;},
        [&rendered](render::RenderResult result) {
            rendered=std::make_shared<render::RenderResult>(std::move(result));
            return core::Status::success();
        }};
    controller.request_preview();
    for(int n=0;n<250 && controller.preview_status()==QStringLiteral("RENDERING");++n)
        QTest::qWait(10);
    QCOMPARE(controller.preview_status(),QStringLiteral("READY"));
    QVERIFY(rendered);
    QCOMPARE(rendered->signatures().size(),std::size_t{5});
    const auto& signature=rendered->signatures().back();
    QCOMPARE(signature.instance_id,p2_id);
    QCOMPARE(signature.disposition,
             render::ModuleExecutionDisposition::PROCESSED);
    const auto* p2signature=
        std::get_if<render::StreamingTruePeakLimiterExecutionSignaturePayload>(
            &signature.payload);
    QVERIFY(p2signature!=nullptr);
    QCOMPARE(p2signature->drive_db,5.0);
    const auto processedLeft=*rendered->view().channel(0).value();
    const auto preparedLeft=*prepared->view().channel(0).value();
    bool different=false;
    for(std::size_t n=0;n<processedLeft.size();++n)
        if(processedLeft[n]!=preparedLeft[n]) {different=true;break;}
    QVERIFY(different);
    QVERIFY(preview.value()->set_user_bypass(p2_id,true));
    controller.request_preview();
    for(int n=0;n<250 && controller.preview_status()==QStringLiteral("RENDERING");++n)
        QTest::qWait(10);
    QCOMPARE(controller.preview_status(),QStringLiteral("READY"));
    QCOMPARE(rendered->signatures().back().disposition,
             render::ModuleExecutionDisposition::BYPASS_IDENTITY);
    const auto bypassLeft=*rendered->view().channel(0).value();
    for(std::size_t n=0;n<bypassLeft.size();++n)
        QCOMPARE(bypassLeft[n],preparedLeft[n]);
}

void MasteringPreviewControllerTest::
testStreamingP2IncrementalPrefixCacheExactnessAndInvalidation()
{
    // Real Product worker, not the research LRU mock: exact source owner,
    // typed first-four modules and fifth P2 parameter edits. The first
    // request calibrates via independent full-chain bit oracle; subsequent
    // P2 edits must skip actual upstream DSP and still match fresh PCM.
    auto base=dsp::ModuleRegistry::create_dsp_package_v1();
    QVERIFY(base);
    auto optIn=dsp::ModuleRegistry::with_streaming_true_peak_preview(
        std::move(*base.value()));
    QVERIFY(optIn);
    const auto uuid=[](const char* x) {
        return *core::Uuid::parse(x).value();
    };
    const auto id=[&](const char* x) {
        return *dsp::ModuleInstanceId::from_uuid(uuid(x)).value();
    };
    auto four=MasteringChainState::create_product_default(
        *optIn.value(),uuid("83200000-0000-4000-8000-000000000001"),
        id("83200000-0000-4000-8000-000000000011"),
        id("83200000-0000-4000-8000-000000000012"),
        id("83200000-0000-4000-8000-000000000013"),
        id("83200000-0000-4000-8000-000000000014"));
    QVERIFY(four);
    auto p2=dsp::StreamingTruePeakLimiterParameters::create(-2.0,3.0,2);
    QVERIFY(p2);
    const auto p2Id=id("83200000-0000-4000-8000-000000000019");
    auto five=MasteringChainState::with_streaming_true_peak_preview(
        std::move(*four.value()),p2Id,*p2.value(),false);
    QVERIFY(five);
    auto& live=*five.value();
    QVERIFY(!live.instances()[2].active());
    QVERIFY(!live.instances()[3].active());
    std::shared_ptr<render::RenderResult> prepared=make_unit_prepared_result(
        *core::SampleRate::create(48000).value(),0.26,4096);
    std::shared_ptr<render::RenderResult> published;
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const auto logPath=dir.filePath(QStringLiteral("p2-product-cache-proof.tsv"));
    MasteringPreviewController controller{
        &live,[&prepared]{return prepared;},
        [&published](render::RenderResult result) {
            published=std::make_shared<render::RenderResult>(std::move(result));
            return core::Status::success();
        }};
    controller.set_research_p2_timing_log_path(logPath);

    const auto execute=[&](bool expectedHit,std::size_t expectedEntries) {
        controller.request_preview();
        QTRY_COMPARE_WITH_TIMEOUT(controller.preview_status(),
                                  QStringLiteral("READY"),10000);
        QVERIFY(published);
        // Every candidate is also rendered FRESH with its complete current
        // five-module state. Comparison includes binary64 bits and all
        // signatures; no approximate amplitude/hash-only validation.
        auto fullReq=render::RenderRequest::create(
            prepared->view(),prepared->view().absolute_range(),
            live.chain(),live.execution_bindings(),
            *core::FrameCount::create(4096).value());
        QVERIFY(fullReq);
        auto oracle=render::render_preview(
            *fullReq.value(),*live.registry_snapshot());
        QVERIFY(oracle);
        QCOMPARE(published->signatures(),oracle.value()->signatures());
        QCOMPARE(published->chain_revision(),oracle.value()->chain_revision());
        QCOMPARE(published->compressor_telemetry_sidecar(),
                 oracle.value()->compressor_telemetry_sidecar());
        // M15 stage sidecars are not equality-comparable C++ values.
        // On the allowed cache topology both must be absent; with M15
        // active the ordinary full renderer must preserve the genuine
        // stage-sidecar identity, domain and capture status.
        const auto& observedCaptures =
            published->stereo_ms_stage_output_sidecars();
        const auto& referenceCaptures =
            oracle.value()->stereo_ms_stage_output_sidecars();
        QCOMPARE(observedCaptures.size(),referenceCaptures.size());
        for (std::size_t i=0;i<observedCaptures.size();++i) {
            const auto& got=observedCaptures[i];
            const auto& expected=referenceCaptures[i];
            QCOMPARE(got.module_instance_id,expected.module_instance_id);
            QCOMPARE(got.chain_revision,expected.chain_revision);
            QCOMPARE(got.realization_id,expected.realization_id);
            QCOMPARE(got.channel_layout,expected.channel_layout);
            QCOMPARE(got.sample_rate_hz,expected.sample_rate_hz);
            QCOMPARE(got.frame_domain_id,expected.frame_domain_id);
            QCOMPARE(got.status,expected.status);
            QCOMPARE(got.requested_begin_frame,expected.requested_begin_frame);
            QCOMPARE(got.requested_end_frame,expected.requested_end_frame);
            QCOMPARE(got.captured_begin_frame,expected.captured_begin_frame);
            QCOMPARE(got.output_lr_frames,expected.output_lr_frames);
            QCOMPARE(got.correlation_status,expected.correlation_status);
            QCOMPARE(got.correlation_windows.size(),
                     expected.correlation_windows.size());
            QCOMPARE(got.side_low_status,expected.side_low_status);
            QCOMPARE(got.side_low_windows.size(),
                     expected.side_low_windows.size());
            QCOMPARE(got.density_status,expected.density_status);
            QCOMPARE(got.density_buckets.size(),
                     expected.density_buckets.size());
        }
        for(std::size_t ch=0;ch<prepared->view().format().channel_count();++ch) {
            const auto got=published->view().channel(ch);
            const auto exp=oracle.value()->view().channel(ch);
            QVERIFY(got&&exp);
            QCOMPARE(got.value()->size(),exp.value()->size());
            for(std::size_t frame=0;frame<got.value()->size();++frame)
                QCOMPARE(std::bit_cast<std::uint64_t>((*got.value())[frame]),
                         std::bit_cast<std::uint64_t>((*exp.value())[frame]));
        }
        QFile evidence{logPath};
        QVERIFY(evidence.open(QIODevice::ReadOnly));
        const auto rows=QString::fromUtf8(evidence.readAll()).split(
            QChar('\n'),Qt::SkipEmptyParts);
        QVERIFY(!rows.isEmpty());
        const auto last=rows.back();
        QVERIFY2(last.contains(
            expectedHit?QStringLiteral("cache_hit=1")
                       :QStringLiteral("cache_hit=0")),qPrintable(last));
        const auto count=QStringLiteral("cache_entries=%1")
            .arg(static_cast<qulonglong>(expectedEntries));
        QVERIFY2(last.contains(count),qPrintable(last));
    };

    execute(false,1); // cold exact oracle, adds one immutable prefix
    auto changed=dsp::StreamingTruePeakLimiterParameters::create(-2.0,6.0,2);
    QVERIFY(changed);
    QVERIFY(live.set_streaming_p2_preview_parameters(*changed.value()));
    execute(true,1); // changed P2 without recomputing upstream
    QVERIFY(live.set_user_bypass(p2Id,true));
    execute(true,1); // bypass retains exact five signatures
    const auto gain=dsp::GainParameters::create(2.5);
    QVERIFY(gain);
    QVERIFY(live.set_gain_parameters(*gain.value()));
    execute(false,2); // second Gain prefix, both within 256 MiB
    QVERIFY(live.set_user_bypass(p2Id,false));
    execute(true,2);
    const auto initialGain=dsp::GainParameters::create(0.0);
    QVERIFY(initialGain);
    QVERIFY(live.set_gain_parameters(*initialGain.value()));
    execute(true,2); // LRU hit after reverting to older Gain state
    QVERIFY(live.set_gain_parameters(*gain.value()));
    execute(true,2); // second prefix still resident
    prepared=make_unit_prepared_result(
        *core::SampleRate::create(48000).value(),0.33,4096);
    execute(false,1); // SOURCE-owner change clears previous entries
    prepared=make_transient_prepared_result(
        *core::SampleRate::create(44100).value(),4096);
    execute(false,1); // 44.1 kHz independent SOURCE/rate
    changed=dsp::StreamingTruePeakLimiterParameters::create(-2.0,4.0,2);
    QVERIFY(changed);
    QVERIFY(live.set_streaming_p2_preview_parameters(*changed.value()));
    execute(true,1); // 44.1 kHz P2 active: fresh bit oracle
    prepared=make_transient_prepared_result(
        *core::SampleRate::create(96000).value(),4096);
    execute(false,1); // 96 kHz independent SOURCE/rate
    QVERIFY(live.set_user_bypass(p2Id,true));
    execute(true,1); // 96 kHz bypass retains verified prefix
    // Active Stereo/M-S captures are genuine telemetry and may not be
    // replaced by a cached no-telemetry prefix.
    const auto msId=id("83200000-0000-4000-8000-000000000014");
    QVERIFY(live.set_user_bypass(msId,false));
    execute(false,1);
    changed=dsp::StreamingTruePeakLimiterParameters::create(-2.0,5.0,2);
    QVERIFY(changed);
    QVERIFY(live.set_streaming_p2_preview_parameters(*changed.value()));
    execute(false,1); // no cache with M15 sidecars
}

void MasteringPreviewControllerTest::testNumericEvidenceFullChainGainAndEq()
{
    auto registry = dsp::ModuleRegistry::create_dsp_package_v1();
    auto chain_id = *core::Uuid::parse("10000000-0000-4000-8000-000000000001").value();
    auto gain_id = *dsp::ModuleInstanceId::from_uuid(*core::Uuid::parse("10000000-0000-4000-8000-000000000010").value()).value();
    auto eq_id = *dsp::ModuleInstanceId::from_uuid(*core::Uuid::parse("10000000-0000-4000-8000-000000000020").value()).value();

    // Gain +6.0 dB (scale = 10^(6/20) ~ 1.99526)
    auto gainParams = dsp::GainParameters::create(+6.0);
    auto eqParams = dsp::ParametricEqParameters::create_legacy_default();

    auto state = MasteringChainState::create(
        *registry.value(), chain_id, gain_id, *gainParams.value(), false, eq_id, *eqParams.value(), false);
    QVERIFY(state);

    auto prepared = make_unit_prepared_result(*core::SampleRate::create(48000).value(), 0.1);
    std::shared_ptr<render::RenderResult> publishedResult;

    MasteringPreviewController controller{
        state.value(),
        [prepared] { return prepared; },
        [&publishedResult](render::RenderResult res) {
            publishedResult = std::make_shared<render::RenderResult>(std::move(res));
            return core::Status::success();
        }
    };

    controller.request_preview();

    for (int i = 0; i < 100 && controller.preview_status() == QStringLiteral("RENDERING"); ++i) {
        QTest::qWait(10);
    }

    QCOMPARE(controller.preview_status(), QStringLiteral("READY"));
    QVERIFY(publishedResult != nullptr);

    // Verify output samples are boosted by Gain (+6 dB ~ 2x)
    auto outSpan = *publishedResult->view().channel(0).value();
    const double expectedBoost = 0.1 * std::pow(10.0, 6.0 / 20.0);
    QVERIFY(std::abs(outSpan[0] - expectedBoost) < 1e-3);
}

void MasteringPreviewControllerTest::testFourDispositionPermutations()
{
    auto registry = dsp::ModuleRegistry::create_dsp_package_v1();
    auto chain_id = *core::Uuid::parse("10000000-0000-4000-8000-000000000001").value();
    auto gain_id = *dsp::ModuleInstanceId::from_uuid(*core::Uuid::parse("10000000-0000-4000-8000-000000000010").value()).value();
    auto eq_id = *dsp::ModuleInstanceId::from_uuid(*core::Uuid::parse("10000000-0000-4000-8000-000000000020").value()).value();
    auto state = MasteringChainState::create_default(*registry.value(), chain_id, gain_id, eq_id);
    QVERIFY(state);

    auto prepared = make_unit_prepared_result();
    std::shared_ptr<render::RenderResult> published;

    MasteringPreviewController controller{
        state.value(),
        [prepared] { return prepared; },
        [&published](render::RenderResult res) {
            published = std::make_shared<render::RenderResult>(std::move(res));
            return core::Status::success();
        }
    };

    auto runPreview = [&]() {
        published.reset();
        controller.request_preview();
        for (int i = 0; i < 100 && controller.preview_status() == QStringLiteral("RENDERING"); ++i) {
            QTest::qWait(10);
        }
        QCOMPARE(controller.preview_status(), QStringLiteral("READY"));
        QVERIFY(published != nullptr);
    };

    // 1. Both active
    QVERIFY(state.value()->set_user_bypass(gain_id, false));
    QVERIFY(state.value()->set_user_bypass(eq_id, false));
    runPreview();
    QCOMPARE(published->signatures()[0].disposition, render::ModuleExecutionDisposition::PROCESSED);
    QCOMPARE(published->signatures()[1].disposition, render::ModuleExecutionDisposition::PROCESSED);

    // 2. Gain bypassed + EQ active
    QVERIFY(state.value()->set_user_bypass(gain_id, true));
    QVERIFY(state.value()->set_user_bypass(eq_id, false));
    runPreview();
    QCOMPARE(published->signatures()[0].disposition, render::ModuleExecutionDisposition::BYPASS_IDENTITY);
    QCOMPARE(published->signatures()[1].disposition, render::ModuleExecutionDisposition::PROCESSED);

    // 3. Gain active + EQ bypassed
    QVERIFY(state.value()->set_user_bypass(gain_id, false));
    QVERIFY(state.value()->set_user_bypass(eq_id, true));
    runPreview();
    QCOMPARE(published->signatures()[0].disposition, render::ModuleExecutionDisposition::PROCESSED);
    QCOMPARE(published->signatures()[1].disposition, render::ModuleExecutionDisposition::BYPASS_IDENTITY);

    // 4. Both bypassed
    QVERIFY(state.value()->set_user_bypass(gain_id, true));
    QVERIFY(state.value()->set_user_bypass(eq_id, true));
    runPreview();
    QCOMPARE(published->signatures()[0].disposition, render::ModuleExecutionDisposition::BYPASS_IDENTITY);
    QCOMPARE(published->signatures()[1].disposition, render::ModuleExecutionDisposition::BYPASS_IDENTITY);
}

void MasteringPreviewControllerTest::testStaleJobRejection()
{
    auto registry = dsp::ModuleRegistry::create_dsp_package_v1();
    auto chain_id = *core::Uuid::parse("10000000-0000-4000-8000-000000000001").value();
    auto gain_id = *dsp::ModuleInstanceId::from_uuid(*core::Uuid::parse("10000000-0000-4000-8000-000000000010").value()).value();
    auto eq_id = *dsp::ModuleInstanceId::from_uuid(*core::Uuid::parse("10000000-0000-4000-8000-000000000020").value()).value();
    auto state = MasteringChainState::create_default(*registry.value(), chain_id, gain_id, eq_id);
    QVERIFY(state);

    auto prepared = make_unit_prepared_result();
    std::vector<std::uint64_t> publishedGenerations;

    std::atomic<bool> blockJob1{true};
    std::mutex cvMutex;
    std::condition_variable cv;
    std::atomic<int> executorCalls{0};
    MasteringPreviewController controller{
        state.value(),
        [prepared] { return prepared; },
        [&publishedGenerations](render::RenderResult res) {
            publishedGenerations.push_back(res.chain_revision());
            return core::Status::success();
        }
    };

    controller.set_preview_executor([&](const MasteringPreviewController::PreviewJob& job) {
        const int callNum = ++executorCalls;
        if (callNum == 1) { // Job 1 blocks
            std::unique_lock lock{cvMutex};
            if(!cv.wait_for(lock,std::chrono::seconds(5),[&] { return !blockJob1.load(); }))
                return core::Result<render::RenderResult>::failure(core::Error{
                    core::ErrorCode::InvalidState,"TEST_PREVIEW_GATE_TIMEOUT"});
        }
        auto reg = dsp::ModuleRegistry::create_dsp_package_v1();
        auto request = render::RenderRequest::create(
            job.preparedSnapshot->view(), job.preparedSnapshot->view().absolute_range(),
            job.chain, job.bindings, *core::FrameCount::create(7).value());
        return render::render_preview(*request.value(), *reg.value());
    });

    const auto activity=std::make_shared<std::atomic<bool>>(true);
    controller.bind_rp_intervention_activity(activity);
    const auto initial=controller.preview_generation();
    controller.request_preview();
    QCOMPARE(controller.preview_generation(),initial);
    QVERIFY(!controller.native_work_outstanding());
    activity->store(false,std::memory_order_release);
    // 1. Trigger Job 1
    controller.request_preview();
    QVERIFY(controller.native_work_outstanding());

    QTRY_VERIFY_WITH_TIMEOUT(executorCalls.load()>=1,3000);

    // A competing request must not cancel the actual worker or consume a
    // generation while RP owns the admission lane.
    activity->store(true,std::memory_order_release);
    const auto first=controller.preview_generation();
    controller.request_preview();
    QCOMPARE(controller.preview_generation(),first);
    QCOMPARE(executorCalls.load(),1);
    QVERIFY(controller.native_work_outstanding());
    activity->store(false,std::memory_order_release);
    // 2. Trigger Job 2 (advances generation)
    controller.request_preview();

    // 3. Unblock Job 1
    {
        const std::scoped_lock lock{cvMutex};
        blockJob1 = false;
    }
    cv.notify_all();

    for (int i = 0; i < 100 && controller.preview_status() == QStringLiteral("RENDERING"); ++i) {
        QTest::qWait(10);
    }

    QCOMPARE(controller.preview_status(), QStringLiteral("READY"));
    QTRY_VERIFY(!controller.native_work_outstanding());
    QCOMPARE(controller.stale_results_discarded(), 1U);
    QCOMPARE(publishedGenerations.size(), std::size_t{1});
}

void MasteringPreviewControllerTest::testStaleSourceSwitchRejectedEvenWithoutNewGeneration()
{
    auto registry = dsp::ModuleRegistry::create_dsp_package_v1();
    auto chain_id = *core::Uuid::parse("10000000-0000-4000-8000-000000000001").value();
    auto gain_id = *dsp::ModuleInstanceId::from_uuid(
        *core::Uuid::parse("10000000-0000-4000-8000-000000000010").value()).value();
    auto eq_id = *dsp::ModuleInstanceId::from_uuid(
        *core::Uuid::parse("10000000-0000-4000-8000-000000000020").value()).value();
    auto state = MasteringChainState::create_default(*registry.value(), chain_id, gain_id, eq_id);
    QVERIFY(state);
    auto original = make_unit_prepared_result();
    auto replacement = make_unit_prepared_result();
    std::shared_ptr<render::RenderResult> selected = original;
    int publishCount = 0;
    std::atomic<bool> unblock{false};
    std::atomic<int> entered{0};
    std::mutex gate;
    std::condition_variable cv;
    MasteringPreviewController controller{
        state.value(),
        [&selected] { return selected; },
        [&publishCount](render::RenderResult) {
            ++publishCount;
            return core::Status::success();
        }
    };
    controller.set_preview_executor([&](const MasteringPreviewController::PreviewJob& job) {
        ++entered;
        std::unique_lock lock(gate);
        if(!cv.wait_for(lock,std::chrono::seconds(5),[&] { return unblock.load(); }))
            return core::Result<render::RenderResult>::failure(core::Error{
                core::ErrorCode::InvalidState,"TEST_PREVIEW_GATE_TIMEOUT"});
        lock.unlock();
        auto reg = dsp::ModuleRegistry::create_dsp_package_v1();
        auto request = render::RenderRequest::create(
            job.preparedSnapshot->view(), job.preparedSnapshot->view().absolute_range(),
            job.chain, job.bindings, *core::FrameCount::create(7).value());
        return render::render_preview(*request.value(), *reg.value());
    });
    controller.request_preview();
    QTRY_VERIFY_WITH_TIMEOUT(entered.load()>0,3000);
    // Source identity changes but no second DSP preview is requested.
    selected = replacement;
    {
        const std::lock_guard<std::mutex> lock(gate);
        unblock=true;
    }
    cv.notify_all();
    QTRY_VERIFY(controller.stale_results_discarded() > 0);
    QCOMPARE(publishCount, 0);
    QCOMPARE(controller.preview_status(),QStringLiteral("IDLE"));
    QCOMPARE(controller.preview_error(),QStringLiteral("PREVIEW_PREPARED_OWNER_CHANGED"));
}

void MasteringPreviewControllerTest::testRpRetiresPreviousPreparedPreviewOnly()
{
    auto registry=dsp::ModuleRegistry::create_dsp_package_v1();
    QVERIFY(registry);
    const auto uuid=[](const char* x){return *core::Uuid::parse(x).value();};
    const auto id=[&](const char* x){return *dsp::ModuleInstanceId::from_uuid(uuid(x)).value();};
    auto state=MasteringChainState::create_default(*registry.value(),
        uuid("ae380000-0000-4000-8000-000000000001"),
        id("ae380000-0000-4000-8000-000000000002"),
        id("ae380000-0000-4000-8000-000000000003"));
    QVERIFY(state);
    const auto original=make_unit_prepared_result();
    const auto replacement=make_unit_prepared_result(*core::SampleRate::create(48000).value(),0.25);
    std::shared_ptr<render::RenderResult> selected=original,published;
    MasteringPreviewController controller{state.value(),[&selected]{return selected;},
        [&published](render::RenderResult result){
            published=std::make_shared<render::RenderResult>(std::move(result));
            return core::Status::success();
        }};
    controller.set_accepted_processed_provider([&published]{return published;});
    QVERIFY(controller.private_rp_serial_can_replace_prepared(original));
    controller.request_preview();
    QVERIFY(controller.native_work_outstanding());
    QVERIFY(!controller.private_rp_serial_can_replace_prepared(original));
    QTRY_COMPARE_WITH_TIMEOUT(controller.preview_status(),QStringLiteral("READY"),10000);
    QTRY_VERIFY(!controller.native_work_outstanding());
    QVERIFY(controller.private_rp_serial_can_replace_prepared(original));
    QVERIFY(controller.published_preview_matches_current_bindings());
    const auto old=published;
    const auto generation=controller.preview_generation();
    QVERIFY(!controller.private_rp_retire_previous_prepared_preview(original,replacement));
    QCOMPARE(controller.preview_generation(),generation);
    selected=replacement;
    QVERIFY(!controller.private_rp_serial_can_replace_prepared(original));
    QVERIFY(!controller.private_rp_serial_can_replace_prepared(replacement)); // stale accepted owner
    QVERIFY(!controller.published_preview_matches_current_bindings());
    QVERIFY(controller.private_rp_retire_previous_prepared_preview(original,replacement));
    QCOMPARE(controller.preview_generation(),generation+1U);
    QCOMPARE(controller.preview_status(),QStringLiteral("IDLE"));
    QVERIFY(!controller.published_preview_is_exact_owner(old));
    QVERIFY(controller.private_rp_serial_can_replace_prepared(replacement));
    controller.request_preview();
    QTRY_COMPARE_WITH_TIMEOUT(controller.preview_status(),QStringLiteral("READY"),10000);
    QVERIFY(published!=old&&controller.published_preview_matches_current_bindings());
    QVERIFY(!controller.private_rp_retire_previous_prepared_preview(original,replacement));
    QVERIFY(controller.published_preview_matches_current_bindings());
    QTRY_VERIFY(!controller.native_work_outstanding());
    QVERIFY(controller.private_rp_serial_can_replace_prepared(replacement));
    qInfo("AH_SERIAL_PREVIEW_OWNER_PASS idle=1 pending_refused=1 stale_refused=1");
}

void MasteringPreviewControllerTest::testStaleManualEditRejectedWithoutNewGeneration()
{
    auto registry=dsp::ModuleRegistry::create_dsp_package_v1();
    QVERIFY(registry);
    const auto uuid=[](const char* x){return *core::Uuid::parse(x).value();};
    const auto id=[&](const char* x){return *dsp::ModuleInstanceId::from_uuid(uuid(x)).value();};
    const auto gainId=id("ae360000-0000-4000-8000-000000000002");
    auto state=MasteringChainState::create_default(*registry.value(),
        uuid("ae360000-0000-4000-8000-000000000001"),gainId,
        id("ae360000-0000-4000-8000-000000000003"));
    QVERIFY(state);
    auto prepared=make_unit_prepared_result();
    std::atomic<bool> entered{false},unblock{false};
    int published=0;
    MasteringPreviewController controller{state.value(),[prepared]{return prepared;},
        [&published](render::RenderResult){++published;return core::Status::success();}};
    controller.set_preview_executor([&](const MasteringPreviewController::PreviewJob& job){
        entered=true;
        const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(5);
        while(!unblock.load()&&std::chrono::steady_clock::now()<deadline)
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        if(!unblock.load())return core::Result<render::RenderResult>::failure(core::Error{
            core::ErrorCode::InvalidState,"TEST_PREVIEW_GATE_TIMEOUT"});
        auto req=render::RenderRequest::create(job.preparedSnapshot->view(),
            job.preparedSnapshot->view().absolute_range(),job.chain,job.bindings,
            *core::FrameCount::create(7).value());
        return render::render_preview(*req.value(),*job.registry);
    });
    controller.request_preview();
    QTRY_VERIFY_WITH_TIMEOUT(entered.load(),3000);
    const auto gain=dsp::GainParameters::create(-3.0);
    QVERIFY(gain);
    QVERIFY(state.value()->set_gain_parameters(*gain.value()));
    unblock=true;
    QTRY_COMPARE_WITH_TIMEOUT(controller.preview_status(),QStringLiteral("IDLE"),10000);
    QCOMPARE(controller.preview_error(),QStringLiteral("PREVIEW_MANUAL_OWNER_CHANGED"));
    QCOMPARE(published,0);
    QCOMPARE(controller.stale_results_discarded(),1U);
    controller.request_preview();
    QTRY_COMPARE_WITH_TIMEOUT(controller.preview_status(),QStringLiteral("READY"),10000);
    QCOMPARE(published,1);
}

void MasteringPreviewControllerTest::testPreviewExecutorReplacementDuringRender()
{
    auto registry=dsp::ModuleRegistry::create_dsp_package_v1();
    QVERIFY(registry);
    const auto uuid=[](const char* x){return *core::Uuid::parse(x).value();};
    const auto id=[&](const char* x){return *dsp::ModuleInstanceId::from_uuid(uuid(x)).value();};
    auto state=MasteringChainState::create_default(*registry.value(),
        uuid("ae370000-0000-4000-8000-000000000001"),
        id("ae370000-0000-4000-8000-000000000002"),
        id("ae370000-0000-4000-8000-000000000003"));
    QVERIFY(state);
    auto prepared=make_unit_prepared_result();
    std::atomic<bool> release{false};
    std::atomic<int> oldCalls{0},newCalls{0};
    std::atomic<bool> oldCancelled{false},newCancelled{true};
    int published=0;
    MasteringPreviewController controller{state.value(),[prepared]{return prepared;},
        [&published](render::RenderResult){++published;return core::Status::success();}};
    const auto renderJob=[](const MasteringPreviewController::PreviewJob& job){
        const auto req=render::RenderRequest::create(job.preparedSnapshot->view(),
            job.preparedSnapshot->view().absolute_range(),job.chain,job.bindings,
            *core::FrameCount::create(7).value());
        return render::render_preview(*req.value(),*job.registry);
    };
    controller.set_preview_executor([&,renderJob](const MasteringPreviewController::PreviewJob& job){
        ++oldCalls;
        const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(5);
        while(!release.load()&&std::chrono::steady_clock::now()<deadline)
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        if(!release.load())return core::Result<render::RenderResult>::failure(core::Error{
            core::ErrorCode::InvalidState,"TEST_PREVIEW_GATE_TIMEOUT"});
        oldCancelled=job.cancellation&&job.cancellation->load(std::memory_order_acquire);
        return renderJob(job);
    });
    controller.request_preview();
    QTRY_COMPARE_WITH_TIMEOUT(oldCalls.load(),1,3000);
    controller.set_preview_executor([&,renderJob](const MasteringPreviewController::PreviewJob& job){
        ++newCalls;
        newCancelled=!job.cancellation||job.cancellation->load(std::memory_order_acquire);
        return renderJob(job);
    });
    controller.request_preview();
    release=true;
    QTRY_COMPARE_WITH_TIMEOUT(controller.preview_status(),QStringLiteral("READY"),10000);
    QCOMPARE(oldCalls.load(),1);
    QCOMPARE(newCalls.load(),1);
    QVERIFY(oldCancelled.load());
    QVERIFY(!newCancelled.load());
    QCOMPARE(published,1);
    QCOMPARE(controller.stale_results_discarded(),1U);
}

void MasteringPreviewControllerTest::testPreviewDestructionDrainsWorkerWithoutPublishing()
{
    auto registry=dsp::ModuleRegistry::create_dsp_package_v1();
    QVERIFY(registry);
    const auto uuid=[](const char* x){return *core::Uuid::parse(x).value();};
    const auto id=[&](const char* x){return *dsp::ModuleInstanceId::from_uuid(uuid(x)).value();};
    auto state=MasteringChainState::create_default(*registry.value(),
        uuid("ae380000-0000-4000-8000-000000000001"),
        id("ae380000-0000-4000-8000-000000000002"),
        id("ae380000-0000-4000-8000-000000000003"));
    QVERIFY(state);
    auto prepared=make_unit_prepared_result();
    std::atomic<bool> release{false};
    std::atomic<int> entered{0},finished{0};
    std::atomic<bool> observedCancellation{false};
    int published=0;
    auto controller=std::make_unique<MasteringPreviewController>(state.value(),
        [prepared]{return prepared;},
        [&published](render::RenderResult){++published;return core::Status::success();});
    controller->set_preview_executor([&](const MasteringPreviewController::PreviewJob& job){
        ++entered;
        const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(5);
        while(!release.load()&&std::chrono::steady_clock::now()<deadline)
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        observedCancellation=job.cancellation&&job.cancellation->load(std::memory_order_acquire);
        auto req=render::RenderRequest::create(job.preparedSnapshot->view(),
            job.preparedSnapshot->view().absolute_range(),job.chain,job.bindings,
            *core::FrameCount::create(7).value());
        auto result=render::render_preview(*req.value(),*job.registry);
        ++finished;return result;
    });
    controller->request_preview();
    QTRY_COMPARE_WITH_TIMEOUT(entered.load(),1,3000);
    // No superseding request here: cancellation must originate in teardown.
    // Release from a non-Qt thread while the owner synchronously destroys.
    std::jthread unblocker([&]{
        std::this_thread::sleep_for(std::chrono::milliseconds(30));
        release=true;
    });
    controller.reset();
    QCOMPARE(finished.load(),entered.load());
    QCOMPARE(entered.load(),1);
    QVERIFY(observedCancellation.load());
    QTest::qWait(10);
    QCOMPARE(published,0);
}

void MasteringPreviewControllerTest::testRenderFailurePreservesLastGoodAudio()
{
    auto registry = dsp::ModuleRegistry::create_dsp_package_v1();
    auto chain_id = *core::Uuid::parse("10000000-0000-4000-8000-000000000001").value();
    auto gain_id = *dsp::ModuleInstanceId::from_uuid(*core::Uuid::parse("10000000-0000-4000-8000-000000000010").value()).value();
    auto eq_id = *dsp::ModuleInstanceId::from_uuid(*core::Uuid::parse("10000000-0000-4000-8000-000000000020").value()).value();
    auto state = MasteringChainState::create_default(*registry.value(), chain_id, gain_id, eq_id);
    QVERIFY(state);

    auto prepared = make_unit_prepared_result();
    int publishCount = 0;
    std::atomic<bool> failNext{false};

    MasteringPreviewController controller{
        state.value(),
        [prepared] { return prepared; },
        [&publishCount](render::RenderResult) {
            ++publishCount;
            return core::Status::success();
        }
    };

    controller.set_preview_executor([prepared, &failNext](const MasteringPreviewController::PreviewJob& job) {
        if (failNext.load()) {
            return core::Result<render::RenderResult>::failure(core::Error{
                core::ErrorCode::InvalidState, "Simulated render error."});
        }
        auto reg = dsp::ModuleRegistry::create_dsp_package_v1();
        auto request = render::RenderRequest::create(
            job.preparedSnapshot->view(), job.preparedSnapshot->view().absolute_range(),
            job.chain, job.bindings, *core::FrameCount::create(7).value());
        return render::render_preview(*request.value(), *reg.value());
    });

    // Good render
    controller.request_preview();
    for (int i = 0; i < 100 && controller.preview_status() == QStringLiteral("RENDERING"); ++i) {
        QTest::qWait(10);
    }
    QCOMPARE(controller.preview_status(), QStringLiteral("READY"));
    QCOMPARE(publishCount, 1);

    // Failed render
    failNext = true;
    controller.request_preview();
    for (int i = 0; i < 100 && controller.preview_status() == QStringLiteral("RENDERING"); ++i) {
        QTest::qWait(10);
    }
    QCOMPARE(controller.preview_status(), QStringLiteral("ERROR"));
    QCOMPARE(publishCount, 1); // Publisher not called on failure
    QVERIFY(!controller.preview_error().isEmpty());
}

void MasteringPreviewControllerTest::testPublisherFailureReportsErrorWithoutCorruptingState()
{
    auto registry = dsp::ModuleRegistry::create_dsp_package_v1();
    auto chain_id = *core::Uuid::parse("10000000-0000-4000-8000-000000000001").value();
    auto gain_id = *dsp::ModuleInstanceId::from_uuid(*core::Uuid::parse("10000000-0000-4000-8000-000000000010").value()).value();
    auto eq_id = *dsp::ModuleInstanceId::from_uuid(*core::Uuid::parse("10000000-0000-4000-8000-000000000020").value()).value();
    auto state = MasteringChainState::create_default(*registry.value(), chain_id, gain_id, eq_id);
    QVERIFY(state);

    auto prepared = make_unit_prepared_result();

    MasteringPreviewController controller{
        state.value(),
        [prepared] { return prepared; },
        [](render::RenderResult) {
            return core::Status::failure(core::Error{
                core::ErrorCode::InvalidArgument, "Publisher rejected candidate."});
        }
    };

    controller.request_preview();
    for (int i = 0; i < 100 && controller.preview_status() == QStringLiteral("RENDERING"); ++i) {
        QTest::qWait(10);
    }

    QCOMPARE(controller.preview_status(), QStringLiteral("ERROR"));
    QCOMPARE(controller.preview_error(), QStringLiteral("Publisher rejected candidate."));

    // State remains valid and active
    QCOMPARE(state.value()->gain_parameters().gain_db(), 0.0);
}

void MasteringPreviewControllerTest::testM12OptInTicketFencesAcceptedPCM()
{
    auto registry=dsp::ModuleRegistry::create_dsp_package_v1();
    QVERIFY(registry);
    const auto chainId=*core::Uuid::parse(
        "e4000000-0000-4000-8000-000000000001").value();
    const auto gainId=*dsp::ModuleInstanceId::from_uuid(
        *core::Uuid::parse(
            "e4000000-0000-4000-8000-000000000002").value()).value();
    const auto eqId=*dsp::ModuleInstanceId::from_uuid(
        *core::Uuid::parse(
            "e4000000-0000-4000-8000-000000000003").value()).value();
    auto state=MasteringChainState::create_default(
        *registry.value(),chainId,gainId,eqId);
    QVERIFY(state);
    auto prepared=make_unit_prepared_result();
    std::shared_ptr<render::RenderResult> accepted;
    MasteringPreviewController controller{
        state.value(),[prepared]{return prepared;},
        [&accepted](render::RenderResult candidate){
            accepted=std::make_shared<render::RenderResult>(
                std::move(candidate));
            return core::Status::success();
        }};
    controller.set_accepted_processed_provider(
        [&accepted]{return accepted;});
    controller.request_preview();
    QTRY_COMPARE(controller.preview_status(),QStringLiteral("READY"));
    QVERIFY(controller.published_preview_matches_current_bindings());
    // The source PREPARED PCM is an independent immutable input owner.
    // No extra preview request is needed to invalidate a stale M21
    // PROCESSED analysis after Source replacement.
    const auto unrelatedPreparedAtReady=make_unit_prepared_result();
    controller.set_snapshot_provider(
        [unrelatedPreparedAtReady]{return unrelatedPreparedAtReady;});
    QVERIFY(!controller.published_preview_matches_current_bindings());
    controller.set_snapshot_provider([prepared]{return prepared;});
    QVERIFY(controller.published_preview_matches_current_bindings());
    const auto priorGeneration=controller.preview_generation();
    const auto oldPCM=accepted;

    // An unissued/invalid M12 ticket must take precedence over any
    // synthetic PreviewExecutor and cannot publish a MANUAL-only stand-in.
    auto invalidTicket=std::make_shared<const
        l3_automatch::m12_frozen::M12ImmutableProductPreviewTicket>();
    controller.set_private_m12_product_preview_ticket(invalidTicket);
    QVERIFY(controller.has_private_m12_product_preview_ticket());
    QCOMPARE(controller.preview_generation(),priorGeneration+1U);
    QCOMPARE(controller.preview_status(),QStringLiteral("IDLE"));
    QVERIFY(!controller.published_preview_matches_current_bindings());
    controller.set_preview_executor(
        [](const MasteringPreviewController::PreviewJob&)
          ->core::Result<render::RenderResult> {
            return core::Result<render::RenderResult>::failure(
                core::Error{core::ErrorCode::InvalidState,
                            "MUST_NOT_BYPASS_M12_TICKET"});
        });
    controller.request_preview();
    QTRY_COMPARE(controller.preview_status(),QStringLiteral("ERROR"));
    QVERIFY(accepted==oldPCM);
    QVERIFY(!controller.published_preview_matches_current_bindings());

    // A parameter-only MANUAL edit may not request a new generation:
    // post-render Qt delivery must STILL revalidate the original job
    // bindings, before publishing even a failed (or formerly valid) result.
    // The Qt event loop is not pumped between request and mutation, so
    // the observed callback necessarily sees the changed Product owner.
    const auto staleBefore=controller.stale_results_discarded();
    const auto oldChainRevision=state.value()->chain().revision();
    controller.request_preview();
    const auto revisedGain=dsp::GainParameters::create(-3.25);
    QVERIFY(revisedGain);
    QVERIFY(state.value()->set_gain_parameters(*revisedGain.value()));
    QCOMPARE(state.value()->chain().revision(),oldChainRevision);
    QTRY_VERIFY(controller.stale_results_discarded()>staleBefore);
    QCOMPARE(controller.preview_status(),QStringLiteral("IDLE"));
    QVERIFY(accepted==oldPCM);
    QVERIFY(!controller.published_preview_matches_current_bindings());

    // A populated linked Product ticket must refuse parameter-only
    // changes SYNCHRONOUSLY on the Qt owner without queueing a costly
    // REF/P2 DSP job. Its MANUAL graph revision does not need to change.
    // The dummy replay pointer stays absent: this is deliberately a
    // pre-worker owner test, not a fake materialization or M13 receipt.
    auto guarded=std::make_shared<
        l3_automatch::m12_frozen::M12ImmutableProductPreviewTicket>();
    const auto currentNodes=state.value()->chain().instances();
    guarded->exact_manual_nodes.assign(
        currentNodes.begin(),currentNodes.end());
    guarded->exact_manual_bindings=state.value()->execution_bindings();
    guarded->exact_prepared_owner=prepared;
    guarded->exact_manual_chain_revision=
        state.value()->chain().revision();
    controller.set_private_m12_product_preview_ticket(guarded);
    const auto guardedGeneration=controller.preview_generation();
    const auto guardedStale=controller.stale_results_discarded();
    const auto ownerRevision=state.value()->chain().revision();
    const auto newerGain=dsp::GainParameters::create(-4.5);
    QVERIFY(newerGain);
    QVERIFY(state.value()->set_gain_parameters(*newerGain.value()));
    QCOMPARE(state.value()->chain().revision(),ownerRevision);
    controller.request_preview();
    QCOMPARE(controller.preview_generation(),guardedGeneration+1U);
    QCOMPARE(controller.preview_status(),QStringLiteral("ERROR"));
    QCOMPARE(controller.preview_error(),QStringLiteral(
        "L3_M12_LINKED_PREVIEW_MANUAL_OR_PREPARED_CHANGED"));
    QCOMPARE(controller.stale_results_discarded(),guardedStale);
    QVERIFY(accepted==oldPCM);
    QVERIFY(controller.has_private_m12_product_preview_ticket());
    QVERIFY(!controller.published_preview_matches_current_bindings());

    // Restoring the MANUAL parameters is not enough when the physical
    // PREPARED realization has been replaced by a different owner with
    // indistinguishable PCM content and the same sample-rate geometry.
    QVERIFY(state.value()->set_gain_parameters(*revisedGain.value()));
    const auto unrelatedPrepared=make_unit_prepared_result();
    controller.set_snapshot_provider(
        [unrelatedPrepared]{return unrelatedPrepared;});
    const auto priorPreparedGeneration=controller.preview_generation();
    controller.request_preview();
    QCOMPARE(controller.preview_generation(),priorPreparedGeneration+1U);
    QCOMPARE(controller.preview_status(),QStringLiteral("ERROR"));
    QCOMPARE(controller.preview_error(),QStringLiteral(
        "L3_M12_LINKED_PREVIEW_MANUAL_OR_PREPARED_CHANGED"));
    QVERIFY(accepted==oldPCM);

    // Explicitly clearing the opt-in restores the unchanged ordinary
    // MANUAL preview path. No REF_LINKED adoption was ever authorized.
    controller.set_snapshot_provider([prepared]{return prepared;});
    controller.set_private_m12_product_preview_ticket({});
    QVERIFY(!controller.has_private_m12_product_preview_ticket());
    QCOMPARE(controller.preview_status(),QStringLiteral("IDLE"));
    controller.set_preview_executor({});
    controller.request_preview();
    QTRY_COMPARE(controller.preview_status(),QStringLiteral("READY"));
    QVERIFY(controller.published_preview_matches_current_bindings());
    // Enabled/bypass flags can change a module's sound without changing
    // its typed parameter bindings. The accepted PCM must not be
    // treated as current even if every execution binding is identical.
    const auto oldBindings=state.value()->execution_bindings();
    QVERIFY(state.value()->set_user_bypass(gainId,true));
    QVERIFY(state.value()->execution_bindings()==oldBindings);
    QVERIFY(!controller.published_preview_matches_current_bindings());
    controller.request_preview();
    QTRY_COMPARE(controller.preview_status(),QStringLiteral("READY"));
    QVERIFY(controller.published_preview_matches_current_bindings());
}

void MasteringPreviewControllerTest::
testM12ExtendedRefRegistryPreservesProductManualOwner()
{
    // A real Product MANUAL chain may have a base registry, while the
    // calculated REF segment needs the opt-in offline DSP factories.
    // Those registry pointers are intentionally different.
    auto base=dsp::ModuleRegistry::create_dsp_package_v1();
    QVERIFY(base);
    const auto id=[](const char* s) {
        return *core::Uuid::parse(s).value();
    };
    const auto module_id=[&](const char* s) {
        return *dsp::ModuleInstanceId::from_uuid(id(s)).value();
    };
    const auto chainId=id("ec000000-0000-4000-8000-000000000001");
    const auto gainId=module_id("ec000000-0000-4000-8000-000000000002");
    const auto eqId=module_id("ec000000-0000-4000-8000-000000000003");
    auto state=MasteringChainState::create_default(
        *base.value(),chainId,gainId,eqId);
    QVERIFY(state);
    auto manualRegistry=state.value()->registry_snapshot();
    auto withDynamic=dsp::ModuleRegistry::with_dynamic_eq_offline(
        *manualRegistry);
    QVERIFY(withDynamic);
    auto withTransient=dsp::ModuleRegistry::with_transient_shaper_offline(
        std::move(*withDynamic.value()));
    QVERIFY(withTransient);
    auto withP2=dsp::ModuleRegistry::with_streaming_true_peak_automatch(*withTransient.value());
    QVERIFY(withP2);
    auto extended=std::make_shared<const dsp::ModuleRegistry>(
        std::move(*withP2.value()));
    QVERIFY(manualRegistry!=extended);
    auto prepared=make_transient_prepared_result(
        *core::SampleRate::create(48000).value(),4800);
    auto bindings=state.value()->execution_bindings();
    namespace m=l3_automatch::m12_frozen;
    m::AcceptedPlanAndOwner plan{
        id("ec000000-0000-4000-8000-000000000004"),
        id("ec000000-0000-4000-8000-000000000005"),
        "exact-plan-checksum","exact-winner-checksum",
        "protected-fixed-checksum","source-ref-scope",11U,
        true,true,true,false};
    auto transient=dsp::TransientShaperParameters::create_default();
    QVERIFY(transient);
    const m::ExactLinkedNode node{
        module_id("ec000000-0000-4000-8000-000000000006"),
        id("ec000000-0000-4000-8000-000000000007"),
        "rgsml.dsp.transient-shaper",*transient.value()};
    const auto limiter=dsp::StreamingTruePeakLimiterParameters::create(-1.5,2.0,5);
    QVERIFY(limiter);
    const m::ExactLinkedNode p2{
        module_id("ec000000-0000-4000-8000-00000000000c"),
        id("ec000000-0000-4000-8000-00000000000d"),
        "rgsml.dsp.streaming-true-peak-limiter",*limiter.value()};
    auto linked=m::stage_exact_m12_native_ref_linked(
        plan,state.value()->chain(),bindings,extended,{node,p2});
    QVERIFY2(linked,linked.error()?linked.error()->message().c_str():"");
    const auto manualNodes=state.value()->chain().instances();
    std::vector<dsp::ModuleInstance> originalNodes(
        manualNodes.begin(),manualNodes.end());
    auto prefix=dsp::ProcessingChain::restore(
        *extended,state.value()->chain().context(),
        state.value()->chain().revision(),std::move(originalNodes));
    QVERIFY(prefix);
    auto replay=std::make_shared<const m::RestoredM12NativeReplayPlan>(
        m::RestoredM12NativeReplayPlan{
            extended,std::move(*prefix.value()),bindings,
            linked.value()->chain,linked.value()->exact_bindings,
            std::nullopt,{},
            id("ec000000-0000-4000-8000-000000000008"),
            id("ec000000-0000-4000-8000-000000000009"),
            id("ec000000-0000-4000-8000-00000000000a"),
            plan.plan_id,
            id("ec000000-0000-4000-8000-00000000000b"),
            plan.exact_plan_content_checksum,
            plan.exact_m10_result_and_topology_checksum,
            plan.exact_m11_fixed_and_protection_checksum,
            plan.exact_source_reference_amount_scope_revision,
            plan.reference_match_controller_id});
    auto ticket=m::prepare_m12_immutable_product_preview_ticket(
        replay,prepared,state.value()->chain(),bindings);
    QVERIFY(ticket);
    auto ownedTicket=std::make_shared<const
        m::M12ImmutableProductPreviewTicket>(std::move(*ticket.value()));
    MasteringPreviewController::PreviewJob cancelledJob{
        1U,prepared,state.value()->chain(),bindings,extended,ownedTicket,{},
        std::make_shared<std::atomic<bool>>(true)};
    const auto cancelled=m::render_m12_exact_product_preview_job(*ownedTicket,cancelledJob,
        *core::FrameCount::create(4096).value());
    QVERIFY(!cancelled);
    QCOMPARE(cancelled.error()->message(),std::string("L3_M12_REPLAY_CANCELLED"));
    std::shared_ptr<render::RenderResult> published;
    MasteringPreviewController controller{
        state.value(),[prepared]{return prepared;},
        [&published](render::RenderResult output) {
            published=std::make_shared<render::RenderResult>(
                std::move(output));
            return core::Status::success();
        }};
    controller.set_accepted_processed_provider(
        [&published]{return published;});
    controller.set_private_m12_product_preview_ticket(ownedTicket);
    QVERIFY(controller.has_private_m12_product_preview_ticket());
    const auto editors=l3_automatch::inspect_current_linked_editors(controller,*state.value());
    QVERIFY(editors&&editors->size()==2U);
    QVERIFY(editors->back().instance.instance_id()==p2.allocated_instance_id);
    const auto projected=l3_automatch::project_linked_editor_parameters(editors->back());
    QCOMPARE(projected.value("ceilingDbTp").toDouble(),-1.5);
    QCOMPARE(projected.value("driveDb").toDouble(),2.0);
    QVERIFY(!projected.value("manualEditable").toBool());
    controller.request_preview();
    QTRY_COMPARE_WITH_TIMEOUT(
        controller.preview_status(),QStringLiteral("READY"),10000);
    QVERIFY(published);
    QVERIFY(controller.published_preview_matches_current_bindings());
    const auto maxBlock=*core::FrameCount::create(4096).value();
    const auto oracle=m::render_restored_m12_full_native_pcm_once(
        *replay,*prepared,maxBlock);
    QVERIFY(oracle);
    const auto actual=published->view();
    const auto expected=oracle.value()->view();
    QCOMPARE(actual.format(),expected.format());
    QCOMPARE(actual.absolute_range(),expected.absolute_range());
    for(std::size_t ch=0;ch<actual.format().channel_count();++ch) {
        const auto a=actual.channel(ch),b=expected.channel(ch);
        QVERIFY(a&&b);
        QCOMPARE(a.value()->size(),b.value()->size());
        for(std::size_t i=0;i<a.value()->size();++i)
            QCOMPARE(std::bit_cast<std::uint64_t>((*a.value())[i]),
                     std::bit_cast<std::uint64_t>((*b.value())[i]));
    }
    // Linked registry opt-in never changes or replaces the Product
    // MANUAL registry; it is exclusively the worker's native factory.
    QVERIFY(state.value()->registry_snapshot()==manualRegistry);
    QVERIFY(replay->registry_owner==extended);
    // A different Product chain STATE pointer is a foreign owner even
    // when it shares the exact registry, IDs, revision and parameters.
    auto twin=MasteringChainState::restore(
        manualRegistry,chainId,state.value()->chain(),
        gainId,state.value()->gain_parameters(),
        eqId,state.value()->parametric_eq_parameters(),
        state.value()->compressor_instance_id(),
        state.value()->compressor_parameters());
    QVERIFY(twin);
    controller.set_chain_state(twin.value());
    QVERIFY(!controller.published_preview_matches_current_bindings());
    const auto priorPCM=published;
    controller.request_preview();
    QCOMPARE(controller.preview_status(),QStringLiteral("ERROR"));
    QCOMPARE(controller.preview_error(),QStringLiteral(
        "L3_M12_LINKED_PREVIEW_MANUAL_OR_PREPARED_CHANGED"));
    QVERIFY(published==priorPCM);
    controller.set_chain_state(state.value());
    controller.request_preview();
    QTRY_COMPARE_WITH_TIMEOUT(
        controller.preview_status(),QStringLiteral("READY"),10000);
    // A different Product MANUAL registry allocation is a new owner,
    // even when its visible nodes/parameters are byte-identical.
    auto replacement=MasteringChainState::create_default(
        *base.value(),chainId,gainId,eqId);
    QVERIFY(replacement);
    state.value()->adopt_chain_after_authorized_project_open(
        std::move(*replacement.value()));
    QVERIFY(state.value()->registry_snapshot()!=manualRegistry);
    const auto acceptedOldPCM=published;
    controller.request_preview();
    QCOMPARE(controller.preview_status(),QStringLiteral("ERROR"));
    QCOMPARE(controller.preview_error(),QStringLiteral(
        "L3_M12_LINKED_PREVIEW_MANUAL_OR_PREPARED_CHANGED"));
    QVERIFY(published==acceptedOldPCM);
    controller.set_private_m12_product_preview_ticket({});
    controller.request_preview();
    QTRY_COMPARE_WITH_TIMEOUT(
        controller.preview_status(),QStringLiteral("READY"),10000);
}

void MasteringPreviewControllerTest::testPreparedInputRemainsImmutable()
{
    auto registry = dsp::ModuleRegistry::create_dsp_package_v1();
    auto chain_id = *core::Uuid::parse("10000000-0000-4000-8000-000000000001").value();
    auto gain_id = *dsp::ModuleInstanceId::from_uuid(*core::Uuid::parse("10000000-0000-4000-8000-000000000010").value()).value();
    auto eq_id = *dsp::ModuleInstanceId::from_uuid(*core::Uuid::parse("10000000-0000-4000-8000-000000000020").value()).value();
    auto state = MasteringChainState::create_default(*registry.value(), chain_id, gain_id, eq_id);
    QVERIFY(state);

    auto prepared = make_unit_prepared_result(*core::SampleRate::create(48000).value(), 0.333);
    const auto channel0Before = *prepared->view().channel(0).value();
    std::vector<double> samplesBefore(channel0Before.begin(), channel0Before.end());

    MasteringPreviewController controller{
        state.value(),
        [prepared] { return prepared; },
        [](render::RenderResult) { return core::Status::success(); }
    };

    controller.request_preview();
    for (int i = 0; i < 100 && controller.preview_status() == QStringLiteral("RENDERING"); ++i) {
        QTest::qWait(10);
    }

    const auto channel0After = *prepared->view().channel(0).value();
    for (std::size_t i = 0; i < samplesBefore.size(); ++i) {
        QCOMPARE(channel0After[i], samplesBefore[i]);
    }
}

}  // namespace
}  // namespace rgsml::tests

QTEST_MAIN(rgsml::tests::MasteringPreviewControllerTest)

#include "test_mastering_preview_controller.moc"
