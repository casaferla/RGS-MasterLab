#include "audition_region_view_model.hpp"
#include "internal/m18_product_controller_binding.hpp"
#include "internal/rp_raw_dc_owner_request.hpp"
#include "internal/rp_raw_dc_snapshot_job.hpp"
#include "internal/rp_dehum_h1_snapshot_job.hpp"
#include "internal/rp_dehum_h1_coordinator.hpp"
#include "internal/rp_dehum_h1_projection.hpp"
#include "internal/rp_dc_analysis_coordinator.hpp"
#include "internal/rp_dc_correction_candidate.hpp"
#include "internal/rp_dc_repair_coordinator.hpp"
#include "internal/rp_dc_restoration_projection.hpp"
#include "internal/rp_applied_visual_coverage.hpp"
#include "internal/rp_dc_persistence_recipe.hpp"
#include "internal/rp_dc_reopen_job.hpp"
#include "internal/rp_dc_reopen_coordinator.hpp"
#include "internal/rp_pcm_memory_policy.hpp"
#include "internal/rp_pcm_phase_admission.hpp"
#include "internal/rp_pcm_lifetime_tracker.hpp"
#include "internal/rp_raw_allocation_coordinator.hpp"
#include "internal/rp_product_raw_session.hpp"
#include "internal/rp_dehum_gq_leased_study.hpp"
#include "internal/rp_dehum_ap2_leased_pair.hpp"
#include "internal/rp_dehum_gq_native_tap.hpp"
#include "internal/rp_dehum_gq_native_study.hpp"
#include "internal/rp_dehum_gq_coordinator.hpp"
#include "internal/rp_dehum_ap2_coordinator.hpp"
#include "internal/rp_dehum_finite_transport.hpp"
#include "internal/rp_dehum_stage_preflight.hpp"
#include "internal/rp_dehum_stage_coordinator.hpp"
#include "internal/rp_private_serial_closure.hpp"
#include "audition_source_selector.hpp"
#include "gold_selection_view_model.hpp"
#include "playback_transport_view_model.hpp"
#include "source_selection_view_model.hpp"

#include "../audio/wav_test_support.hpp"
#include "../platform/fake_playback_service.hpp"

#include <rgsml/audio/audio_buffer.hpp>
#include <rgsml/dsp/compressor_parameters.hpp>
#include <rgsml/dsp/dehum_p1_p3_preflight.hpp>
#include <rgsml/dsp/dehum_t1_geometry.hpp>
#include <rgsml/dsp/declip_h10_geometry.hpp>
#include <rgsml/dsp/module_registry.hpp>
#include <rgsml/dsp/processing_chain.hpp>
#include <rgsml/platform/windows/windows_resource_reader.hpp>
#include <rgsml/render/render_preview.hpp>
#include <rgsml/render/render_request.hpp>

#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QTest>
#include <QSignalSpy>
#include <QUrl>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <memory>
#include <optional>
#include <stdexcept>
#include <thread>
#include <vector>

namespace rgsml::tests {
namespace {

// Deterministic paired-service protocol fixture, NOT a device or a DAC.
class DehumFiniteFixturePlayback final : public core::IAudioPlaybackService {
public:
    using Request=platform::windows::InterventionTransportRequest;
    using Action=platform::windows::InterventionTransportAction;
    using Arm=core::AlternatingLoopClock::Arm;
    using Snapshot=platform::windows::InterventionTransportSnapshot;
    using Device=platform::windows::InterventionDeviceBinding;
    FakePlaybackService ordinary;
    std::uint64_t serial{},token{};
    int installedRate{},installedChannels{};
    int installs{},retires{};
    bool refuseRetire{false},deviceLost{false},automaticMode{false},pendingMode{false};
    std::optional<Arm> consumed;
    Arm selected{Arm::without_intervention};
    std::shared_ptr<const void> first,second;
    [[nodiscard]] core::Status prepare(const core::ResourceReference& r)override{return ordinary.prepare(r);}
    [[nodiscard]] core::Status clear()override{return ordinary.clear();}
    [[nodiscard]] core::Status play()override{return ordinary.play();}
    [[nodiscard]] core::Status pause()override{return ordinary.pause();}
    [[nodiscard]] core::Status stop()override{return ordinary.stop();}
    [[nodiscard]] core::Status seek(core::FrameIndex f)override{return ordinary.seek(f);}
    [[nodiscard]] core::Status set_loop(std::optional<core::FrameRange> r)override{return ordinary.set_loop(r);}
    [[nodiscard]] core::Result<core::PlaybackSnapshot> snapshot()const override{return ordinary.snapshot();}
    [[nodiscard]] core::Result<std::uint64_t> prepare_intervention_pair(
        audio::AudioBufferView with,audio::AudioBufferView without,
        std::shared_ptr<const void> a,std::shared_ptr<const void> b,
        std::optional<core::FrameRange> loop,Arm arm,bool automatic,double gain,bool protectLoop=false){
        using R=core::Result<std::uint64_t>;
        if(token||ordinary.state!=core::PlaybackState::NO_SOURCE||!a||!b||loop.has_value()!=protectLoop||automatic!=protectLoop||gain!=1.||
           with.format()!=without.format()||with.absolute_range()!=without.absolute_range())
            return R::failure(core::Error{core::ErrorCode::InvalidState,"fixture install"});
        ++installs;token=++serial;selected=arm;first=std::move(a);second=std::move(b);
        installedRate=static_cast<int>(with.format().sample_rate().value());
        installedChannels=static_cast<int>(with.format().channel_count());
        ordinary.state=core::PlaybackState::STOPPED;ordinary.position=core::FrameIndex{0};
        ordinary.duration=with.frame_count();ordinary.loop=loop;automaticMode=automatic;
        pendingMode=false;consumed.reset();return R::success(token);
    }
    [[nodiscard]] core::Result<Snapshot> intervention_snapshot_if_owned(std::uint64_t expected)const{
        using R=core::Result<Snapshot>;
        if(!token||expected!=token||deviceLost)
            return R::failure(core::Error{core::ErrorCode::InvalidState,"fixture snapshot"});
        const Device device{token,"fixture-only",installedRate,installedRate,installedChannels,
            platform::windows::InterventionDeviceEncoding::ieee_f32,1.};
        const bool loop=ordinary.loop.has_value();
        return R::success(Snapshot{*ordinary.snapshot().value(),consumed,automaticMode,pendingMode,
            false,false,loop?std::nullopt:std::optional<Arm>{selected},
            loop?std::nullopt:std::optional<Device>{device},
            loop?std::optional<Device>{device}:std::nullopt});
    }
    [[nodiscard]] core::Status control_intervention_if_owned(std::uint64_t expected,Request r){
        if(token&&expected==token){
            switch(r.action){
            case Action::RETIRE:
                ++retires;if(refuseRetire)break;
                (void)ordinary.clear();token=0;first.reset();second.reset();return core::Status::success();
            case Action::SEEK:return ordinary.seek(r.frame);
            case Action::PLAY:return ordinary.play();
            case Action::PAUSE:return ordinary.pause();
            case Action::STOP:return ordinary.stop();
            case Action::SET_AUTOMATIC:automaticMode=r.automatic;pendingMode=true;return core::Status::success();
            case Action::TOGGLE_ARM:selected=r.arm;if(ordinary.loop)pendingMode=true;return core::Status::success();
            default:break;
            }
        }
        return core::Status::failure(core::Error{core::ErrorCode::InvalidState,"fixture command"});
    }
};

[[nodiscard]] render::RenderResult realization(
    std::int64_t begin, std::int64_t frames,
    std::uint32_t sampleRateHz = 48'000)
{
    auto rate = core::SampleRate::create(sampleRateHz);
    auto format = audio::AudioFormat::create(
        *rate.value(), audio::ChannelLayout::STEREO_LR);
    auto count = core::FrameCount::create(frames);
    auto buffer = audio::AudioBuffer::create(
        *format.value(), audio::FrameDomainId::SOURCE_PROCESSING_RATE,
        core::FrameIndex{begin}, *count.value());
    auto registry = dsp::ModuleRegistry::create_dsp_package_v1();
    auto chain = dsp::ProcessingChain::create(
        *registry.value(),
        dsp::ProcessingChainContext{
            dsp::ProcessingStage::MASTER, dsp::ChainSegment::MANUAL});
    auto request = render::RenderRequest::create(
        buffer.value()->view(), buffer.value()->view().absolute_range(),
        *chain.value(), {}, *core::FrameCount::create(7).value());
    auto result = render::render_preview(*request.value(), *registry.value());
    Q_ASSERT(result);
    return std::move(*result.value());
}

[[nodiscard]] render::RenderResult compressor_realization(
    std::int64_t begin, std::int64_t frames)
{
    auto rate = core::SampleRate::create(48'000);
    auto format = audio::AudioFormat::create(
        *rate.value(), audio::ChannelLayout::STEREO_LR);
    auto count = core::FrameCount::create(frames);
    auto buffer = audio::AudioBuffer::create(
        *format.value(), audio::FrameDomainId::SOURCE_PROCESSING_RATE,
        core::FrameIndex{begin}, *count.value());
    auto registry = dsp::ModuleRegistry::create_dsp_package_v1();
    auto chain = dsp::ProcessingChain::create(
        *registry.value(),
        dsp::ProcessingChainContext{
            dsp::ProcessingStage::MASTER, dsp::ChainSegment::MANUAL});

    const auto uuid =
        core::Uuid::parse("61000000-0000-0000-0000-000000000001");
    Q_ASSERT(uuid);
    const auto compressorId =
        dsp::ModuleInstanceId::from_uuid(*uuid.value());
    Q_ASSERT(compressorId);
    const auto addCompressor = chain.value()->add(
        *compressorId.value(), "rgsml.dsp.compressor", 0);
    Q_ASSERT(addCompressor);

    const auto parameters = dsp::CompressorParameters::create_default();
    Q_ASSERT(parameters);
    auto request = render::RenderRequest::create(
        buffer.value()->view(), buffer.value()->view().absolute_range(),
        *chain.value(),
        {dsp::ModuleExecutionBinding{
            *compressorId.value(), *parameters.value()}},
        *core::FrameCount::create(64).value());
    Q_ASSERT(request);
    auto result = render::render_preview(
        *request.value(), *registry.value());
    Q_ASSERT(result);
    Q_ASSERT(result.value()->compressor_telemetry_sidecar().has_value());
    Q_ASSERT(
        !result.value()->compressor_telemetry_sidecar()
             ->realization_id.has_value());
    return std::move(*result.value());
}

void install_pcm_handler(
    app::PlaybackTransportViewModel& transport,
    FakePlaybackService* service)
{
    transport.set_pcm_prepare_handler(
        [service](
            audio::AudioBufferView view,
            std::shared_ptr<const void>,
            std::optional<core::RealizationId> realizationId) {
            service->state = core::PlaybackState::STOPPED;
            service->position = view.absolute_start_frame();
            service->duration = *core::FrameCount::create(
                view.absolute_end_frame().value()).value();
            service->loop.reset();
            service->audibleRealization = realizationId
                ? core::AudibleRealizationState{
                    core::AudibleHandoffPhase::NEW, realizationId}
                : core::AudibleRealizationState{};
            return core::Status::success();
        });
    transport.set_pcm_handoff_handler(
        [service](
            audio::AudioBufferView view,
            std::shared_ptr<const void>,
            std::optional<core::RealizationId> realizationId) {
            service->duration = *core::FrameCount::create(
                view.absolute_end_frame().value()).value();
            if (service->position == view.absolute_end_frame()) {
                service->position = view.absolute_start_frame();
            }
            service->audibleRealization = realizationId
                ? core::AudibleRealizationState{
                    core::AudibleHandoffPhase::NEW, realizationId}
                : core::AudibleRealizationState{};
            return core::Status::success();
        });
}

[[nodiscard]] QString write_valid_wav(
    QTemporaryDir& directory, const QString& name, std::int64_t seed,
    std::uint32_t sourceRate = 48'000U,
    std::uint16_t channels = 1U)
{
    using namespace wav_support;
    std::vector<std::int64_t> samples(64U);
    for (std::size_t index = 0; index < samples.size(); ++index) {
        samples[index] = (static_cast<std::int64_t>(index) + seed) % 100;
    }
    const auto bytes = make_wav(
        1U, 16U, channels, sourceRate, pcm_payload(samples, 16U));
    const auto path = directory.filePath(name);
    QFile file{path};
    if (!file.open(QIODevice::WriteOnly | QIODevice::NewOnly)
        || file.write(
            reinterpret_cast<const char*>(bytes.data()),
            static_cast<qint64>(bytes.size())) != static_cast<qint64>(bytes.size())) {
        return {};
    }
    file.close();
    return path;
}

[[nodiscard]] core::ResourceReference reference_for(const QString& path)
{
    const auto pathUtf8 = path.toUtf8();
    const auto nameUtf8 = QFileInfo{path}.fileName().toUtf8();
    auto reference = platform::windows::WindowsResourceReader::make_read_reference(
        std::string_view{pathUtf8.constData(), static_cast<std::size_t>(pathUtf8.size())},
        std::string_view{nameUtf8.constData(), static_cast<std::size_t>(nameUtf8.size())});
    Q_ASSERT(reference);
    return std::move(*reference.value());
}

}  // namespace

class AuditionSourceSelectorTest final : public QObject {
    Q_OBJECT

private slots:
    void availabilityCuesSwitchingAndFallbackAreTruthful();
    void rpRawDcObservationUsesDecodedSource();
    void rpRawDcSnapshotJobRejectsStaleOwnerAndRequest();
    void rpRawDcSnapshotJobUsesBoundProductAuthority();
    void rpDcAnalysisCoordinatorExplicitLifecycle();
    void rpRestorationObservationDoesNotClaimRepair();
    void rpDcCorrectionCandidateReservesAndVerifiesWithoutPublication();
    void rpDcRecipeNativeRateAndLayoutMatrix();
    void rpDcReopenStagesNativePairWithoutPublication();
    void rpDcInactiveCommitRejectsStaleAndRetainsOwner();
    void rpDcExclusiveCommitUsesPhysicalFanout();
    void rpDehumStructuralP1P3();
    void rpDehumT1Geometry();
    void rpDeclipH10Geometry();
    void rpDehumScratchSharesExistingLedger();
    void rpDehumH1AsyncStereoLifecycle();
    void rpDehumPartialOwnerMatrix_data();
    void rpDehumPartialOwnerMatrix();
    void rpDcCompanionAdmissionChargesSameLedger();
    void rpChangedCoverageBoundsFragmentedRepairs();
    void rpDcRepairWorkerLifecycle();
    void rpImmutableRawRetentionUsesActualDecode();
    void rpNativePcmMemoryProjectionCountsOnlyNewBytes();
    void rpPcmPhaseAdmissionUsesFreshSharedLedger();
    void rpPcmLeaseSurvivesActualSharedOwners();
    void rpActualSelectorPublishesLeasedRawAndPrepared();
    void rpRawAuditionUsesExactOwnerAndSourceCue();
    void rpParkRestoreRequiresStoppedNativeAudition();
    void rpProductRawPreviewCheckedSourceLifecycle();
    void rpRetainedMarginFollowsRealPcmLifetime();
    void rpRawCoordinatorRefusesUnknownOrInsufficientResources();
    void rpRawAllocationPolicyGuardsActualDecodeAndRender();
    void rpRawDcOwnerRequestUsesSelectedMetadata();
    void rpRawDcBoundProductSourceGeneration();
    void m18GoldClearFallbackRequiresSingleMutationAdmission();
    void m18GoldClearFallbackToProcessedUsesOneAdmission();
    void m18SelectorAdmissionAndPublicationAreNonReentrant();
    void m18SelectorThrowingAdmissionPreservesAuditionAndCanRecover();
    void m18GoldClearQtChangedCannotReinstallGoldDuringPublication();
    void m18GoldViewModelAndSelectorUseOneProductAdmission();
    void m18GoldSelectorOnlyGateRejectsQtReentryAfterSelection();
    void m18GoldOwnGateRejectsReentrantCallbackAndCanRecover();
    void m18RealAuditionGoldRegionControllersShareOneProductEpoch();
    void m18InvalidProcessedCueDoesNotConsumeEpoch();
    void partialRealizationRejectsCueOutsideAbsoluteRange();
    void failedGoldSelectionPreservesPriorGoldAndSourceRealization();
    void failedActiveGoldReplacementRollsBackFileIdentity();
    void referenceLoopReinstalledAfterIndependentTargetSwitch();
    void loopOutsideRealizationIsNotAppliedAndLifecycleClearsBorrowedPcm();
    void playIntentIsRestoredAcrossTargetSwitches();
    void researchP2LivePreparedProcessedSwitchDoesNotStopPlayback();
    void activeProcessedRealizationReplacementPreservesCueAndState();
    void eofCueIsCanonicalizedToRangeBegin();
    void loopRegionIntentPreservedAcrossAuditionRebinds();
    void seamlessProcessedHandoffPreservesStateAndTargetRaces();
    void processedRealizationIdentityIsMonotonicAndFailureAtomic();
    void terminalIdentityReservationChecksOwnersPhaseAndSharedSequence();
    void privateTerminalReturnRestoresExactManualSourceCueAndLoop();
    void terminalActivationIntentCapturesExactPlayingAndPausedSource();
    void processedTelemetryBindsAcceptedRealizationIdentity();
    void initialUnsupportedDeviceOfflineMasterProvenance_data();
    void initialUnsupportedDeviceOfflineMasterProvenance();
};


void AuditionSourceSelectorTest::initialUnsupportedDeviceOfflineMasterProvenance_data()
{
    QTest::addColumn<std::uint32_t>("sourceRate");
    QTest::addColumn<int>("channels");
    // A rejected physical sink must never force SRC, fake a playable
    // realization or block the explicit offline MASTER path at ANY frozen
    // source rate. Keep both supported layouts in the negative oracle.
    for (auto rate : {44'100U,48'000U,88'200U,96'000U,176'400U,192'000U}) {
        for (auto channels : {1,2}) {
            const auto label=QStringLiteral("%1_%2ch").arg(rate).arg(channels);
            QTest::newRow(qPrintable(label)) << rate << channels;
        }
    }
}

void AuditionSourceSelectorTest::initialUnsupportedDeviceOfflineMasterProvenance()
{
    QFETCH(std::uint32_t,sourceRate);
    QFETCH(int,channels);
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path=write_valid_wav(
        directory,QStringLiteral("unsupported-device-source.wav"),1,sourceRate,
        static_cast<std::uint16_t>(channels));
    QVERIFY(!path.isEmpty());

    auto service=std::make_unique<FakePlaybackService>();
    auto* device=service.get();
    app::PlaybackTransportViewModel transport{std::move(service)};
    transport.set_pcm_prepare_handler(
        [](audio::AudioBufferView,std::shared_ptr<const void>,
           std::optional<core::RealizationId>)->core::Status {
            return core::Status::failure(core::Error{
                core::ErrorCode::UnsupportedOperation,
                "TEST_WINDOWS_INITIAL_SOURCE_FORMAT_REJECTED"});
        });
    app::AuditionSourceSelector selector{&transport};
    selector.set_source_loop_provider([] {
        return std::optional<core::FrameRange>{};
    });
    QVERIFY(selector.source_committed(reference_for(path)));
    QVERIFY(selector.prepared_available());
    QVERIFY(!selector.active_target());
    const auto prepared=selector.prepared_realization_snapshot();
    QVERIFY(prepared);
    QCOMPARE(prepared->view().format().sample_rate(),
             *core::SampleRate::create(sourceRate).value());
    QCOMPARE(prepared->view().format().channel_layout(),
        channels==1 ? audio::ChannelLayout::MONO_C
                    : audio::ChannelLayout::STEREO_LR);
    const auto registry=dsp::ModuleRegistry::create_dsp_package_v1();
    QVERIFY(registry);
    const auto chain=dsp::ProcessingChain::create(
        *registry.value(),{dsp::ProcessingStage::MASTER,dsp::ChainSegment::MANUAL});
    QVERIFY(chain);
    const auto request=render::RenderRequest::create(
        prepared->view(),prepared->view().absolute_range(),
        *chain.value(),{},*core::FrameCount::create(64).value());
    QVERIFY(request);
    auto output=render::render_preview(*request.value(),*registry.value());
    QVERIFY(output);
    QVERIFY(selector.set_processed_realization(std::move(*output.value())));
    // The hardware rejects the INITIAL source/processed selection. No
    // activeTarget or audible RealizationId may be fabricated to fix it.
    QVERIFY(!selector.switch_to(app::AuditionTarget::PROCESSED));
    QVERIFY(!selector.active_target());
    QVERIFY(!selector.offline_processed_selected_for_final_master());
    QVERIFY(selector.authorize_offline_processed_for_final_master());
    QVERIFY(selector.offline_processed_provenance_current());
    QVERIFY(selector.offline_processed_selected_for_final_master());
    const auto empty=transport.playback_snapshot();
    QVERIFY(empty);
    QCOMPARE(empty.value()->state,core::PlaybackState::NO_SOURCE);
    QCOMPARE(empty.value()->audibleRealization.phase,
             core::AudibleHandoffPhase::UNAVAILABLE);
    QVERIFY(!empty.value()->audibleRealization.realizationId);
    QVERIFY(!empty.value()->duration);

    const auto region=core::FrameRange::create(
        core::FrameIndex{0},core::FrameIndex{32});
    QVERIFY(region);
    std::optional<core::FrameRange> loop=*region.value();
    selector.set_source_loop_provider([&loop] {return loop;});
    QVERIFY(!selector.offline_processed_provenance_current());
    QVERIFY(!selector.offline_processed_selected_for_final_master());
    QVERIFY(!selector.authorize_offline_processed_for_final_master());
    loop.reset();
    QVERIFY(selector.authorize_offline_processed_for_final_master());

    // Foreign ownership is never inferred to be the manual PREPARED source.
    device->state=core::PlaybackState::STOPPED;
    device->audibleRealization={
        core::AudibleHandoffPhase::NEW,core::RealizationId{0xAA55}};
    // SOURCE provenance still exists, but an alien DEVICE is NEVER
    // installable through an offline-only SOURCE authorization.
    QVERIFY(selector.offline_processed_provenance_current());
    QVERIFY(!selector.offline_processed_selected_for_final_master());
    QVERIFY(!selector.authorize_offline_processed_for_final_master());
    // A test-controlled external device removal permits a new admission.
    QVERIFY(device->clear());
    QVERIFY(selector.authorize_offline_processed_for_final_master());
    // Even the same file becomes a new SOURCE epoch: old tickets are void.
    QVERIFY(selector.source_committed(reference_for(path)));
    QVERIFY(!selector.offline_processed_provenance_current());
    QVERIFY(!selector.offline_processed_selected_for_final_master());
    QVERIFY(!selector.processed_realization_snapshot());
}

void AuditionSourceSelectorTest::
m18GoldClearFallbackRequiresSingleMutationAdmission()
{
    auto service=std::make_unique<FakePlaybackService>();
    auto* observed=service.get();
    app::PlaybackTransportViewModel transport{std::move(service)};
    install_pcm_handler(transport,observed);
    app::AuditionSourceSelector selector{&transport};
    QVERIFY(selector.set_prepared_realization(realization(0,200)));
    QVERIFY(selector.switch_to(app::AuditionTarget::PREPARED));
    const auto gold=core::ResourceReference::create(
        "rgsml.windows.local-file","C:/Gold/m18-once.wav",
        true,false,"m18-once.wav");
    QVERIFY(gold);
    QVERIFY(selector.set_gold(
        *gold.value(),*core::SampleRate::create(48000).value(),
        *core::FrameCount::create(200).value()));
    QVERIFY(selector.switch_to(app::AuditionTarget::GOLD));
    QVERIFY(selector.gold_active());
    std::size_t accepted=0;
    selector.set_private_m18_mutation_admission(
        [&](const char* op)->core::Status {
            if(op==nullptr)return core::Status::failure(core::Error{
                core::ErrorCode::InvalidState,
                "M18_AUDITION_OPERATION_MISSING"});
            ++accepted;
            if(accepted>1)return core::Status::failure(core::Error{
                core::ErrorCode::InvalidState,
                "M18_AUDITION_SECOND_EPOCH_FORBIDDEN"});
            return core::Status::success();
        });
    QSignalSpy changed{&selector,&app::AuditionSourceSelector::changed};
    // One GOLD clear must include its PREPARED fallback under the SAME
    // Product epoch, not request a second independent authorization.
    QVERIFY(selector.clear_gold());
    QCOMPARE(accepted,std::size_t{1});
    QCOMPARE(selector.active_target(),
        std::optional{app::AuditionTarget::PREPARED});
    QVERIFY(!selector.gold_available());
    QCOMPARE(changed.count(),1);
    // True no-ops and unavailable targets never consume another epoch.
    QVERIFY(selector.clear_gold());
    QVERIFY(selector.switch_to(app::AuditionTarget::PREPARED));
    QVERIFY(!selector.switch_to(app::AuditionTarget::GOLD));
    QCOMPARE(accepted,std::size_t{1});
    QCOMPARE(changed.count(),1);
    // QML wrappers must not publish error messages from a foreign thread.
    std::thread worker([&] {
        selector.selectGold();
        selector.selectProcessed();
        selector.selectPrepared();
    });
    worker.join();
    QCOMPARE(accepted,std::size_t{1});
    QCOMPARE(changed.count(),1);
    QCOMPARE(selector.active_target(),
        std::optional{app::AuditionTarget::PREPARED});
    selector.set_private_m18_mutation_admission({});
}

void AuditionSourceSelectorTest::
m18GoldClearFallbackToProcessedUsesOneAdmission()
{
    auto fake=std::make_unique<FakePlaybackService>();
    auto* observed=fake.get();
    app::PlaybackTransportViewModel transport{std::move(fake)};
    install_pcm_handler(transport,observed);
    app::AuditionSourceSelector selector{&transport};
    QVERIFY(selector.set_processed_realization(realization(0,140)));
    QVERIFY(selector.switch_to(app::AuditionTarget::PROCESSED));
    const auto gold=core::ResourceReference::create(
        "rgsml.windows.local-file","C:/Gold/m18-processed.wav",
        true,false,"m18-processed.wav");
    QVERIFY(gold);
    QVERIFY(selector.set_gold(
        *gold.value(),*core::SampleRate::create(48000).value(),
        *core::FrameCount::create(140).value()));
    QVERIFY(selector.switch_to(app::AuditionTarget::GOLD));
    std::size_t admits=0;
    selector.set_private_m18_mutation_admission(
        [&](const char*)->core::Status {
            ++admits;
            if(admits>1)return core::Status::failure(core::Error{
                core::ErrorCode::InvalidState,"M18_SECOND_ADMISSION"});
            return core::Status::success();
        });
    QVERIFY(selector.clear_gold());
    QCOMPARE(admits,std::size_t{1});
    QCOMPARE(selector.active_target(),
        std::optional{app::AuditionTarget::PROCESSED});
    QVERIFY(!selector.gold_available());
    QVERIFY(selector.processed_available());
}

void AuditionSourceSelectorTest::
m18SelectorAdmissionAndPublicationAreNonReentrant()
{
    auto fake=std::make_unique<FakePlaybackService>();
    auto* observed=fake.get();
    app::PlaybackTransportViewModel transport{std::move(fake)};
    install_pcm_handler(transport,observed);
    app::AuditionSourceSelector selector{&transport};
    QVERIFY(selector.set_prepared_realization(realization(0,180)));
    QVERIFY(selector.set_processed_realization(realization(0,180)));
    QVERIFY(selector.switch_to(app::AuditionTarget::PREPARED));
    std::size_t admissionCount=0;
    bool reentrantAdmissionDenied=false;
    selector.set_private_m18_mutation_admission(
        [&](const char*)->core::Status {
            ++admissionCount;
            if(admissionCount==1) {
                // The callback itself cannot recursively approve another
                // Product epoch while the outer one is still pending.
                const auto nested=selector.switch_to(app::AuditionTarget::PROCESSED);
                reentrantAdmissionDenied=!nested
                    &&nested.error()->code()==core::ErrorCode::InvalidState;
            }
            return core::Status::success();
        });
    QVERIFY(selector.switch_to(app::AuditionTarget::PROCESSED));
    QVERIFY(reentrantAdmissionDenied);
    QCOMPARE(admissionCount,std::size_t{1});
    QCOMPARE(selector.active_target(),
        std::optional{app::AuditionTarget::PROCESSED});

    std::size_t publicationAttempts=0,publicationDenied=0;
    QObject::connect(&selector,&app::AuditionSourceSelector::changed,
        &selector,[&] {
            ++publicationAttempts;
            const auto alternate=selector.active_target()
                ==app::AuditionTarget::PREPARED
                ?app::AuditionTarget::PROCESSED
                :app::AuditionTarget::PREPARED;
            const auto nested=selector.switch_to(alternate);
            if(!nested &&nested.error()->code()
               ==core::ErrorCode::InvalidState)++publicationDenied;
        });
    // An accepted visible switch emits changed() before the outer
    // publication has left its Single-Writer scope. Its listeners
    // cannot switch again (and cannot start a second worker epoch).
    QVERIFY(!selector.switch_to(app::AuditionTarget::GOLD));
    QCOMPARE(admissionCount,std::size_t{1}); // unavailable is epoch-neutral
    QVERIFY(selector.switch_to(app::AuditionTarget::PREPARED));
    QCOMPARE(admissionCount,std::size_t{2});
    QCOMPARE(publicationAttempts,std::size_t{1});
    QCOMPARE(publicationDenied,std::size_t{1});
    QCOMPARE(selector.active_target(),
        std::optional{app::AuditionTarget::PREPARED});
    // An independent edit after the scope is released is permitted.
    QVERIFY(selector.switch_to(app::AuditionTarget::PROCESSED));
    QCOMPARE(admissionCount,std::size_t{3});
    QCOMPARE(publicationAttempts,std::size_t{2});
    QCOMPARE(publicationDenied,std::size_t{2});
    QCOMPARE(selector.active_target(),
        std::optional{app::AuditionTarget::PROCESSED});
}
void AuditionSourceSelectorTest::
m18SelectorThrowingAdmissionPreservesAuditionAndCanRecover()
{
    auto service=std::make_unique<FakePlaybackService>();
    auto* observed=service.get();
    app::PlaybackTransportViewModel transport{std::move(service)};
    install_pcm_handler(transport,observed);
    app::AuditionSourceSelector selector{&transport};
    QVERIFY(selector.set_prepared_realization(realization(0,175)));
    QVERIFY(selector.set_processed_realization(realization(0,175)));
    QVERIFY(selector.switch_to(app::AuditionTarget::PREPARED));
    QSignalSpy changed{&selector,&app::AuditionSourceSelector::changed};
    selector.set_private_m18_mutation_admission(
        [](const char*)->core::Status {
            throw std::runtime_error("M18_SIMULATED_PRODUCT_CALLBACK_FAILURE");
        });
    const auto denied=selector.switch_to(app::AuditionTarget::PROCESSED);
    QVERIFY(!denied);
    QCOMPARE(denied.error()->code(),core::ErrorCode::InvalidState);
    QCOMPARE(selector.active_target(),
        std::optional{app::AuditionTarget::PREPARED});
    QCOMPARE(changed.count(),0);
    // The fail-closed callback guard is scoped, not a permanent BUSY.
    std::size_t admits=0;
    selector.set_private_m18_mutation_admission(
        [&](const char*)->core::Status {
            ++admits;
            return core::Status::success();
        });
    QVERIFY(selector.switch_to(app::AuditionTarget::PROCESSED));
    QCOMPARE(admits,std::size_t{1});
    QCOMPARE(selector.active_target(),
        std::optional{app::AuditionTarget::PROCESSED});
    QCOMPARE(changed.count(),1);
    selector.set_private_m18_mutation_admission({});
}

void AuditionSourceSelectorTest::
m18GoldClearQtChangedCannotReinstallGoldDuringPublication()
{
    auto fake=std::make_unique<FakePlaybackService>();
    auto* observed=fake.get();
    app::PlaybackTransportViewModel transport{std::move(fake)};
    install_pcm_handler(transport,observed);
    app::AuditionSourceSelector selector{&transport};
    QVERIFY(selector.set_prepared_realization(realization(0,125)));
    const auto first=core::ResourceReference::create(
        "rgsml.windows.local-file","C:/Gold/m18-clear-original.wav",
        true,false,"m18-clear-original.wav");
    const auto replacement=core::ResourceReference::create(
        "rgsml.windows.local-file","C:/Gold/m18-clear-reentrant.wav",
        true,false,"m18-clear-reentrant.wav");
    QVERIFY(first&&replacement);
    const auto rate=*core::SampleRate::create(48000).value();
    const auto frames=*core::FrameCount::create(125).value();
    QVERIFY(selector.set_gold(*first.value(),rate,frames));
    QVERIFY(selector.switch_to(app::AuditionTarget::GOLD));

    std::size_t accepted=0,nestedDenied=0;
    selector.set_private_m18_mutation_admission(
        [&](const char*)->core::Status {
            ++accepted;
            return core::Status::success();
        });
    QObject::connect(&selector,&app::AuditionSourceSelector::changed,
        &selector,[&]{
            // During the true Qt publication callback, another Product
            // mutation must not rebind GOLD or advance a second epoch.
            const auto nested=selector.set_gold(
                *replacement.value(),rate,frames);
            if(!nested &&nested.error()->code()
               ==core::ErrorCode::InvalidState)++nestedDenied;
        });
    QVERIFY(selector.clear_gold());
    QCOMPARE(accepted,std::size_t{1});
    QCOMPARE(nestedDenied,std::size_t{1});
    QVERIFY(!selector.gold_available());
    QCOMPARE(selector.active_target(),
        std::optional{app::AuditionTarget::PREPARED});
    // The following independent operation succeeds after RAII unwind.
    QVERIFY(selector.set_gold(*replacement.value(),rate,frames));
    QCOMPARE(accepted,std::size_t{2});
    QCOMPARE(nestedDenied,std::size_t{2});
    QVERIFY(selector.gold_available());
}

void AuditionSourceSelectorTest::
m18GoldViewModelAndSelectorUseOneProductAdmission()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const auto first=write_valid_wav(dir,QStringLiteral("m18-gold-one.wav"),1);
    const auto second=write_valid_wav(dir,QStringLiteral("m18-gold-two.wav"),2);
    QVERIFY(!first.isEmpty()&&!second.isEmpty());
    auto fake=std::make_unique<FakePlaybackService>();
    app::PlaybackTransportViewModel transport{std::move(fake)};
    app::AuditionSourceSelector selector{&transport};
    app::GoldSelectionViewModel model{&selector};
    std::size_t selectorCalls=0,modelCalls=0;
    selector.set_private_m18_mutation_admission(
        [&](const char*)->core::Status {
            ++selectorCalls;
            return core::Status::success();
        });
    model.selectGold(QUrl::fromLocalFile(first));
    QVERIFY(model.has_gold());
    QCOMPARE(model.display_name(),QStringLiteral("m18-gold-one.wav"));
    QCOMPARE(selectorCalls,std::size_t{1});

    model.set_private_m18_gold_mutation_admission(
        [&](const char*)->core::Status {
            ++modelCalls;
            return core::Status::success();
        });
    model.selectGold(QUrl::fromLocalFile(second));
    QCOMPARE(selectorCalls,std::size_t{1});
    QCOMPARE(modelCalls,std::size_t{0});
    QVERIFY(!model.error_message().isEmpty());
    QCOMPARE(model.display_name(),QStringLiteral("m18-gold-one.wav"));
    model.clearGold();
    QCOMPARE(selectorCalls,std::size_t{1});
    QCOMPARE(modelCalls,std::size_t{0});
    QVERIFY(model.has_gold());

    // Selector-only gate handles physical GOLD mutation exactly once.
    model.set_private_m18_gold_mutation_admission({});
    model.selectGold(QUrl::fromLocalFile(second));
    QCOMPARE(selectorCalls,std::size_t{2});
    QCOMPARE(modelCalls,std::size_t{0});
    QCOMPARE(model.display_name(),QStringLiteral("m18-gold-two.wav"));
    model.clearGold();
    QCOMPARE(selectorCalls,std::size_t{3});
    QVERIFY(!model.has_gold());
    selector.set_private_m18_mutation_admission({});

    // A standalone GOLD ViewModel gate remains supported when there is
    // no independent selector gate, without changing legacy M17.
    model.set_private_m18_gold_mutation_admission(
        [&](const char*)->core::Status {
            ++modelCalls;
            return core::Status::success();
        });
    model.selectGold(QUrl::fromLocalFile(first));
    QCOMPARE(modelCalls,std::size_t{1});
    QVERIFY(model.has_gold());
    model.clearGold();
    QCOMPARE(modelCalls,std::size_t{2});
    QVERIFY(!model.has_gold());
    model.set_private_m18_gold_mutation_admission({});
}

void AuditionSourceSelectorTest::
m18GoldSelectorOnlyGateRejectsQtReentryAfterSelection()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const auto path=write_valid_wav(
        dir,QStringLiteral("m18-gold-qt-reentry.wav"),14);
    QVERIFY(!path.isEmpty());
    auto fake=std::make_unique<FakePlaybackService>();
    app::PlaybackTransportViewModel transport{std::move(fake)};
    app::AuditionSourceSelector selector{&transport};
    app::GoldSelectionViewModel gold{&selector};
    std::size_t admissions=0,observerCalls=0;
    selector.set_private_m18_mutation_admission(
        [&](const char*)->core::Status {
            ++admissions;
            return core::Status::success();
        });
    QObject::connect(&gold,&app::GoldSelectionViewModel::changed,
        &gold,[&] {
            ++observerCalls;
            // The selector has finished its own nested set_gold(), but
            // this Gold VM still owns the outer publication epoch.
            // A synchronous listener must not clear or reload GOLD.
            gold.clearGold();
        });
    gold.selectGold(QUrl::fromLocalFile(path));
    QCOMPARE(admissions,std::size_t{1});
    QCOMPARE(observerCalls,std::size_t{1});
    QVERIFY(gold.has_gold());
    QCOMPARE(gold.display_name(),
             QStringLiteral("m18-gold-qt-reentry.wav"));
    // After RAII publication unwind, an independent clear is permitted.
    gold.clearGold();
    QCOMPARE(admissions,std::size_t{2});
    QCOMPARE(observerCalls,std::size_t{2});
    QVERIFY(!gold.has_gold());
    selector.set_private_m18_mutation_admission({});
}

void AuditionSourceSelectorTest::
m18GoldOwnGateRejectsReentrantCallbackAndCanRecover()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const auto path=write_valid_wav(
        dir,QStringLiteral("m18-gold-reentrant-callback.wav"),21);
    QVERIFY(!path.isEmpty());
    auto fake=std::make_unique<FakePlaybackService>();
    app::PlaybackTransportViewModel transport{std::move(fake)};
    app::AuditionSourceSelector selector{&transport};
    app::GoldSelectionViewModel gold{&selector};
    std::size_t authorized=0;
    gold.set_private_m18_gold_mutation_admission(
        [&](const char*)->core::Status {
            ++authorized;
            // A Product callback cannot nest a second GOLD mutation
            // before authorizing the first one.
            gold.clearGold();
            return core::Status::success();
        });
    gold.selectGold(QUrl::fromLocalFile(path));
    QCOMPARE(authorized,std::size_t{1});
    QVERIFY(gold.has_gold());
    QCOMPARE(gold.display_name(),
             QStringLiteral("m18-gold-reentrant-callback.wav"));
    gold.set_private_m18_gold_mutation_admission(
        [](const char*)->core::Status {
            throw std::runtime_error("M18_GOLD_ADMISSION_FAULT");
        });
    const auto priorName=gold.display_name();
    gold.clearGold();
    QVERIFY(gold.has_gold());
    QCOMPARE(gold.display_name(),priorName);
    QVERIFY(!gold.error_message().isEmpty());
    // A thrown gate cannot leave the original Product forever BUSY.
    gold.set_private_m18_gold_mutation_admission(
        [&](const char*)->core::Status {
            ++authorized;
            return core::Status::success();
        });
    gold.clearGold();
    QCOMPARE(authorized,std::size_t{2});
    QVERIFY(!gold.has_gold());
    QVERIFY(gold.error_message().isEmpty());
    gold.set_private_m18_gold_mutation_admission({});
}

void AuditionSourceSelectorTest::
m18RealAuditionGoldRegionControllersShareOneProductEpoch()
{
    using platform::windows::internal::M18ProductEpochTicketAuthority;
    using platform::windows::internal::M18ProductExportIdentity;
    using platform::windows::internal::M18OwnerMutationFanout;
    QTemporaryDir dir;QVERIFY(dir.isValid());
    const auto goldFile=write_valid_wav(
        dir,QStringLiteral("m18-shared-owner-gold.wav"),5);
    QVERIFY(!goldFile.isEmpty());
    auto service=std::make_unique<FakePlaybackService>();
    app::PlaybackTransportViewModel playback{std::move(service)};
    app::AuditionRegionViewModel region{&playback};
    app::AuditionSourceSelector audition{&playback};
    app::GoldSelectionViewModel gold{&audition};
    region.source_committed(
        *core::FrameCount::create(64).value(),
        *core::SampleRate::create(48000).value());
    region.set_waveform_ready(true);
    const auto selection=core::FrameRange::create(
        core::FrameIndex{2},core::FrameIndex{48});
    QVERIFY(selection);
    const M18ProductExportIdentity id{11U,12U,13U,0U,48000U,2U};
    auto owner=std::make_shared<M18ProductEpochTicketAuthority>(
        150U,id);
    QVERIFY(owner->try_transition(150U,151U,id,true));
    auto ticket=owner->capture(id);QVERIFY(ticket);
    M18OwnerMutationFanout fanout{owner,151U,id};
    app::internal::M18ProductControllerBinding::bind_audition_region_gold(
        audition,region,gold,fanout);
    auto lease=ticket.value()->commit_lease_factory()();
    QVERIFY(lease);
    // Same held commit excludes *both* actual Qt editor surfaces:
    // a Region edit and file-probed GOLD replacement.
    QVERIFY(!region.set_region(*selection.value()));
    gold.selectGold(QUrl::fromLocalFile(goldFile));
    QVERIFY(!gold.has_gold());
    QVERIFY(!region.has_region());
    QVERIFY((*lease.value())->revalidate_current());
    lease.value()->reset();

    QVERIFY(region.set_region(*selection.value()));
    QVERIFY(!ticket.value()->commit_lease_factory()());
    gold.selectGold(QUrl::fromLocalFile(goldFile));
    QVERIFY(gold.has_gold());
    QCOMPARE(gold.display_name(),
        QStringLiteral("m18-shared-owner-gold.wav"));
    QVERIFY(region.clear_region());
    gold.clearGold();
    QVERIFY(!gold.has_gold());
    // No GUI export action or consent was installed by this binding.
    QVERIFY(!owner->capture(id));
}

void AuditionSourceSelectorTest::rpRawDcBoundProductSourceGeneration()
{
    using namespace platform::windows::internal;
    using app::internal::capture_raw_dc_product_request;
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path=write_valid_wav(directory,QStringLiteral("rp-bound-source.wav"),1);
    QVERIFY(!path.isEmpty());
    auto service=std::make_unique<FakePlaybackService>();
    app::PlaybackTransportViewModel transport{std::move(service)};
    app::AuditionSourceSelector selector{&transport};
    app::SourceSelectionViewModel sourceOwner;
    const M18ProductExportIdentity identity{11U,12U,13U,0U,48000U,2U};
    auto authority=std::make_shared<M18ProductEpochTicketAuthority>(150U,identity);
    M18OwnerMutationFanout fanout{authority,150U,identity};
    QVERIFY(!capture_raw_dc_product_request(sourceOwner,fanout,1U));
    sourceOwner.set_private_m18_source_batch_begin(fanout.source_commit_batch());
    sourceOwner.set_private_m18_checked_source_committed_handler(
        [&](const core::ResourceReference& resource)->core::Status {
            auto captured=capture_raw_dc_product_request(sourceOwner,fanout,1U);
            if(!captured)return core::Status::failure(*captured.error());
            return selector.source_committed(resource,captured.value());
        });
    sourceOwner.selectSource(QUrl::fromLocalFile(path));
    QVERIFY(sourceOwner.has_source());
    const auto first=capture_raw_dc_product_request(sourceOwner,fanout,1U);
    QVERIFY(first);
    QCOMPARE(first.value()->source_generation,std::uint64_t{12});
    QCOMPARE(first.value()->owner_epoch,std::uint64_t{151});
    const auto measured=selector.raw_dc_observation(*first.value());
    QVERIFY(measured&&measured->measurement().means_fs[0]);
    QCOMPARE(*measured->measurement().means_fs[0],32.5/32768.0);
    // Same filename and geometry are not the same source generation.
    sourceOwner.selectSource(QUrl::fromLocalFile(path));
    QVERIFY(sourceOwner.has_source());
    const auto second=capture_raw_dc_product_request(sourceOwner,fanout,1U);
    QVERIFY(second);
    QCOMPARE(second.value()->source_generation,std::uint64_t{13});
    QVERIFY(!selector.raw_dc_observation(*first.value()));
    QVERIFY(selector.raw_dc_observation(*second.value()));
    const auto snapshot=fanout.current_owner_snapshot();
    QVERIFY(snapshot);
    QVERIFY(fanout.reconcile_current_rate_and_chain(*snapshot,1U,48000U,2U));
    const auto reconciled=capture_raw_dc_product_request(sourceOwner,fanout,1U);
    QVERIFY(reconciled);
    QCOMPARE(reconciled.value()->source_generation,second.value()->source_generation);
    QVERIFY(reconciled.value()->owner_epoch!=second.value()->owner_epoch);
    QVERIFY(!selector.raw_dc_observation(*reconciled.value()));
}

void AuditionSourceSelectorTest::rpRawDcOwnerRequestUsesSelectedMetadata()
{
    using app::internal::capture_raw_dc_owner_request;
    app::SourceSelectionViewModel sourceOwner;
    QVERIFY(!capture_raw_dc_owner_request(sourceOwner,7,11,13));
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path=write_valid_wav(directory,QStringLiteral("rp-owner-source.wav"),1,96000U,2U);
    QVERIFY(!path.isEmpty());
    sourceOwner.selectSource(QUrl::fromLocalFile(path));
    QVERIFY(sourceOwner.has_source());
    const auto captured=capture_raw_dc_owner_request(sourceOwner,7,11,13);
    QVERIFY(captured);
    const auto& request=*captured.value();
    QCOMPARE(request.native_format.sample_rate().value(),std::int64_t{96000});
    QVERIFY(request.native_format.channel_layout()==audio::ChannelLayout::STEREO_LR);
    QCOMPARE(request.source_range.end().value(),std::int64_t{32});
    QVERIFY(request.scope_origin==dsp::DcAnalysisScopeOrigin::full_source);
    QVERIFY(request.resource.same_resource_identity(reference_for(path)));
    const auto selection=core::FrameRange::create(core::FrameIndex{2},core::FrameIndex{8});
    QVERIFY(selection);
    const auto region=capture_raw_dc_owner_request(sourceOwner,7,11,14,*selection.value());
    QVERIFY(region);
    QVERIFY(region.value()->analysis_range==*selection.value());
    QVERIFY(region.value()->scope_origin==dsp::DcAnalysisScopeOrigin::explicit_selection);
    QVERIFY(!capture_raw_dc_owner_request(sourceOwner,0,11,14));
    const auto outside=core::FrameRange::create(core::FrameIndex{0},core::FrameIndex{33});
    QVERIFY(outside);
    QVERIFY(!capture_raw_dc_owner_request(sourceOwner,7,11,14,*outside.value()));
    bool foreignRefused=false;
    std::thread worker([&]{
        foreignRefused=!capture_raw_dc_owner_request(sourceOwner,7,11,14);
    });
    worker.join();
    QVERIFY(foreignRefused);
}

void AuditionSourceSelectorTest::rpNativePcmMemoryProjectionCountsOnlyNewBytes()
{
    using namespace app::internal;
    using Kind=audio::MonitoringMemoryAdviceKind;
    constexpr std::uint64_t mib=1024ULL*1024;
    for(const auto rate:{44100U,48000U,88200U,96000U,176400U,192000U}){
        for(const auto layout:{audio::ChannelLayout::MONO_C,audio::ChannelLayout::STEREO_LR}){
            const auto frames=core::FrameCount::create(static_cast<std::int64_t>(rate)*600);
            QVERIFY(frames);
            const auto bytes=static_cast<std::uint64_t>(rate)*600U*8U*
                (layout==audio::ChannelLayout::MONO_C?1U:2U);
            const audio::MonitoringMemoryObservation available{8ULL*1024*mib,6ULL*1024*mib,256*mib};
            const auto start=project_rp_pcm_memory(*frames.value(),layout,RpPcmPhase::before_source_decode,available);
            const auto decoded=project_rp_pcm_memory(*frames.value(),layout,RpPcmPhase::decoded_raw_resident,available);
            const auto replace=project_rp_pcm_memory(*frames.value(),layout,RpPcmPhase::before_prepared_replacement,available);
            QVERIFY(start&&decoded&&replace);
            QCOMPARE(start.value()->one_native_pcm_bytes,bytes);
            QCOMPARE(start.value()->new_native_pcm_bytes,2*bytes);
            QCOMPARE(start.value()->resident_native_pcm_bytes,std::uint64_t{0});
            QCOMPARE(decoded.value()->resident_native_pcm_bytes,bytes);
            QCOMPARE(decoded.value()->new_native_pcm_bytes,bytes);
            QCOMPARE(replace.value()->resident_native_pcm_bytes,2*bytes);
            QCOMPARE(replace.value()->new_native_pcm_bytes,bytes);
            QCOMPARE(replace.value()->known_peak_native_pcm_bytes,3*bytes);
            QVERIFY(replace.value()->kind==decoded.value()->kind);
            QVERIFY(start.value()->kind==audio::classify_monitoring_memory(2*bytes,available));
        }
    }
    const auto frames=core::FrameCount::create(32*mib); // mono buffer = 256 MiB
    QVERIFY(frames);
    const auto before=project_rp_pcm_memory(*frames.value(),audio::ChannelLayout::MONO_C,
        RpPcmPhase::before_source_decode,{1024*mib,768*mib,0});
    const auto after=project_rp_pcm_memory(*frames.value(),audio::ChannelLayout::MONO_C,
        RpPcmPhase::decoded_raw_resident,{1024*mib,768*mib,0});
    QVERIFY(before&&after);
    QVERIFY(before.value()->kind==Kind::DISCOURAGED_INSUFFICIENT_HEADROOM);
    QVERIFY(after.value()->kind==Kind::CAUTION_LIMITED_HEADROOM);
    QCOMPARE(after.value()->safe_budget_before_new_pcm_bytes,256*mib);
    const auto unknown=project_rp_pcm_memory(*frames.value(),audio::ChannelLayout::MONO_C,
        RpPcmPhase::decoded_raw_resident,{1024*mib,0,0});
    QVERIFY(unknown&&unknown.value()->kind==Kind::UNKNOWN);
    const auto huge=core::FrameCount::create(std::numeric_limits<std::int64_t>::max());
    QVERIFY(huge);
    QVERIFY(!project_rp_pcm_memory(*huge.value(),audio::ChannelLayout::STEREO_LR,
        RpPcmPhase::before_source_decode,{}));
    const auto overflowPeak=core::FrameCount::create(std::numeric_limits<std::int64_t>::max()/8);
    QVERIFY(overflowPeak);
    QVERIFY(!project_rp_pcm_memory(*overflowPeak.value(),audio::ChannelLayout::MONO_C,
        RpPcmPhase::before_prepared_replacement,{}));
}

void AuditionSourceSelectorTest::rpPcmPhaseAdmissionUsesFreshSharedLedger()
{
    using namespace app::internal;
    using L=app::offline::ResourceLedger;
    constexpr std::uint64_t mib=1024ULL*1024;
    const auto frames=core::FrameCount::create(32*mib);
    QVERIFY(frames);
    L ledger;
    QVERIFY(ledger.begin(1));
    const auto now=L::Clock::now();
    const L::Envelope scratch{64*mib,128*mib};
    const auto reserve=[&](RpPcmPhase phase,std::optional<L::Envelope> extra,
                           std::optional<L::Sample> sample,L::Clock::time_point at){
        return reserve_rp_pcm_phase(ledger,*frames.value(),audio::ChannelLayout::MONO_C,
            phase,extra,sample,at);
    };
    const L::Sample good{now,{8*1024*mib,6*1024*mib},{1024*mib,1024*mib},true};
    QVERIFY(!reserve(RpPcmPhase::before_source_decode,scratch,std::nullopt,now));
    QVERIFY(!reserve(RpPcmPhase::before_source_decode,std::nullopt,good,now));
    QVERIFY(!reserve(RpPcmPhase::before_source_decode,scratch,good,now+std::chrono::seconds{2}));
    QCOMPARE(ledger.outstanding(),std::size_t{0});
    const auto start=reserve(RpPcmPhase::before_source_decode,scratch,good,now);
    QVERIFY(start);
    QCOMPARE(start->projection.new_native_pcm_bytes,512*mib);
    QCOMPARE(start->charged_bytes.ram,576*mib);
    QCOMPARE(start->charged_bytes.commit,640*mib);
    QCOMPARE(ledger.charged().ram,576*mib);
    auto next=good;
    next.at+=std::chrono::milliseconds{1};
    const auto decoded=reserve(RpPcmPhase::decoded_raw_resident,scratch,next,next.at);
    QVERIFY(decoded);
    QCOMPARE(decoded->projection.resident_native_pcm_bytes,256*mib);
    QCOMPARE(decoded->charged_bytes.ram,320*mib);
    QCOMPARE(decoded->charged_bytes.commit,384*mib);
    QCOMPARE(decoded->projection.observation.reserved_other_prepare_bytes,768*mib);
    QCOMPARE(ledger.outstanding(),std::size_t{2});
    QVERIFY(ledger.abandon(start->ticket));
    QVERIFY(ledger.abandon(decoded->ticket));
    QCOMPARE(ledger.charged().ram,std::uint64_t{0});
    next.at+=std::chrono::milliseconds{1};
    next.available.commit=1100*mib;
    QVERIFY(!reserve(RpPcmPhase::before_prepared_replacement,scratch,next,next.at));
    QCOMPARE(ledger.outstanding(),std::size_t{0});
    next.at+=std::chrono::milliseconds{1};
    next.available.commit=6*1024*mib;
    next.audio_healthy=false;
    QVERIFY(!reserve(RpPcmPhase::before_source_decode,scratch,next,next.at));
    QCOMPARE(ledger.outstanding(),std::size_t{0});
    ledger.drain();
    next.at+=std::chrono::milliseconds{1};
    next.audio_healthy=true;
    QVERIFY(!reserve(RpPcmPhase::before_source_decode,scratch,next,next.at));
}

void AuditionSourceSelectorTest::rpPcmLeaseSurvivesActualSharedOwners()
{
    using namespace app::internal;
    using L=app::offline::ResourceLedger;
    constexpr std::uint64_t mib=1024ULL*1024;
    L ledger;
    QVERIFY(ledger.begin(1));
    RpPcmLifetimeTracker tracker{ledger};
    const auto now=L::Clock::now();
    const auto frames=core::FrameCount::create(32);
    const auto rate=core::SampleRate::create(48000);
    QVERIFY(frames&&rate);
    const auto format=audio::AudioFormat::create(*rate.value(),audio::ChannelLayout::STEREO_LR);
    QVERIFY(format);
    const L::Sample good{now,{8*1024*mib,6*1024*mib},{1024*mib,1024*mib},true};
    const auto reserved=reserve_rp_pcm_phase(ledger,*frames.value(),
        audio::ChannelLayout::STEREO_LR,RpPcmPhase::before_source_decode,
        L::Envelope{64,64},good,now);
    QVERIFY(reserved);
    auto lease=tracker.adopt(*reserved,now);
    QVERIFY(lease);
    QCOMPARE(ledger.outstanding(),std::size_t{1});
    auto a=audio::AudioBuffer::create(*format.value(),
        audio::FrameDomainId::SOURCE_PROCESSING_RATE,core::FrameIndex{0},*frames.value());
    auto b=audio::AudioBuffer::create(*format.value(),
        audio::FrameDomainId::SOURCE_PROCESSING_RATE,core::FrameIndex{0},*frames.value());
    QVERIFY(a&&b);
    auto raw=attach_rp_pcm_lease(std::move(*a.value()),lease);
    auto prepared=attach_rp_pcm_lease(std::move(*b.value()),lease);
    QVERIFY(raw&&prepared);
    QCOMPARE(raw->view().frame_count().value(),std::int64_t{32});
    lease.reset();
    raw.reset();
    QCOMPARE(tracker.collect(),std::size_t{0});
    QCOMPARE(ledger.charged().ram,reserved->charged_bytes.ram);
    std::size_t workerReleased=99;
    std::thread worker([&tracker,&workerReleased,pcm=std::move(prepared)]()mutable{
        pcm.reset();
        workerReleased=tracker.collect();
    });
    worker.join();
    QCOMPARE(workerReleased,std::size_t{0});
    QCOMPARE(ledger.outstanding(),std::size_t{1});
    QCOMPARE(tracker.collect(),std::size_t{1});
    QCOMPARE(ledger.outstanding(),std::size_t{0});
    QCOMPARE(ledger.charged().ram,std::uint64_t{0});
    QCOMPARE(tracker.collect(),std::size_t{0});

    // An allocation scope that fails before publication releases only
    // after unwinding, even if no PCM owner was constructed.
    auto next=good;
    next.at+=std::chrono::milliseconds{1};
    const auto failed=reserve_rp_pcm_phase(ledger,*frames.value(),
        audio::ChannelLayout::STEREO_LR,RpPcmPhase::before_source_decode,
        L::Envelope{64,64},next,next.at);
    QVERIFY(failed);
    {
        const auto scoped=tracker.adopt(*failed,next.at);
        QVERIFY(scoped);
        QCOMPARE(tracker.collect(),std::size_t{0});
    }
    QCOMPARE(tracker.collect(),std::size_t{1});
    QCOMPARE(ledger.outstanding(),std::size_t{0});
    next.at+=std::chrono::milliseconds{1};
    const auto stale=reserve_rp_pcm_phase(ledger,*frames.value(),
        audio::ChannelLayout::STEREO_LR,RpPcmPhase::before_source_decode,
        L::Envelope{64,64},next,next.at);
    QVERIFY(stale);
    QVERIFY(!tracker.adopt(*stale,next.at+std::chrono::seconds{2}));
    QCOMPARE(ledger.outstanding(),std::size_t{0});
}

void AuditionSourceSelectorTest::rpRawCoordinatorRefusesUnknownOrInsufficientResources()
{
    using namespace app::internal;
    using Selector=app::AuditionSourceSelector;
    using L=app::offline::ResourceLedger;
    constexpr std::uint64_t mib=1024ULL*1024;
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path=write_valid_wav(directory,QStringLiteral("rp-lease-pressure.wav"),1,48000,1);
    QVERIFY(!path.isEmpty());
    const auto frames=core::FrameCount::create(32*mib);
    const auto rate=core::SampleRate::create(48000);
    QVERIFY(frames&&rate);
    const auto format=audio::AudioFormat::create(*rate.value(),audio::ChannelLayout::MONO_C);
    QVERIFY(format);
    const Selector::RawAllocationRequest request{reference_for(path),1,*format.value(),
        *frames.value(),RpPcmPhase::before_source_decode,128};
    L ledger;
    QVERIFY(ledger.begin(1));
    RpRawAllocationCoordinator coordinator{ledger};
    auto now=L::Clock::now();
    const L::Envelope scratch{128,128};
    QVERIFY(!coordinator.acquire(request,scratch,std::nullopt,now));
    const L::Sample good{now,{8*1024*mib,6*1024*mib},{1024*mib,1024*mib},true};
    QVERIFY(!coordinator.acquire(request,std::nullopt,good,now));
    QVERIFY(!coordinator.acquire(request,scratch,good,now+std::chrono::seconds{2}));
    QCOMPARE(ledger.outstanding(),std::size_t{0});
    auto low=good;
    low.at+=std::chrono::milliseconds{1};
    low.available.commit=768*mib;
    QVERIFY(!coordinator.acquire(request,scratch,low,low.at));
    QCOMPARE(ledger.max_admissible_lanes({1,1},1,low.at),std::uint32_t{0});
    QCOMPARE(ledger.outstanding(),std::size_t{0});
    auto recovery=good;
    recovery.at=low.at+std::chrono::milliseconds{1};
    QVERIFY(!coordinator.acquire(request,scratch,recovery,recovery.at));
    QCOMPARE(ledger.outstanding(),std::size_t{0});
    // Real OS probe must not turn a false audio-idle attestation into a grant.
    L realLedger;
    QVERIFY(realLedger.begin(1));
    RpRawAllocationCoordinator real{realLedger};
    QVERIFY(!real.acquire_current(request,scratch,false));
    QCOMPARE(realLedger.outstanding(),std::size_t{0});
}

void AuditionSourceSelectorTest::rpRetainedMarginFollowsRealPcmLifetime()
{
    using namespace app::internal;
    using Selector=app::AuditionSourceSelector;
    using L=app::offline::ResourceLedger;
    constexpr std::uint64_t mib=1024ULL*1024;
    struct ResetMargin final {
        ~ResetMargin(){app::offline::publish_product_rp_retained_margin({0,0});}
    } reset;
    app::offline::publish_product_rp_retained_margin({0,0});
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path=write_valid_wav(directory,QStringLiteral("rp-margin.wav"),1);
    QVERIFY(!path.isEmpty());
    const auto ref=reference_for(path);
    RpProductRawSession rp{true};
    auto service=std::make_unique<FakePlaybackService>();
    app::PlaybackTransportViewModel transport{std::move(service)};
    Selector selector{&transport};
    selector.set_private_m18_mutation_admission([](const char*){return core::Status::success();});
    auto now=L::Clock::now();
    const auto base=[&]{
        return L::Sample{now,{8*1024*mib,6*1024*mib},{1024*mib,1024*mib},true};
    };
    const auto provider=[&](const Selector::RawAllocationRequest& request){
        now+=std::chrono::milliseconds{1};
        return rp.acquire(request,base(),now);
    };
    QVERIFY(selector.source_committed(ref,nullptr,Selector::RawRetention::retain_immutable,{},provider));
    const auto original=base();
    const auto first=app::offline::apply_product_rp_retained_margin(original);
    QVERIFY(first);
    QVERIFY(first->reserve.ram>original.reserve.ram+128*mib);
    QCOMPARE(first->reserve.ram,first->reserve.commit);
    auto raw=selector.raw_source_snapshot();
    auto prepared=selector.prepared_realization_snapshot();
    QVERIFY(raw&&prepared);
    QVERIFY(selector.source_committed(ref,nullptr,Selector::RawRetention::retain_immutable,{},provider));
    const auto replaced=app::offline::apply_product_rp_retained_margin(original);
    QVERIFY(replaced);
    QCOMPARE(replaced->reserve.ram-original.reserve.ram,2*(first->reserve.ram-original.reserve.ram));
    raw.reset();
    prepared.reset();
    QCOMPARE(rp.collect(),std::size_t{2});
    const auto collected=app::offline::apply_product_rp_retained_margin(original);
    QVERIFY(collected);
    QCOMPARE(collected->reserve.ram,first->reserve.ram);
    QVERIFY(selector.source_committed(ref));
    QCOMPARE(rp.collect(),std::size_t{2});
    const auto cleared=app::offline::apply_product_rp_retained_margin(original);
    QVERIFY(cleared);
    QCOMPARE(cleared->reserve.ram,original.reserve.ram);
    auto overflow=original;
    overflow.reserve.ram=(std::numeric_limits<L::Bytes>::max)();
    app::offline::publish_product_rp_retained_margin({1,1});
    QVERIFY(!app::offline::apply_product_rp_retained_margin(overflow));
}

void AuditionSourceSelectorTest::rpProductRawPreviewCheckedSourceLifecycle()
{
    using namespace app::internal;
    using Selector=app::AuditionSourceSelector;
    using L=app::offline::ResourceLedger;
    constexpr std::uint64_t mib=1024ULL*1024;
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto first=write_valid_wav(directory,QStringLiteral("rp-product-first.wav"),1);
    const auto second=write_valid_wav(directory,QStringLiteral("rp-product-second.wav"),7);
    QVERIFY(!first.isEmpty()&&!second.isEmpty());
    RpProductRawSession rp;
    auto service=std::make_unique<FakePlaybackService>();
    app::PlaybackTransportViewModel transport{std::move(service)};
    Selector selector{&transport};
    app::SourceSelectionViewModel source;
    selector.set_private_m18_mutation_admission([](const char*){return core::Status::success();});
    unsigned batches=0;
    source.set_private_m18_source_batch_begin([&]()->core::Result<std::shared_ptr<const void>>{
        ++batches;
        return core::Result<std::shared_ptr<const void>>::success(std::make_shared<const int>(1));
    });
    auto now=L::Clock::now();
    bool unknown=false;
    const auto observe=[&]()->std::optional<L::Sample>{
        now+=std::chrono::milliseconds{1};
        if(unknown)return {};
        return L::Sample{now,{8*1024*mib,6*1024*mib},{1024*mib,1024*mib},true};
    };
    source.set_private_m18_source_candidate_preflight([&](const audio::SourceResource& candidate){
        const auto sample=observe();
        return rp.preflight(candidate,sample,now);
    });
    source.set_private_m18_checked_source_committed_handler([&](const core::ResourceReference& ref){
        return selector.source_committed(ref,nullptr,Selector::RawRetention::retain_immutable,{},
            [&](const Selector::RawAllocationRequest& request){
                const auto sample=observe();
                return rp.acquire(request,sample,now);
            });
    });
    source.selectSource(QUrl::fromLocalFile(first));
    QVERIFY(source.has_source()&&selector.prepared_available());
    QVERIFY(!selector.restored_available());
    auto old=selector.raw_source_snapshot();
    QVERIFY(old&&old->pcm);
    QCOMPARE(rp.outstanding(),std::size_t{2});
    unknown=true;
    source.selectSource(QUrl::fromLocalFile(second));
    QCOMPARE(batches,1U);
    QCOMPARE(source.display_name(),QStringLiteral("rp-product-first.wav"));
    QVERIFY(source.error_message().contains(QStringLiteral("RAW memory check refused")));
    QVERIFY(selector.raw_source_snapshot()&&selector.raw_source_snapshot()->pcm==old->pcm);
    unknown=false;
    source.selectSource(QUrl::fromLocalFile(second));
    QCOMPARE(batches,2U);
    QCOMPARE(source.display_name(),QStringLiteral("rp-product-second.wav"));
    QVERIFY(source.error_message().isEmpty());
    const auto next=selector.raw_source_snapshot();
    QVERIFY(next&&next->pcm!=old->pcm);
    QVERIFY(!selector.restored_available());
    QCOMPARE(next->pcm->view().channel(0).value()->front(),7.0/32768.0);
    QCOMPARE(old->pcm->view().channel(0).value()->front(),1.0/32768.0);
    QCOMPARE(rp.outstanding(),std::size_t{3});
    old.reset();
    QCOMPARE(rp.collect(),std::size_t{1});
    QCOMPARE(rp.outstanding(),std::size_t{2});
}

void AuditionSourceSelectorTest::rpParkRestoreRequiresStoppedNativeAudition()
{
    using Selector=app::AuditionSourceSelector;
    using Target=app::AuditionTarget;
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path=write_valid_wav(directory,QStringLiteral("rp-park.wav"),1,48000,2);
    QVERIFY(!path.isEmpty());
    auto service=std::make_unique<FakePlaybackService>();
    auto* observed=service.get();
    app::PlaybackTransportViewModel transport{std::move(service)};
    transport.set_pcm_prepare_handler([&](audio::AudioBufferView view,
        std::shared_ptr<const void>,std::optional<core::RealizationId> id){
        observed->state=core::PlaybackState::STOPPED;
        observed->position=view.absolute_start_frame();
        observed->duration=*core::FrameCount::create(view.absolute_end_frame().value()).value();
        observed->loop.reset();
        observed->audibleRealization=id?core::AudibleRealizationState{core::AudibleHandoffPhase::NEW,id}:
            core::AudibleRealizationState{};
        return core::Status::success();
    });
    Selector selector{&transport};
    unsigned admissions=0;
    selector.set_private_m18_mutation_admission([&](const char*){
        ++admissions;return core::Status::success();
    });
    QVERIFY(selector.source_committed(reference_for(path),nullptr,Selector::RawRetention::retain_immutable,
        [](const Selector::RawAllocationRequest&){return core::Status::success();}));
    const auto prepared=selector.prepared_realization_snapshot();
    QVERIFY(selector.switch_to(Target::PREPARED));
    transport.playOrResume();
    observed->position=core::FrameIndex{8};
    const auto before=admissions;
    QVERIFY(!selector.park_stopped_restore_audition());
    QCOMPARE(admissions,before);
    QVERIFY(selector.active_target()==Target::PREPARED);
    // Model an actual stopped native device at the same cue.
    observed->state=core::PlaybackState::STOPPED;
    QVERIFY(selector.park_stopped_restore_audition());
    QCOMPARE(admissions,before+1U);
    QVERIFY(!selector.active_target());
    QCOMPARE(selector.source_derived_cue().value(),std::int64_t{8});
    QVERIFY(selector.prepared_realization_snapshot()==prepared);
    QVERIFY(selector.raw_available());
    QCOMPARE(observed->state,core::PlaybackState::NO_SOURCE);
    QVERIFY(selector.park_stopped_restore_audition());
    QCOMPARE(admissions,before+1U);
    QVERIFY(selector.switch_to(Target::RAW));
    QCOMPARE(observed->position.value(),std::int64_t{8});
    QVERIFY(selector.set_processed_realization(realization(0,32)));
    QVERIFY(selector.switch_to(Target::PROCESSED));
    const auto masterAdmissions=admissions;
    QVERIFY(!selector.park_stopped_restore_audition());
    QCOMPARE(admissions,masterAdmissions);
    QVERIFY(selector.active_target()==Target::PROCESSED);
}

void AuditionSourceSelectorTest::rpRawAuditionUsesExactOwnerAndSourceCue()
{
    using Selector=app::AuditionSourceSelector;
    using Target=app::AuditionTarget;
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path=write_valid_wav(directory,QStringLiteral("rp-audition.wav"),1,48000,2);
    QVERIFY(!path.isEmpty());
    auto service=std::make_unique<FakePlaybackService>();
    auto* observed=service.get();
    app::PlaybackTransportViewModel transport{std::move(service)};
    std::shared_ptr<const void> installedOwner;
    double installedFirst=0.0;
    transport.set_pcm_prepare_handler([&](audio::AudioBufferView view,
        std::shared_ptr<const void> owner,std::optional<core::RealizationId> id){
        installedOwner=std::move(owner);
        installedFirst=view.channel(0).value()->front();
        observed->state=core::PlaybackState::STOPPED;
        observed->position=view.absolute_start_frame();
        observed->duration=*core::FrameCount::create(view.absolute_end_frame().value()).value();
        observed->loop.reset();
        observed->audibleRealization=id?core::AudibleRealizationState{core::AudibleHandoffPhase::NEW,id}:
            core::AudibleRealizationState{};
        return core::Status::success();
    });
    Selector selector{&transport};
    unsigned admissions=0;
    selector.set_private_m18_mutation_admission([&](const char*){
        ++admissions;return core::Status::success();
    });
    QVERIFY(!selector.switch_to(Target::RAW));
    QCOMPARE(admissions,0U);
    const auto resource=reference_for(path);
    QVERIFY(selector.source_committed(resource,nullptr,Selector::RawRetention::retain_immutable,
        [](const Selector::RawAllocationRequest&){return core::Status::success();}));
    auto raw=selector.raw_source_snapshot();
    QVERIFY(raw&&raw->pcm);
    QVERIFY(selector.set_processed_realization(realization(0,32)));
    const auto id=selector.processed_realization_id();
    const auto loop=*core::FrameRange::create(core::FrameIndex{2},core::FrameIndex{20}).value();
    selector.set_source_loop_provider([&]{return std::optional{loop};});
    QVERIFY(selector.switch_to(Target::PREPARED));
    transport.playOrResume();
    observed->position=core::FrameIndex{8};
    QVERIFY(selector.switch_to(Target::RAW));
    QCOMPARE(selector.active_target(),std::optional{Target::RAW});
    QCOMPARE(selector.active_target_label(),QStringLiteral("RAW"));
    QVERIFY(installedOwner.get()==raw->pcm.get());
    QCOMPARE(installedFirst,1.0/32768.0);
    QCOMPARE(observed->position.value(),std::int64_t{8});
    QCOMPARE(observed->state,core::PlaybackState::PLAYING);
    QVERIFY(observed->loop==std::optional{loop});
    QVERIFY(!observed->audibleRealization.realizationId);
    QCOMPARE(selector.processed_realization_id(),id);
    QVERIFY(!selector.capture_terminal_activation_intent());
    const auto before=admissions;
    QVERIFY(selector.switch_to(Target::RAW));
    QCOMPARE(admissions,before);
    QVERIFY(selector.switch_to(Target::PROCESSED));
    QCOMPARE(observed->audibleRealization.realizationId,id);
    QVERIFY(selector.switch_to(Target::PREPARED));
    QVERIFY(selector.source_committed(resource));
    QVERIFY(!selector.raw_available());
    QVERIFY(selector.switch_to(Target::PREPARED));
    const auto beforeRefusal=admissions;
    QVERIFY(!selector.switch_to(Target::RAW));
    QCOMPARE(admissions,beforeRefusal);
    QCOMPARE(selector.active_target(),std::optional{Target::PREPARED});
}

void AuditionSourceSelectorTest::rpActualSelectorPublishesLeasedRawAndPrepared()
{
    using namespace app::internal;
    using Selector=app::AuditionSourceSelector;
    using L=app::offline::ResourceLedger;
    constexpr std::uint64_t mib=1024ULL*1024;
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path=write_valid_wav(directory,QStringLiteral("rp-leased.wav"),1,96000,2);
    QVERIFY(!path.isEmpty());
    const auto resource=reference_for(path);
    L ledger;
    QVERIFY(ledger.begin(1));
    RpRawAllocationCoordinator coordinator{ledger};
    auto service=std::make_unique<FakePlaybackService>();
    app::PlaybackTransportViewModel transport{std::move(service)};
    Selector selector{&transport};
    selector.set_private_m18_mutation_admission([](const char*){return core::Status::success();});
    auto now=L::Clock::now();
    bool denyPrepared=true;
    const auto provider=[&](const Selector::RawAllocationRequest& request)->RpPcmLease{
        now+=std::chrono::milliseconds{1};
        if(denyPrepared&&request.phase==RpPcmPhase::decoded_raw_resident)return {};
        return coordinator.acquire(request,L::Envelope{128,128},
            L::Sample{now,{8*1024*mib,6*1024*mib},{1024*mib,1024*mib},true},now);
    };
    using R=Selector::RawRetention;
    QVERIFY(!selector.source_committed(resource,nullptr,R::retain_immutable,{},provider));
    QVERIFY(!selector.raw_source_snapshot()&&!selector.prepared_available());
    QCOMPARE(coordinator.collect(),std::size_t{1});
    QCOMPARE(ledger.outstanding(),std::size_t{0});
    denyPrepared=false;
    QVERIFY(selector.source_committed(resource,nullptr,R::retain_immutable,{},provider));
    auto raw=selector.raw_source_snapshot();
    auto prepared=selector.prepared_realization_snapshot();
    QVERIFY(raw&&raw->pcm&&prepared);
    QCOMPARE(ledger.outstanding(),std::size_t{2});
    QCOMPARE(raw->pcm->view().channel(0).value()->front(),prepared->view().channel(0).value()->front());
    QVERIFY(selector.source_committed(resource,nullptr,R::retain_immutable,{},provider));
    QCOMPARE(ledger.outstanding(),std::size_t{4});
    auto next=selector.raw_source_snapshot();
    QVERIFY(next&&next->pcm!=raw->pcm);
    next.reset();
    raw.reset();
    QCOMPARE(coordinator.collect(),std::size_t{1});
    std::thread worker([pcm=std::move(prepared)]()mutable{pcm.reset();});
    worker.join();
    QCOMPARE(coordinator.collect(),std::size_t{1});
    QCOMPARE(ledger.outstanding(),std::size_t{2});
    QVERIFY(selector.source_committed(resource));
    QCOMPARE(coordinator.collect(),std::size_t{2});
    QCOMPARE(ledger.outstanding(),std::size_t{0});
    QVERIFY(!selector.raw_source_snapshot()&&selector.prepared_available());
}

void AuditionSourceSelectorTest::rpRawAllocationPolicyGuardsActualDecodeAndRender()
{
    using Selector=app::AuditionSourceSelector;
    using Phase=app::internal::RpPcmPhase;
    using Retention=Selector::RawRetention;
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path=write_valid_wav(directory,QStringLiteral("rp-raw-admission.wav"),1,96000,2);
    QVERIFY(!path.isEmpty());
    const auto resource=reference_for(path);
    auto service=std::make_unique<FakePlaybackService>();
    app::PlaybackTransportViewModel transport{std::move(service)};
    Selector selector{&transport};
    selector.set_private_m18_mutation_admission([](const char*){
        return core::Status::success();
    });
    const auto denied=[]{
        return core::Status::failure(core::Error{core::ErrorCode::InvalidState,"RP_TEST_MEMORY_REFUSED"});
    };
    QVERIFY(!selector.source_committed(resource,nullptr,Retention::retain_immutable));
    QVERIFY(!selector.prepared_available());
    for(const auto blocked:{Phase::before_source_decode,Phase::decoded_raw_resident}){
        unsigned calls=0;
        bool geometry=true,reentryRefused=true;
        const auto status=selector.source_committed(resource,nullptr,Retention::retain_immutable,
            [&](const Selector::RawAllocationRequest& request){
                ++calls;
                geometry=geometry&&request.resource.same_resource_identity(resource)&&
                    request.selector_source_epoch!=0&&request.format.sample_rate().value()==96000&&
                    request.frames.value()==32&&request.known_phase_payload_scratch_bytes==
                        (request.phase==Phase::before_source_decode?640U:0U);
                reentryRefused=reentryRefused&&!selector.source_committed(resource);
                return request.phase==blocked?denied():core::Status::success();
            });
        QVERIFY(!status);
        QVERIFY(geometry&&reentryRefused);
        QCOMPARE(calls,blocked==Phase::before_source_decode?1U:2U);
        QVERIFY(!selector.raw_source_snapshot()&&!selector.prepared_available());
        QVERIFY(!selector.active_target());
    }
    const auto thrown=selector.source_committed(resource,nullptr,Retention::retain_immutable,
        [](const Selector::RawAllocationRequest&)->core::Status{throw 1;});
    QVERIFY(!thrown&&!selector.raw_source_snapshot()&&!selector.prepared_available());
    std::vector<Phase> phases;
    std::uint64_t epoch=0;
    bool sameEpoch=true;
    QVERIFY(selector.source_committed(resource,nullptr,Retention::retain_immutable,
        [&](const Selector::RawAllocationRequest& request){
            if(phases.empty())epoch=request.selector_source_epoch;
            sameEpoch=sameEpoch&&epoch==request.selector_source_epoch;
            phases.push_back(request.phase);
            return core::Status::success();
        }));
    QVERIFY(sameEpoch&&phases==std::vector<Phase>({Phase::before_source_decode,Phase::decoded_raw_resident}));
    const auto raw=selector.raw_source_snapshot();
    QVERIFY(raw&&raw->pcm&&selector.prepared_available());
    QCOMPARE(raw->selector_source_epoch,epoch);
    QVERIFY(selector.source_committed(resource));
    QVERIFY(!selector.raw_source_snapshot()&&selector.prepared_available());
}

void AuditionSourceSelectorTest::rpImmutableRawRetentionUsesActualDecode()
{
    using Retention=app::AuditionSourceSelector::RawRetention;
    for(const auto rate:{44100U,48000U,88200U,96000U,176400U,192000U}){
        for(const auto channels:{1U,2U}){
            QTemporaryDir directory;
            QVERIFY(directory.isValid());
            const auto path=write_valid_wav(directory,QStringLiteral("rp-raw.wav"),1,rate,
                static_cast<std::uint16_t>(channels));
            QVERIFY(!path.isEmpty());
            auto service=std::make_unique<FakePlaybackService>();
            app::PlaybackTransportViewModel transport{std::move(service)};
            app::AuditionSourceSelector selector{&transport};
            QVERIFY(!selector.raw_source_snapshot());
            QVERIFY(selector.source_committed(reference_for(path),nullptr,Retention::retain_immutable));
            const auto first=selector.raw_source_snapshot();
            const auto prepared=selector.prepared_realization_snapshot();
            QVERIFY(first&&first->pcm&&prepared);
            QVERIFY(first->resource.same_resource_identity(reference_for(path)));
            QVERIFY(first->selector_source_epoch!=0);
            QVERIFY(first->pcm->view().format()==prepared->view().format());
            QVERIFY(first->pcm->view().absolute_range()==prepared->view().absolute_range());
            QCOMPARE(first->pcm->view().format().sample_rate().value(),static_cast<std::int64_t>(rate));
            for(std::size_t channel=0;channel<channels;++channel){
                const auto raw=first->pcm->view().channel(channel);
                const auto prep=prepared->view().channel(channel);
                QVERIFY(raw&&prep);
                QCOMPARE(raw.value()->size(),prep.value()->size());
                for(std::size_t i=0;i<raw.value()->size();++i)
                    QCOMPARE((*raw.value())[i],(*prep.value())[i]);
            }
            QCOMPARE(first->pcm->view().channel(0).value()->front(),1.0/32768.0);
            bool foreignRefused=false;
            std::thread worker([&]{foreignRefused=!selector.raw_source_snapshot();});
            worker.join();
            QVERIFY(foreignRefused);
            // Replacing the same path must create a different RAW owner.
            QVERIFY(QFile::remove(path));
            QCOMPARE(write_valid_wav(directory,QStringLiteral("rp-raw.wav"),7,rate,
                static_cast<std::uint16_t>(channels)),path);
            QVERIFY(selector.source_committed(reference_for(path),nullptr,Retention::retain_immutable));
            const auto second=selector.raw_source_snapshot();
            QVERIFY(second&&second->pcm&&second->pcm!=first->pcm);
            QVERIFY(second->selector_source_epoch>first->selector_source_epoch);
            QCOMPARE(second->pcm->view().channel(0).value()->front(),7.0/32768.0);
            QCOMPARE(first->pcm->view().channel(0).value()->front(),1.0/32768.0);
            QVERIFY(selector.source_committed(reference_for(path)));
            QVERIFY(!selector.raw_source_snapshot()); // legacy default
            QVERIFY(selector.prepared_available());
            QVERIFY(!selector.active_target());
        }
    }
}

void AuditionSourceSelectorTest::rpDcCorrectionCandidateReservesAndVerifiesWithoutPublication()
{
    using namespace app::internal;
    using namespace platform::windows::internal;
    using Selector=app::AuditionSourceSelector;
    using Candidate=RpDcCorrectionCandidate;
    using L=app::offline::ResourceLedger;
    constexpr std::uint64_t mib=1024ULL*1024;
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path=write_valid_wav(directory,QStringLiteral("rp-dc-candidate.wav"),1);
    QVERIFY(!path.isEmpty());
    auto service=std::make_unique<FakePlaybackService>();
    app::PlaybackTransportViewModel transport{std::move(service)};
    Selector selector{&transport};
    app::SourceSelectionViewModel source;
    const M18ProductExportIdentity identity{11U,12U,13U,0U,48000U,2U};
    auto authority=std::make_shared<M18ProductEpochTicketAuthority>(150U,identity);
    M18OwnerMutationFanout fanout{authority,150U,identity};
    RpProductRawSession session;
    auto now=L::Clock::now();
    const auto acquire=[&](const Selector::RawAllocationRequest& request){
        now+=std::chrono::milliseconds{1};
        return session.acquire(request,L::Sample{now,{8*1024*mib,6*1024*mib},
            {1024*mib,1024*mib},true},now);
    };
    selector.set_private_m18_mutation_admission([](const char*){return core::Status::success();});
    source.set_private_m18_source_batch_begin(fanout.source_commit_batch());
    source.set_private_m18_checked_source_committed_handler([&](const core::ResourceReference& ref){
        return selector.source_committed(ref,nullptr,Selector::RawRetention::retain_immutable,{},acquire);
    });
    source.selectSource(QUrl::fromLocalFile(path));
    QVERIFY(source.has_source());
    QCOMPARE(session.outstanding(),std::size_t{2});
    const std::array<double,1> offsets{1.0/32768.0};
    const auto parameters=dsp::DcCorrectionParameters::create(audio::ChannelLayout::MONO_C,offsets);
    const auto scope=core::FrameRange::create(core::FrameIndex{2},core::FrameIndex{8});
    const auto block=core::FrameCount::create(3);
    QVERIFY(parameters&&scope&&block);
    auto captured=Candidate::capture(selector,source,fanout,1U,*parameters.value(),*scope.value());
    QVERIFY(captured);
    QVERIFY(!captured.value()->materialize({},*block.value()));
    auto lease=acquire(captured.value()->allocation_request());
    QVERIFY(lease);
    QCOMPARE(session.outstanding(),std::size_t{3});
    std::shared_ptr<const render::RenderResult> retainedCandidate;
    {
        auto result=captured.value()->materialize(lease,*block.value());
        QVERIFY(result);
        QVERIFY(captured.value()->current(selector,source,fanout,*result.value()));
        retainedCandidate=result.value()->prepared_candidate();
        QVERIFY(retainedCandidate);
        QVERIFY(&retainedCandidate->buffer()==result.value()->pcm().get());
        QVERIFY(retainedCandidate->render_window()==selector.prepared_realization_snapshot()->render_window());
        QVERIFY(retainedCandidate->frame_domain_id()==audio::FrameDomainId::SOURCE_PROCESSING_RATE);
        QVERIFY(retainedCandidate->signatures().empty());
        QCOMPARE(retainedCandidate->chain_revision(),selector.prepared_realization_snapshot()->chain_revision());
        QCOMPARE(result.value()->changed_samples()[0],std::uint64_t{6});
        QCOMPARE(result.value()->changed_samples()[1],std::uint64_t{0});
        const auto samples=result.value()->pcm()->view().channel(0);
        QVERIFY(samples);
        for(std::size_t i=0;i<samples.value()->size();++i){
            const auto expected=static_cast<double>(i+1)-(i>=2&&i<8?1.0:0.0);
            QCOMPARE((*samples.value())[i],expected/32768.0);
        }
        QVERIFY(result.value()->before().means_fs[0]&&result.value()->after().means_fs[0]);
        QCOMPARE(*result.value()->before().means_fs[0]-*result.value()->after().means_fs[0],offsets[0]);
        // Qualification-only offline batch. The second candidate has its
        // own lease; the two read-only verification jobs share its views.
        auto parallelLease=acquire(captured.value()->allocation_request());
        QVERIFY(parallelLease);
        std::atomic<bool> cancelled{true};
        app::offline::BatchControls cancelledControls;
        cancelledControls.cancellation=&cancelled;
        app::offline::BatchReceipt cancelledReceipt;
        QVERIFY(!captured.value()->materialize(parallelLease,*block.value(),nullptr,cancelledControls,&cancelledReceipt));
        QCOMPARE(cancelledReceipt.jobs,std::uint32_t{0});
        {
            app::offline::OfflineBatchExecutor executor;
            app::offline::BatchReceipt receipt;
            auto parallel=captured.value()->materialize(parallelLease,*block.value(),&executor,{},&receipt);
            QVERIFY(parallel);
            QVERIFY(receipt.reconciled());
            QCOMPARE(receipt.jobs,std::uint32_t{2});
            const auto& timing=parallel.value()->timings();
            using Duration=Candidate::PhaseTimings::Duration;
            QVERIFY(timing.predecessor_verify>=Duration::zero());
            QVERIFY(timing.materialize>=Duration::zero());
            QVERIFY(timing.sample_verify>=Duration::zero());
            QVERIFY(timing.observe>=Duration::zero());
            QVERIFY(timing.carrier>=Duration::zero());
            QVERIFY(captured.value()->current(selector,source,fanout,*parallel.value()));
            QVERIFY(parallel.value()->changed_samples()==result.value()->changed_samples());
            QVERIFY(parallel.value()->before().means_fs==result.value()->before().means_fs);
            QVERIFY(parallel.value()->after().means_fs==result.value()->after().means_fs);
            const auto ps=parallel.value()->pcm()->view().channel(0);
            QVERIFY(ps);
            QCOMPARE(ps.value()->size(),samples.value()->size());
            for(std::size_t i=0;i<ps.value()->size();++i)
                QCOMPARE(std::bit_cast<std::uint64_t>((*ps.value())[i]),
                         std::bit_cast<std::uint64_t>((*samples.value())[i]));
        }
        parallelLease.reset();
        QCOMPARE(session.collect(),std::size_t{1});
        QCOMPARE((*selector.prepared_realization_snapshot()->view().channel(0).value())[2],3.0/32768.0);
        QVERIFY(selector.set_prepared_realization(realization(0,64)));
        QVERIFY(!captured.value()->current(selector,source,fanout,*result.value()));
        lease.reset();
        QCOMPARE(session.collect(),std::size_t{0});
    }
    QCOMPARE(session.collect(),std::size_t{0}); // carrier still owns the lease
    QVERIFY(retainedCandidate);
    QCOMPARE((*retainedCandidate->view().channel(0).value())[2],2.0/32768.0);
    retainedCandidate.reset();
    QCOMPARE(session.collect(),std::size_t{1});
}

void AuditionSourceSelectorTest::rpDcReopenStagesNativePairWithoutPublication()
{
    using namespace app::internal;
    using L=app::offline::ResourceLedger;
    constexpr std::uint64_t mib=1024ULL*1024;
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path=write_valid_wav(directory,QStringLiteral("rp-reopen.wav"),1);
    const auto altered=write_valid_wav(directory,QStringLiteral("rp-reopen-altered.wav"),2);
    QVERIFY(!path.isEmpty()&&!altered.isEmpty());
    const auto ref=reference_for(path);
    auto service=std::make_unique<FakePlaybackService>();
    app::PlaybackTransportViewModel transport{std::move(service)};
    app::AuditionSourceSelector selector{&transport};
    QVERIFY(selector.source_committed(ref,nullptr,app::AuditionSourceSelector::RawRetention::retain_immutable));
    const auto original=selector.raw_source_snapshot();
    const auto prior=selector.prepared_realization_snapshot();
    QVERIFY(original&&prior);
    const auto raw=original->pcm->view();
    const auto full=raw.absolute_range();
    const auto block=core::FrameCount::create(7);
    const auto scope=core::FrameRange::create(core::FrameIndex{2},core::FrameIndex{8});
    const std::array<double,1> offsets{1.0/32768.0};
    const auto params=dsp::DcCorrectionParameters::create(raw.format().channel_layout(),offsets);
    QVERIFY(block&&scope&&params);
    const auto corrected=dsp::materialize_stored_dc_window(*params.value(),*scope.value(),raw,full,full,*block.value());
    QVERIFY(corrected);
    const auto recipe=RpDcPersistenceRecipe::create(raw.format(),full,*scope.value(),*params.value(),
        rp_native_pcm_sha256_v1(raw),rp_native_pcm_sha256_v1(corrected.value()->view()));
    const auto sourceId=core::Uuid::parse("ae390000-0000-4000-8000-000000000003");
    QVERIFY(recipe&&sourceId);
    const auto nextEpoch=original->selector_source_epoch+1U;
    const auto job=RpDcReopenJob::capture(*sourceId.value(),ref,nextEpoch,*recipe.value(),*block.value());
    QVERIFY(job);
    RpProductRawSession session;
    auto now=L::Clock::now();
    const auto sample=[&]{
        now+=std::chrono::milliseconds{1};
        return L::Sample{now,{8*1024*mib,6*1024*mib},{1024*mib,1024*mib},true};
    };
    const auto rawRequest=job.value()->raw_allocation_request();
    const auto preparedRequest=job.value()->prepared_allocation_request();
    const auto first=sample();
    auto denied=sample();denied.audio_healthy=false;
    QVERIFY(!session.acquire_reopen_pair(rawRequest,preparedRequest,first,first.at,denied,denied.at));
    QCOMPARE(session.outstanding(),std::size_t{0});
    // A pressure event requires cooldown, so use a separate isolated
    // fixture ledger for successful pair admission, not a bypass in Product.
    RpProductRawSession healthySession;
    const auto good1=sample(),good2=sample();
    auto pair=healthySession.acquire_reopen_pair(rawRequest,preparedRequest,good1,good1.at,good2,good2.at);
    QVERIFY(pair);
    auto rawLease=std::move(pair->raw);
    auto preparedLease=std::move(pair->prepared);
    QVERIFY(rawLease&&preparedLease);
    QVERIFY(!job.value()->materialize(rawLease,rawLease,0));
    {
        auto staged=job.value()->materialize(rawLease,preparedLease,0);
        QVERIFY(staged);
        QVERIFY(staged.value()->matches(*sourceId.value(),ref,nextEpoch,*recipe.value()));
        QVERIFY(!staged.value()->matches(*sourceId.value(),ref,nextEpoch+1U,*recipe.value()));
        QCOMPARE(rp_native_pcm_sha256_v1(staged.value()->raw()->view()),recipe.value()->raw_digest());
        QCOMPARE(rp_native_pcm_sha256_v1(staged.value()->prepared()->view()),recipe.value()->prepared_digest());
        QVERIFY(selector.raw_source_snapshot()->pcm==original->pcm);
        QVERIFY(selector.prepared_realization_snapshot()==prior);
        rawLease.reset();preparedLease.reset();
        QCOMPARE(healthySession.collect(),std::size_t{0});
    }
    QCOMPARE(healthySession.collect(),std::size_t{2});
    {
        using Coordinator=RpDcReopenCoordinator;
        using State=Coordinator::State;
        Coordinator coordinator{healthySession};
        const auto start=[&](bool admitted){
            const auto a=sample(),b=sample();
            return coordinator.start(*job.value(),150U,0,admitted,true,Coordinator::Profile::balanced,
                a,a.at,b,b.at);
        };
        QVERIFY(!start(false));
        QVERIFY(start(true));
        QVERIFY(!start(true));
        QTRY_VERIFY((coordinator.poll(150U,true),!coordinator.busy()));
        QVERIFY(coordinator.state()==State::ready);
        const auto rev=coordinator.revision();
        QVERIFY(coordinator.current(150U,rev,*sourceId.value(),ref,nextEpoch,*recipe.value()));
        QVERIFY(!coordinator.current(151U,rev,*sourceId.value(),ref,nextEpoch,*recipe.value()));
        QVERIFY(!coordinator.current(150U,rev+1U,*sourceId.value(),ref,nextEpoch,*recipe.value()));
        QVERIFY(coordinator.poll(151U,true));
        QVERIFY(coordinator.state()==State::stale);
        QCOMPARE(healthySession.outstanding(),std::size_t{0});
        QVERIFY(start(true));
        coordinator.discard();
        QTRY_VERIFY((coordinator.poll(150U,true),!coordinator.busy()));
        QVERIFY(coordinator.state()==State::idle);
        QCOMPARE(healthySession.outstanding(),std::size_t{0});
    }
    QVERIFY(QFile::remove(path));
    QVERIFY(QFile::copy(altered,path));
    const auto good3=sample(),good4=sample();
    pair=healthySession.acquire_reopen_pair(rawRequest,preparedRequest,good3,good3.at,good4,good4.at);
    QVERIFY(pair);
    rawLease=std::move(pair->raw);preparedLease=std::move(pair->prepared);
    QVERIFY(rawLease&&preparedLease);
    QVERIFY(!job.value()->materialize(rawLease,preparedLease,0));
    QVERIFY(selector.raw_source_snapshot()->pcm==original->pcm);
    QVERIFY(selector.prepared_realization_snapshot()==prior);
    rawLease.reset();preparedLease.reset();
    QCOMPARE(healthySession.collect(),std::size_t{2});
}

void AuditionSourceSelectorTest::rpDcRecipeNativeRateAndLayoutMatrix()
{
    using namespace app::internal;
    const auto full=core::FrameRange::create(core::FrameIndex{0},core::FrameIndex{64});
    const auto scope=core::FrameRange::create(core::FrameIndex{2},core::FrameIndex{43});
    const auto frames=core::FrameCount::create(64);
    const auto one=core::FrameCount::create(1),odd=core::FrameCount::create(7);
    QVERIFY(full&&scope&&frames&&one&&odd);
    for(const auto rate:{44100,48000,88200,96000,176400,192000}){
        const auto sr=core::SampleRate::create(rate);
        QVERIFY(sr);
        for(const auto layout:{audio::ChannelLayout::MONO_C,audio::ChannelLayout::STEREO_LR}){
            const auto format=audio::AudioFormat::create(*sr.value(),layout);
            QVERIFY(format);
            auto buffer=audio::AudioBuffer::create(*format.value(),audio::FrameDomainId::SOURCE_PROCESSING_RATE,
                core::FrameIndex{0},*frames.value());
            QVERIFY(buffer);
            auto mutableView=buffer.value()->mutable_view();
            for(std::size_t channel=0;channel<format.value()->channel_count();++channel){
                const auto plane=mutableView.channel(channel);
                QVERIFY(plane);
                for(std::size_t i=0;i<plane.value()->size();++i)
                    (*plane.value())[i]=i==0?-0.0:static_cast<double>(i+channel)/128.0;
            }
            const auto raw=buffer.value()->view();
            const auto rawHash=rp_native_pcm_sha256_v1(raw);
            const std::array<double,2> offsets{0.03125,-0.015625};
            const auto params=dsp::DcCorrectionParameters::create(layout,
                std::span<const double>(offsets.data(),format.value()->channel_count()));
            QVERIFY(params);
            const auto corrected=dsp::materialize_stored_dc_window(*params.value(),*scope.value(),raw,
                *full.value(),*full.value(),*one.value());
            QVERIFY(corrected);
            const auto recipe=RpDcPersistenceRecipe::create(*format.value(),*full.value(),*scope.value(),
                *params.value(),rawHash,rp_native_pcm_sha256_v1(corrected.value()->view()));
            QVERIFY(recipe);
            const auto json=recipe.value()->encode();
            QVERIFY(json);
            const auto decoded=RpDcPersistenceRecipe::decode(*json.value());
            QVERIFY(decoded);
            const auto replay=decoded.value()->reconstruct(raw,*odd.value());
            QVERIFY(replay);
            QCOMPARE(rp_native_pcm_sha256_v1(replay.value()->view()),recipe.value()->prepared_digest());
            QCOMPARE(rp_native_pcm_sha256_v1(raw),rawHash);
            const auto object=QJsonDocument::fromJson(QByteArray::fromStdString(json.value()->canonical_utf8())).object();
            const auto reject=[&](QString key,QJsonValue value){
                auto altered=object;altered.insert(key,value);
                const auto invalid=project::OpaqueJsonValue::parse(QJsonDocument(altered).toJson(QJsonDocument::Compact).toStdString());
                return invalid&&!RpDcPersistenceRecipe::decode(*invalid.value());
            };
            QVERIFY(reject(QStringLiteral("begin"),QStringLiteral("-1")));
            QVERIFY(reject(QStringLiteral("end"),QStringLiteral("65")));
            QVERIFY(reject(QStringLiteral("frames"),QStringLiteral("064")));
            QVERIFY(reject(QStringLiteral("offsetBits"),QJsonArray{QStringLiteral("7ff8000000000000")}));
            QVERIFY(reject(QStringLiteral("raw"),QString(64,QLatin1Char('G'))));
            QVERIFY(reject(QStringLiteral("extra"),true));
        }
    }
}

void AuditionSourceSelectorTest::rpChangedCoverageBoundsFragmentedRepairs()
{
    using app::internal::RpChangedCoverage;
    RpChangedCoverage coverage;
    QVERIFY(coverage.complete()&&coverage.runs().empty());
    coverage.append_changed(2);
    coverage.append_changed(3);
    coverage.append_changed(7);
    QCOMPARE(coverage.count(),std::uint64_t{3});
    QCOMPARE(coverage.runs().size(),std::size_t{2});
    QCOMPARE(coverage.runs()[0].begin,std::int64_t{2});
    QCOMPARE(coverage.runs()[0].end,std::int64_t{4});
    RpChangedCoverage fragmented;
    for(std::size_t i=0;i<RpChangedCoverage::capacity+1;++i)
        fragmented.append_changed(static_cast<std::int64_t>(2*i));
    QVERIFY(!fragmented.complete());
    QCOMPARE(fragmented.runs().size(),RpChangedCoverage::capacity);
    QCOMPARE(fragmented.count(),static_cast<std::uint64_t>(RpChangedCoverage::capacity+1));
}

void AuditionSourceSelectorTest::rpDcCompanionAdmissionChargesSameLedger()
{
    using namespace app::internal;
    using L=app::offline::ResourceLedger;
    constexpr std::uint64_t mib=1024ULL*1024;
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path=write_valid_wav(directory,QStringLiteral("rp-dc-admission.wav"),1);
    QVERIFY(!path.isEmpty());
    const auto rate=core::SampleRate::create(48000);
    const auto format=audio::AudioFormat::create(*rate.value(),audio::ChannelLayout::MONO_C);
    const auto frames=core::FrameCount::create(64);
    QVERIFY(format&&frames);
    const app::AuditionSourceSelector::RawAllocationRequest request{
        reference_for(path),1U,*format.value(),*frames.value(),RpPcmPhase::before_prepared_replacement,0U};
    RpProductRawSession session;
    auto now=L::Clock::now();
    const auto sample=[&]{
        now+=std::chrono::milliseconds{1};
        return L::Sample{now,{8*1024*mib,6*1024*mib},{1024*mib,1024*mib},true};
    };
    const auto first=sample();
    auto serial=session.acquire_dc_repair(request,false,first,now);
    QVERIFY(serial);
    const auto serialCharge=session.charged_for_owner();
    QVERIFY(serialCharge);
    QCOMPARE(serialCharge->ram,64U*8U+RpProductRawSession::phase_extra_margin);
    QCOMPARE(serialCharge->commit,serialCharge->ram);
    const auto second=sample();
    auto pair=session.acquire_dc_repair(request,true,second,now);
    QVERIFY(pair);
    const auto both=session.charged_for_owner();
    QVERIFY(both);
    QCOMPARE(both->ram-serialCharge->ram,serialCharge->ram+RpProductRawSession::phase_extra_margin);
    QCOMPARE(both->commit,both->ram);
    QCOMPARE(session.outstanding(),std::size_t{2});
    const auto third=sample();
    QVERIFY(!session.acquire_dc_repair(request,true,std::nullopt,now));
    auto wrong=request;
    wrong.phase=RpPcmPhase::before_source_decode;
    QVERIFY(!session.acquire_dc_repair(wrong,true,third,now));
    serial.reset();
    QCOMPARE(session.collect(),std::size_t{1});
    QVERIFY(session.charged_for_owner());
    QCOMPARE(session.charged_for_owner()->ram,both->ram-serialCharge->ram);
    pair.reset();
    QCOMPARE(session.collect(),std::size_t{1});
    QCOMPARE(session.charged_for_owner()->ram,std::uint64_t{0});
    QCOMPARE(session.charged_for_owner()->commit,std::uint64_t{0});
}

void AuditionSourceSelectorTest::rpDcRepairWorkerLifecycle()
{
    using namespace app::internal;
    using namespace platform::windows::internal;
    using L=app::offline::ResourceLedger;
    using Coordinator=RpDcRepairCoordinator;
    using State=Coordinator::State;
    using Profile=Coordinator::Profile;
    using Selector=app::AuditionSourceSelector;
    constexpr std::uint64_t mib=1024ULL*1024;
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path=write_valid_wav(directory,QStringLiteral("rp-dc-repair-worker.wav"),1);
    QVERIFY(!path.isEmpty());
    auto service=std::make_unique<FakePlaybackService>();
    app::PlaybackTransportViewModel transport{std::move(service)};
    Selector selector{&transport};
    app::SourceSelectionViewModel source;
    const M18ProductExportIdentity identity{11U,12U,13U,0U,48000U,2U};
    auto authority=std::make_shared<M18ProductEpochTicketAuthority>(150U,identity);
    M18OwnerMutationFanout fanout{authority,150U,identity};
    RpProductRawSession resources;
    auto now=L::Clock::now();
    const auto sample=[&]{
        now+=std::chrono::milliseconds{1};
        return L::Sample{now,{8*1024*mib,6*1024*mib},{1024*mib,1024*mib},true};
    };
    selector.set_private_m18_mutation_admission(fanout.status_admission());
    source.set_private_m18_source_batch_begin(fanout.source_commit_batch());
    source.set_private_m18_checked_source_committed_handler([&](const core::ResourceReference& ref){
        const auto acquire=[&](const Selector::RawAllocationRequest& request){
            const auto observation=sample();
            return resources.acquire(request,observation,now);
        };
        return selector.source_committed(ref,nullptr,Selector::RawRetention::retain_immutable,{},acquire);
    });
    source.selectSource(QUrl::fromLocalFile(path));
    QVERIFY(source.has_source());
    Coordinator dc{selector,source,fanout,resources};
    const std::array<double,1> offsets{1.0/32768.0};
    const auto parameters=dsp::DcCorrectionParameters::create(audio::ChannelLayout::MONO_C,offsets);
    const auto scope=core::FrameRange::create(core::FrameIndex{2},core::FrameIndex{8});
    const auto block=core::FrameCount::create(3);
    QVERIFY(parameters&&scope&&block);
    const auto start=[&](bool admitted,bool idle,bool pair){
        const auto observation=sample();
        return dc.start(*parameters.value(),*scope.value(),*block.value(),admitted,idle,
            Profile::balanced,pair,observation,now);
    };
    QVERIFY(!start(false,true,true));
    QVERIFY(!start(true,false,true));
    const auto prior=selector.prepared_realization_snapshot();
    QVERIFY(start(true,true,true));
    QVERIFY(dc.busy()&&dc.state()==State::running);
    QVERIFY(!start(true,true,false));
    QTRY_VERIFY((dc.poll(true),!dc.busy()));
    QVERIFY(dc.state()==State::ready);
    QVERIFY(dc.current());
    QVERIFY(dc.current_batch_receipt()&&dc.current_batch_receipt()->reconciled());
    const auto offer=dc.current_offer();
    QVERIFY(offer&&dc.matches_offer(*offer));
    QCOMPARE(offer->revision(),dc.revision());
    QCOMPARE(dc.current()->changed_samples()[0],std::uint64_t{6});
    QVERIFY(selector.prepared_realization_snapshot()==prior);
    QVERIFY(!start(true,true,false));
    dc.discard();
    QVERIFY(!dc.current());
    QVERIFY(!dc.matches_offer(*offer));
    QCOMPARE(resources.outstanding(),std::size_t{2}); // offer is weak
    QVERIFY(start(true,true,false));
    QTRY_VERIFY((dc.poll(true),!dc.busy()));
    QVERIFY(dc.current());
    QVERIFY(!dc.matches_offer(*offer));
    const auto nextOffer=dc.current_offer();
    QVERIFY(nextOffer&&dc.matches_offer(*nextOffer));
    dc.discard();
    QCOMPARE(resources.outstanding(),std::size_t{2});
    QVERIFY(start(true,true,false));
    dc.discard();
    QTRY_VERIFY((dc.poll(true),!dc.busy()));
    QVERIFY(dc.state()==State::idle&&!dc.current());
    QCOMPARE(resources.outstanding(),std::size_t{2});
    QVERIFY(start(true,true,false));
    (void)dc.poll(false);
    QTRY_VERIFY((dc.poll(false),!dc.busy()));
    QVERIFY(dc.state()==State::idle&&!dc.current());
    QVERIFY(start(true,true,false));
    source.selectSource(QUrl::fromLocalFile(path));
    QTRY_VERIFY((dc.poll(true),!dc.busy()));
    QVERIFY(dc.state()==State::stale&&!dc.current());
    QVERIFY(start(true,true,false));
    QTRY_VERIFY((dc.poll(true),!dc.busy()));
    const auto liveOffer=dc.current_offer();
    QVERIFY(liveOffer);
    QVERIFY(!dc.commit_ready_exclusive_inactive(*offer,true));
    QVERIFY(!dc.commit_ready_exclusive_inactive(*liveOffer,false));
    QVERIFY(dc.current());
    const auto epoch=fanout.current_owner_snapshot();
    QVERIFY(epoch);
    bool reentryRefused=false,nestedMutationRefused=false;
    const auto listener=QObject::connect(&selector,&Selector::changed,&selector,[&]{
        dc.discard(); // must not erase the in-use candidate
        reentryRefused=!dc.commit_ready_exclusive_inactive(*liveOffer,true)&&!dc.current();
        nestedMutationRefused=!fanout.status_admission()("gain_parameters");
    });
    QVERIFY(dc.commit_ready_exclusive_inactive(*liveOffer,true));
    QObject::disconnect(listener);
    QVERIFY(reentryRefused&&nestedMutationRefused);
    QCOMPARE(fanout.current_owner_snapshot()->epoch,epoch->epoch+1U);
    QCOMPARE(fanout.current_owner_snapshot()->identity.source_generation,
        epoch->identity.source_generation);
    QVERIFY(dc.state()==State::applied&&!dc.current());
    QVERIFY(dc.current_applied());
    QCOMPARE(dc.current_applied()->changed_samples()[0],std::uint64_t{6});
    QVERIFY(!dc.commit_ready_exclusive_inactive(*liveOffer,true));
    QCOMPARE((*selector.prepared_realization_snapshot()->view().channel(0).value())[2],2.0/32768.0);
    source.selectSource(QUrl::fromLocalFile(path));
    QVERIFY(!dc.current_applied());
    QVERIFY(dc.poll(true));
    QVERIFY(dc.state()==State::stale);
}

void AuditionSourceSelectorTest::rpDehumH1AsyncStereoLifecycle()
{
    using namespace app::internal;
    using namespace platform::windows::internal;
    using L=app::offline::ResourceLedger;
    using Coordinator=RpDehumH1Coordinator;
    using State=Coordinator::State;
    using Profile=Coordinator::Profile;
    using Selector=app::AuditionSourceSelector;
    constexpr std::uint64_t mib=1024ULL*1024;
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path=write_valid_wav(directory,QStringLiteral("rp-dehum-h1-stereo.wav"),1,48000,2);
    QVERIFY(!path.isEmpty());
    auto service=std::make_unique<DehumFiniteFixturePlayback>();
    auto* finiteFixture=service.get();
    app::PlaybackTransportViewModel transport{std::move(service)};
    Selector selector{&transport};
    app::SourceSelectionViewModel source;
    const M18ProductExportIdentity identity{11U,12U,13U,0U,48000U,2U};
    auto authority=std::make_shared<M18ProductEpochTicketAuthority>(150U,identity);
    M18OwnerMutationFanout fanout{authority,150U,identity};
    RpProductRawSession resources;
    auto now=L::Clock::now();
    const auto sample=[&]{
        now+=std::chrono::milliseconds{1};
        return L::Sample{now,{8*1024*mib,6*1024*mib},{1024*mib,1024*mib},true};
    };
    selector.set_private_m18_mutation_admission(fanout.status_admission());
    source.set_private_m18_source_batch_begin(fanout.source_commit_batch());
    source.set_private_m18_checked_source_committed_handler([&](const core::ResourceReference& ref){
        const auto acquire=[&](const Selector::RawAllocationRequest& request){
            const auto observation=sample();
            return resources.acquire(request,observation,now);
        };
        return selector.source_committed(ref,nullptr,Selector::RawRetention::retain_immutable,{},acquire);
    });
    source.selectSource(QUrl::fromLocalFile(path));
    QVERIFY(source.has_source());
    Coordinator h1{selector,source,fanout,resources};
    const auto activity=h1.activity_signal();
    QVERIFY(activity&&!activity->load());
    const auto prepared=selector.prepared_realization_snapshot();
    QVERIFY(prepared);
    QCOMPARE(prepared->view().format().channel_count(),std::size_t{2});
    const auto full=prepared->view().absolute_range();
    const auto identityWitness=Coordinator::Job::capture(selector,source,fanout,41U,full);
    QVERIFY(identityWitness);
    QCOMPARE(identityWitness->owner_mismatch(selector,source,fanout,41U),0U);
    QCOMPARE(identityWitness->owner_mismatch(selector,source,fanout,42U),64U);
    QCOMPARE(identityWitness->owner_mismatch(selector,source,fanout,0U),1U);
    const auto digest=rp_native_pcm_sha256_v1(prepared->view());
    const auto raw=selector.raw_source_snapshot();
    QVERIFY(raw&&raw->pcm);
    const auto rawDigest=rp_native_pcm_sha256_v1(raw->pcm->view());
    const auto tap=RpDehumGQNativeTap::capture(selector,source,fanout,41U);
    QVERIFY(tap&&tap->current(selector,source,fanout,41U));
    QVERIFY(!tap->current(selector,source,fanout,42U));
    QVERIFY(!RpDehumGQNativeTap::capture(selector,source,fanout,0U));
    QVERIFY(tap->native_view().absolute_range()==full);
    QCOMPARE(rp_native_pcm_sha256_v1(tap->native_view()),digest);
    for(std::size_t ch=0;ch<2;++ch){
        const auto captured=tap->native_view().channel(ch);
        const auto actual=prepared->view().channel(ch);
        QVERIFY(captured&&actual&&captured.value()->data()==actual.value()->data());
    }
    {
        using namespace dsp::internal;
        const auto frames=tap->native_view().channel(0).value()->size();
        const auto n=static_cast<std::int64_t>(frames);
        const std::array<double,3> f{49.,50.,51.},amplitude{0.,2.,0.},zero{};
        const std::array<DehumReferenceSeriesInput,1> series{{{amplitude,zero}}};
        const DehumReferenceSearchBudget budget{{100,4,1,1,3,3,3},{12,0,0,0,0,0,0}};
        const auto he=dehum_reference_compose_he2(f,series,1,1,48000,1,budget);
        QVERIFY(he);
        const std::array<DehumReferenceBranch,1> branches{{
            {std::nullopt,2,1,{{dsp::EqFilterType::NOTCH,20.,{}}},
             {dsp::EqRouting::STEREO},{{n,0,n,0,0}}}}};
        const auto search=dehum_reference_compose_gh(*he,branches,48000,audio::ChannelLayout::STEREO_LR,n);
        QVERIFY(search&&search->plans.size()==3U);
        // No independently justified hum evidence: zero placeholders
        // are not a zero-radius certificate and all receipts are UNKNOWN.
        const std::vector<double> zeros(frames,0.);
        const std::array<std::span<const double>,2> profile{zeros,zeros};
        const DehumGQStudyPremises premises{true,true,true,true,false};
        app::offline::OfflineBatchExecutor executor;
        app::offline::PlaybackAdmission playback;
        const app::offline::BatchControls controls{nullptr,&playback,true,Profile::balanced};
        const auto gates=[](const auto&,auto,auto)->std::optional<DehumGQStudyGates>{
            return DehumGQStudyGates{{},{},{}};
        };
        const auto existing=resources.outstanding();
        const auto observation=sample();
        auto ticket=resources.acquire_dehum_gq_scratch(frames,2,3,3,0,4096,observation,now);
        QVERIFY(ticket);
        playback.publish(true);
        auto result=dehum_gq_native_study(*tap,std::move(*ticket),*search,profile,0.,
            6*frames,premises,gates,executor,controls,3,true);
        QVERIFY(result);
        const auto* offered=result->current(selector,source,fanout,41U);
        QVERIFY(offered&&offered->receipts.size()==3U&&offered->selection.unresolved&&
            !offered->selection.winner_ordinal);
        QVERIFY(!result->current(selector,source,fanout,42U));
        QCOMPARE(resources.outstanding(),existing+1U);
        QCOMPARE(rp_native_pcm_sha256_v1(prepared->view()),digest);
        result.reset();
        QCOMPARE(resources.collect(),std::size_t{1});
        QCOMPARE(resources.outstanding(),existing);
        // Same immutable native owner and plan/profile owners, now
        // executed by the explicit asynchronous study coordinator.
        using GQ=RpDehumGQCoordinator;
        GQ gq{selector,source,fanout,resources};
        const auto active=gq.activity_signal();
        auto plans=std::make_shared<const GQ::Search>(*search);
        auto hum=std::make_shared<const std::vector<std::vector<double>>>(
            std::vector<std::vector<double>>{zeros,zeros});
        const auto launch=[&](bool admitted,bool idle,bool known=false){
            const auto fresh=sample();
            const auto gate=known?GQ::Gate{[](const auto&,auto,auto)->std::optional<DehumGQStudyGates>{
                return DehumGQStudyGates{true,true,true};
            }}:GQ::Gate{gates};
            return gq.start(plans,hum,0.,6*frames,premises,gate,true,admitted,idle,
                Profile::balanced,3,0,4096,fresh,now);
        };
        QVERIFY(!launch(false,true));
        QVERIFY(!launch(true,false));
        QVERIFY(launch(true,true));
        QVERIFY(gq.busy()&&active->load());
        QVERIFY(!launch(true,true));
        QTRY_VERIFY((gq.poll(true),!gq.busy()));
        QVERIFY(gq.state()==GQ::State::ready&&gq.current()&&!active->load());
        QVERIFY(gq.current()->selection.unresolved&&!gq.current()->selection.winner_ordinal);
        QVERIFY(gq.current_search()==plans.get()&&gq.current_profile()==hum.get()&&gq.current_radius()==0.);
        for(std::size_t ordinal=0;ordinal<plans->plans.size();++ordinal)
            QVERIFY(gq.current_plan(ordinal)==&plans->plans[ordinal]);
        QVERIFY(!gq.current_plan(plans->plans.size()));
        QCOMPARE(resources.outstanding(),existing+1U);
        // Private synthetic authorization only. No causal inference or
        // real review admission follows from these UNKNOWN receipts.
        const auto rev=gq.revision();
        using ReviewRoute=DehumReferenceReviewRoute;
        using ReviewState=DehumReferenceReviewState;
        DehumReferenceReviewPremises review{};
        review.complete=review.current=review.exact_binding=review.candidate_present=true;
        review.private_render_verified=review.review_authorized=true;
        review.independent_risk_policy=review.risk_admissible=true;
        review.technical=review.spectral=review.local=true;
        review.exact_human_intent=review.independent_impact_policy=true;
        review.impact=true;
        const DehumAP2ImpactPolicy impactPolicy{true,{{frames,frames,1.,1.}},1.,1,4*frames};
        const auto impactBytes=impactPolicy.scratch_bytes(frames,2);
        QVERIFY(impactBytes&&*impactBytes>0);
        // External synthetic all-pass cannot upgrade the actual UNKNOWN gates.
        QVERIFY(gq.classify_current_review(0,rev,ReviewRoute::explicit_intent,review)==ReviewState::abstain);
        QVERIFY(gq.classify_current_review(0,rev+1,ReviewRoute::explicit_intent,review)==ReviewState::withhold);
        QVERIFY(gq.classify_current_review(plans->plans.size(),rev,ReviewRoute::explicit_intent,review)==ReviewState::withhold);
        std::atomic<bool> reviewCancel{true};
        QVERIFY(gq.classify_current_review(0,rev,ReviewRoute::explicit_intent,review,&reviewCancel)==ReviewState::withhold);
        QVERIFY(!gq.capture_classified_ap2_request(0,rev,ReviewRoute::explicit_intent,review));
        QVERIFY(!gq.capture_classified_ap2_request(0,rev,ReviewRoute::certified,review));
        QVERIFY(!gq.capture_classified_ap2_request(0,rev,ReviewRoute::explicit_intent,review,&reviewCancel));
        QVERIFY(!gq.capture_ap2_request(0,rev,false,true,true));
        QVERIFY(!gq.capture_ap2_request(0,rev,true,false,true));
        QVERIFY(!gq.capture_ap2_request(0,rev,true,true,false));
        QVERIFY(!gq.capture_ap2_request(0,rev+1,true,true,true));
        QVERIFY(!gq.capture_ap2_request(plans->plans.size(),rev,true,true,true));
        auto request=gq.capture_ap2_request(0,rev,true,true,true);
        QVERIFY(request);
        const auto ap2Sample=sample();
        auto ap2=resources.acquire_dehum_ap2_scratch(frames,2,frames,0,ap2Sample,now);
        QVERIFY(ap2);
        auto pair=request->build(std::move(*ap2),0,0,.5,2*frames,4*frames,4*frames);
        QVERIFY(pair&&pair->current(selector,source,fanout,rev));
        QVERIFY(!pair->current_classified_origin(selector,source,fanout,rev));
        QVERIFY(!pair->current_monitoring_identity(selector,source,fanout,rev));
        QVERIFY(!pair->current(selector,source,fanout,rev+1));
        QCOMPARE(resources.outstanding(),existing+2U);
        gq.invalidate();
        QVERIFY(!pair->current(selector,source,fanout,rev));
        QVERIFY(gq.classify_current_review(0,rev,ReviewRoute::explicit_intent,review)==ReviewState::withhold);
        QCOMPARE(resources.outstanding(),existing+2U); // request retains GQ2
        const auto staleSample=sample();
        auto staleTicket=resources.acquire_dehum_ap2_scratch(frames,2,frames,0,staleSample,now);
        QVERIFY(staleTicket);
        QVERIFY(!request->build(std::move(*staleTicket),0,0,.5,2*frames,4*frames,4*frames));
        QCOMPARE(resources.collect(),std::size_t{1});
        request.reset();pair.reset();
        QCOMPARE(resources.collect(),std::size_t{2});
        QCOMPARE(resources.outstanding(),existing);
        QVERIFY(launch(true,true));
        QTRY_VERIFY((gq.poll(true),!gq.busy()));
        QVERIFY(gq.current());
        QVERIFY(!launch(true,true));
        gq.discard();
        QVERIFY(launch(true,true,true));
        QTRY_VERIFY((gq.poll(true),!gq.busy()));
        QVERIFY(gq.current());
        const auto newRev=gq.revision();
        QVERIFY(gq.classify_current_review(0,rev,ReviewRoute::explicit_intent,review)==ReviewState::withhold);
        QVERIFY(gq.classify_current_review(0,newRev,ReviewRoute::explicit_intent,review)==ReviewState::review_required);
        QVERIFY(!gq.capture_classified_ap2_request(0,rev,ReviewRoute::explicit_intent,review));
        QVERIFY(!gq.capture_classified_ap2_request(plans->plans.size(),newRev,ReviewRoute::explicit_intent,review));
        QVERIFY(!gq.capture_classified_ap2_request(0,newRev,ReviewRoute::certified,review));
        QVERIFY(!gq.capture_classified_ap2_request(0,newRev,ReviewRoute::explicit_intent,review,&reviewCancel));
        {
            using AP2=RpDehumAP2Coordinator;
            using APState=AP2::State;
            AP2 ap{selector,source,fanout,resources};
            bool authorityAvailable=true,throwAuthority=false,sawMonitoring=false,revokeInside=false;
            const AP2::LiveAuthority ap2LiveAuthority=[&](const AP2::LiveBinding& binding){
                if(throwAuthority)throw std::runtime_error("fixture revocation");
                if(binding.monitoring)sawMonitoring=true;
                if(revokeInside){ap.invalidate();revokeInside=false;}
                return authorityAvailable&&binding.revision==newRev&&binding.ordinal==0U&&
                    binding.route==ReviewRoute::explicit_intent&&binding.left_context==0U&&
                    binding.right_context==0U&&binding.common_gain==.5&&binding.impact_policy&&
                    binding.impact_policy->independently_bound&&binding.impact_policy->global_peak==1.&&
                    binding.impact_policy->window_cap==1U&&binding.impact_policy->sample_cap==4*frames&&
                    (!binding.monitoring||(binding.monitoring->channels==2U&&
                        binding.monitoring->end-binding.monitoring->begin==frames&&
                        binding.monitoring->common_gain==.5));
            };
            const auto startAP=[&](bool admitted,bool idle,std::uint64_t revision,
                ReviewRoute route,AP2::Limits caps){
                const auto observation=sample();
                return ap.start(gq,0,revision,route,review,0,0,.5,caps,
                    admitted,idle,Profile::balanced,0,observation,now,ap2LiveAuthority,&impactPolicy);
            };
            const AP2::Limits caps{2*frames,4*frames,4*frames};
            const auto missingObservation=sample();
            QVERIFY(!ap.start(gq,0,newRev,ReviewRoute::explicit_intent,review,0,0,.5,caps,
                true,true,Profile::balanced,0,missingObservation,now,{}));
            authorityAvailable=false;
            QVERIFY(!startAP(true,true,newRev,ReviewRoute::explicit_intent,caps));
            authorityAvailable=true;
            QVERIFY(!startAP(false,true,newRev,ReviewRoute::explicit_intent,caps));
            QVERIFY(!startAP(true,false,newRev,ReviewRoute::explicit_intent,caps));
            QVERIFY(!startAP(true,true,rev,ReviewRoute::explicit_intent,caps));
            QVERIFY(!startAP(true,true,newRev,ReviewRoute::certified,caps));
            QVERIFY(!startAP(true,true,newRev,ReviewRoute::explicit_intent,{1,1,1}));
            QCOMPARE(resources.outstanding(),existing+1U);
            QVERIFY(startAP(true,true,newRev,ReviewRoute::explicit_intent,caps));
            QVERIFY(ap.busy()&&ap.state()==APState::running&&!ap.current()&&!ap.current_offer());
            QVERIFY(!startAP(true,true,newRev,ReviewRoute::explicit_intent,caps));
            ap.discard();
            QTRY_VERIFY((ap.poll(true),!ap.busy()));
            QVERIFY(ap.state()==APState::idle&&!ap.current());
            QCOMPARE(resources.outstanding(),existing+1U);
            QVERIFY(startAP(true,true,newRev,ReviewRoute::explicit_intent,caps));
            (void)ap.poll(false);
            QTRY_VERIFY((ap.poll(false),!ap.busy()));
            QVERIFY(ap.state()==APState::idle&&!ap.current());
            QCOMPARE(resources.outstanding(),existing+1U);
            QVERIFY(startAP(true,true,newRev,ReviewRoute::explicit_intent,caps));
            ap.invalidate();
            QTRY_VERIFY((ap.poll(true),!ap.busy()));
            QVERIFY(ap.state()==APState::stale&&!ap.current());
            QCOMPARE(resources.outstanding(),existing+1U);
            QVERIFY(startAP(true,true,newRev,ReviewRoute::explicit_intent,caps));
            QTRY_VERIFY((ap.poll(true),!ap.busy()));
            QVERIFY(ap.state()==APState::ready&&ap.current());
            QVERIFY(ap.current()->current_monitoring_identity(selector,source,fanout,newRev));
            const auto offer=ap.current_offer();
            QVERIFY(offer&&ap.current_for_offer(*offer)==ap.current());
            QCOMPARE(resources.outstanding(),existing+2U);
            auto ap2TransportInput=ap.pin_transport_input(*offer);
            QVERIFY(ap2TransportInput&&ap.transport_input_current(*ap2TransportInput));
            const auto* exact=ap.current()->current(selector,source,fanout,newRev);
            QVERIFY(exact);
            const auto aView=ap2TransportInput->without_intervention(),bView=ap2TransportInput->with_intervention();
            QVERIFY(aView.format()==bView.format()&&aView.absolute_range()==bView.absolute_range());
            QVERIFY(aView.absolute_start_frame().value()==0&&
                aView.frame_count().value()==static_cast<std::int64_t>(frames));
            QVERIFY(ap2TransportInput->native_crop()==prepared->view().absolute_range());
            QVERIFY(ap2TransportInput->transport_gain()==1.);
            for(std::size_t ch=0;ch<2;++ch){
                QVERIFY(aView.channel(ch).value()->data()==exact->a[ch].data());
                QVERIFY(bView.channel(ch).value()->data()==exact->b[ch].data());
            }
            const auto aBefore=rp_native_pcm_sha256_v1(aView),bBefore=rp_native_pcm_sha256_v1(bView);
            QVERIFY(!aBefore.isEmpty()&&!bBefore.isEmpty()&&aBefore!=bBefore);
            auto sinkLifetime=ap2TransportInput->lifetime();
            QVERIFY(sinkLifetime);
            QVERIFY(!startAP(true,true,newRev,ReviewRoute::explicit_intent,caps));
            ap.discard();
            QVERIFY(ap.state()==APState::idle&&!ap.current()&&!ap.current_offer()&&!ap.current_for_offer(*offer));
            QVERIFY(!ap.transport_input_current(*ap2TransportInput)&&!ap.pin_transport_input(*offer));
            ap2TransportInput.reset();
            QCOMPARE(resources.outstanding(),existing+2U);
            QCOMPARE(rp_native_pcm_sha256_v1(aView),aBefore);
            QCOMPARE(rp_native_pcm_sha256_v1(bView),bBefore);
            sinkLifetime.reset();
            QCOMPARE(resources.collect(),std::size_t{1});
            QCOMPARE(resources.outstanding(),existing+1U);
            qInfo("AH_DEHUM_AP2_TRANSPORT_INPUT_PASS zero_copy=1 arms=1 unity=1 revoke=1 lifetime=1");
            // Same revision, same plan, same gain: a fresh construction
            // still has a distinct offer lifetime, without a second PCM owner.
            QVERIFY(startAP(true,true,newRev,ReviewRoute::explicit_intent,caps));
            QTRY_VERIFY((ap.poll(true),!ap.busy()));
            const auto freshOffer=ap.current_offer();
            QVERIFY(freshOffer&&ap.current_for_offer(*freshOffer)==ap.current());
            QVERIFY(!ap.current_for_offer(*offer));
            QVERIFY(sawMonitoring);
            authorityAvailable=false;
            QVERIFY(!ap.current()&&!ap.current_offer()&&!ap.current_for_offer(*freshOffer));
            authorityAvailable=true;
            // A later PASS cannot revive an offer after observed loss.
            QVERIFY(!ap.current_for_offer(*freshOffer));
            QVERIFY(ap.poll(true));
            QVERIFY(ap.state()==APState::stale&&!ap.current());
            QCOMPARE(resources.outstanding(),existing+1U);
            QVERIFY(startAP(true,true,newRev,ReviewRoute::explicit_intent,caps));
            throwAuthority=true;
            QTRY_VERIFY((ap.poll(true),!ap.busy()));
            throwAuthority=false;
            QVERIFY(ap.state()==APState::stale&&!ap.current());
            QCOMPARE(resources.outstanding(),existing+1U);
            QVERIFY(startAP(true,true,newRev,ReviewRoute::explicit_intent,caps));
            QTRY_VERIFY((ap.poll(true),!ap.busy()));
            QVERIFY(ap.current()&&!ap.current_for_offer(*freshOffer));
            revokeInside=true;
            QVERIFY(!ap.current()); // callback explicitly revoked, despite returning true
            QVERIFY(!ap.current_offer());
            QVERIFY(ap.poll(true));
            QVERIFY(ap.state()==APState::stale);
            QCOMPARE(resources.outstanding(),existing+1U);
        }
        // An external prospective PASS without bound limits cannot form
        // a classified request. A valid but zero-impact policy must
        // refuse this nonzero actual native candidate before monitoring.
        QVERIFY(!gq.capture_classified_ap2_request(0,newRev,ReviewRoute::explicit_intent,review));
        auto unbound=impactPolicy;unbound.independently_bound=false;
        QVERIFY(!gq.capture_classified_ap2_request(0,newRev,ReviewRoute::explicit_intent,review,nullptr,&unbound));
        auto zeroImpact=impactPolicy;zeroImpact.global_peak=0.;
        auto deniedRequest=gq.capture_classified_ap2_request(0,newRev,ReviewRoute::explicit_intent,review,nullptr,&zeroImpact);
        QVERIFY(deniedRequest);
        const auto deniedSample=sample();
        auto deniedTicket=resources.acquire_dehum_ap2_scratch(frames,2,frames,*impactBytes,deniedSample,now);
        QVERIFY(deniedTicket);
        QVERIFY(!deniedRequest->build(std::move(*deniedTicket),0,0,.5,2*frames,4*frames,4*frames));
        QCOMPARE(resources.collect(),std::size_t{1});
        deniedRequest.reset();
        auto classifiedRequest=gq.capture_classified_ap2_request(0,newRev,ReviewRoute::explicit_intent,review,nullptr,&impactPolicy);
        QVERIFY(classifiedRequest);
        const auto lowScratchSample=sample();
        auto lowScratch=resources.acquire_dehum_ap2_scratch(frames,2,frames,*impactBytes-1,lowScratchSample,now);
        QVERIFY(lowScratch);
        QVERIFY(!classifiedRequest->build(std::move(*lowScratch),0,0,.5,2*frames,4*frames,4*frames));
        QCOMPARE(resources.collect(),std::size_t{1});
        const auto classifiedSample=sample();
        auto classifiedTicket=resources.acquire_dehum_ap2_scratch(frames,2,frames,*impactBytes,classifiedSample,now);
        QVERIFY(classifiedTicket);
        auto classifiedPair=classifiedRequest->build(std::move(*classifiedTicket),0,0,.5,2*frames,4*frames,4*frames);
        QVERIFY(classifiedPair&&classifiedPair->current(selector,source,fanout,newRev));
        const auto origin=classifiedPair->current_classified_origin(selector,source,fanout,newRev);
        QVERIFY(origin&&origin->route==ReviewRoute::explicit_intent&&origin->ordinal==0U&&origin->revision==newRev);
        QVERIFY(!classifiedPair->current_classified_origin(selector,source,fanout,rev));
        QVERIFY(!classifiedPair->current_monitoring_identity(selector,source,fanout,rev));
        const auto monitoringIdentity=classifiedPair->current_monitoring_identity(selector,source,fanout,newRev);
        const auto* monitor=classifiedPair->current(selector,source,fanout,newRev);
        QVERIFY(monitoringIdentity&&monitor);
        QVERIFY(monitoringIdentity->begin==monitor->begin&&monitoringIdentity->end==monitor->end&&
            monitoringIdentity->channels==2U&&monitoringIdentity->native_rate==48000U&&monitoringIdentity->common_gain==.5);
        std::array<std::span<const double>,2> aa{monitor->a[0],monitor->a[1]};
        std::array<std::span<const double>,2> bb{monitor->b[0],monitor->b[1]};
        const auto aDigest=rp_native_planar_pcm_sha256_v1(aa);
        const auto bDigest=rp_native_planar_pcm_sha256_v1(bb);
        QVERIFY(aDigest&&bDigest&&monitoringIdentity->a_digest==*aDigest&&monitoringIdentity->b_digest==*bDigest);
        QVERIFY(monitoringIdentity->end-monitoringIdentity->begin==frames);
        QCOMPARE(resources.outstanding(),existing+2U);
        review.exact_human_intent=false;
        QVERIFY(gq.classify_current_review(0,newRev,ReviewRoute::explicit_intent,review)==ReviewState::abstain);
        QVERIFY(gq.classify_current_review(0,newRev,ReviewRoute::certified,review)==ReviewState::abstain);
        QVERIFY(!gq.capture_classified_ap2_request(0,newRev,ReviewRoute::explicit_intent,review));
        // Changed external intent requires explicit owner invalidation,
        // which also revokes the already retained request and pair.
        gq.invalidate();
        QVERIFY(!classifiedPair->current(selector,source,fanout,newRev));
        QVERIFY(!classifiedPair->current_classified_origin(selector,source,fanout,newRev));
        QVERIFY(!classifiedPair->current_monitoring_identity(selector,source,fanout,newRev));
        QVERIFY(!gq.capture_classified_ap2_request(0,newRev,ReviewRoute::explicit_intent,review));
        classifiedRequest.reset();classifiedPair.reset();
        QCOMPARE(resources.collect(),std::size_t{2});
        QCOMPARE(resources.outstanding(),existing);
        gq.discard();
        QVERIFY(!gq.current_search()&&!gq.current_profile()&&!gq.current_radius()&&!gq.current_plan(0));
        QCOMPARE(resources.outstanding(),existing);
        QVERIFY(launch(true,true));
        gq.discard();
        QVERIFY(active->load());
        QTRY_VERIFY((gq.poll(true),!gq.busy()));
        QVERIFY(gq.state()==GQ::State::idle&&!gq.current()&&!active->load());
        QCOMPARE(resources.outstanding(),existing);
        QVERIFY(launch(true,true));
        (void)gq.poll(false);
        QTRY_VERIFY((gq.poll(false),!gq.busy()));
        QVERIFY(gq.state()==GQ::State::idle&&!gq.current()&&!active->load());
        QCOMPARE(resources.outstanding(),existing);
        QVERIFY(launch(true,true));
        gq.invalidate();
        QVERIFY(gq.state()==GQ::State::stale&&active->load()&&!gq.current());
        QVERIFY(!launch(true,true));
        QTRY_VERIFY((gq.poll(true),!gq.busy()));
        QVERIFY(gq.state()==GQ::State::stale&&!gq.current()&&!active->load());
        QCOMPARE(resources.outstanding(),existing);
        QVERIFY(launch(true,true,true));
        QTRY_VERIFY((gq.poll(true),!gq.busy()));
        QVERIFY(gq.current());
        {
            using AP2=RpDehumAP2Coordinator;
            AP2 ap{selector,source,fanout,resources};
            review.exact_human_intent=true;
            const auto ap2Observation=sample();
            QVERIFY(ap.start(gq,0,gq.revision(),ReviewRoute::explicit_intent,review,
                0,0,.5,{2*frames,4*frames,4*frames},true,true,Profile::balanced,0,ap2Observation,now,
                [](const AP2::LiveBinding&){return true;},&impactPolicy));
            QTRY_VERIFY((ap.poll(true),!ap.busy()));
            QVERIFY(ap.current());
            // External GQ owner invalidation revokes already-ready AP2
            // before AP2's next polling tick.
            gq.invalidate();
            QVERIFY(!ap.current());
            QVERIFY(ap.poll(true));
            QVERIFY(ap.state()==AP2::State::stale&&!ap.current());
        }
        QVERIFY(gq.state()==GQ::State::stale&&!gq.current()&&!active->load());
        QCOMPARE(resources.outstanding(),existing);
        QCOMPARE(rp_native_pcm_sha256_v1(prepared->view()),digest);
        qInfo("AH_DEHUM_OWNER_AP1_PASS actual_pair=1 measured_fail_refused=1 unbound_refused=1 insufficient_lease_refused=1");
    }
    const std::vector<double> frequencies{3000.0,6000.0};
    const auto start=[&](bool admitted,bool idle,bool pair){
        const auto observation=sample();
        return h1.start(full,64,frequencies,admitted,idle,Profile::balanced,pair,observation,now);
    };
    QVERIFY(!start(false,true,true));
    QVERIFY(!start(true,false,true));
    const auto baseline=resources.outstanding();
    QVERIFY(start(true,true,false));
    QVERIFY(h1.busy()&&activity->load()&&h1.current_analysis_pending());
    QVERIFY(!start(true,true,true));
    QTRY_VERIFY((h1.poll(true),!h1.busy()));
    QVERIFY(h1.state()==State::measured&&h1.current()&&!activity->load()&&!h1.current_analysis_pending());
    QCOMPARE(h1.current()->channels().size(),std::size_t{2});
    const auto projection=RpDehumH1Projection::from_current(h1);
    QVERIFY(projection);
    QVERIFY(projection->module()==RpRestorationModule::dehum);
    QVERIFY(projection->kind()==RpEvidenceKind::observation);
    QVERIFY(projection->tap()==RpEvidenceTap::stage_input);
    QVERIFY(projection->scope().region==full);
    QVERIFY(projection->scope().channels[0]&&projection->scope().channels[1]);
    QCOMPARE(projection->frequency_count(),frequencies.size());
    QCOMPARE(projection->bin_spacing_hz(),750.0);
    const auto left=h1.current()->channels()[0].bins[0].one_sided_psd;
    const auto right=h1.current()->channels()[1].bins[0].one_sided_psd;
    QCOMPARE(resources.outstanding(),baseline+1U);
    h1.discard();
    QCOMPARE(resources.outstanding(),baseline);
    QVERIFY(start(true,true,true));
    QTRY_VERIFY((h1.poll(true),!h1.busy()));
    QVERIFY(h1.current());
    const auto receipt=h1.current_batch_receipt();
    QVERIFY(receipt&&receipt->reconciled());
    QCOMPARE(receipt->jobs,2U);
    QCOMPARE(h1.current()->channels()[0].bins[0].one_sided_psd,left);
    QCOMPARE(h1.current()->channels()[1].bins[0].one_sided_psd,right);
    QCOMPARE(rp_native_pcm_sha256_v1(prepared->view()),digest);
    QCOMPARE(rp_native_pcm_sha256_v1(raw->pcm->view()),rawDigest);
    QVERIFY(selector.prepared_realization_snapshot()==prepared);
    h1.discard();
    QVERIFY(start(true,true,true));
    h1.discard();
    QVERIFY(!h1.current_analysis_pending());
    QVERIFY(activity->load()); // held until future is drained
    QTRY_VERIFY((h1.poll(true),!h1.busy()));
    QVERIFY(!activity->load());
    QVERIFY(h1.state()==State::idle&&!h1.current());
    QCOMPARE(resources.outstanding(),baseline);
    QVERIFY(start(true,true,true));
    (void)h1.poll(false);
    QTRY_VERIFY((h1.poll(false),!h1.busy()));
    QVERIFY(h1.state()==State::idle&&!h1.current());
    QCOMPARE(resources.outstanding(),baseline);
    QVERIFY(start(true,true,true));
    QVERIFY(h1.current_analysis_pending());
    source.selectSource(QUrl::fromLocalFile(path));
    QVERIFY(!h1.current_analysis_pending());
    QTRY_VERIFY((h1.poll(true),!h1.busy()));
    QVERIFY(h1.state()==State::stale&&!h1.current()&&!activity->load());
    QVERIFY(h1.stale_reason()!=0U);
    QVERIFY(identityWitness->owner_mismatch(selector,source,fanout,41U)!=0U);
    QVERIFY(!RpDehumH1Projection::from_current(h1));
    QVERIFY(!tap->current(selector,source,fanout,41U));
    QCOMPARE(rp_native_pcm_sha256_v1(tap->native_view()),digest);
    const auto replacement=RpDehumGQNativeTap::capture(selector,source,fanout,42U);
    QVERIFY(replacement&&replacement->current(selector,source,fanout,42U));
    {
        using namespace dsp::internal;
        using GQ=RpDehumGQCoordinator;
        const auto frames=replacement->native_view().channel(0).value()->size();
        const auto n=static_cast<std::int64_t>(frames);
        const std::array<double,3> f{49.,50.,51.},amplitude{0.,2.,0.},zero{};
        const std::array<DehumReferenceSeriesInput,1> series{{{amplitude,zero}}};
        const DehumReferenceSearchBudget budget{{100,4,1,1,3,3,3},{12,0,0,0,0,0,0}};
        const auto he=dehum_reference_compose_he2(f,series,1,1,48000,1,budget);
        QVERIFY(he);
        const std::array<DehumReferenceBranch,1> branches{{
            {std::nullopt,2,1,{{dsp::EqFilterType::NOTCH,20.,{}}},
             {dsp::EqRouting::STEREO},{{n,0,n,0,0}}}}};
        const auto search=dehum_reference_compose_gh(*he,branches,48000,audio::ChannelLayout::STEREO_LR,n);
        QVERIFY(search&&search->plans.size()==3U);
        auto plans=std::make_shared<const GQ::Search>(*search);
        const auto hum=std::make_shared<const std::vector<std::vector<double>>>(
            std::vector<std::vector<double>>(2,std::vector<double>(frames,0.)));
        const DehumGQStudyPremises premises{true,true,true,true,false};
        const auto gates=[](const auto&,auto,auto)->std::optional<DehumGQStudyGates>{
            return DehumGQStudyGates{{},{},{}};
        };
        GQ gq{selector,source,fanout,resources};
        const auto active=gq.activity_signal();
        const auto launch=[&](bool known=false){
            const auto fresh=sample();
            const auto gate=known?GQ::Gate{[](const auto&,auto,auto)->std::optional<DehumGQStudyGates>{
                return DehumGQStudyGates{true,true,true};
            }}:GQ::Gate{gates};
            return gq.start(plans,hum,0.,6*frames,premises,gate,true,true,true,
                Profile::balanced,3,0,4096,fresh,now);
        };
        QVERIFY(launch());
        QTRY_VERIFY((gq.poll(true),!gq.busy()));
        QVERIFY(gq.current()&&gq.state()==GQ::State::ready);
        source.selectSource(QUrl::fromLocalFile(path));
        QVERIFY(!gq.current()); // refuse readback even before owner poll
        QVERIFY(gq.classify_current_review(0,gq.revision(),DehumReferenceReviewRoute::explicit_intent,
            DehumReferenceReviewPremises{})==DehumReferenceReviewState::withhold);
        QVERIFY(!gq.current_search()&&!gq.current_profile()&&!gq.current_radius()&&!gq.current_plan(0));
        QVERIFY(!replacement->current(selector,source,fanout,42U));
        (void)resources.collect();
        const auto retained=resources.outstanding();
        (void)gq.poll(true);
        QVERIFY(gq.state()==GQ::State::stale&&!gq.current());
        QCOMPARE(resources.outstanding()+1U,retained);
        const auto held=RpDehumGQNativeTap::capture(selector,source,fanout,43U);
        QVERIFY(held);
        const auto heldDigest=rp_native_pcm_sha256_v1(held->native_view());
        QVERIFY(launch());
        source.selectSource(QUrl::fromLocalFile(path)); // before result handoff
        QVERIFY(!gq.current());
        QTRY_VERIFY((gq.poll(true),!gq.busy()));
        QVERIFY(gq.state()==GQ::State::stale&&!gq.current()&&!active->load());
        QVERIFY(!held->current(selector,source,fanout,43U));
        QCOMPARE(rp_native_pcm_sha256_v1(held->native_view()),heldDigest);
        QVERIFY(launch());
        QTRY_VERIFY((gq.poll(true),!gq.busy()));
        QVERIFY(gq.state()==GQ::State::ready&&gq.current());
        gq.discard();
        QVERIFY(!gq.current()&&!active->load());
        using AP2=RpDehumAP2Coordinator;
        using Route=DehumReferenceReviewRoute;
        DehumReferenceReviewPremises review{};
        review.complete=review.current=review.exact_binding=review.candidate_present=true;
        review.private_render_verified=review.review_authorized=true;
        review.independent_risk_policy=review.risk_admissible=true;
        review.technical=review.spectral=review.local=true;
        review.exact_human_intent=review.independent_impact_policy=true;
        review.impact=true;
        const DehumAP2ImpactPolicy impactPolicy{true,{{frames,frames,1.,1.}},1.,1,4*frames};
        const auto impactBytes=impactPolicy.scratch_bytes(frames,2);
        QVERIFY(impactBytes&&*impactBytes>0);
        // Pending and ready AP2 must independently reject same-path
        // replacement, without waiting for GQ to poll or invalidate.
        for(const bool ready:{false,true}){
            QVERIFY(launch(true));
            QTRY_VERIFY((gq.poll(true),!gq.busy()));
            const auto prior=selector.prepared_realization_snapshot();
            QVERIFY(prior);
            const auto priorDigest=rp_native_pcm_sha256_v1(prior->view());
            AP2 ap{selector,source,fanout,resources};
            const auto observation=sample();
            QVERIFY(ap.start(gq,0,gq.revision(),Route::explicit_intent,review,
                0,0,.5,{2*frames,4*frames,4*frames},true,true,Profile::balanced,0,observation,now,
                [](const AP2::LiveBinding&){return true;},&impactPolicy));
            if(ready){
                QTRY_VERIFY((ap.poll(true),!ap.busy()));
                QVERIFY(ap.current());
            }else{
                QVERIFY(ap.busy()&&!ap.current());
            }
            const auto offer=ap.current_offer();
            QCOMPARE(offer.has_value(),ready);
            source.selectSource(QUrl::fromLocalFile(path));
            QVERIFY(!gq.current()&&!ap.current()&&!ap.current_offer());
            if(offer)QVERIFY(!ap.current_for_offer(*offer));
            QTRY_VERIFY((ap.poll(true),!ap.busy()));
            QVERIFY(ap.state()==AP2::State::stale&&!ap.current());
            (void)gq.poll(true);
            QVERIFY(gq.state()==GQ::State::stale&&!gq.current());
            QCOMPARE(rp_native_pcm_sha256_v1(prior->view()),priorDigest);
        }
        // Park BEFORE capture: never rebase an old offer across a route mutation.
        // This decoded source has never been auditioned. The idempotent
        // empty-device path must reconcile SOURCE mode without a new epoch.
        const auto beforePark=fanout.current_owner_snapshot();
        QVERIFY(beforePark&&!selector.active_target());
        QVERIFY(finiteFixture->ordinary.state==core::PlaybackState::NO_SOURCE);
        const auto beforeParkClears=finiteFixture->ordinary.clearCalls;
        QVERIFY(selector.park_stopped_restore_audition());
        QVERIFY(selector.park_stopped_restore_audition());
        const auto afterPark=fanout.current_owner_snapshot();
        QVERIFY(afterPark&&afterPark->epoch==beforePark->epoch&&afterPark->identity==beforePark->identity);
        QCOMPARE(finiteFixture->ordinary.clearCalls,beforeParkClears);
        QVERIFY(!selector.active_target());
        QVERIFY(launch(true));
        QTRY_VERIFY((gq.poll(true),!gq.busy()));
        AP2 ap{selector,source,fanout,resources};
        const auto finiteObservation=sample();
        QVERIFY(ap.start(gq,0,gq.revision(),Route::explicit_intent,review,
            0,0,.5,{2*frames,4*frames,4*frames},true,true,Profile::balanced,0,finiteObservation,now,
            [](const AP2::LiveBinding&){return true;},&impactPolicy));
        QTRY_VERIFY((ap.poll(true),!ap.busy()));
        const auto finiteOffer=ap.current_offer();
        QVERIFY(finiteOffer);
        using Finite=RpDehumFiniteTransport<DehumFiniteFixturePlayback>;
        Finite finite{ap};
        RpDehumWindowsFiniteTransport actualWindows{ap};
        bool policy=true,deviceAllowed=true;
        const Finite::Admission admitFinite=[&](const AP2::TransportBinding& binding){
            return policy&&binding.review.monitoring&&binding.review.common_gain==.5&&
                binding.review.revision==gq.revision()&&binding.review.ordinal==0U&&
                binding.native_crop==selector.prepared_realization_snapshot()->view().absolute_range();
        };
        const Finite::Protection protectFinite=[&](const AP2::TransportBinding& binding,const Finite::Device& d){
            return deviceAllowed&&binding.review.monitoring&&d.installation==finiteFixture->token&&
                d.common_gain==1.&&d.opaque_endpoint_id=="fixture-only";
        };
        QVERIFY(!actualWindows.begin(*finiteOffer,true,admitFinite,protectFinite));
        QVERIFY(!actualWindows.command(Finite::Request{}));QVERIFY(!actualWindows.poll());QVERIFY(actualWindows.retire());
        QVERIFY(!finite.begin(*finiteOffer,false,admitFinite,protectFinite));
        QVERIFY(!finite.begin(*finiteOffer,true,{},protectFinite));
        policy=false;QVERIFY(!finite.begin(*finiteOffer,true,admitFinite,protectFinite));
        policy=true;QCOMPARE(finiteFixture->installs,0);
        deviceAllowed=false;
        const auto deviceDenied=finite.begin(*finiteOffer,true,admitFinite,protectFinite);
        QVERIFY(!deviceDenied);
        QCOMPARE(QString::fromStdString(deviceDenied.error()->message()),
            QStringLiteral("AH_DEHUM_FINITE_DEVICE_PROTECTION_REFUSED"));
        QCOMPARE(finiteFixture->installs,1);QCOMPARE(finiteFixture->retires,1);
        QVERIFY(!finite.active()&&finiteFixture->ordinary.playCalls==0);
        deviceAllowed=true;
        const auto finiteStarted=finite.begin(*finiteOffer,true,admitFinite,protectFinite);
        QVERIFY2(finiteStarted,finiteStarted?"":qPrintable(QString::fromStdString(finiteStarted.error()->message())));
        QVERIFY(finite.active()&&finite.poll()&&finiteFixture->ordinary.playCalls==0);
        QVERIFY(!fanout.status_admission()("switch_target"));
        Finite::Request finiteCommand;finiteCommand.action=Finite::Action::SET_LOOP;
        QVERIFY(!finite.command(finiteCommand));
        finiteCommand.action=Finite::Action::TOGGLE_ARM;finiteCommand.arm=Finite::Arm::with_intervention;
        QVERIFY(finite.command(finiteCommand));
        finiteCommand.action=Finite::Action::PLAY;QVERIFY(finite.command(finiteCommand));
        QCOMPARE(finiteFixture->ordinary.playCalls,1);
        finiteCommand.action=Finite::Action::TOGGLE_ARM;QVERIFY(!finite.command(finiteCommand));
        finiteCommand.action=Finite::Action::STOP;QVERIFY(finite.command(finiteCommand));
        // Same immutable AP2 offer, independently admitted loop installation.
        QVERIFY(finite.retire()&&!finite.active());
        QVERIFY(!actualWindows.begin_loop(*finiteOffer,true,admitFinite,protectFinite));
        QVERIFY(!finite.begin_loop(*finiteOffer,false,admitFinite,protectFinite));
        const auto loopStarted=finite.begin_loop(*finiteOffer,true,admitFinite,protectFinite);
        QVERIFY2(loopStarted,loopStarted?"":qPrintable(QString::fromStdString(loopStarted.error()->message())));
        const auto loopInitial=finite.poll();
        QVERIFY(loopInitial&&loopInitial->automatic&&loopInitial->protected_loop_device&&
            !loopInitial->finite_device&&!loopInitial->selected_finite_arm&&!loopInitial->consumed_arm);
        QVERIFY(loopInitial->transport.loop&&loopInitial->transport.loop->begin().value()==0&&
            loopInitial->transport.loop->end().value()==static_cast<std::int64_t>(frames));
        finiteCommand.action=Finite::Action::SET_LOOP;QVERIFY(!finite.command(finiteCommand));
        finiteCommand.action=Finite::Action::SET_AUTOMATIC;finiteCommand.automatic=false;
        QVERIFY(!finite.command(finiteCommand)); // no consumed evidence
        finiteCommand.action=Finite::Action::PLAY;QVERIFY(finite.command(finiteCommand));
        // Fixture supplies simulated service observations, not audio evidence.
        finiteFixture->consumed=Finite::Arm::without_intervention;
        finiteCommand.action=Finite::Action::SET_AUTOMATIC;QVERIFY(finite.command(finiteCommand));
        finiteCommand.action=Finite::Action::TOGGLE_ARM;finiteCommand.arm=Finite::Arm::with_intervention;
        QVERIFY(!finite.command(finiteCommand)); // pending policy
        finiteFixture->pendingMode=false;
        QVERIFY(finite.command(finiteCommand));
        finiteFixture->consumed=Finite::Arm::with_intervention;finiteFixture->pendingMode=false;
        finiteCommand.action=Finite::Action::SET_AUTOMATIC;finiteCommand.automatic=true;
        QVERIFY(finite.command(finiteCommand));
        finiteFixture->pendingMode=false;
        finiteCommand.action=Finite::Action::STOP;QVERIFY(finite.command(finiteCommand));
        qInfo("AH_DEHUM_PROTECTED_LOOP_PASS exact_crop=1 separate_device=1 consumed_gate=1 pending_gate=1");
        // Exercise the nonzero-crop projection separately from the actual
        // full-file AP2 fixture. Never change its immutable native crop.
        const auto range=[](std::int64_t start,std::int64_t end){
            return *core::FrameRange::create(core::FrameIndex{start},core::FrameIndex{end}).value();
        };
        core::PlaybackSnapshot localDisplay;
        localDisplay.state=core::PlaybackState::STOPPED;
        localDisplay.position=core::FrameIndex{7};
        localDisplay.duration=*core::FrameCount::create(20).value();
        localDisplay.loop=range(0,20);
        const auto projected=Finite::project_source(localDisplay,range(40,60),range(0,100));
        QVERIFY(projected&&projected->position.value()==47&&projected->duration->value()==100&&
            projected->loop==range(40,60));
        QVERIFY(!Finite::project_source(localDisplay,range(90,110),range(0,100)));
        const auto cropMap=RpPairedSourceCrop::make(range(40,60),range(0,100));
        QVERIFY(cropMap&&cropMap->local_seek(core::FrameIndex{40})==core::FrameIndex{0});
        QVERIFY(cropMap->local_seek(core::FrameIndex{59})==core::FrameIndex{19});
        QVERIFY(!cropMap->local_seek(core::FrameIndex{39})&&!cropMap->local_seek(core::FrameIndex{60}));
        auto wrongDomain=localDisplay;
        wrongDomain.audibleRealization.phase=core::AudibleHandoffPhase::NEW;
        QVERIFY(!cropMap->project(wrongDomain));
        wrongDomain=localDisplay;wrongDomain.loop=range(1,20);
        QVERIFY(!cropMap->project(wrongDomain));
        wrongDomain=localDisplay;wrongDomain.position=core::FrameIndex{21};
        QVERIFY(!cropMap->project(wrongDomain));
        QVERIFY(finite.bind_loop_controls());
        QVERIFY(transport.paired_audition_active()&&transport.can_play());
        QVERIFY(!transport.stop_and_clear());
        QVERIFY(!transport.set_loop_source_range(range(0,10)));
        QVERIFY(!transport.set_paired_audition_loop(range(0,10)));
        QVERIFY(transport.seek_source_frame(core::FrameIndex{7}));
        QCOMPARE(transport.position_frames(),qint64{7});
        QVERIFY(!transport.seek_source_frame(core::FrameIndex{static_cast<std::int64_t>(frames)}));
        const auto keys=transport.paired_audition_selector();
        const auto ownerKey=keys.value(QStringLiteral("ownerKey")).toString();
        const auto sessionKey=keys.value(QStringLiteral("sessionKey")).toString();
        QVERIFY(ownerKey.startsWith(QStringLiteral("dehum/"))&&!sessionKey.isEmpty());
        QVERIFY(!transport.requestPairedAuditionAutomatic(ownerKey,sessionKey+QStringLiteral("0"),false));
        transport.playOrResume();QVERIFY(transport.is_playing());
        finiteFixture->consumed=Finite::Arm::with_intervention;
        QVERIFY(transport.requestPairedAuditionAutomatic(ownerKey,sessionKey,false));
        QVERIFY(!transport.requestPairedAuditionToggle(ownerKey,sessionKey,QStringLiteral("without")));
        finiteFixture->pendingMode=false;
        QVERIFY(transport.requestPairedAuditionToggle(ownerKey,sessionKey,QStringLiteral("without")));
        transport.pause();QVERIFY(transport.is_paused());
        const auto finiteRetained=resources.outstanding();
        finiteFixture->refuseRetire=true;deviceAllowed=false;
        QVERIFY(!finite.poll()&&finite.active()&&finite.revoked());
        QVERIFY(finiteFixture->first&&finiteFixture->second&&transport.paired_audition_active());
        deviceAllowed=true;QVERIFY(!finite.poll()&&!finite.command(finiteCommand));
        ap.discard();QCOMPARE(resources.outstanding(),finiteRetained);
        QVERIFY(!finite.retire()&&finite.active());
        finiteFixture->refuseRetire=false;
        transport.stop(); // explicit exact-owner Stop retries retirement and detaches
        QVERIFY(!finite.active()&&!transport.paired_audition_active());
        QVERIFY(!transport.requestPairedAuditionAutomatic(ownerKey,sessionKey,true));
        QVERIFY(!finiteFixture->first&&!finiteFixture->second);
        qInfo("AH_DEHUM_GUI_LOOP_PASS mapped=1 keys=1 locked_crop=1 stop_retry=1");
        QCOMPARE(resources.collect(),std::size_t{1});
        QVERIFY(!finite.begin(*finiteOffer,true,admitFinite,protectFinite));
        gq.discard();
        qInfo("AH_DEHUM_FINITE_OWNER_PASS parked=1 separate_device=1 stopped=1 exclusive=1 revoked=1 retry=1");
    }
}

void AuditionSourceSelectorTest::rpDehumPartialOwnerMatrix_data()
{
    QTest::addColumn<int>("nativeRate");
    QTest::addColumn<int>("nativeChannels");
    for(const int rate:{44100,48000,88200,96000,176400,192000}){
        for(const int count:{1,2}){
            const auto name=QByteArray::number(rate)+"-"+QByteArray::number(count)+"ch";
            QTest::newRow(name.constData())<<rate<<count;
        }
    }
}

void AuditionSourceSelectorTest::rpDehumPartialOwnerMatrix()
{
    using namespace app::internal;
    using namespace platform::windows::internal;
    using namespace dsp::internal;
    using GQ=RpDehumGQCoordinator;
    using AP2=RpDehumAP2Coordinator;
    using Finite=RpDehumFiniteTransport<DehumFiniteFixturePlayback>;
    using L=app::offline::ResourceLedger;
    QFETCH(int,nativeRate);
    QFETCH(int,nativeChannels);
    const auto fs=static_cast<std::uint32_t>(nativeRate);
    const auto channels=static_cast<std::size_t>(nativeChannels);
    const auto layout=channels==1?audio::ChannelLayout::MONO_C:audio::ChannelLayout::STEREO_LR;
    constexpr std::uint64_t mib=1024ULL*1024;
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path=write_valid_wav(directory,QStringLiteral("rp-dehum-partial.wav"),1,fs,
        static_cast<std::uint16_t>(channels));
    QVERIFY(!path.isEmpty());
    auto service=std::make_unique<DehumFiniteFixturePlayback>();
    auto* observed=service.get();
    app::PlaybackTransportViewModel transport{std::move(service)};
    app::AuditionSourceSelector selector{&transport};
    app::SourceSelectionViewModel source;
    const M18ProductExportIdentity identity{11U,12U,13U,0U,fs,static_cast<std::uint32_t>(channels)};
    auto authority=std::make_shared<M18ProductEpochTicketAuthority>(150U,identity);
    M18OwnerMutationFanout fanout{authority,150U,identity};
    RpProductRawSession resources;
    auto now=L::Clock::now();
    const auto sample=[&]{
        now+=std::chrono::milliseconds{1};
        return L::Sample{now,{8*1024*mib,6*1024*mib},{1024*mib,1024*mib},true};
    };
    selector.set_private_m18_mutation_admission(fanout.status_admission());
    source.set_private_m18_source_batch_begin(fanout.source_commit_batch());
    source.set_private_m18_checked_source_committed_handler([&](const core::ResourceReference& ref){
        const auto acquire=[&](const app::AuditionSourceSelector::RawAllocationRequest& request){
            const auto observation=sample();
            return resources.acquire(request,observation,now);
        };
        return selector.source_committed(ref,nullptr,
            app::AuditionSourceSelector::RawRetention::retain_immutable,{},acquire);
    });
    source.selectSource(QUrl::fromLocalFile(path));
    QVERIFY(source.has_source()&&selector.park_stopped_restore_audition());
    const auto prepared=selector.prepared_realization_snapshot();
    const auto raw=selector.raw_source_snapshot();
    QVERIFY(prepared&&raw&&raw->pcm);
    const auto view=prepared->view();
    const auto frames=static_cast<std::size_t>(view.frame_count().value());
    const auto n=static_cast<std::int64_t>(frames);
    QVERIFY(frames>=32U&&view.format().channel_count()==channels);
    const auto beforeDigest=rp_native_pcm_sha256_v1(view);
    const auto rawDigest=rp_native_pcm_sha256_v1(raw->pcm->view());
    // Actual partial T1 geometry, not an independently chosen playback crop.
    const std::int64_t begin=n/4,end=n-n/4;
    constexpr std::size_t left=2,right=3;
    const auto range=[](std::int64_t lo,std::int64_t hi){
        return *core::FrameRange::create(core::FrameIndex{lo},core::FrameIndex{hi}).value();
    };
    const auto crop=range(begin-static_cast<std::int64_t>(left),end+static_cast<std::int64_t>(right));
    const std::array<double,3> f{49.,50.,51.},amplitude{0.,2.,0.},zero{};
    const std::array<DehumReferenceSeriesInput,1> series{{{amplitude,zero}}};
    const DehumReferenceSearchBudget budget{{100,4,1,1,3,3,3},{12,0,0,0,0,0,0}};
    const auto he=dehum_reference_compose_he2(f,series,1,1,fs,1,budget);
    QVERIFY(he);
    const std::array<DehumReferenceBranch,1> branches{{
        {std::nullopt,2,1,{{dsp::EqFilterType::NOTCH,20.,{}}},
         {dsp::EqRouting::STEREO},{{n,begin,end,2,2}}}}};
    const auto search=dehum_reference_compose_gh(*he,branches,fs,layout,n);
    QVERIFY(search&&search->plans.size()==3U);
    const auto plans=std::make_shared<const GQ::Search>(*search);
    const auto hum=std::make_shared<const GQ::Hum>(channels,std::vector<double>(frames,0.));
    const DehumGQStudyPremises premises{true,true,true,true,false};
    GQ gq{selector,source,fanout,resources};
    const auto gqSample=sample();
    QVERIFY(gq.start(plans,hum,0.,3*channels*frames,premises,
        [](const auto&,auto,auto)->std::optional<DehumGQStudyGates>{return DehumGQStudyGates{true,true,true};},
        true,true,true,GQ::Profile::balanced,3,0,4096,gqSample,now));
    QTRY_VERIFY((gq.poll(true),!gq.busy()));
    QVERIFY(gq.current());
    DehumReferenceReviewPremises review{};
    review.complete=review.current=review.exact_binding=review.candidate_present=true;
    review.private_render_verified=review.review_authorized=true;
    review.independent_risk_policy=review.risk_admissible=true;
    review.technical=review.spectral=review.local=true;
    review.exact_human_intent=review.independent_impact_policy=true;
    review.impact=true;
    const DehumAP2ImpactPolicy impactPolicy{true,{{frames,frames,1.,1.}},1.,1,2*channels*frames};
    AP2 ap{selector,source,fanout,resources};
    const auto apSample=sample();
    QVERIFY(ap.start(gq,0,gq.revision(),DehumReferenceReviewRoute::explicit_intent,review,
        left,right,.5,{channels*frames,2*channels*frames,2*channels*frames},
        true,true,GQ::Profile::balanced,0,apSample,now,
        [](const AP2::LiveBinding&){return true;},&impactPolicy));
    QTRY_VERIFY((ap.poll(true),!ap.busy()));
    const auto offer=ap.current_offer();
    QVERIFY(offer);
    const auto* pair=ap.current();
    QVERIFY(pair);
    const auto pin=ap.pin_transport_input(*offer);
    QVERIFY(pin&&pin->native_crop()==crop&&pin->transport_gain()==1.);
    const auto& binding=pin->binding();
    QVERIFY(binding.review.monitoring&&binding.review.monitoring->channels==channels&&
        binding.review.monitoring->native_rate==fs);
    QVERIFY(binding.review.full&&binding.review.full->affected==range(begin,end));
    QVERIFY(binding.review.full->source_digest==gq.current()->input_digest&&
        binding.review.full->candidate_digest==gq.current()->candidate_digests[0]);
    QVERIFY(binding.review.full->source_digest!=binding.review.full->candidate_digest);
    QVERIFY(rp_native_view_digest(view)==binding.review.full->source_digest);
    std::array<std::span<const double>,2> fullPlanes{};
    for(std::size_t ch=0;ch<channels;++ch)fullPlanes[ch]=*view.channel(ch).value();
    const auto rendered=dehum_gq_reference_rematerialize(*plans,*gq.current(),0,
        std::span<const std::span<const double>>(fullPlanes).first(channels),fs,true,true,channels*frames);
    QVERIFY(rendered&&rendered->size()==channels);
    auto created=audio::AudioBuffer::create(view.format(),audio::FrameDomainId::SOURCE_PROCESSING_RATE,
        core::FrameIndex{0},view.frame_count());
    QVERIFY(created);
    auto staged=std::make_shared<audio::AudioBuffer>(std::move(*created.value()));
    for(std::size_t ch=0;ch<channels;++ch){
        auto target=staged->mutable_view().channel(ch);
        QVERIFY(target&&target.value()->size()==(*rendered)[ch].size());
        std::copy((*rendered)[ch].begin(),(*rendered)[ch].end(),target.value()->begin());
    }
    QVERIFY(dehum_stage_pcm_matches(binding,staged->view()));
    QVERIFY(!dehum_stage_pcm_matches(binding,view));
    const auto aView=pin->without_intervention(),bView=pin->with_intervention();
    QVERIFY(!dehum_stage_pcm_matches(binding,bView)); // listening crop and gain are not the correction
    QVERIFY(aView.absolute_range()==range(0,crop.end().value()-crop.begin().value())&&
        bView.absolute_range()==aView.absolute_range());
    for(std::size_t ch=0;ch<channels;++ch){
        const auto sourcePlane=view.channel(ch),aPlane=aView.channel(ch),bPlane=bView.channel(ch);
        QVERIFY(sourcePlane&&aPlane&&bPlane);
        for(std::size_t i=0;i<aPlane.value()->size();++i)
            QCOMPARE((*aPlane.value())[i],.5*(*sourcePlane.value())[i+static_cast<std::size_t>(crop.begin().value())]);
    }
    Finite finite{ap};
    const auto admitted=[&](const AP2::TransportBinding& current){
        return current.native_crop==crop&&current.review.monitoring&&
            current.review.monitoring->native_rate==fs&&current.review.monitoring->channels==channels;
    };
    const auto protectedDevice=[&](const AP2::TransportBinding&,const Finite::Device& d){
        return d.device_rate_hz==nativeRate&&d.channels==nativeChannels&&d.common_gain==1.;
    };
    const auto started=finite.begin_loop(*offer,true,admitted,protectedDevice);
    QVERIFY2(started,started?"":qPrintable(QString::fromStdString(started.error()->message())));
    QVERIFY(finite.bind_loop_controls());
    using Decision=RpDehumReviewDecision;
    using Choice=Decision::Choice;
    Decision accepted{ap},rejected{ap},deferred{ap};
    bool reviewAuthority=true;
    const Decision::Authority reviewCurrent=[&](const AP2::TransportBinding& current,Choice){
        return reviewAuthority&&current.review.full==binding.review.full&&
            current.review.revision==binding.review.revision&&current.native_crop==crop;
    };
    QVERIFY(!accepted.record(*offer,Choice::accept,true,reviewCurrent)); // still installed
    QCOMPARE(transport.position_frames(),static_cast<qint64>(crop.begin().value()));
    QCOMPARE(transport.duration_frames(),static_cast<qint64>(n));
    QVERIFY(transport.paired_audition_loop()==crop);
    QVERIFY(transport.seek_source_frame(core::FrameIndex{begin}));
    QCOMPARE(observed->ordinary.position.value(),static_cast<std::int64_t>(left));
    QCOMPARE(transport.position_frames(),static_cast<qint64>(begin));
    QVERIFY(!transport.seek_source_frame(crop.end()));
    QVERIFY(!transport.seek_source_frame(core::FrameIndex{crop.begin().value()-1}));
    QCOMPARE(observed->ordinary.position.value(),static_cast<std::int64_t>(left));
    const auto oldKeys=transport.paired_audition_selector();
    transport.stop();
    QVERIFY(!finite.active()&&!transport.paired_audition_active());
    QVERIFY(finite.begin_loop(*offer,true,admitted,protectedDevice));
    QVERIFY(finite.bind_loop_controls());
    const auto newKeys=transport.paired_audition_selector();
    QVERIFY(oldKeys.value(QStringLiteral("sessionKey"))!=newKeys.value(QStringLiteral("sessionKey")));
    QVERIFY(!transport.requestPairedAuditionAutomatic(
        oldKeys.value(QStringLiteral("ownerKey")).toString(),
        oldKeys.value(QStringLiteral("sessionKey")).toString(),false));
    QVERIFY(finite.active());
    transport.stop();
    QVERIFY(!finite.active()&&!transport.paired_audition_active());
    QVERIFY(!accepted.current()); // Stop did not imply acceptance
    QVERIFY(!accepted.record(*offer,Choice::accept,false,reviewCurrent));
    QVERIFY(!accepted.record(*offer,Choice::accept,true,{}));
    QVERIFY(rejected.record(*offer,Choice::reject,true,reviewCurrent));
    QVERIFY(rejected.current()==Choice::reject&&!rejected.accepted_binding());
    QVERIFY(deferred.record(*offer,Choice::defer,true,reviewCurrent));
    QVERIFY(deferred.current()==Choice::defer&&!deferred.accepted_binding());
    QVERIFY(accepted.record(*offer,Choice::accept,true,reviewCurrent));
    QVERIFY(accepted.current()==Choice::accept&&accepted.accepted_binding());
    QVERIFY(!accepted.record(*offer,Choice::reject,true,reviewCurrent));
    bool stageAllowed=false;
    int stageChecks=0;
    const DehumStageAuthority stageCurrent=[&](const AP2::TransportBinding& current){
        ++stageChecks;return stageAllowed&&current.review.full==binding.review.full;
    };
    QVERIFY(!dehum_stage_preflight(rejected,staged->view(),staged,stageCurrent));
    QVERIFY(!dehum_stage_preflight(deferred,staged->view(),staged,stageCurrent));
    QCOMPARE(stageChecks,0);
    QVERIFY(!dehum_stage_preflight(accepted,staged->view(),{},stageCurrent));
    QVERIFY(!dehum_stage_preflight(accepted,staged->view(),staged,{}));
    QVERIFY(!dehum_stage_preflight(accepted,view,prepared,stageCurrent));
    QCOMPARE(stageChecks,0);
    QVERIFY(!dehum_stage_preflight(accepted,staged->view(),staged,stageCurrent));
    QCOMPARE(stageChecks,1);
    stageAllowed=true;
    QVERIFY(dehum_stage_preflight(accepted,staged->view(),staged,stageCurrent));
    std::atomic<bool> cancelled{true};
    QVERIFY(!dehum_stage_preflight(accepted,staged->view(),staged,stageCurrent,&cancelled));
    auto altered=staged->mutable_view().channel(0);
    QVERIFY(altered);
    const auto prior=altered.value()->front();
    altered.value()->front()=prior+1.;
    QVERIFY(!dehum_stage_preflight(accepted,staged->view(),staged,stageCurrent));
    altered.value()->front()=prior;
    // Actual asynchronous stage build, not a caller-owned mock candidate.
    using Stage=RpDehumStageCoordinator;
    Stage stage{accepted,resources};
    const auto stageActivity=stage.activity_signal();
    const auto launchStage=[&](Stage& coordinator,bool admit,bool idle,std::size_t cap,
        const DehumStageAuthority& authority){
        const auto fresh=sample();
        return coordinator.start(admit,idle,Stage::Profile::balanced,cap,0,fresh,now,authority);
    };
    const auto stageBaseline=resources.outstanding();
    const auto stageBytes=RpProductRawSession::stage_scratch_bytes(frames,channels,0);
    QVERIFY(stageBytes);
    const auto chargedBefore=resources.charged_for_owner()->ram;
    Stage rejectedStage{rejected,resources},deferredStage{deferred,resources};
    RpProductRawSession alienResources;
    Stage alienStage{accepted,alienResources};
    QVERIFY(!launchStage(rejectedStage,true,true,channels*frames,stageCurrent));
    QVERIFY(!launchStage(deferredStage,true,true,channels*frames,stageCurrent));
    QVERIFY(!launchStage(alienStage,true,true,channels*frames,stageCurrent));
    QVERIFY(!launchStage(stage,false,true,channels*frames,stageCurrent));
    QVERIFY(!launchStage(stage,true,false,channels*frames,stageCurrent));
    QVERIFY(!launchStage(stage,true,true,channels*frames-1U,stageCurrent));
    QVERIFY(!launchStage(stage,true,true,channels*frames,{}));
    stageAllowed=false;
    QVERIFY(!launchStage(stage,true,true,channels*frames,stageCurrent));
    stageAllowed=true;
    QCOMPARE(resources.outstanding(),stageBaseline);
    QCOMPARE(resources.charged_for_owner()->ram,chargedBefore);
    QVERIFY(launchStage(stage,true,true,channels*frames,stageCurrent));
    QVERIFY(stage.busy()&&stageActivity->load());
    QCOMPARE(resources.outstanding(),stageBaseline+1U);
    QCOMPARE(resources.charged_for_owner()->ram,chargedBefore+*stageBytes);
    Stage competing{accepted,resources};
    QVERIFY(!launchStage(competing,true,true,channels*frames,stageCurrent));
    QVERIFY(!launchStage(stage,true,true,channels*frames,stageCurrent));
    QCOMPARE(resources.outstanding(),stageBaseline+1U);
    QTRY_VERIFY((stage.poll(true),!stage.busy()));
    QVERIFY(stage.state()==Stage::State::ready&&!stageActivity->load());
    auto actualStage=stage.current_pcm();
    QVERIFY(actualStage&&dehum_stage_pcm_matches(binding,actualStage->view()));
    QCOMPARE(rp_native_pcm_sha256_v1(actualStage->view()),rp_native_pcm_sha256_v1(staged->view()));
    QVERIFY(selector.prepared_realization_snapshot()==prepared);
    for(std::size_t ch=0;ch<channels;++ch){
        const auto orig=view.channel(ch),result=actualStage->view().channel(ch);
        QVERIFY(orig&&result);
        for(std::size_t i=0;i<frames;++i)
            if(i<static_cast<std::size_t>(begin)||i>=static_cast<std::size_t>(end))
                QCOMPARE(std::bit_cast<std::uint64_t>((*result.value())[i]),
                    std::bit_cast<std::uint64_t>((*orig.value())[i]));
    }
    auto stagePin=stage.pin_current_stage();
    QVERIFY(stagePin&&stage.stage_pin_current(*stagePin)&&stagePin->pcm()==actualStage);
    QVERIFY(stagePin->binding().review.full==binding.review.full);
    QVERIFY(stagePin->predecessor()==prepared&&stagePin->carrier()->runtime_restore_candidate());
    QVERIFY(stagePin->carrier()->signatures().empty()&&
        stagePin->carrier()->chain_revision()==prepared->chain_revision());
    QCOMPARE(&stagePin->carrier()->buffer(),actualStage.get());
    // Actual native carrier, no publication. Exercise the exact ordered
    // closure using independently supplied fixture-only plan authority.
    {
        using Chain=RpPrivateSerialClosure;
        using Plan=Chain::Plan;
        const Plan::Intent dehumIntent=std::make_shared<const int>(1);
        const Plan::Intent noopIntent=std::make_shared<const int>(2);
        const Plan::Intent residual=std::make_shared<const int>(3);
        QVERIFY(!Plan::make({},2));
        QVERIFY(!Plan::make({dehumIntent,noopIntent},1));
        QVERIFY(!Plan::make({dehumIntent,dehumIntent},2));
        QVERIFY(!Plan::make({dehumIntent,{}},2));
        std::atomic<bool> stopPlan{true};
        QVERIFY(!Plan::make({dehumIntent},2,&stopPlan));
        const auto plan=Plan::make({dehumIntent,noopIntent},2);
        QVERIFY(plan&&plan->size()==2U);
        auto currentPlan=plan;
        const Chain::RootAuthority rootAuthority=[&](const Plan& actual,const Chain::Root& root){
            return &actual==currentPlan.get()&&root.predecessor()==prepared&&
                root.digest()==binding.review.full->source_digest;
        };
        const Chain::StageAuthority intentAuthority=[&](const Plan::Intent& intent,const Stage::StagePin& receipt){
            return Plan::same_intent(intent,dehumIntent)&&receipt.carrier()==stagePin->carrier()&&
                receipt.binding().review.full==binding.review.full;
        };
        auto chain=Chain::capture(selector,source,fanout,gq.revision(),plan,rootAuthority);
        QVERIFY(chain);
        const auto root=chain->prefix();
        QVERIFY(root&&root->count()==0U&&root->carrier()==prepared);
        QVERIFY(!chain->complete()&&!chain->preflight_native(*root));
        QVERIFY(!chain->append_dehum(*root,noopIntent,stage,intentAuthority));
        QVERIFY(!chain->append_dehum(*root,dehumIntent,stage,{}));
        QVERIFY(chain->append_dehum(*root,dehumIntent,stage,intentAuthority));
        const auto changed=chain->prefix();
        QVERIFY(changed&&changed->count()==1U&&changed->carrier()==stagePin->carrier());
        QVERIFY(changed->digest()==binding.review.full->candidate_digest);
        QVERIFY(!chain->prefix_current(*root)&&!chain->complete()&&!chain->preflight_native(*changed));
        QVERIFY(!chain->append_dehum(*changed,noopIntent,stage,intentAuthority));
        // Downstream reads retain the actual charged intermediate carrier,
        // not physical PREPARED, and bind the next exact intent.
        const auto tap=chain->capture_downstream_tap(*changed,noopIntent);
        QVERIFY(tap&&tap->carrier()==stagePin->carrier()&&tap->ordinal()==1U);
        QVERIFY(Plan::same_intent(tap->intent(),noopIntent));
        QVERIFY(tap->digest()==changed->digest());
        QVERIFY(rp_native_view_digest(tap->native_view())==std::optional<RpNativePcmDigest>{changed->digest()});
        QVERIFY(tap->native_view().format()==prepared->view().format());
        QVERIFY(tap->native_view().absolute_range()==prepared->view().absolute_range());
        QVERIFY(chain->downstream_tap_current(*tap));
        QVERIFY(!chain->capture_downstream_tap(*root,noopIntent));
        QVERIFY(!chain->capture_downstream_tap(*changed,dehumIntent));
        QVERIFY(!chain->capture_downstream_tap(*changed,{}));
        std::atomic<bool> tapCancelled{true};
        QVERIFY(!chain->capture_downstream_tap(*changed,noopIntent,&tapCancelled));
        QVERIFY(!chain->downstream_tap_current(*tap,&tapCancelled));
        auto downstreamWorker=std::async(std::launch::async,[&]{
            const auto copy=*tap;
            return rp_native_view_digest(copy.native_view())==std::optional<RpNativePcmDigest>{copy.digest()}&&
                !chain->downstream_tap_current(copy)&&
                !chain->capture_downstream_tap(*changed,noopIntent);
        });
        QVERIFY(downstreamWorker.get());
        QVERIFY(chain->downstream_tap_current(*tap));
        const Chain::UnchangedAuthority noopAuthority=[&](const Plan::Intent& intent,
            const Chain::PrefixPin& input,const Plan::Intent& evidence){
            return Plan::same_intent(intent,noopIntent)&&Plan::same_intent(evidence,residual)&&
                input.plan()==plan&&input.count()==1U&&input.carrier()==stagePin->carrier()&&
                input.digest()==binding.review.full->candidate_digest;
        };
        QVERIFY(!chain->append_authorized_noop(*changed,noopIntent,false,residual,noopAuthority));
        QVERIFY(!chain->append_authorized_noop(*changed,noopIntent,true,{},noopAuthority));
        QVERIFY(!chain->append_authorized_noop(*root,noopIntent,true,residual,noopAuthority));
        QVERIFY(chain->append_authorized_noop(*changed,noopIntent,true,residual,noopAuthority));
        const auto closed=chain->complete();
        QVERIFY(closed&&closed->count()==2U&&closed->carrier()==changed->carrier()&&
            closed->digest()==changed->digest());
        QVERIFY(!chain->prefix_current(*changed)&&chain->complete_current(*closed));
        // Even a terminal no-op preserves PCM but retires the exact
        // earlier prefix and its downstream readback capability.
        QVERIFY(!chain->downstream_tap_current(*tap));
        QVERIFY(!chain->capture_downstream_tap(*closed,noopIntent));
        QVERIFY(tap->carrier()==closed->carrier());
        QVERIFY(rp_native_view_digest(tap->native_view())==std::optional<RpNativePcmDigest>{tap->digest()});
        const auto epochBefore=fanout.current_owner_snapshot();
        QVERIFY(epochBefore);
        QSignalSpy changes{&selector,&app::AuditionSourceSelector::changed};
        QVERIFY(chain->preflight_native(*closed));
        QCOMPARE(changes.count(),0);
        QVERIFY(selector.prepared_realization_snapshot()==prepared&&selector.raw_source_snapshot()->pcm==raw->pcm);
        QCOMPARE(fanout.current_owner_snapshot()->epoch,epochBefore->epoch);
        currentPlan=Plan::make({dehumIntent,noopIntent},2); // same values, different exact plan
        QVERIFY(!chain->complete_current(*closed)&&!chain->preflight_native(*closed));
        currentPlan=plan;
        QVERIFY(!chain->complete_current(*closed)); // observed loss is sticky
        // Same PCM cannot stand in for the exact upstream derivation.
        const auto reversed=Plan::make({noopIntent,dehumIntent},2);
        currentPlan=reversed;
        auto wrongOrder=Chain::capture(selector,source,fanout,gq.revision(),reversed,rootAuthority);
        QVERIFY(wrongOrder);
        const auto wrongRoot=wrongOrder->prefix();
        QVERIFY(wrongRoot&&!wrongOrder->prefix_current(*root));
        const Chain::UnchangedAuthority rootNoop=[&](const Plan::Intent& intent,
            const Chain::PrefixPin& input,const Plan::Intent& evidence){
            return Plan::same_intent(intent,noopIntent)&&Plan::same_intent(evidence,residual)&&
                input.count()==0U&&input.carrier()==prepared;
        };
        QVERIFY(wrongOrder->append_authorized_noop(*wrongRoot,noopIntent,true,residual,rootNoop));
        const auto unchangedPrefix=wrongOrder->prefix();
        QVERIFY(unchangedPrefix&&unchangedPrefix->carrier()==prepared&&
            unchangedPrefix->digest()==wrongRoot->digest()&&!wrongOrder->prefix_current(*wrongRoot));
        QVERIFY(!wrongOrder->append_dehum(*unchangedPrefix,dehumIntent,stage,intentAuthority));
        QVERIFY(!wrongOrder->capture_downstream_tap(*unchangedPrefix,dehumIntent));
        QVERIFY(!wrongOrder->downstream_tap_current(*tap));
        QVERIFY(!wrongOrder->complete());
        const auto unchangedPlan=Plan::make({noopIntent},1);
        currentPlan=unchangedPlan;
        auto noCorrection=Chain::capture(selector,source,fanout,gq.revision(),unchangedPlan,rootAuthority);
        QVERIFY(noCorrection);
        const auto unchangedRoot=noCorrection->prefix();
        QVERIFY(unchangedRoot&&noCorrection->append_authorized_noop(*unchangedRoot,noopIntent,true,residual,rootNoop));
        const auto unchanged= noCorrection->complete();
        QVERIFY(unchanged&&noCorrection->complete_current(*unchanged)&&
            !noCorrection->has_complete_correction(*unchanged)&&!noCorrection->preflight_native(*unchanged));
        QCOMPARE(changes.count(),0);
        const auto singlePlan=Plan::make({dehumIntent},1);
        currentPlan=singlePlan;
        auto revokedChain=Chain::capture(selector,source,fanout,gq.revision(),singlePlan,rootAuthority);
        QVERIFY(revokedChain);
        const auto revokedRoot=revokedChain->prefix();
        QVERIFY(revokedRoot);
        QVERIFY(!revokedChain->append_dehum(*revokedRoot,dehumIntent,stage,
            [&](const Plan::Intent&,const Stage::StagePin&){
                revokedChain->invalidate();return true;
            }));
        QVERIFY(!revokedChain->prefix());
        auto exceptionChain=Chain::capture(selector,source,fanout,gq.revision(),singlePlan,rootAuthority);
        QVERIFY(exceptionChain);
        const auto exceptionRoot=exceptionChain->prefix();
        QVERIFY(exceptionRoot);
        QVERIFY(!exceptionChain->append_dehum(*exceptionRoot,dehumIntent,stage,
            [](const Plan::Intent&,const Stage::StagePin&)->bool{
                throw std::runtime_error("fixture plan authority");
            }));
        QVERIFY(!exceptionChain->complete());
        bool stageIntentAllowed=true;
        auto liveChain=Chain::capture(selector,source,fanout,gq.revision(),singlePlan,rootAuthority);
        QVERIFY(liveChain);
        const auto liveRoot=liveChain->prefix();
        QVERIFY(liveRoot&&liveChain->append_dehum(*liveRoot,dehumIntent,stage,
            [&](const Plan::Intent& intent,const Stage::StagePin& receipt){
                return stageIntentAllowed&&intentAuthority(intent,receipt);
            }));
        const auto liveComplete=liveChain->complete();
        QVERIFY(liveComplete&&liveChain->preflight_native(*liveComplete));
        stageIntentAllowed=false;
        QVERIFY(!liveChain->complete_current(*liveComplete));
        stageIntentAllowed=true;
        QVERIFY(!liveChain->preflight_native(*liveComplete));
        QCOMPARE(changes.count(),0);
    }
    stage.discard();
    QVERIFY(!stage.current_pcm()&&stage.state()==Stage::State::idle);
    QVERIFY(!stage.stage_pin_current(*stagePin));
    QCOMPARE(resources.outstanding(),stageBaseline+1U); // immutable external pin
    actualStage.reset();
    QCOMPARE(resources.collect(),std::size_t{0}); // exact old stage pin still owns PCM
    QVERIFY(launchStage(stage,true,true,channels*frames,stageCurrent));
    QTRY_VERIFY((stage.poll(true),!stage.busy()));
    QVERIFY(!stage.stage_pin_current(*stagePin)); // same bytes, new generation
    auto freshStage=stage.pin_current_stage();
    QVERIFY(freshStage&&stage.stage_pin_current(*freshStage));
    {
        using Chain=RpPrivateSerialClosure;
        const Chain::Intent intent=std::make_shared<const int>(4);
        const auto plan=Chain::Plan::make({intent},1);
        auto chain=Chain::capture(selector,source,fanout,gq.revision(),plan,
            [&](const Chain::Plan& p,const Chain::Root& r){return &p==plan.get()&&r.predecessor()==prepared;});
        QVERIFY(chain);
        const auto prefix=chain->prefix();
        QVERIFY(prefix&&chain->append_dehum(*prefix,intent,stage,
            [&](const Chain::Intent& i,const Stage::StagePin& receipt){
                return Chain::Plan::same_intent(i,intent)&&receipt.carrier()==freshStage->carrier();
            }));
        const auto closure=chain->complete();
        QVERIFY(closure&&chain->preflight_native(*closure));
        stage.invalidate();
        QVERIFY(!chain->complete_current(*closure)&&!chain->preflight_native(*closure));
        QVERIFY(!stage.stage_pin_current(*freshStage));
    }
    stagePin.reset();
    QCOMPARE(resources.collect(),std::size_t{1});
    stage.discard();
    QVERIFY(!stage.stage_pin_current(*freshStage));
    freshStage.reset();
    QCOMPARE(resources.collect(),std::size_t{1});

    QCOMPARE(resources.outstanding(),stageBaseline);
    // Ready and pending owner-side cancellation must drain and release
    // the same private worker/lease, never publish or keep an offer current.
    QVERIFY(launchStage(stage,true,true,channels*frames,stageCurrent));
    stage.discard();
    QTRY_VERIFY((stage.poll(true),!stage.busy()));
    QVERIFY(stage.state()==Stage::State::idle&&!stage.current_pcm()&&!stageActivity->load());
    QCOMPARE(resources.outstanding(),stageBaseline);
    QVERIFY(launchStage(stage,true,true,channels*frames,stageCurrent));
    (void)stage.poll(false);
    QTRY_VERIFY((stage.poll(false),!stage.busy()));
    QVERIFY(stage.state()==Stage::State::stale&&!stage.current_pcm());
    QCOMPARE(resources.outstanding(),stageBaseline);
    QVERIFY(launchStage(stage,true,true,channels*frames,stageCurrent));
    QTRY_VERIFY((stage.poll(true),!stage.busy()));
    QVERIFY(stage.current_pcm());
    stageAllowed=false;
    QVERIFY(!stage.current_pcm()&&stage.state()==Stage::State::stale);
    stageAllowed=true;
    QVERIFY(!stage.current_pcm()); // no resurrection
    QCOMPARE(resources.outstanding(),stageBaseline);
    // Reentrant invalidation from the stage-authority callback cannot
    // authorize dispatch; an exception is also fail closed.
    QVERIFY(!launchStage(stage,true,true,channels*frames,[&](const AP2::TransportBinding&){
        stage.invalidate();return true;
    }));
    QVERIFY(!stage.busy()&&!stage.current_pcm());
    QVERIFY(!launchStage(stage,true,true,channels*frames,[](const AP2::TransportBinding&)->bool{
        throw std::runtime_error("fixture stage policy");
    }));
    QVERIFY(!stage.busy()&&!stage.current_pcm());
    QCOMPARE(resources.outstanding(),stageBaseline);
    // Observed policy loss or reentrant invalidation cannot be healed
    // by later true callbacks for the same decision.
    Decision reentrant{ap};
    QVERIFY(!reentrant.record(*offer,Choice::accept,true,
        [&](const AP2::TransportBinding&,Choice){reentrant.invalidate();return true;}));
    QVERIFY(!reentrant.current());
    reviewAuthority=false;
    QVERIFY(!accepted.current()&&!accepted.accepted_binding());
    reviewAuthority=true;
    QVERIFY(!accepted.current()&&!dehum_stage_preflight(accepted,staged->view(),staged,stageCurrent));
    Decision stale{ap};
    QVERIFY(stale.record(*offer,Choice::accept,true,reviewCurrent));
    const auto invalidatingStage=[&](const AP2::TransportBinding&){
        stale.invalidate();return true;
    };
    QVERIFY(!dehum_stage_preflight(stale,staged->view(),staged,invalidatingStage));
    QVERIFY(!stale.current());
    // A real owner-route transition during navigation must stop the
    // simulated paired worker, detach the gate and reject the stale seek.
    QVERIFY(finite.begin_loop(*offer,true,admitted,protectedDevice));
    QVERIFY(finite.bind_loop_controls());
    transport.playOrResume();QVERIFY(transport.is_playing());
    observed->deviceLost=true;
    QVERIFY(!transport.seek_source_frame(core::FrameIndex{begin}));
    QVERIFY(!finite.active()&&!transport.paired_audition_active());
    QVERIFY(!observed->token&&!observed->first&&!observed->second);
    observed->deviceLost=false;
    QVERIFY(selector.prepared_realization_snapshot()==prepared);
    QCOMPARE(rp_native_pcm_sha256_v1(prepared->view()),beforeDigest);
    QCOMPARE(rp_native_pcm_sha256_v1(raw->pcm->view()),rawDigest);
    // Same-path replacement revokes all recorded exact-offer decisions,
    // even while fixture-owned old PCM remains byte-identical.
    Decision replaced{ap};
    QVERIFY(replaced.record(*offer,Choice::accept,true,reviewCurrent));
    Stage replacementStage{replaced,resources};
    QVERIFY(launchStage(replacementStage,true,true,channels*frames,stageCurrent));
    using Serial=RpPrivateSerialClosure;
    const Serial::Intent replacementIntent=std::make_shared<const int>(5);
    const auto replacementPlan=Serial::Plan::make({replacementIntent},1);
    auto replacementChain=Serial::capture(selector,source,fanout,gq.revision(),replacementPlan,
        [&](const Serial::Plan& p,const Serial::Root& r){
            return &p==replacementPlan.get()&&r.predecessor()==prepared;
        });
    QVERIFY(replacementChain);
    const auto replacementPrefix=replacementChain->prefix();
    QVERIFY(replacementPrefix);
    source.selectSource(QUrl::fromLocalFile(path));
    QVERIFY(!replacementChain->prefix_current(*replacementPrefix)&&!replacementChain->prefix());
    QVERIFY(!replaced.current()&&!ap.current_offer()&&!replacementStage.current_pcm());
    QTRY_VERIFY((replacementStage.poll(true),!replacementStage.busy()));
    QVERIFY(replacementStage.state()==Stage::State::stale&&!replacementStage.current_pcm());
    QVERIFY(!dehum_stage_preflight(replaced,staged->view(),staged,stageCurrent));
    QCOMPARE(rp_native_pcm_sha256_v1(prepared->view()),beforeDigest);
    qInfo("AH_DEHUM_PARTIAL_OWNER_PASS rate=%d channels=%d",nativeRate,nativeChannels);
    qInfo("AH_DEHUM_CA2_CA3_PREFLIGHT_PASS rate=%d channels=%d",nativeRate,nativeChannels);
    qInfo("AH_DEHUM_PRIVATE_STAGE_PASS rate=%d channels=%d",nativeRate,nativeChannels);
    qInfo("AH_DEHUM_SERIAL_CLOSURE_PASS rate=%d channels=%d",nativeRate,nativeChannels);
    qInfo("AH_SERIAL_DOWNSTREAM_TAP_PASS rate=%d channels=%d",nativeRate,nativeChannels);
}

void AuditionSourceSelectorTest::rpDehumScratchSharesExistingLedger()
{
    using namespace app::internal;
    using L=app::offline::ResourceLedger;
    constexpr std::uint64_t mib=1024ULL*1024;
    RpProductRawSession session;
    auto now=L::Clock::now();
    const auto sample=[&](std::uint64_t available){
        now+=std::chrono::milliseconds{1};
        return L::Sample{now,{available,available},{mib,mib},true};
    };
    auto fresh=sample(1024*mib);
    auto serial=session.acquire_dehum_h1_scratch(4096,4096,12,2,false,fresh,now);
    QVERIFY(serial);
    const auto serialBytes=session.charged_for_owner()->ram;
    QCOMPARE(session.outstanding(),std::size_t{1});
    QVERIFY(serialBytes>RpProductRawSession::phase_extra_margin);
    fresh=sample(1024*mib);
    auto pair=session.acquire_dehum_h1_scratch(4096,4096,12,2,true,fresh,now);
    QVERIFY(pair);
    QCOMPARE(session.outstanding(),std::size_t{2});
    const auto both=session.charged_for_owner()->ram;
    QVERIFY(both>2*serialBytes);
    fresh=sample(both+mib);
    QVERIFY(!session.acquire_dehum_h1_scratch(4096,4096,12,2,true,fresh,now));
    auto workerHeld=pair;
    pair.reset();
    QCOMPARE(session.collect(),std::size_t{0});
    workerHeld.reset();
    QCOMPARE(session.collect(),std::size_t{1});
    QCOMPARE(session.charged_for_owner()->ram,serialBytes);
    serial.reset();
    QCOMPARE(session.collect(),std::size_t{1});
    QCOMPARE(session.outstanding(),std::size_t{0});
    // Same owner ledger, H1 and GQ2 simultaneously reserved.
    fresh=sample(2048*mib);
    auto h1=session.acquire_dehum_h1_scratch(4096,4096,12,2,false,fresh,now);
    QVERIFY(h1);
    const auto prior=session.charged_for_owner()->ram;
    fresh=sample(2048*mib);
    constexpr std::uint64_t retained=4096,gate=8192;
    auto gq=session.acquire_dehum_gq_scratch(4096,2,17,4,gate,retained,fresh,now);
    QVERIFY(gq&&gq->covers(4096,2,17,4)&&gq->covers(4096,2,17,1));
    QVERIFY(!gq->covers(4096,2,17,8)&&!gq->covers(4097,2,17,4)&&
        !gq->covers(4096,1,17,4)&&!gq->covers(4096,2,18,4));
    const auto expected=4*(4096ULL*2*2*sizeof(double)+gate+
        RpProductRawSession::phase_extra_margin)+retained;
    QCOMPARE(gq->bytes(),expected);
    QCOMPARE(session.charged_for_owner()->ram,prior+expected);
    QCOMPARE(session.charged_for_owner()->commit,prior+expected);
    fresh=sample(prior+expected+mib);
    QVERIFY(!session.acquire_dehum_gq_scratch(4096,2,17,4,gate,retained,fresh,now));
    fresh=sample(2048*mib);
    QVERIFY(!session.acquire_dehum_gq_scratch(4096,2,17,17,gate,retained,fresh,now));
    QVERIFY(!session.acquire_dehum_gq_scratch(4096,2,3,4,gate,retained,fresh,now));
    QVERIFY(!session.acquire_dehum_gq_scratch(4096,2,17,4,gate,0,fresh,now));
    QVERIFY(!session.acquire_dehum_gq_scratch(4096,2,17,4,
        (std::numeric_limits<std::uint64_t>::max)(),retained,fresh,now));
    auto worker=gq->lifetime();
    gq.reset();
    QCOMPARE(session.collect(),std::size_t{0});
    worker.reset();
    QCOMPARE(session.collect(),std::size_t{1});
    QCOMPARE(session.charged_for_owner()->ram,prior);
    h1.reset();
    QCOMPARE(session.collect(),std::size_t{1});
    QCOMPARE(session.outstanding(),std::size_t{0});

    // Generic full-native stage reservation shares the same ledger.
    constexpr auto stageNeed=RpProductRawSession::phase_extra_margin+4096ULL*2*3*sizeof(double);
    QVERIFY(RpProductRawSession::stage_scratch_bytes(4096,2,0)==stageNeed);
    QVERIFY(!RpProductRawSession::stage_scratch_bytes(0,2,0));
    QVERIFY(!RpProductRawSession::stage_scratch_bytes(4096,3,0));
    QVERIFY(!RpProductRawSession::stage_scratch_bytes(
        (std::numeric_limits<std::size_t>::max)(),2,0));
    QVERIFY(!RpProductRawSession::stage_scratch_bytes(4096,2,
        (std::numeric_limits<L::Bytes>::max)()));
    fresh=sample(2048*mib);
    auto stageScratch=session.acquire_stage_scratch(4096,2,0,fresh,now);
    QVERIFY(stageScratch&&stageScratch->covers(4096,2)&&!stageScratch->covers(4096,1));
    QCOMPARE(stageScratch->bytes(),stageNeed);
    QCOMPARE(session.charged_for_owner()->ram,stageNeed);
    fresh=sample(stageNeed+mib);
    QVERIFY(!session.acquire_stage_scratch(4096,2,0,fresh,now));
    auto stageLease=stageScratch->lease();
    stageScratch.reset();
    QCOMPARE(session.collect(),std::size_t{0});
    stageLease.reset();
    QCOMPARE(session.collect(),std::size_t{1});
    QCOMPARE(session.outstanding(),std::size_t{0});
    qInfo("AH_PRIVATE_STAGE_LEDGER_PASS exact_charge=1 cap=1 lifetime=1");

    // Actual short full-origin GQ2 dispatch, charged on the same ledger.
    using namespace dsp::internal;
    constexpr std::size_t n=32;
    const std::array<double,3> f{49.,50.,51.},amplitude{0.,2.,0.},zero{};
    const std::array<DehumReferenceSeriesInput,1> series{{{amplitude,zero}}};
    const DehumReferenceSearchBudget budget{{100,4,1,1,3,3,3},{12,0,0,0,0,0,0}};
    const auto he=dehum_reference_compose_he2(f,series,1,1,44100,1,budget);
    QVERIFY(he);
    const std::array<DehumReferenceBranch,1> branches{{
        {std::nullopt,2,1,{{dsp::EqFilterType::NOTCH,20.,{}}},
         {dsp::EqRouting::STEREO},{{n,0,n,0,0}}}}};
    const auto search=dehum_reference_compose_gh(*he,branches,44100,audio::ChannelLayout::MONO_C,n);
    QVERIFY(search&&search->plans.size()==3U);
    const std::array<double,n> silence{};
    const std::array<std::span<const double>,1> pcm{silence};
    const DehumGQStudyPremises premises{true,true,true,true,true};
    app::offline::OfflineBatchExecutor executor;
    app::offline::PlaybackAdmission playback;
    const app::offline::BatchControls controls{nullptr,&playback,true,
        app::offline::ProcessingProfile::background};
    const auto pass=[](const auto&,auto,auto)->std::optional<DehumGQStudyGates>{
        return DehumGQStudyGates{true,true,true};
    };
    fresh=sample(2048*mib);
    auto ticket=session.acquire_dehum_gq_scratch(n,1,3,3,0,retained,fresh,now);
    QVERIFY(ticket);
    const auto charged=ticket->bytes();
    playback.publish(true);
    auto study=dehum_gq_leased_study(std::move(*ticket),*search,pcm,pcm,44100,0.,3*n,
        premises,pass,executor,controls,3,true);
    QVERIFY(study&&study->result().receipts.size()==3U&&study->result().batches.size()==1U);
    QVERIFY(!study->result().selection.winner_ordinal&&!study->result().selection.unresolved);
    ticket.reset();
    QCOMPARE(session.collect(),std::size_t{0});
    QCOMPARE(session.charged_for_owner()->ram,charged);
    // Private AP2 with explicit synthetic permission, not an automatic
    // review route or inferred winner on silence.
    fresh=sample(2048*mib);
    auto ap2=session.acquire_dehum_ap2_scratch(n,1,n,0,fresh,now);
    QVERIFY(ap2&&ap2->covers(n,1,n)&&!ap2->covers(n,2,n));
    const auto ap2Bytes=ap2->bytes();
    QCOMPARE(ap2Bytes,RpProductRawSession::phase_extra_margin+4ULL*n*sizeof(double));
    auto listening=DehumAP2LeasedPair::build(std::move(*ap2),*search,study->result(),0,
        pcm,44100,0,0,.5,true,true,true,n,2*n,2*n);
    QVERIFY(listening&&listening->ordinal()==0U);
    const auto& monitoring=listening->monitoring();
    QVERIFY(monitoring.begin==0U&&monitoring.end==n&&monitoring.native_rate==44100U&&
        monitoring.common_gain==.5&&monitoring.a.size()==1U&&monitoring.b.size()==1U);
    QVERIFY(monitoring.a[0]==std::vector<double>(n,0.)&&monitoring.b[0]==monitoring.a[0]);
    QCOMPARE(session.charged_for_owner()->ram,charged+ap2Bytes);
    ap2.reset();
    QCOMPARE(session.collect(),std::size_t{0});
    listening.reset();
    QCOMPARE(session.collect(),std::size_t{1});
    QCOMPARE(session.charged_for_owner()->ram,charged);
    fresh=sample(2048*mib);
    auto insufficient=session.acquire_dehum_ap2_scratch(n,1,n-1,0,fresh,now);
    QVERIFY(insufficient);
    QVERIFY(!DehumAP2LeasedPair::build(std::move(*insufficient),*search,study->result(),0,
        pcm,44100,0,0,.5,true,true,true,n,2*n,2*n));
    QCOMPARE(session.collect(),std::size_t{1});
    fresh=sample(2048*mib);
    auto deniedReview=session.acquire_dehum_ap2_scratch(n,1,n,0,fresh,now);
    QVERIFY(deniedReview);
    QVERIFY(!DehumAP2LeasedPair::build(std::move(*deniedReview),*search,study->result(),0,
        pcm,44100,0,0,.5,true,true,false,n,2*n,2*n));
    QCOMPARE(session.collect(),std::size_t{1});
    study.reset();
    QCOMPARE(session.collect(),std::size_t{1});
    QCOMPARE(session.outstanding(),std::size_t{0});
    fresh=sample(2048*mib);
    auto too_small=session.acquire_dehum_gq_scratch(n,1,3,3,0,1,fresh,now);
    QVERIFY(too_small);
    playback.publish(true);
    QVERIFY(!dehum_gq_leased_study(std::move(*too_small),*search,pcm,pcm,44100,0.,3*n,
        premises,pass,executor,controls,3,true));
    QCOMPARE(session.collect(),std::size_t{1});
    QCOMPARE(session.outstanding(),std::size_t{0});

    // Nonzero full-origin candidate with a partial T1 region, including
    // both ramps, and explicit asymmetric listening context. The
    // monitoring crop must not be used as filter initial state.
    auto regional_branches=branches;
    regional_branches[0].scopes={{n,8,24,2,2}};
    const auto regional=dehum_reference_compose_gh(*he,regional_branches,44100,
        audio::ChannelLayout::MONO_C,n);
    QVERIFY(regional&&regional->plans.size()==3U);
    std::array<double,n> signal{};
    for(std::size_t i=0;i<n;++i)signal[i]=.125+static_cast<double>(i)/256.;
    const std::array<std::span<const double>,1> original{signal};
    fresh=sample(2048*mib);
    auto regionalTicket=session.acquire_dehum_gq_scratch(n,1,3,3,0,retained,fresh,now);
    QVERIFY(regionalTicket);
    playback.publish(true);
    auto regionalStudy=dehum_gq_leased_study(std::move(*regionalTicket),*regional,original,original,44100,
        0.,3*n,premises,pass,executor,controls,3,true);
    QVERIFY(regionalStudy);
    const auto& recorded=regionalStudy->result();
    const auto& plan=regional->plans[0].plan;
    const auto full=dehum_reference_crop(original,44100.,plan.routing,plan.sections,plan.region,0,n);
    QVERIFY(full&&full->size()==1U&&(*full)[0].size()==n);
    bool different=false;
    for(std::size_t i=0;i<n;++i){
        if(i<8||i>=24)QCOMPARE((*full)[0][i],signal[i]);
        else if((*full)[0][i]!=signal[i])different=true;
    }
    QVERIFY(different);
    constexpr std::size_t lo=5,hi=29,length=hi-lo;
    fresh=sample(2048*mib);
    auto regionalAP2=session.acquire_dehum_ap2_scratch(n,1,length,0,fresh,now);
    QVERIFY(regionalAP2);
    auto regionalPair=DehumAP2LeasedPair::build(std::move(*regionalAP2),*regional,recorded,0,
        original,44100,3,5,.5,true,true,true,n,2*n,2*length);
    QVERIFY(regionalPair&&regionalPair->monitoring().begin==lo&&regionalPair->monitoring().end==hi);
    const auto& arms=regionalPair->monitoring();
    QCOMPARE(arms.a[0].size(),length);
    QCOMPARE(arms.b[0].size(),length);
    for(std::size_t i=0;i<length;++i){
        QCOMPARE(arms.a[0][i],.5*signal[lo+i]);
        QCOMPARE(arms.b[0][i],.5*(*full)[0][lo+i]);
    }
    regionalAP2.reset();
    QCOMPARE(session.collect(),std::size_t{0});
    regionalPair.reset();
    QCOMPARE(session.collect(),std::size_t{1});
    auto altered=signal;
    altered[0]+=.125; // even a change outside listening context refuses
    const std::array<std::span<const double>,1> changed{altered};
    fresh=sample(2048*mib);
    auto changedTicket=session.acquire_dehum_ap2_scratch(n,1,length,0,fresh,now);
    QVERIFY(changedTicket);
    QVERIFY(!DehumAP2LeasedPair::build(std::move(*changedTicket),*regional,recorded,0,
        changed,44100,3,5,.5,true,true,true,n,2*n,2*length));
    QCOMPARE(session.collect(),std::size_t{1});
    fresh=sample(2048*mib);
    auto capTicket=session.acquire_dehum_ap2_scratch(n,1,length,0,fresh,now);
    QVERIFY(capTicket);
    QVERIFY(!DehumAP2LeasedPair::build(std::move(*capTicket),*regional,recorded,0,
        original,44100,3,5,.5,true,true,true,n,2*n,2*length-1));
    QCOMPARE(session.collect(),std::size_t{1});
    regionalTicket.reset();
    regionalStudy.reset();
    QCOMPARE(session.collect(),std::size_t{1});
    QCOMPARE(session.outstanding(),std::size_t{0});
}

void AuditionSourceSelectorTest::rpDeclipH10Geometry()
{
    using dsp::DeclipH10GeometryIndex;
    using dsp::DeclipH10Region;
    using P=dsp::DeclipH10Polarity;
    const std::vector<DeclipH10Region> input{
        {1,8,12,P::positive},{0,20,22,P::negative},
        {0,8,12,P::positive},{0,12,15,P::negative}};
    const auto index=DeclipH10GeometryIndex::build(100,2,input);
    QVERIFY(index);
    QCOMPARE(index->regions().size(),std::size_t{4});
    QCOMPARE(input[0].channel,std::size_t{1});
    QCOMPARE(index->regions()[0].begin,std::int64_t{8});
    const auto first=index->context(0,20);
    QVERIFY(first);
    QCOMPARE(first->dependency_begin,std::int64_t{0});
    QCOMPARE(first->dependency_end,std::int64_t{32});
    QCOMPARE(first->left_begin,std::int64_t{0});
    QCOMPARE(first->right_end,std::int64_t{12});
    const auto middle=index->context(1,20);
    QVERIFY(middle);
    QCOMPARE(middle->left_begin,std::int64_t{12});
    QCOMPARE(middle->right_end,std::int64_t{20});
    const auto independent=index->context(3,20);
    QVERIFY(independent);
    QCOMPARE(independent->left_begin,std::int64_t{0});
    QCOMPARE(independent->right_end,std::int64_t{32});
    auto bad=input;
    bad.push_back(input[2]);
    QVERIFY(!DeclipH10GeometryIndex::build(100,2,bad));
    bad=input;bad[3].begin=11;
    QVERIFY(!DeclipH10GeometryIndex::build(100,2,bad));
    bad=input;bad[3].polarity=static_cast<P>(255);
    QVERIFY(!DeclipH10GeometryIndex::build(100,2,bad));
    QVERIFY(!DeclipH10GeometryIndex::build(100,1,input));
    QVERIFY(!index->context(0,-1));
    QVERIFY(!index->context(4,20));
    const auto large=index->context(0,(std::numeric_limits<std::int64_t>::max)());
    QVERIFY(large&&large->dependency_end==100);
    const auto empty=DeclipH10GeometryIndex::build(100,2,{});
    QVERIFY(empty&&empty->regions().empty()); // geometric empty only, no carrier authority
}

void AuditionSourceSelectorTest::rpDehumT1Geometry()
{
    using dsp::dehum_t1_geometry_valid;
    QVERIFY(dehum_t1_geometry_valid({100,0,100,0,0}));
    QVERIFY(dehum_t1_geometry_valid({100,0,4,0,2}));
    QVERIFY(dehum_t1_geometry_valid({100,96,100,2,0}));
    QVERIFY(dehum_t1_geometry_valid({100,10,14,2,2}));
    QVERIFY(dehum_t1_geometry_valid({100,10,15,2,2}));
    QVERIFY(!dehum_t1_geometry_valid({100,10,13,2,2}));
    QVERIFY(!dehum_t1_geometry_valid({100,10,15,1,2}));
    QVERIFY(!dehum_t1_geometry_valid({100,0,10,2,2}));
    QVERIFY(!dehum_t1_geometry_valid({100,90,100,2,2}));
    QVERIFY(!dehum_t1_geometry_valid({100,10,15,0,2}));
    QVERIFY(!dehum_t1_geometry_valid({100,10,15,2,-1}));
    QVERIFY(!dehum_t1_geometry_valid({100,-1,15,0,2}));
    QVERIFY(!dehum_t1_geometry_valid({100,10,101,2,0}));
    QVERIFY(!dehum_t1_geometry_valid({100,10,10,2,2}));
    constexpr auto max=(std::numeric_limits<std::int64_t>::max)();
    QVERIFY(!dehum_t1_geometry_valid({max,1,max-1,max,max}));
}

void AuditionSourceSelectorTest::rpDehumStructuralP1P3()
{
    using dsp::DehumSectionPreflight;
    using dsp::EqFilterType;
    using dsp::EqRouting;
    using dsp::dehum_p1_p3_structurally_valid;
    for(const double rate:{44100.0,48000.0,88200.0,96000.0,176400.0,192000.0}){
        const std::vector<DehumSectionPreflight> legal{
            {EqFilterType::NOTCH,50.0,5.0,std::nullopt,true},
            {EqFilterType::BELL,100.0,100.0,-60.0,false},
            {EqFilterType::BELL,150.0,5.0,-1.0,true}};
        for(const auto route:{EqRouting::STEREO,EqRouting::LEFT,EqRouting::RIGHT,EqRouting::MID,EqRouting::SIDE})
            QVERIFY(dehum_p1_p3_structurally_valid(route,legal,rate,audio::ChannelLayout::STEREO_LR));
        QVERIFY(dehum_p1_p3_structurally_valid(EqRouting::STEREO,legal,rate,audio::ChannelLayout::MONO_C));
        for(const auto route:{EqRouting::LEFT,EqRouting::RIGHT,EqRouting::MID,EqRouting::SIDE})
            QVERIFY(!dehum_p1_p3_structurally_valid(route,legal,rate,audio::ChannelLayout::MONO_C));
        const auto upper=std::min(20000.0,0.45*rate);
        auto edge=legal;
        edge[0].frequency_hz=20.0;edge[1].frequency_hz=upper;
        QVERIFY(dehum_p1_p3_structurally_valid(EqRouting::STEREO,edge,rate,audio::ChannelLayout::STEREO_LR));
        edge[1].frequency_hz=std::nextafter(upper,upper+1.0);
        QVERIFY(!dehum_p1_p3_structurally_valid(EqRouting::STEREO,edge,rate,audio::ChannelLayout::STEREO_LR));
        edge=legal;edge[1].frequency_hz=std::nextafter(20.0,0.0);
        QVERIFY(!dehum_p1_p3_structurally_valid(EqRouting::STEREO,edge,rate,audio::ChannelLayout::STEREO_LR));
        auto bad=legal;
        bad[1].q=100.01;
        QVERIFY(!dehum_p1_p3_structurally_valid(EqRouting::STEREO,bad,rate,audio::ChannelLayout::STEREO_LR));
        bad=legal;bad[1].depth_db=-60.01;
        QVERIFY(!dehum_p1_p3_structurally_valid(EqRouting::STEREO,bad,rate,audio::ChannelLayout::STEREO_LR));
        bad=legal;bad[1].depth_db.reset();
        QVERIFY(!dehum_p1_p3_structurally_valid(EqRouting::STEREO,bad,rate,audio::ChannelLayout::STEREO_LR));
        bad=legal;bad[0].depth_db=-20.0;
        QVERIFY(!dehum_p1_p3_structurally_valid(EqRouting::STEREO,bad,rate,audio::ChannelLayout::STEREO_LR));
        bad=legal;bad[1].frequency_hz=rate/2.0;
        QVERIFY(!dehum_p1_p3_structurally_valid(EqRouting::STEREO,bad,rate,audio::ChannelLayout::STEREO_LR));
        bad=legal;bad[1].shape=EqFilterType::LOW_SHELF;
        QVERIFY(!dehum_p1_p3_structurally_valid(EqRouting::STEREO,bad,rate,audio::ChannelLayout::STEREO_LR));
        bad.assign(12,legal[1]);
        QVERIFY(dehum_p1_p3_structurally_valid(EqRouting::STEREO,bad,rate,audio::ChannelLayout::STEREO_LR));
        bad.push_back(legal[1]);
        QVERIFY(!dehum_p1_p3_structurally_valid(EqRouting::STEREO,bad,rate,audio::ChannelLayout::STEREO_LR));
        QVERIFY(!dehum_p1_p3_structurally_valid(static_cast<EqRouting>(255),legal,rate,audio::ChannelLayout::STEREO_LR));
    }
}

void AuditionSourceSelectorTest::rpDcExclusiveCommitUsesPhysicalFanout()
{
    using namespace app::internal;
    using namespace platform::windows::internal;
    using Selector=app::AuditionSourceSelector;
    using Candidate=RpDcCorrectionCandidate;
    using L=app::offline::ResourceLedger;
    constexpr std::uint64_t mib=1024ULL*1024;
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path=write_valid_wav(directory,QStringLiteral("rp-dc-exclusive.wav"),1);
    QVERIFY(!path.isEmpty());
    auto service=std::make_unique<FakePlaybackService>();
    app::PlaybackTransportViewModel transport{std::move(service)};
    Selector selector{&transport};
    app::SourceSelectionViewModel source;
    const M18ProductExportIdentity identity{11U,12U,13U,0U,48000U,2U};
    auto authority=std::make_shared<M18ProductEpochTicketAuthority>(150U,identity);
    M18OwnerMutationFanout fanout{authority,150U,identity};
    RpProductRawSession session;
    auto now=L::Clock::now();
    const auto acquire=[&](const Selector::RawAllocationRequest& request){
        now+=std::chrono::milliseconds{1};
        return session.acquire(request,L::Sample{now,{8*1024*mib,6*1024*mib},
            {1024*mib,1024*mib},true},now);
    };
    selector.set_private_m18_mutation_admission(fanout.status_admission());
    source.set_private_m18_source_batch_begin(fanout.source_commit_batch());
    source.set_private_m18_checked_source_committed_handler([&](const core::ResourceReference& ref){
        return selector.source_committed(ref,nullptr,Selector::RawRetention::retain_immutable,{},acquire);
    });
    source.selectSource(QUrl::fromLocalFile(path));
    QVERIFY(source.has_source());
    QCOMPARE(session.outstanding(),std::size_t{2});
    const std::array<double,1> offsets{1.0/32768.0};
    const auto parameters=dsp::DcCorrectionParameters::create(audio::ChannelLayout::MONO_C,offsets);
    const auto scope=core::FrameRange::create(core::FrameIndex{2},core::FrameIndex{8});
    const auto block=core::FrameCount::create(3);
    QVERIFY(parameters&&scope&&block);
    auto captured=Candidate::capture(selector,source,fanout,1U,*parameters.value(),*scope.value());
    QVERIFY(captured);
    QVERIFY(!captured.value()->materialize({},*block.value()));
    auto lease=acquire(captured.value()->allocation_request());
    QVERIFY(lease);
    QCOMPARE(session.outstanding(),std::size_t{3});
    const auto result=captured.value()->materialize(lease,*block.value());
    QVERIFY(result);
    const auto before=fanout.current_owner_snapshot();
    const auto raw=selector.raw_source_snapshot();
    const auto prior=selector.prepared_realization_snapshot();
    QVERIFY(before&&raw&&prior);
    const std::vector<double> frequencies{6000.0,12000.0};
    const auto full=prior->view().absolute_range();
    const auto h1Prior=RpDehumH1SnapshotJob::capture(selector,source,fanout,1U,full);
    QVERIFY(h1Prior);
    const auto measuredPrior=h1Prior->measure(64,frequencies);
    QVERIFY(measuredPrior&&h1Prior->current(selector,source,fanout,1U,*measuredPrior));
    std::optional<Candidate::AppliedReceipt> receipt;
    QVERIFY(!captured.value()->commit_exclusive_inactive_for_owner(
        selector,source,fanout,*result.value(),2U,&receipt));
    QVERIFY(!receipt);
    QCOMPARE(fanout.current_owner_snapshot()->epoch,before->epoch);
    bool nestedRefused=false;
    const auto connection=QObject::connect(&selector,&Selector::changed,&selector,[&]{
        nestedRefused=!fanout.status_admission()("gain_parameters");
    });
    QVERIFY(captured.value()->commit_exclusive_inactive_for_owner(
        selector,source,fanout,*result.value(),1U,&receipt));
    QObject::disconnect(connection);
    QVERIFY(nestedRefused&&receipt&&receipt->current(selector,source,fanout));
    const auto after=fanout.current_owner_snapshot();
    QVERIFY(after);
    QCOMPARE(after->epoch,before->epoch+1U);
    QCOMPARE(after->identity.source_generation,before->identity.source_generation);
    QCOMPARE(after->identity.project_generation,before->identity.project_generation);
    QCOMPARE(after->identity.master_generation,before->identity.master_generation+1U);
    QVERIFY(selector.raw_source_snapshot()->pcm==raw->pcm);
    QVERIFY(selector.prepared_realization_snapshot()==result.value()->prepared_candidate());
    QVERIFY(selector.restored_available());
    QVERIFY(!h1Prior->current(selector,source,fanout,1U,*measuredPrior));
    const auto fresh=RpDehumH1SnapshotJob::capture(selector,source,fanout,2U,full);
    QVERIFY(fresh);
    const auto currentPrepared=selector.prepared_realization_snapshot();
    const auto digestBefore=rp_native_pcm_sha256_v1(currentPrepared->view());
    const auto measured=fresh->measure(64,frequencies);
    QVERIFY(measured&&fresh->current(selector,source,fanout,2U,*measured));
    QVERIFY(!fresh->current(selector,source,fanout,3U,*measured));
    QCOMPARE(measured->channels().size(),std::size_t{1});
    const auto direct=analysis::observe_dehum_h1(*currentPrepared->view().channel(0).value(),0,48000,64,frequencies);
    QVERIFY(direct);
    QCOMPARE(measured->channels()[0].bins[0].one_sided_psd,direct->bins[0].one_sided_psd);
    QVERIFY(measured->channels()[0].bins[0].one_sided_psd!=measuredPrior->channels()[0].bins[0].one_sided_psd);
    QCOMPARE(rp_native_pcm_sha256_v1(currentPrepared->view()),digestBefore);
    QCOMPARE(rp_native_pcm_sha256_v1(raw->pcm->view()),receipt->raw_digest());
    app::offline::OfflineBatchExecutor executor;
    app::offline::BatchReceipt batch;
    const auto batched=fresh->measure(64,frequencies,&executor,{},&batch);
    QVERIFY(batched&&batch.reconciled());
    QCOMPARE(batched->channels()[0].bins[0].one_sided_psd,direct->bins[0].one_sided_psd);
    std::atomic<bool> cancelled{true};
    QVERIFY(!fresh->measure(64,frequencies,nullptr,{&cancelled}));

    QVERIFY(!captured.value()->commit_exclusive_inactive_for_owner(
        selector,source,fanout,*result.value(),1U));
    QCOMPARE(fanout.current_owner_snapshot()->epoch,after->epoch);
}

void AuditionSourceSelectorTest::rpDcInactiveCommitRejectsStaleAndRetainsOwner()
{
    using namespace app::internal;
    using namespace platform::windows::internal;
    using Selector=app::AuditionSourceSelector;
    using Candidate=RpDcCorrectionCandidate;
    using L=app::offline::ResourceLedger;
    constexpr std::uint64_t mib=1024ULL*1024;
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path=write_valid_wav(directory,QStringLiteral("rp-dc-commit.wav"),1);
    QVERIFY(!path.isEmpty());
    auto service=std::make_unique<FakePlaybackService>();
    app::PlaybackTransportViewModel transport{std::move(service)};
    Selector selector{&transport};
    app::SourceSelectionViewModel source;
    const M18ProductExportIdentity identity{11U,12U,13U,0U,48000U,2U};
    auto authority=std::make_shared<M18ProductEpochTicketAuthority>(150U,identity);
    M18OwnerMutationFanout fanout{authority,150U,identity};
    RpProductRawSession session;
    auto now=L::Clock::now();
    const auto acquire=[&](const Selector::RawAllocationRequest& request){
        now+=std::chrono::milliseconds{1};
        return session.acquire(request,L::Sample{now,{8*1024*mib,6*1024*mib},
            {1024*mib,1024*mib},true},now);
    };
    bool deny=false;
    selector.set_private_m18_mutation_admission([&](const char*){
        return deny?core::Status::failure(core::Error{core::ErrorCode::InvalidState,"test denial"}):
            core::Status::success();
    });
    source.set_private_m18_source_batch_begin(fanout.source_commit_batch());
    source.set_private_m18_checked_source_committed_handler([&](const core::ResourceReference& ref){
        return selector.source_committed(ref,nullptr,Selector::RawRetention::retain_immutable,{},acquire);
    });
    source.selectSource(QUrl::fromLocalFile(path));
    QVERIFY(source.has_source());
    QCOMPARE(session.outstanding(),std::size_t{2});
    const std::array<double,1> offsets{1.0/32768.0};
    const auto parameters=dsp::DcCorrectionParameters::create(audio::ChannelLayout::MONO_C,offsets);
    const auto scope=core::FrameRange::create(core::FrameIndex{2},core::FrameIndex{8});
    const auto block=core::FrameCount::create(3);
    QVERIFY(parameters&&scope&&block);
    auto captured=Candidate::capture(selector,source,fanout,1U,*parameters.value(),*scope.value());
    QVERIFY(captured);
    QVERIFY(!captured.value()->materialize({},*block.value()));
    auto lease=acquire(captured.value()->allocation_request());
    QVERIFY(lease);
    QCOMPARE(session.outstanding(),std::size_t{3});
    auto result=captured.value()->materialize(lease,*block.value());
    QVERIFY(result);
    const auto raw=selector.raw_source_snapshot();
    QVERIFY(raw);
    const auto predecessor=selector.prepared_realization_snapshot();
    QVERIFY(selector.set_processed_realization(realization(0,64)));
    const auto oldProcessed=selector.processed_realization_snapshot();
    QVERIFY(oldProcessed);
    std::optional<Candidate::AppliedReceipt> receipt;
    QVERIFY(!captured.value()->commit_inactive_for_owner(selector,source,fanout,*result.value(),2U,&receipt));
    QVERIFY(!receipt);
    QVERIFY(selector.prepared_realization_snapshot()==predecessor);
    deny=true;
    QVERIFY(!captured.value()->commit_inactive_for_owner(selector,source,fanout,*result.value(),1U,&receipt));
    QVERIFY(!receipt);
    QVERIFY(selector.prepared_realization_snapshot()==predecessor);
    QVERIFY(selector.processed_realization_snapshot()==oldProcessed);
    deny=false;
    QVERIFY(captured.value()->commit_inactive_for_owner(selector,source,fanout,*result.value(),1U,&receipt));
    QVERIFY(receipt);
    QVERIFY(receipt->current(selector,source,fanout));
    QCOMPARE(receipt->revision(),std::uint64_t{1});
    QVERIFY(receipt->region()==*scope.value());
    QVERIFY(receipt->parameters()==*parameters.value());
    QCOMPARE(receipt->raw_digest().size(),qsizetype{64});
    QCOMPARE(receipt->prepared_digest().size(),qsizetype{64});
    QCOMPARE(receipt->raw_digest(),rp_native_pcm_sha256_v1(raw->pcm->view()));
    QCOMPARE(receipt->prepared_digest(),rp_native_pcm_sha256_v1(selector.prepared_realization_snapshot()->view()));
    QVERIFY(receipt->raw_digest()!=receipt->prepared_digest());
    const auto recipe=RpDcPersistenceRecipe::from_current(*receipt,selector,source,fanout);
    QVERIFY(recipe);
    const auto encoded=recipe.value()->encode();
    QVERIFY(encoded);
    const auto decoded=RpDcPersistenceRecipe::decode(*encoded.value());
    QVERIFY(decoded);
    QVERIFY(decoded.value()->parameters()==receipt->parameters());
    QVERIFY(decoded.value()->scope()==receipt->region());
    QVERIFY(decoded.value()->format()==raw->pcm->view().format());
    QCOMPARE(decoded.value()->raw_digest(),receipt->raw_digest());
    QCOMPARE(decoded.value()->prepared_digest(),receipt->prepared_digest());
    const auto reencoded=decoded.value()->encode();
    QVERIFY(reencoded&&*reencoded.value()==*encoded.value());
    const auto reconstructed=decoded.value()->reconstruct(raw->pcm->view(),*block.value());
    QVERIFY(reconstructed);
    QCOMPARE(rp_native_pcm_sha256_v1(reconstructed.value()->view()),receipt->prepared_digest());
    QVERIFY(!decoded.value()->reconstruct(selector.prepared_realization_snapshot()->view(),*block.value()));
    const auto wrongOutput=RpDcPersistenceRecipe::create(decoded.value()->format(),decoded.value()->full(),
        decoded.value()->scope(),decoded.value()->parameters(),decoded.value()->raw_digest(),QString(64,QLatin1Char('a')));
    QVERIFY(wrongOutput&&!wrongOutput.value()->reconstruct(raw->pcm->view(),*block.value()));
    std::atomic<bool> replayCancelled{true};
    QVERIFY(!decoded.value()->reconstruct(raw->pcm->view(),*block.value(),&replayCancelled));
    QVERIFY(!decoded.value()->reconstruct_leased(raw->pcm->view(),*block.value(),predecessor->chain_revision(),{}));
    const auto liveBefore=session.outstanding();
    auto replayLease=acquire(captured.value()->allocation_request());
    QVERIFY(replayLease);
    {
        const auto restored=decoded.value()->reconstruct_leased(raw->pcm->view(),*block.value(),
            predecessor->chain_revision(),replayLease);
        QVERIFY(restored&&*restored.value());
        QVERIFY((*restored.value())->runtime_restore_candidate());
        QCOMPARE(rp_native_pcm_sha256_v1((*restored.value())->view()),receipt->prepared_digest());
        replayLease.reset();
        QCOMPARE(session.collect(),std::size_t{0});
        QCOMPARE(session.outstanding(),liveBefore+1U);
    }
    QCOMPARE(session.collect(),std::size_t{1});
    QCOMPARE(session.outstanding(),liveBefore);
    auto altered=QJsonDocument::fromJson(QByteArray::fromStdString(encoded.value()->canonical_utf8())).object();
    altered.insert(QStringLiteral("schema"),QStringLiteral("rgsml.restore.dc-recipe/2"));
    const auto bad=project::OpaqueJsonValue::parse(QJsonDocument(altered).toJson(QJsonDocument::Compact).toStdString());
    QVERIFY(bad&&!RpDcPersistenceRecipe::decode(*bad.value()));
    std::atomic<bool> hashCancelled{true};
    QVERIFY(rp_native_pcm_sha256_v1(raw->pcm->view(),&hashCancelled).isEmpty());
    // Reconstruct from the actual stored repair input, not by estimating
    // offsets again from the residual or descriptive before measurement.
    const auto full=raw->pcm->view().absolute_range();
    const auto replay=dsp::materialize_stored_dc_window(receipt->parameters(),
        receipt->region(),raw->pcm->view(),full,full,*block.value());
    QVERIFY(replay);
    QCOMPARE(rp_native_pcm_sha256_v1(replay.value()->view()),receipt->prepared_digest());
    const auto replayChannel=replay.value()->view().channel(0);
    const auto appliedChannel=selector.prepared_realization_snapshot()->view().channel(0);
    QVERIFY(replayChannel&&appliedChannel);
    QCOMPARE(replayChannel.value()->size(),appliedChannel.value()->size());
    for(std::size_t i=0;i<replayChannel.value()->size();++i)
        QCOMPARE(std::bit_cast<std::uint64_t>((*replayChannel.value())[i]),
                 std::bit_cast<std::uint64_t>((*appliedChannel.value())[i]));
    QVERIFY(receipt->changed_samples()==result.value()->changed_samples());
    const auto& coverage=receipt->changed_coverage();
    QVERIFY(coverage[0].complete()&&coverage[1].complete());
    QCOMPARE(coverage[0].count(),std::uint64_t{6});
    QCOMPARE(coverage[0].runs().size(),std::size_t{1});
    QCOMPARE(coverage[0].runs()[0].begin,std::int64_t{2});
    QCOMPARE(coverage[0].runs()[0].end,std::int64_t{8});
    QVERIFY(coverage[1].runs().empty());
    QVERIFY(receipt->before_means()==result.value()->before().means_fs);
    QVERIFY(receipt->after_means()==result.value()->after().means_fs);
    const auto projection=RpDcRestorationProjection::from_current(*receipt,selector,source,fanout);
    QVERIFY(projection);
    QVERIFY(projection->module()==RpRestorationModule::dc_offset);
    QVERIFY(projection->applied_kind()==RpEvidenceKind::applied);
    QVERIFY(projection->residual_kind()==RpEvidenceKind::residual);
    QVERIFY(projection->residual_tap()==RpEvidenceTap::stage_output);
    QVERIFY(projection->requested_scope_with_changed_channels().region==*scope.value());
    QVERIFY(projection->requested_scope_with_changed_channels().channels[0]);
    QVERIFY(!projection->requested_scope_with_changed_channels().channels[1]);
    QCOMPARE(projection->actual_coverage()[0].runs()[0].end,std::int64_t{8});
    QVERIFY(projection->residual_means()==receipt->after_means());
    const auto visual=rp_dc_applied_visual_coverage(*receipt,selector,source,fanout);
    QVERIFY(visual);
    QCOMPARE(visual->source_begin,std::int64_t{0});
    QCOMPARE(visual->source_end,std::int64_t{64});
    QCOMPARE(visual->runs.size(),std::size_t{1});
    QVERIFY(visual->runs[0].module==RpRestorationModule::dc_offset);
    QCOMPARE(visual->runs[0].channel,std::size_t{0});
    QCOMPARE(visual->runs[0].begin,std::int64_t{2});
    QCOMPARE(visual->runs[0].end,std::int64_t{8});
    QVERIFY(visual->channel_complete[0]);
    QVERIFY(selector.prepared_realization_snapshot()==result.value()->prepared_candidate());
    QVERIFY(!selector.processed_available());
    QVERIFY(!selector.processed_realization_id());
    QVERIFY(selector.raw_source_snapshot()->pcm==raw->pcm);
    QCOMPARE((*raw->pcm->view().channel(0).value())[2],3.0/32768.0);
    QCOMPARE((*selector.prepared_realization_snapshot()->view().channel(0).value())[2],2.0/32768.0);
    QVERIFY(!captured.value()->commit_inactive_for_owner(selector,source,fanout,*result.value(),1U));
    const auto next=Candidate::capture(selector,source,fanout,2U,*parameters.value(),*scope.value());
    QVERIFY(next);
    auto nextLease=acquire(next.value()->allocation_request());
    QVERIFY(nextLease);
    const auto repeated=next.value()->materialize(nextLease,*block.value());
    QVERIFY(!repeated);
    QVERIFY(selector.prepared_realization_snapshot()==result.value()->prepared_candidate());
    QVERIFY(selector.set_prepared_realization(realization(0,64)));
    QVERIFY(!receipt->current(selector,source,fanout));
    QVERIFY(!RpDcRestorationProjection::from_current(*receipt,selector,source,fanout));
    QVERIFY(!rp_dc_applied_visual_coverage(*receipt,selector,source,fanout));
    QVERIFY(!RpDcPersistenceRecipe::from_current(*receipt,selector,source,fanout));
}

void AuditionSourceSelectorTest::rpRestorationObservationDoesNotClaimRepair()
{
    using namespace app::internal;
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path=write_valid_wav(directory,QStringLiteral("rp-record.wav"),1,96000U,2U);
    QVERIFY(!path.isEmpty());
    const auto ref=reference_for(path);
    auto service=std::make_unique<FakePlaybackService>();
    app::PlaybackTransportViewModel transport{std::move(service)};
    app::AuditionSourceSelector selector{&transport};
    using R=app::AuditionSourceSelector::RawRetention;
    QVERIFY(selector.source_committed(ref,nullptr,R::retain_immutable));
    const auto raw=selector.raw_source_snapshot();
    QVERIFY(raw&&raw->pcm);
    const auto full=raw->pcm->view().absolute_range();
    const auto support=core::FrameRange::create(core::FrameIndex{2},core::FrameIndex{8});
    QVERIFY(support);
    dsp::RawDcObservationRequest request{ref,5,7,9,raw->pcm->view().format(),full,
        *support.value(),dsp::DcAnalysisScopeOrigin::explicit_selection};
    const auto measured=dsp::observe_raw_dc_mean(raw->pcm->view(),request);
    QVERIFY(measured);
    const auto record=RpRestorationObservation::from_dc(*measured.value());
    QVERIFY(record);
    QVERIFY(record->kind()==RpEvidenceKind::observation);
    QVERIFY(record->tap()==RpEvidenceTap::raw);
    QVERIFY(record->module()==RpRestorationModule::dc_offset);
    QVERIFY(record->scope().resource.same_resource_identity(ref));
    QCOMPARE(record->scope().owner_epoch,std::uint64_t{5});
    QCOMPARE(record->scope().source_generation,std::uint64_t{7});
    QCOMPARE(record->scope().request_revision,std::uint64_t{9});
    QVERIFY(record->scope().source_range==full);
    QVERIFY(record->scope().region==*support.value());
    QVERIFY(record->scope().channels[0]&&record->scope().channels[1]);
    QVERIFY(record->dc_mean_fs()==measured.value()->measurement().means_fs);
    QVERIFY(selector.prepared_available());
}

void AuditionSourceSelectorTest::rpDcAnalysisCoordinatorExplicitLifecycle()
{
    using namespace platform::windows::internal;
    using Selector=app::AuditionSourceSelector;
    using Coordinator=app::internal::RpDcAnalysisCoordinator;
    using State=Coordinator::State;
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path=write_valid_wav(directory,QStringLiteral("rp-dc-coordinator.wav"),1);
    QVERIFY(!path.isEmpty());
    auto service=std::make_unique<FakePlaybackService>();
    app::PlaybackTransportViewModel transport{std::move(service)};
    Selector selector{&transport};
    app::SourceSelectionViewModel sourceOwner;
    const M18ProductExportIdentity identity{11U,12U,13U,0U,48000U,2U};
    auto authority=std::make_shared<M18ProductEpochTicketAuthority>(150U,identity);
    M18OwnerMutationFanout fanout{authority,150U,identity};
    Coordinator dc{selector,sourceOwner,fanout};
    QVERIFY(!dc.start(true));
    QVERIFY(dc.state()==State::refused);
    sourceOwner.set_private_m18_source_batch_begin(fanout.source_commit_batch());
    sourceOwner.set_private_m18_checked_source_committed_handler(
        [&](const core::ResourceReference& resource){
            return selector.source_committed(resource,nullptr,Selector::RawRetention::retain_immutable);
        });
    sourceOwner.selectSource(QUrl::fromLocalFile(path));
    QVERIFY(dc.available());
    QVERIFY(!dc.start(false));
    QVERIFY(!dc.current_measurement());
    QVERIFY(dc.start(true));
    QVERIFY(dc.busy()&&dc.state()==State::running&&dc.current_analysis_pending());
    QVERIFY(!dc.start(true));
    QTRY_VERIFY((dc.poll(),!dc.busy()));
    QVERIFY(dc.state()==State::measured&&!dc.current_analysis_pending());
    QVERIFY(dc.current_measurement()&&dc.current_measurement()->means_fs[0]);
    QCOMPARE(*dc.current_measurement()->means_fs[0],32.5/32768.0);
    const auto record=dc.current_record();
    QVERIFY(record&&record->kind()==app::internal::RpEvidenceKind::observation);
    QCOMPARE(record->scope().region.end().value(),std::int64_t{64});
    QVERIFY(selector.prepared_available());
    QCOMPARE(selector.prepared_realization_snapshot()->view().channel(0).value()->front(),1.0/32768.0);
    sourceOwner.selectSource(QUrl::fromLocalFile(path));
    QVERIFY(!dc.current_measurement());
    QVERIFY(!dc.current_record());
    QVERIFY(dc.poll());
    QVERIFY(dc.state()==State::stale);
    QVERIFY(dc.start(true));
    QVERIFY(dc.current_analysis_pending());
    sourceOwner.selectSource(QUrl::fromLocalFile(path));
    QVERIFY(!dc.current_analysis_pending());
    QTRY_VERIFY((dc.poll(),!dc.busy()));
    QVERIFY(dc.state()==State::stale);
    QVERIFY(!dc.current_measurement());
    QVERIFY(dc.start(true));
    dc.discard();
    QVERIFY(dc.state()==State::discarding&&!dc.current_analysis_pending());
    QTRY_VERIFY((dc.poll(),!dc.busy()));
    QVERIFY(dc.state()==State::idle);
    QVERIFY(dc.start(true));
    QTRY_VERIFY((dc.poll(),!dc.busy()));
    QVERIFY(dc.current_measurement());
    dc.discard();
    QVERIFY(dc.state()==State::idle&&!dc.current_measurement());
}

void AuditionSourceSelectorTest::rpRawDcSnapshotJobUsesBoundProductAuthority()
{
    using namespace platform::windows::internal;
    using Selector=app::AuditionSourceSelector;
    using Job=app::internal::RpRawDcSnapshotJob;
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path=write_valid_wav(directory,QStringLiteral("rp-bound-dc-job.wav"),1);
    QVERIFY(!path.isEmpty());
    auto service=std::make_unique<FakePlaybackService>();
    app::PlaybackTransportViewModel transport{std::move(service)};
    Selector selector{&transport};
    app::SourceSelectionViewModel sourceOwner;
    const M18ProductExportIdentity identity{11U,12U,13U,0U,48000U,2U};
    auto authority=std::make_shared<M18ProductEpochTicketAuthority>(150U,identity);
    M18OwnerMutationFanout fanout{authority,150U,identity};
    QVERIFY(!Job::capture_product(selector,sourceOwner,fanout,1U));
    sourceOwner.set_private_m18_source_batch_begin(fanout.source_commit_batch());
    sourceOwner.set_private_m18_checked_source_committed_handler(
        [&](const core::ResourceReference& resource){
            return selector.source_committed(resource,nullptr,Selector::RawRetention::retain_immutable);
        });
    sourceOwner.selectSource(QUrl::fromLocalFile(path));
    QVERIFY(sourceOwner.has_source());
    const auto job=Job::capture_product(selector,sourceOwner,fanout,1U);
    QVERIFY(job);
    const auto measured=job.value()->measure();
    QVERIFY(measured);
    QVERIFY(job.value()->current_product(selector,sourceOwner,fanout,1U,*measured.value()));
    QCOMPARE(*measured.value()->observation().measurement().means_fs[0],32.5/32768.0);
    QVERIFY(!job.value()->current_product(selector,sourceOwner,fanout,2U,*measured.value()));
    const auto snapshot=fanout.current_owner_snapshot();
    QVERIFY(snapshot);
    QVERIFY(fanout.reconcile_current_rate_and_chain(*snapshot,1U,48000U,2U));
    QVERIFY(!job.value()->current_product(selector,sourceOwner,fanout,1U,*measured.value()));
    const auto recaptured=Job::capture_product(selector,sourceOwner,fanout,1U);
    QVERIFY(recaptured);
    const auto fresh=recaptured.value()->measure();
    QVERIFY(fresh&&recaptured.value()->current_product(selector,sourceOwner,fanout,1U,*fresh.value()));
    sourceOwner.selectSource(QUrl::fromLocalFile(path));
    QVERIFY(sourceOwner.has_source());
    QVERIFY(!recaptured.value()->current_product(selector,sourceOwner,fanout,1U,*fresh.value()));
}

void AuditionSourceSelectorTest::rpRawDcSnapshotJobRejectsStaleOwnerAndRequest()
{
    using Selector=app::AuditionSourceSelector;
    using Job=app::internal::RpRawDcSnapshotJob;
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path=write_valid_wav(directory,QStringLiteral("rp-dc-job.wav"),1);
    QVERIFY(!path.isEmpty());
    const auto resource=reference_for(path);
    auto service=std::make_unique<FakePlaybackService>();
    app::PlaybackTransportViewModel transport{std::move(service)};
    Selector selector{&transport};
    const auto rate=core::SampleRate::create(48000);
    QVERIFY(rate);
    const auto format=audio::AudioFormat::create(*rate.value(),audio::ChannelLayout::MONO_C);
    const auto full=core::FrameRange::create(core::FrameIndex{0},core::FrameIndex{64});
    const auto support=core::FrameRange::create(core::FrameIndex{0},core::FrameIndex{8});
    QVERIFY(format&&full&&support);
    dsp::RawDcObservationRequest request{resource,7,11,13,*format.value(),
        *full.value(),*support.value(),dsp::DcAnalysisScopeOrigin::explicit_selection};
    QVERIFY(!Job::capture(selector,request));
    QVERIFY(selector.source_committed(resource,nullptr,Selector::RawRetention::retain_immutable));
    const auto job=Job::capture(selector,request);
    QVERIFY(job);
    auto invalid=request;
    invalid.scope_origin=dsp::DcAnalysisScopeOrigin::full_source;
    QVERIFY(!Job::capture(selector,invalid));
    std::optional<Job::Measurement> measured;
    bool foreignCaptureRefused=false,foreignReadbackRefused=false;
    std::thread worker([&]{
        foreignCaptureRefused=!Job::capture(selector,request);
        auto result=job.value()->measure();
        if(result){
            measured=std::move(*result.value());
            foreignReadbackRefused=!job.value()->current(selector,request,*measured);
        }
    });
    worker.join();
    QVERIFY(foreignCaptureRefused&&foreignReadbackRefused);
    QVERIFY(measured&&measured->observation().measurement().means_fs[0]);
    QCOMPARE(*measured->observation().measurement().means_fs[0],4.5/32768.0);
    QVERIFY(job.value()->current(selector,request,*measured));
    auto newer=request;
    ++newer.request_revision;
    QVERIFY(!job.value()->current(selector,newer,*measured));
    newer=request;
    ++newer.owner_epoch;
    QVERIFY(!job.value()->current(selector,newer,*measured));
    // PREPARED can be a different realization. Observation remains RAW.
    QVERIFY(selector.set_prepared_realization(realization(0,64)));
    auto repeated=job.value()->measure();
    QVERIFY(repeated);
    QCOMPARE(*repeated.value()->observation().measurement().means_fs[0],4.5/32768.0);
    QVERIFY(job.value()->current(selector,request,*measured));
    // Same path, new native owner: old PCM remains measurable, but cannot
    // publish as current even if a stale caller repeats the old stamp.
    QVERIFY(selector.source_committed(resource,nullptr,Selector::RawRetention::retain_immutable));
    QVERIFY(!job.value()->current(selector,request,*measured));
    const auto newJob=Job::capture(selector,request);
    QVERIFY(newJob);
    QVERIFY(!newJob.value()->current(selector,request,*measured));
    QVERIFY(job.value()->measure());
    QVERIFY(selector.source_committed(resource));
    QVERIFY(!Job::capture(selector,request));
}

void AuditionSourceSelectorTest::rpRawDcObservationUsesDecodedSource()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path=write_valid_wav(directory,QStringLiteral("rp-raw-dc.wav"),1);
    QVERIFY(!path.isEmpty());
    const auto reference=reference_for(path);
    const auto rate=core::SampleRate::create(48000);
    QVERIFY(rate);
    const auto format=audio::AudioFormat::create(*rate.value(),audio::ChannelLayout::MONO_C);
    const auto full=core::FrameRange::create(core::FrameIndex{0},core::FrameIndex{64});
    const auto support=core::FrameRange::create(core::FrameIndex{0},core::FrameIndex{8});
    QVERIFY(format&&full&&support);
    dsp::RawDcObservationRequest request{reference,7,11,13,*format.value(),
        *full.value(),*support.value(),dsp::DcAnalysisScopeOrigin::explicit_selection};
    auto service=std::make_unique<FakePlaybackService>();
    app::PlaybackTransportViewModel transport{std::move(service)};
    app::AuditionSourceSelector selector{&transport};
    QVERIFY(selector.source_committed(reference,&request));
    const auto observation=selector.raw_dc_observation(request);
    QVERIFY(observation&&observation->measurement().means_fs[0]);
    QVERIFY(!observation->measurement().means_fs[1]);
    QCOMPARE(*observation->measurement().means_fs[0],4.5/32768.0);
    const auto prepared=selector.prepared_realization_snapshot();
    QVERIFY(prepared);
    QCOMPARE(prepared->view().channel(0).value()->front(),1.0/32768.0);
    QCOMPARE(prepared->view().channel(0).value()->back(),64.0/32768.0);
    auto stale=request;
    ++stale.source_generation;
    QVERIFY(!selector.raw_dc_observation(stale));
    // Ordinary source replacement at the same path must invalidate the
    // old observation, and legacy source selection must remain unchanged.
    QVERIFY(selector.source_committed(reference));
    QVERIFY(!selector.raw_dc_observation(request));
    auto mismatch=request;
    mismatch.source_range=*core::FrameRange::create(core::FrameIndex{0},core::FrameIndex{65}).value();
    QVERIFY(selector.source_committed(reference,&mismatch));
    QVERIFY(!selector.raw_dc_observation(mismatch));
    QVERIFY(selector.prepared_available());
}

void AuditionSourceSelectorTest::availabilityCuesSwitchingAndFallbackAreTruthful()
{
    auto service = std::make_unique<FakePlaybackService>();
    auto* observed = service.get();
    app::PlaybackTransportViewModel transport{std::move(service)};
    install_pcm_handler(transport, observed);
    app::AuditionSourceSelector selector{&transport};

    QVERIFY(!selector.prepared_available());
    QVERIFY(!selector.processed_available());
    QVERIFY(!selector.gold_available());
    QVERIFY(!selector.switch_to(app::AuditionTarget::PREPARED));
    QVERIFY(!selector.active_target());

    QVERIFY(selector.set_prepared_realization(realization(0, 100)));
    QVERIFY(selector.set_processed_realization(realization(0, 100)));
    QVERIFY(selector.switch_to(app::AuditionTarget::PREPARED));
    QCOMPARE(selector.active_target(), std::optional{app::AuditionTarget::PREPARED});
    QVERIFY(selector.source_playhead_visible());
    observed->position = core::FrameIndex{42};

    QVERIFY(selector.switch_to(app::AuditionTarget::PROCESSED));
    QCOMPARE(selector.source_derived_cue().value(), std::int64_t{42});
    QCOMPARE(observed->position.value(), std::int64_t{42});

    auto gold = core::ResourceReference::create(
        "rgsml.windows.local-file", "C:/Gold/reference.wav", true, false, "reference.wav");
    QVERIFY(gold);
    QVERIFY(selector.set_gold(
        std::move(*gold.value()), *core::SampleRate::create(48'000).value(),
        *core::FrameCount::create(100).value()));
    observed->position = core::FrameIndex{55};
    QVERIFY(selector.switch_to(app::AuditionTarget::GOLD));
    QCOMPARE(selector.source_derived_cue().value(), std::int64_t{55});
    QVERIFY(selector.gold_active());
    QVERIFY(!selector.source_playhead_visible());
    observed->position = core::FrameIndex{77};

    QVERIFY(selector.switch_to(app::AuditionTarget::PREPARED));
    QCOMPARE(selector.gold_cue().value(), std::int64_t{77});
    QCOMPARE(observed->position.value(), std::int64_t{55});
    QVERIFY(selector.switch_to(app::AuditionTarget::GOLD));
    QCOMPARE(observed->position.value(), std::int64_t{77});
    // Replacing Gold while it is selected must keep the audible target
    // REFERENCE and initialize the new file at cue zero.
    auto secondGold=core::ResourceReference::create(
        "rgsml.windows.local-file","C:/Gold/replacement.wav",true,false,
        "replacement.wav");
    QVERIFY(secondGold);
    QVERIFY(selector.set_gold(std::move(*secondGold.value()),
        *core::SampleRate::create(48'000).value(),
        *core::FrameCount::create(100).value()));
    QVERIFY(selector.gold_active());
    QCOMPARE(selector.active_target(),std::optional{app::AuditionTarget::GOLD});
    QCOMPARE(observed->position.value(),std::int64_t{0});
    QVERIFY(selector.clear_gold());
    QCOMPARE(selector.active_target(), std::optional{app::AuditionTarget::PREPARED});
    QVERIFY(!selector.gold_available());
    QCOMPARE(observed->position.value(), std::int64_t{55});
}

void AuditionSourceSelectorTest::partialRealizationRejectsCueOutsideAbsoluteRange()
{
    auto service = std::make_unique<FakePlaybackService>();
    auto* observed = service.get();
    app::PlaybackTransportViewModel transport{std::move(service)};
    install_pcm_handler(transport, observed);
    app::AuditionSourceSelector selector{&transport};
    QVERIFY(selector.set_prepared_realization(realization(0, 300)));
    QVERIFY(selector.switch_to(app::AuditionTarget::PREPARED));
    observed->position = core::FrameIndex{90};
    auto gold = core::ResourceReference::create(
        "rgsml.windows.local-file", "C:/Gold/reference.wav", true, false);
    QVERIFY(gold);
    QVERIFY(selector.set_gold(
        std::move(*gold.value()), *core::SampleRate::create(48'000).value(),
        *core::FrameCount::create(100).value()));
    QVERIFY(selector.switch_to(app::AuditionTarget::GOLD));
    QVERIFY(selector.set_prepared_realization(realization(100, 100)));
    QVERIFY(!selector.switch_to(app::AuditionTarget::PREPARED));
    QVERIFY(!selector.active_target());
    QCOMPARE(observed->state, core::PlaybackState::NO_SOURCE);
}

void AuditionSourceSelectorTest::failedGoldSelectionPreservesPriorGoldAndSourceRealization()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto sourcePath = write_valid_wav(directory, QStringLiteral("source.wav"), 1);
    const auto goldPath = write_valid_wav(directory, QStringLiteral("gold.wav"), 2);
    QVERIFY(!sourcePath.isEmpty() && !goldPath.isEmpty());

    auto service = std::make_unique<FakePlaybackService>();
    app::PlaybackTransportViewModel transport{std::move(service)};
    app::AuditionSourceSelector selector{&transport};
    app::GoldSelectionViewModel gold{&selector};
    gold.selectGold(QUrl::fromLocalFile(goldPath));
    QVERIFY(gold.has_gold());
    QCOMPARE(gold.display_name(), QStringLiteral("gold.wav"));

    const auto sourceReference = reference_for(sourcePath);
    QVERIFY(selector.source_committed(sourceReference));
    QVERIFY(selector.prepared_available());
    gold.selectGold(QUrl::fromLocalFile(sourcePath));
    QVERIFY(gold.has_gold());
    QCOMPARE(gold.display_name(), QStringLiteral("gold.wav"));
    QVERIFY(!gold.error_message().isEmpty());
    QVERIFY(selector.prepared_available());
}

void AuditionSourceSelectorTest::referenceLoopReinstalledAfterIndependentTargetSwitch()
{
    auto service=std::make_unique<FakePlaybackService>();
    auto* fake=service.get();
    app::PlaybackTransportViewModel transport{std::move(service)};
    install_pcm_handler(transport,fake);
    app::AuditionSourceSelector selector{&transport};
    // Mirror the Product's exact-owner guard. When re-entering GOLD
    // the file is already installed but GOLD must not be published until
    // the loop/seek/playback transaction succeeds.
    bool sawScopedRearmBeforePublication=false;
    transport.set_reference_audition_checker([&] {
        if(selector.reference_device_installing() &&!selector.gold_active())
            sawScopedRearmBeforePublication=true;
        return selector.gold_active() ||selector.reference_device_installing();
    });
    const auto sourceLoop=*core::FrameRange::create(
        core::FrameIndex{20},core::FrameIndex{40}).value();
    const auto referenceLoop=*core::FrameRange::create(
        core::FrameIndex{70},core::FrameIndex{90}).value();
    selector.set_source_loop_provider([&]{return std::optional{sourceLoop};});
    selector.set_reference_loop_provider([&]{return std::optional{referenceLoop};});
    QVERIFY(selector.set_prepared_realization(realization(0,100)));
    QVERIFY(selector.set_processed_realization(realization(0,100)));
    QVERIFY(selector.switch_to(app::AuditionTarget::PROCESSED));
    QCOMPARE(fake->loop,std::optional{sourceLoop});
    transport.playOrResume();
    QCOMPARE(fake->state,core::PlaybackState::PLAYING);
    const auto reference=core::ResourceReference::create(
        "rgsml.windows.local-file","C:/Gold/ref-loop.wav",true,false);
    QVERIFY(reference);
    QVERIFY(selector.set_gold(*reference.value(),
        *core::SampleRate::create(48000).value(),
        *core::FrameCount::create(100).value()));
    QVERIFY(selector.switch_to(app::AuditionTarget::GOLD));
    QVERIFY(sawScopedRearmBeforePublication);
    QVERIFY(!selector.reference_device_installing());
    QCOMPARE(fake->loop,std::optional{referenceLoop});
    QCOMPARE(fake->position.value(),referenceLoop.begin().value());
    QCOMPARE(fake->state,core::PlaybackState::PLAYING);
    QVERIFY(selector.switch_to(app::AuditionTarget::PREPARED));
    QCOMPARE(fake->loop,std::optional{sourceLoop});
    QCOMPARE(fake->state,core::PlaybackState::PLAYING);
    QVERIFY(selector.switch_to(app::AuditionTarget::GOLD));
    QCOMPARE(fake->loop,std::optional{referenceLoop});
    QCOMPARE(fake->state,core::PlaybackState::PLAYING);
    QVERIFY(selector.gold_active());
    QVERIFY(!selector.reference_device_installing());
    // Switching back to a SOURCE-owned endpoint must reject a late
    // REFERENCE loop command, leaving SOURCE playback untouched.
    QVERIFY(selector.switch_to(app::AuditionTarget::PROCESSED));
    QCOMPARE(fake->loop,std::optional{sourceLoop});
    QVERIFY(!transport.set_loop_reference_range(referenceLoop));
    QCOMPARE(fake->loop,std::optional{sourceLoop});
}

void AuditionSourceSelectorTest::failedActiveGoldReplacementRollsBackFileIdentity()
{
    auto service=std::make_unique<FakePlaybackService>();
    auto* device=service.get();
    app::PlaybackTransportViewModel transport{std::move(service)};
    app::AuditionSourceSelector selector{&transport};
    const auto rate=*core::SampleRate::create(48000).value();
    const auto frames=*core::FrameCount::create(100).value();
    const auto original=core::ResourceReference::create(
        "rgsml.windows.local-file","C:/Gold/first.wav",true,false,"first.wav");
    const auto replacement=core::ResourceReference::create(
        "rgsml.windows.local-file","C:/Gold/second.wav",true,false,"second.wav");
    QVERIFY(original &&replacement);
    QVERIFY(selector.set_gold(*original.value(),rate,frames));
    QVERIFY(selector.switch_to(app::AuditionTarget::GOLD));
    QVERIFY(selector.gold_active());
    device->failPrepare=true;
    QVERIFY(!selector.set_gold(*replacement.value(),rate,frames));
    // A failed second device install must not publish the new REFERENCE
    // identity as though GoldSelection had committed it.
    QVERIFY(selector.gold_available());
    QVERIFY(!selector.gold_active()); // old device was retired fail-closed
    device->failPrepare=false;
    QVERIFY(selector.switch_to(app::AuditionTarget::GOLD));
    QCOMPARE(selector.active_target(),
        std::optional{app::AuditionTarget::GOLD});
    QCOMPARE(device->lastPreparedLocator,
        std::string(original.value()->locator()));
    QVERIFY(selector.clear_gold());
}

void AuditionSourceSelectorTest::loopOutsideRealizationIsNotAppliedAndLifecycleClearsBorrowedPcm()
{
    auto service = std::make_unique<FakePlaybackService>();
    auto* observed = service.get();
    app::PlaybackTransportViewModel transport{std::move(service)};
    install_pcm_handler(transport, observed);
    const auto outside = *core::FrameRange::create(
        core::FrameIndex{50}, core::FrameIndex{150}).value();
    {
        app::AuditionSourceSelector selector{&transport};
        selector.set_source_loop_provider([outside] { return std::optional{outside}; });
        QVERIFY(selector.set_prepared_realization(realization(0, 100)));
        QCOMPARE(observed->clearCalls, 0);
        QVERIFY(selector.switch_to(app::AuditionTarget::PREPARED));
        QCOMPARE(observed->state, core::PlaybackState::STOPPED);
        QVERIFY(!observed->loop);
    }
    QVERIFY(observed->clearCalls >= 2);
    QCOMPARE(observed->state, core::PlaybackState::NO_SOURCE);
}

void AuditionSourceSelectorTest::playIntentIsRestoredAcrossTargetSwitches()
{
    auto service = std::make_unique<FakePlaybackService>();
    auto* observed = service.get();
    app::PlaybackTransportViewModel transport{std::move(service)};
    install_pcm_handler(transport, observed);
    app::AuditionSourceSelector selector{&transport};

    QVERIFY(selector.set_prepared_realization(realization(0, 100)));
    QVERIFY(selector.set_processed_realization(realization(0, 100)));

    // 1. PREPARED playing -> PROCESSED
    QVERIFY(selector.switch_to(app::AuditionTarget::PREPARED));
    transport.playOrResume();
    QCOMPARE(observed->state, core::PlaybackState::PLAYING);
    observed->position = core::FrameIndex{30};

    QVERIFY(selector.switch_to(app::AuditionTarget::PROCESSED));
    QCOMPARE(selector.active_target(), std::optional{app::AuditionTarget::PROCESSED});
    QCOMPARE(selector.source_derived_cue().value(), std::int64_t{30});
    QCOMPARE(observed->position.value(), std::int64_t{30});
    QCOMPARE(observed->state, core::PlaybackState::PLAYING);

    // 2. PROCESSED playing -> PREPARED
    observed->position = core::FrameIndex{45};
    QVERIFY(selector.switch_to(app::AuditionTarget::PREPARED));
    QCOMPARE(selector.active_target(), std::optional{app::AuditionTarget::PREPARED});
    QCOMPARE(selector.source_derived_cue().value(), std::int64_t{45});
    QCOMPARE(observed->position.value(), std::int64_t{45});
    QCOMPARE(observed->state, core::PlaybackState::PLAYING);

    // 3. PAUSED switch -> prepares new target at cue point in STOPPED state
    transport.pause();
    QCOMPARE(observed->state, core::PlaybackState::PAUSED);
    QVERIFY(selector.switch_to(app::AuditionTarget::PROCESSED));
    QCOMPARE(observed->state, core::PlaybackState::STOPPED);

    // 4. STOPPED switch -> remains STOPPED
    transport.stop();
    QCOMPARE(observed->state, core::PlaybackState::STOPPED);
    QVERIFY(selector.switch_to(app::AuditionTarget::PREPARED));
    QCOMPARE(observed->state, core::PlaybackState::STOPPED);
}

void AuditionSourceSelectorTest::researchP2LivePreparedProcessedSwitchDoesNotStopPlayback()
{
    // The same experiment must remain opt-in and must not affect ordinary
    // source selection. Include the user's exact 44.1-kHz stereo case.
    auto service = std::make_unique<FakePlaybackService>();
    auto* device = service.get();
    app::PlaybackTransportViewModel transport{std::move(service)};
    install_pcm_handler(transport, device);
    int handoffs = 0;
    bool refuse = false;
    transport.set_pcm_handoff_handler(
        [device, &handoffs, &refuse](
            audio::AudioBufferView view, std::shared_ptr<const void>,
            std::optional<core::RealizationId> id) -> core::Status {
            if (refuse) return core::Status::failure(core::Error{
                core::ErrorCode::InvalidState, "P2_TEST_HANDOFF_REJECTED"});
            ++handoffs;
            device->duration = *core::FrameCount::create(
                view.absolute_end_frame().value()).value();
            device->audibleRealization = id
                ? core::AudibleRealizationState{
                    core::AudibleHandoffPhase::NEW, id}
                : core::AudibleRealizationState{};
            return core::Status::success();
        });
    app::AuditionSourceSelector selector{&transport};
    selector.set_research_p2_seamless_target_switch(true);
    QVERIFY(selector.set_prepared_realization(realization(0, 960, 44'100)));
    QVERIFY(selector.set_processed_realization(realization(0, 960, 44'100)));
    QVERIFY(selector.switch_to(app::AuditionTarget::PREPARED));
    transport.playOrResume();
    device->position = core::FrameIndex{444};
    QVERIFY(device->state == core::PlaybackState::PLAYING);
    const auto clearCount = device->clearCalls;
    const auto stopCount = device->stopCalls;
    const auto playCount = device->playCalls;

    QVERIFY(selector.switch_to(app::AuditionTarget::PROCESSED));
    QCOMPARE(selector.active_target(), std::optional{app::AuditionTarget::PROCESSED});
    QVERIFY(device->audibleRealization.realizationId.has_value());
    QCOMPARE(selector.source_derived_cue().value(), std::int64_t{444});
    QCOMPARE(device->position.value(), std::int64_t{444});
    QCOMPARE(device->state, core::PlaybackState::PLAYING);
    QCOMPARE(device->clearCalls, clearCount);
    QCOMPARE(device->stopCalls, stopCount);
    QCOMPARE(device->playCalls, playCount);
    QCOMPARE(handoffs, 1);

    // A second alternating A/B follows the identical continuous route.
    QVERIFY(selector.switch_to(app::AuditionTarget::PREPARED));
    QCOMPARE(device->state, core::PlaybackState::PLAYING);
    QVERIFY(!device->audibleRealization.realizationId);
    QCOMPARE(device->clearCalls, clearCount);
    QCOMPARE(device->stopCalls, stopCount);
    QCOMPARE(device->playCalls, playCount);
    QCOMPARE(handoffs, 2);

    // Rejection never invokes stop/clear and never changes selection.
    refuse = true;
    QVERIFY(!selector.switch_to(app::AuditionTarget::PROCESSED));
    QCOMPARE(selector.active_target(), std::optional{app::AuditionTarget::PREPARED});
    QCOMPARE(device->state, core::PlaybackState::PLAYING);
    QCOMPARE(device->clearCalls, clearCount);
    QCOMPARE(device->stopCalls, stopCount);
    QCOMPARE(handoffs, 2);
}

void AuditionSourceSelectorTest::activeProcessedRealizationReplacementPreservesCueAndState()
{
    auto service = std::make_unique<FakePlaybackService>();
    auto* observed = service.get();
    app::PlaybackTransportViewModel transport{std::move(service)};
    install_pcm_handler(transport, observed);
    app::AuditionSourceSelector selector{&transport};

    QVERIFY(selector.set_prepared_realization(realization(0, 200)));
    QVERIFY(selector.set_processed_realization(realization(0, 200)));

    // Case 1: PROCESSED is PLAYING at cue 42 -> replace Processed realization
    QVERIFY(selector.switch_to(app::AuditionTarget::PROCESSED));
    transport.playOrResume();
    observed->position = core::FrameIndex{42};
    QCOMPARE(observed->state, core::PlaybackState::PLAYING);

    QVERIFY(selector.set_processed_realization(realization(0, 200)));
    QCOMPARE(selector.active_target(), std::optional{app::AuditionTarget::PROCESSED});
    QCOMPARE(selector.source_derived_cue().value(), std::int64_t{42});
    QCOMPARE(observed->position.value(), std::int64_t{42});
    QCOMPARE(observed->state, core::PlaybackState::PLAYING);

    // Case 2: PROCESSED is PAUSED at cue 55 -> replace Processed realization
    observed->position = core::FrameIndex{55};
    transport.pause();
    QCOMPARE(observed->state, core::PlaybackState::PAUSED);

    QVERIFY(selector.set_processed_realization(realization(0, 200)));
    QCOMPARE(selector.active_target(), std::optional{app::AuditionTarget::PROCESSED});
    QCOMPARE(selector.source_derived_cue().value(), std::int64_t{55});
    QCOMPARE(observed->position.value(), std::int64_t{55});
    QCOMPARE(observed->state, core::PlaybackState::PAUSED);

    // Case 3: PROCESSED is STOPPED -> replace Processed realization
    transport.stop();
    QCOMPARE(observed->state, core::PlaybackState::STOPPED);

    QVERIFY(selector.set_processed_realization(realization(0, 200)));
    QCOMPARE(selector.active_target(), std::optional{app::AuditionTarget::PROCESSED});
    QCOMPARE(observed->state, core::PlaybackState::STOPPED);

    // Case 4: PREPARED is active -> replace Processed realization
    QVERIFY(selector.switch_to(app::AuditionTarget::PREPARED));
    QCOMPARE(selector.active_target(), std::optional{app::AuditionTarget::PREPARED});

    QVERIFY(selector.set_processed_realization(realization(0, 200)));
    QCOMPARE(selector.active_target(), std::optional{app::AuditionTarget::PREPARED});

    // Case 5: GOLD is active -> replace Processed realization
    auto gold = core::ResourceReference::create(
        "rgsml.windows.local-file", "C:/Gold/reference.wav", true, false, "reference.wav");
    QVERIFY(gold);
    QVERIFY(selector.set_gold(
        std::move(*gold.value()), *core::SampleRate::create(48'000).value(),
        *core::FrameCount::create(200).value()));
    QVERIFY(selector.switch_to(app::AuditionTarget::GOLD));
    QCOMPARE(selector.active_target(), std::optional{app::AuditionTarget::GOLD});

    QVERIFY(selector.set_processed_realization(realization(0, 200)));
    QCOMPARE(selector.active_target(), std::optional{app::AuditionTarget::GOLD});

    // Case 6: Atomic failure path on invalid replacement range
    QVERIFY(selector.switch_to(app::AuditionTarget::PROCESSED));
    observed->position = core::FrameIndex{150};

    // Realization range [0..100) does not contain cue 150 -> fails atomically
    QVERIFY(!selector.set_processed_realization(realization(0, 100)));
    QCOMPARE(selector.active_target(), std::optional{app::AuditionTarget::PROCESSED});
    QCOMPARE(observed->position.value(), std::int64_t{150});
    QVERIFY(selector.processed_available());
    QCOMPARE(selector.processed_realization_snapshot()->render_window().end().value(), std::int64_t{200});
    QVERIFY(!selector.status_text().isEmpty());
}

void AuditionSourceSelectorTest::eofCueIsCanonicalizedToRangeBegin()
{
    auto service = std::make_unique<FakePlaybackService>();
    auto* observed = service.get();
    app::PlaybackTransportViewModel transport{std::move(service)};
    install_pcm_handler(transport, observed);
    app::AuditionSourceSelector selector{&transport};

    QVERIFY(selector.set_prepared_realization(realization(0, 100)));
    QVERIFY(selector.set_processed_realization(realization(0, 100)));

    // 1. PREPARED replay at EOF (cue == range.end() == 100) -> canonicalizes to 0
    QVERIFY(selector.switch_to(app::AuditionTarget::PREPARED));
    observed->position = core::FrameIndex{100}; // at EOF
    QVERIFY(selector.switch_to(app::AuditionTarget::PROCESSED)); // store cue 100, prepare_realization canonicalizes in-place
    QCOMPARE(selector.source_derived_cue().value(), std::int64_t{0});

    // Replay PREPARED at EOF -> should canonicalize cue 100 to 0 and succeed
    observed->position = core::FrameIndex{100};
    QVERIFY(selector.switch_to(app::AuditionTarget::PREPARED));
    QCOMPARE(selector.source_derived_cue().value(), std::int64_t{0});
    QCOMPARE(observed->position.value(), std::int64_t{0});

    // 2. PROCESSED replay at EOF
    observed->position = core::FrameIndex{100}; // at EOF
    QVERIFY(selector.switch_to(app::AuditionTarget::PROCESSED));
    QCOMPARE(selector.source_derived_cue().value(), std::int64_t{0});
    QCOMPARE(observed->position.value(), std::int64_t{0});

    // 3. Processed realization replacement at EOF
    observed->position = core::FrameIndex{100};
    QVERIFY(selector.set_processed_realization(realization(0, 100)));
    QCOMPARE(selector.source_derived_cue().value(), std::int64_t{0});
    QCOMPARE(observed->position.value(), std::int64_t{0});

    // 4. Out of bounds cue rejections (cue < begin or cue > end)
    observed->position = core::FrameIndex{150}; // cue > end (100)
    QVERIFY(!selector.set_processed_realization(realization(0, 100)));
    QCOMPARE(selector.active_target(), std::optional{app::AuditionTarget::PROCESSED});
    QVERIFY(selector.processed_available());
}

void AuditionSourceSelectorTest::seamlessProcessedHandoffPreservesStateAndTargetRaces()
{
    auto service = std::make_unique<FakePlaybackService>();
    auto* observed = service.get();
    app::PlaybackTransportViewModel transport{std::move(service)};
    install_pcm_handler(transport, observed);
    app::AuditionSourceSelector selector{&transport};

    QVERIFY(selector.set_prepared_realization(realization(0, 200)));
    QVERIFY(selector.set_processed_realization(realization(0, 200)));

    // 1. Target race condition: switch to PREPARED while PROCESSED replacement is pending
    QVERIFY(selector.switch_to(app::AuditionTarget::PROCESSED));
    QCOMPARE(selector.active_target(), std::optional{app::AuditionTarget::PROCESSED});

    // User switches away to PREPARED
    QVERIFY(selector.switch_to(app::AuditionTarget::PREPARED));
    QCOMPARE(selector.active_target(), std::optional{app::AuditionTarget::PREPARED});

    // Processed realization completes afterwards -> MUST NOT switch target back to PROCESSED
    QVERIFY(selector.set_processed_realization(realization(0, 200)));
    QCOMPARE(selector.active_target(), std::optional{app::AuditionTarget::PREPARED});

    // 2. PAUSED state handoff: replacement when PAUSED preserves PAUSED state
    QVERIFY(selector.switch_to(app::AuditionTarget::PROCESSED));
    transport.playOrResume();
    observed->position = core::FrameIndex{60};
    transport.pause();
    QCOMPARE(observed->state, core::PlaybackState::PAUSED);

    QVERIFY(selector.set_processed_realization(realization(0, 200)));
    QCOMPARE(selector.active_target(), std::optional{app::AuditionTarget::PROCESSED});
    QCOMPARE(observed->state, core::PlaybackState::PAUSED);
    QCOMPARE(observed->position.value(), std::int64_t{60});

    // 3. Failure atomicity: failed replacement preserves old realization, cue, and state
    observed->position = core::FrameIndex{80};
    // Incompatible candidate (e.g. range [0..50) when cue is 80)
    QVERIFY(!selector.set_processed_realization(realization(0, 50)));
    QCOMPARE(selector.active_target(), std::optional{app::AuditionTarget::PROCESSED});
    QCOMPARE(observed->state, core::PlaybackState::PAUSED);
    QCOMPARE(observed->position.value(), std::int64_t{80});
    QVERIFY(selector.processed_available());
    QCOMPARE(selector.processed_realization_snapshot()->render_window().end().value(), std::int64_t{200});
}

void AuditionSourceSelectorTest::m18InvalidProcessedCueDoesNotConsumeEpoch()
{
    auto service=std::make_unique<FakePlaybackService>();
    auto* observed=service.get();
    app::PlaybackTransportViewModel transport{std::move(service)};
    install_pcm_handler(transport,observed);
    app::AuditionSourceSelector selector{&transport};

    QVERIFY(selector.set_prepared_realization(realization(0,200)));
    QVERIFY(selector.set_processed_realization(realization(0,200)));
    QVERIFY(selector.switch_to(app::AuditionTarget::PROCESSED));
    const auto currentId=observed->audibleRealization.realizationId;
    QVERIFY(currentId);
    std::size_t admissions=0;
    selector.set_private_m18_mutation_admission(
        [&](const char*)->core::Status {
            ++admissions;
            return core::Status::failure(core::Error{
                core::ErrorCode::InvalidState,
                "M18_PRODUCT_WORKER_COMMIT_BUSY"});
        });
    observed->position=core::FrameIndex{150};
    const auto invalid=selector.set_processed_realization(realization(0,100));
    QVERIFY(!invalid);
    QCOMPARE(admissions,std::size_t{0});
    QCOMPARE(observed->audibleRealization.realizationId,currentId);
    QVERIFY(selector.processed_available());
    QCOMPARE(selector.processed_realization_snapshot()->render_window().end().value(),
             std::int64_t{200});
    // A genuine next PROCESSED candidate must still be checked by the
    // same installed M18 owner gate, and denial leaves the old PCM.
    observed->position=core::FrameIndex{50};
    QVERIFY(!selector.set_processed_realization(realization(0,200)));
    QCOMPARE(admissions,std::size_t{1});
    QCOMPARE(observed->audibleRealization.realizationId,currentId);
    selector.set_private_m18_mutation_admission({});
    QVERIFY(selector.set_processed_realization(realization(0,200)));
    QVERIFY(observed->audibleRealization.realizationId);
    QVERIFY(observed->audibleRealization.realizationId->value>currentId->value);
}

void AuditionSourceSelectorTest::processedRealizationIdentityIsMonotonicAndFailureAtomic()
{
    auto service = std::make_unique<FakePlaybackService>();
    auto* observed = service.get();
    app::PlaybackTransportViewModel transport{std::move(service)};
    install_pcm_handler(transport, observed);
    app::AuditionSourceSelector selector{&transport};

    QVERIFY(selector.set_prepared_realization(realization(0, 200)));
    QVERIFY(selector.set_processed_realization(realization(0, 200)));

    QVERIFY(selector.switch_to(app::AuditionTarget::PREPARED));
    QCOMPARE(
        observed->audibleRealization.phase,
        core::AudibleHandoffPhase::UNAVAILABLE);
    QVERIFY(!observed->audibleRealization.realizationId.has_value());

    QVERIFY(selector.switch_to(app::AuditionTarget::PROCESSED));
    const auto firstId = observed->audibleRealization.realizationId;
    QVERIFY(firstId.has_value());
    QCOMPARE(
        observed->audibleRealization.phase,
        core::AudibleHandoffPhase::NEW);

    QVERIFY(selector.set_processed_realization(realization(0, 200)));
    const auto secondId = observed->audibleRealization.realizationId;
    QVERIFY(secondId.has_value());
    QVERIFY(secondId->value > firstId->value);

    // A handoff-layer failure must not publish or consume the candidate ID.
    transport.set_pcm_handoff_handler(
        [](audio::AudioBufferView,
           std::shared_ptr<const void>,
           std::optional<core::RealizationId>) {
            return core::Status::failure(core::Error{
                core::ErrorCode::IoFailure,
                "Injected PCM handoff failure."});
        });
    QVERIFY(!selector.set_processed_realization(realization(0, 200)));
    QCOMPARE(observed->audibleRealization.realizationId, secondId);
    install_pcm_handler(transport, observed);

    // A pre-handoff validation failure is likewise identity-neutral.
    observed->position = core::FrameIndex{150};
    QVERIFY(!selector.set_processed_realization(realization(0, 100)));
    QCOMPARE(observed->audibleRealization.realizationId, secondId);

    observed->position = core::FrameIndex{50};
    QVERIFY(selector.set_processed_realization(realization(0, 200)));
    const auto thirdId = observed->audibleRealization.realizationId;
    QVERIFY(thirdId.has_value());
    QCOMPARE(thirdId->value, secondId->value + 1U);
}

void AuditionSourceSelectorTest::terminalIdentityReservationChecksOwnersPhaseAndSharedSequence()
{
    auto service = std::make_unique<FakePlaybackService>();
    auto* audible = service.get();
    app::PlaybackTransportViewModel transport{std::move(service)};
    install_pcm_handler(transport, audible);
    app::AuditionSourceSelector selector{&transport};

    QVERIFY(!selector.reserve_private_terminal_realization_id({}, {}, {}));
    QVERIFY(selector.set_prepared_realization(realization(0, 200)));
    QVERIFY(selector.set_processed_realization(realization(0, 200)));
    const auto prepared = selector.prepared_realization_snapshot();
    const auto manual = selector.processed_realization_snapshot();
    const auto manualId = selector.processed_realization_id();
    QVERIFY(prepared && manual && manualId);
    QVERIFY(!selector.reserve_private_terminal_realization_id(
        prepared, manual, manualId)); // PROCESSED not selected/audible
    QVERIFY(selector.switch_to(app::AuditionTarget::PROCESSED));
    QVERIFY(!selector.reserve_private_terminal_realization_id(
        manual, manual, manualId)); // wrong PREPARED owner
    QVERIFY(!selector.reserve_private_terminal_realization_id(
        prepared, prepared, manualId)); // wrong MANUAL owner
    QVERIFY(!selector.reserve_private_terminal_realization_id(
        prepared, manual, core::RealizationId{0}));
    QVERIFY(!selector.reserve_private_terminal_realization_id(
        prepared, manual, core::RealizationId{manualId->value + 50U}));
    audible->audibleRealization.phase = core::AudibleHandoffPhase::OLD;
    QVERIFY(!selector.reserve_private_terminal_realization_id(
        prepared, manual, manualId));
    audible->audibleRealization.phase = core::AudibleHandoffPhase::NEW;
    audible->duration = *core::FrameCount::create(199).value();
    QVERIFY(!selector.reserve_private_terminal_realization_id(
        prepared, manual, manualId));
    audible->duration = *core::FrameCount::create(200).value();
    transport.playOrResume();
    QVERIFY(!selector.reserve_private_terminal_realization_id(
        prepared, manual, manualId));
    transport.pause();
    QVERIFY(!selector.reserve_private_terminal_realization_id(
        prepared, manual, manualId));
    transport.stop();
    auto terminal1 = selector.reserve_private_terminal_realization_id(
        prepared, manual, manualId);
    QVERIFY(terminal1);
    QCOMPARE(terminal1.value()->value, manualId->value + 1U);
    QCOMPARE(selector.processed_realization_id(), manualId);
    QCOMPARE(audible->audibleRealization.realizationId, manualId);
    QCOMPARE(selector.active_target(), std::optional{app::AuditionTarget::PROCESSED});
    // A failed or stale future terminal installation must not reuse its ID.
    auto terminal2 = selector.reserve_private_terminal_realization_id(
        prepared, manual, manualId);
    QVERIFY(terminal2);
    QCOMPARE(terminal2.value()->value, terminal1.value()->value + 1U);
    QVERIFY(selector.set_processed_realization(realization(0, 200)));
    const auto nextManualId = selector.processed_realization_id();
    QVERIFY(nextManualId);
    QCOMPARE(nextManualId->value, terminal2.value()->value + 1U);
    QVERIFY(!selector.reserve_private_terminal_realization_id(
        prepared, manual, manualId)); // stale prior MANUAL owner
    const auto freshManual = selector.processed_realization_snapshot();
    QVERIFY(selector.reserve_private_terminal_realization_id(
        prepared, freshManual, nextManualId));
    QVERIFY(selector.switch_to(app::AuditionTarget::PREPARED));
    QVERIFY(!selector.reserve_private_terminal_realization_id(
        prepared, freshManual, nextManualId));
}

void AuditionSourceSelectorTest::terminalActivationIntentCapturesExactPlayingAndPausedSource()
{
    auto service=std::make_unique<FakePlaybackService>();
    auto* audio=service.get();
    app::PlaybackTransportViewModel transport{std::move(service)};
    install_pcm_handler(transport,audio);
    app::AuditionSourceSelector selector{&transport};
    QVERIFY(!selector.capture_terminal_activation_intent());
    QVERIFY(selector.set_prepared_realization(realization(0,200)));
    QVERIFY(selector.set_processed_realization(realization(0,200)));
    QVERIFY(!selector.capture_terminal_activation_intent()); // Not selected.
    const auto owner=selector.processed_realization_snapshot();
    const auto id=selector.processed_realization_id();
    QVERIFY(id);
    const auto loop=core::FrameRange::create(core::FrameIndex{20},
        core::FrameIndex{90});
    QVERIFY(loop);
    selector.set_source_loop_provider([&] {
        return std::optional{*loop.value()};
    });
    QVERIFY(selector.switch_to(app::AuditionTarget::PROCESSED));
    auto intent=selector.capture_terminal_activation_intent();
    QVERIFY(intent);
    QVERIFY(intent.value()->manualOwner==owner);
    QCOMPARE(intent.value()->manualId,*id);
    QCOMPARE(intent.value()->previousPlaybackState,core::PlaybackState::STOPPED);
    QCOMPARE(intent.value()->sourceLoop,std::optional{*loop.value()});
    QVERIFY(transport.seek_source_frame(core::FrameIndex{37}));
    transport.playOrResume();
    intent=selector.capture_terminal_activation_intent();
    QVERIFY(intent);
    QCOMPARE(intent.value()->sourceCue,core::FrameIndex{37});
    QCOMPARE(intent.value()->previousPlaybackState,core::PlaybackState::PLAYING);
    transport.pause();
    intent=selector.capture_terminal_activation_intent();
    QVERIFY(intent);
    QCOMPARE(intent.value()->previousPlaybackState,core::PlaybackState::PAUSED);
    audio->audibleRealization.realizationId=core::RealizationId{id->value+22};
    QVERIFY(!selector.capture_terminal_activation_intent());
    audio->audibleRealization.realizationId=id;
    audio->audibleRealization.phase=core::AudibleHandoffPhase::TRANSITION;
    QVERIFY(!selector.capture_terminal_activation_intent());
    audio->audibleRealization.phase=core::AudibleHandoffPhase::NEW;
    audio->duration=*core::FrameCount::create(199).value();
    QVERIFY(!selector.capture_terminal_activation_intent());
    audio->duration=*core::FrameCount::create(200).value();
    QVERIFY(selector.capture_terminal_activation_intent());
}

void AuditionSourceSelectorTest::privateTerminalReturnRestoresExactManualSourceCueAndLoop()
{
    auto service=std::make_unique<FakePlaybackService>();
    auto* audio=service.get();
    app::PlaybackTransportViewModel transport{std::move(service)};
    install_pcm_handler(transport,audio);
    app::AuditionSourceSelector selector{&transport};
    QVERIFY(selector.set_prepared_realization(realization(0,200)));
    QVERIFY(selector.set_processed_realization(realization(0,200)));
    const auto manual=selector.processed_realization_snapshot();
    const auto id=selector.processed_realization_id();
    QVERIFY(manual && id);
    auto loop=core::FrameRange::create(
        core::FrameIndex{20},core::FrameIndex{60});
    QVERIFY(loop);
    selector.set_source_loop_provider([&] {
        return std::optional{*loop.value()};
    });
    QVERIFY(selector.switch_to(app::AuditionTarget::PROCESSED));
    QCOMPARE(audio->state,core::PlaybackState::STOPPED);
    QCOMPARE(audio->loop,std::optional{*loop.value()});
    QCOMPARE(audio->audibleRealization.realizationId,id);
    QVERIFY(!selector.restore_manual_processed_after_terminal(
        manual,*id,core::FrameIndex{37})); // Never replace a live MANUAL.

    // A terminal device can leave NO_SOURCE only after its own separately
    // authorized retirement. Simulate that exact state without inventing
    // an OUTPUT_RATE owner or claiming the limiter was actually heard.
    QVERIFY(transport.stop_and_clear());
    QVERIFY(!selector.restore_manual_processed_after_terminal(
        manual,core::RealizationId{id->value+1},core::FrameIndex{37}));
    QVERIFY(!selector.restore_manual_processed_after_terminal(
        manual,*id,core::FrameIndex{201}));
    QVERIFY(!selector.restore_manual_processed_after_terminal(
        {},*id,core::FrameIndex{37}));
    QVERIFY(selector.restore_manual_processed_after_terminal(
        manual,*id,core::FrameIndex{37}));
    QCOMPARE(selector.active_target(),std::optional{app::AuditionTarget::PROCESSED});
    QVERIFY(selector.processed_realization_snapshot()==manual);
    QCOMPARE(selector.processed_realization_id(),id);
    QCOMPARE(audio->audibleRealization.realizationId,id);
    QCOMPARE(audio->position,core::FrameIndex{37});
    QVERIFY(audio->duration.has_value());
    QCOMPARE(audio->duration->value(),std::int64_t{200});
    QCOMPARE(audio->loop,std::optional{*loop.value()});
    QCOMPARE(audio->state,core::PlaybackState::STOPPED);
    QVERIFY(!selector.restore_manual_processed_after_terminal(
        manual,*id,core::FrameIndex{38})); // no double-install
    // Canonical EOF cue returns to beginning, never one sample beyond.
    QVERIFY(transport.stop_and_clear());
    QVERIFY(selector.restore_manual_processed_after_terminal(
        manual,*id,core::FrameIndex{200}));
    QCOMPARE(audio->position,core::FrameIndex{0});
    QCOMPARE(selector.processed_realization_id(),id);
}

void AuditionSourceSelectorTest::processedTelemetryBindsAcceptedRealizationIdentity()
{
    auto service = std::make_unique<FakePlaybackService>();
    auto* observed = service.get();
    app::PlaybackTransportViewModel transport{std::move(service)};
    install_pcm_handler(transport, observed);
    app::AuditionSourceSelector selector{&transport};

    // The published Processed identity is absent until publication.
    QVERIFY(!selector.processed_realization_id().has_value());
    QVERIFY(selector.set_prepared_realization(realization(0, 200)));
    QVERIFY(!selector.processed_realization_id().has_value());
    QVERIFY(selector.set_processed_realization(
        compressor_realization(0, 200)));

    auto first = selector.processed_realization_snapshot();
    QVERIFY(first);
    QVERIFY(first->compressor_telemetry_sidecar().has_value());
    const auto firstId =
        first->compressor_telemetry_sidecar()->realization_id;
    QVERIFY(firstId.has_value());
    QCOMPARE(selector.processed_realization_id(), firstId);
    for (const auto& lane :
         first->compressor_telemetry_sidecar()->channel_lanes) {
        for (const auto& bucket : lane.buckets) {
            QCOMPARE(bucket.realization_id, firstId);
        }
    }

    QVERIFY(selector.switch_to(app::AuditionTarget::PROCESSED));
    QCOMPARE(observed->audibleRealization.realizationId, firstId);

    QVERIFY(selector.set_processed_realization(
        compressor_realization(0, 200)));
    auto second = selector.processed_realization_snapshot();
    QVERIFY(second);
    QVERIFY(second->compressor_telemetry_sidecar().has_value());
    const auto secondId =
        second->compressor_telemetry_sidecar()->realization_id;
    QVERIFY(secondId.has_value());
    QCOMPARE(selector.processed_realization_id(), secondId);
    QVERIFY(secondId->value > firstId->value);
    QCOMPARE(observed->audibleRealization.realizationId, secondId);
    for (const auto& lane :
         second->compressor_telemetry_sidecar()->channel_lanes) {
        for (const auto& bucket : lane.buckets) {
            QCOMPARE(bucket.realization_id, secondId);
        }
    }
}

void AuditionSourceSelectorTest::loopRegionIntentPreservedAcrossAuditionRebinds()
{
    auto service = std::make_unique<FakePlaybackService>();
    auto* observed = service.get();
    app::PlaybackTransportViewModel transport{std::move(service)};
    install_pcm_handler(transport, observed);

    app::AuditionSourceSelector selector{&transport};
    app::AuditionRegionViewModel regionModel{&transport};

    const auto frameCount = *core::FrameCount::create(200).value();
    const auto sampleRate = *core::SampleRate::create(48000).value();
    regionModel.source_committed(frameCount, sampleRate);
    regionModel.set_waveform_ready(true);

    selector.set_source_loop_provider([&regionModel] {
        return regionModel.loop_enabled() ? regionModel.region() : std::nullopt;
    });

    QVERIFY(selector.set_prepared_realization(realization(0, 200)));
    QVERIFY(selector.set_processed_realization(realization(0, 200)));

    // 1. PREPARED active, set region [10, 50], enable Loop Region
    QVERIFY(selector.switch_to(app::AuditionTarget::PREPARED));
    const auto testRange = *core::FrameRange::create(core::FrameIndex{10}, core::FrameIndex{50}).value();
    QVERIFY(regionModel.set_region(testRange));
    QVERIFY(regionModel.set_loop_enabled(true));
    QVERIFY(regionModel.loop_enabled());
    QVERIFY(observed->loop.has_value());
    QCOMPARE(observed->loop->begin().value(), std::int64_t{10});
    QCOMPARE(observed->loop->end().value(), std::int64_t{50});

    // Start playback
    transport.playOrResume();
    observed->position = core::FrameIndex{25};
    QCOMPARE(observed->state, core::PlaybackState::PLAYING);

    // 2. Switch PREPARED -> PROCESSED while PLAYING with armed loop
    QVERIFY(selector.switch_to(app::AuditionTarget::PROCESSED));
    QCOMPARE(selector.active_target(), std::optional{app::AuditionTarget::PROCESSED});
    QVERIFY(regionModel.loop_enabled());
    QVERIFY(observed->loop.has_value());
    QCOMPARE(observed->loop->begin().value(), std::int64_t{10});
    QCOMPARE(observed->loop->end().value(), std::int64_t{50});
    QCOMPARE(observed->position.value(), std::int64_t{25});
    QCOMPARE(observed->state, core::PlaybackState::PLAYING);

    // 3. Switch PROCESSED -> PREPARED while PLAYING with armed loop
    observed->position = core::FrameIndex{35};
    QVERIFY(selector.switch_to(app::AuditionTarget::PREPARED));
    QCOMPARE(selector.active_target(), std::optional{app::AuditionTarget::PREPARED});
    QVERIFY(regionModel.loop_enabled());
    QVERIFY(observed->loop.has_value());
    QCOMPARE(observed->loop->begin().value(), std::int64_t{10});
    QCOMPARE(observed->loop->end().value(), std::int64_t{50});
    QCOMPARE(observed->position.value(), std::int64_t{35});
    QCOMPARE(observed->state, core::PlaybackState::PLAYING);

    // 4. Active PROCESSED replacement (e.g. EQ parameter edit / A-B toggle)
    QVERIFY(selector.switch_to(app::AuditionTarget::PROCESSED));
    observed->position = core::FrameIndex{40};

    // Replace Processed realization multiple times
    for (int rep = 1; rep <= 3; ++rep) {
        QVERIFY(selector.set_processed_realization(realization(0, 200)));
        QCOMPARE(selector.active_target(), std::optional{app::AuditionTarget::PROCESSED});
        QVERIFY(regionModel.loop_enabled());
        QVERIFY(observed->loop.has_value());
        QCOMPARE(observed->loop->begin().value(), std::int64_t{10});
        QCOMPARE(observed->loop->end().value(), std::int64_t{50});
        QCOMPARE(observed->position.value(), std::int64_t{40});
        QCOMPARE(observed->state, core::PlaybackState::PLAYING);
    }

    // 5. Explicit user disable Loop Region disarms intent and backend loop
    QVERIFY(regionModel.set_loop_enabled(false));
    QVERIFY(!regionModel.loop_enabled());
    QVERIFY(!observed->loop.has_value());

    // Switch targets after user disable -> loop remains disarmed
    QVERIFY(selector.switch_to(app::AuditionTarget::PREPARED));
    QVERIFY(!regionModel.loop_enabled());
    QVERIFY(!observed->loop.has_value());

    // 6. User re-enables loop and clears region
    QVERIFY(regionModel.set_loop_enabled(true));
    QVERIFY(regionModel.loop_enabled());
    QVERIFY(observed->loop.has_value());

    QVERIFY(regionModel.clear_region());
    QVERIFY(!regionModel.has_region());
    QVERIFY(!regionModel.loop_enabled());
    QVERIFY(!observed->loop.has_value());
}

}  // namespace rgsml::tests

QTEST_APPLESS_MAIN(rgsml::tests::AuditionSourceSelectorTest)

#include "test_audition_source_selector.moc"
