#include <rgsml/dsp/multiband_eq_defaults.hpp>
#include "project_session_view_model.hpp"
#include "internal/rp_ordinary_project_commit.hpp"
#include "internal/rp_dc_review_candidate.hpp"
#include "internal/rp_dc_review_coordinator.hpp"
#include "internal/rp_dc_audition_entry.hpp"
#include "internal/rp_dc_project_carrier.hpp"
#include "internal/rp_dc_reopen_archive_request.hpp"
#include "internal/rp_dc_reopen_source_dispatch.hpp"
#include "internal/rp_dc_project_reopen_session.hpp"
#include "automatch_view_model.hpp"
#include "internal/l3_m12_product_preview_worker_ticket.hpp"
#include "internal/l3_manual_match_transfer_project.hpp"
#include "internal/l3_linked_editor_snapshot.hpp"
#include "internal/l3_linked_editor_parameter_projection.hpp"
#include "internal/l3_linked_dsp_module_adapter.hpp"
#include <rgsml/render/linked_activity_playback_projection.hpp>
#include "internal/l3_m12_product_reopen_preflight.hpp"
#include "internal/l3_m13_provisional_verification_assessment.hpp"
#include "internal/l3_m13_provisional_report_codec.hpp"
#include "internal/l3_m13_fresh_original_native_import.hpp"
#include "internal/l3_m13_current_search_worker.hpp"
#include "internal/l3_native_qt_search_handoff.hpp"
#include "internal/l3_native_qt_product_action.hpp"
#include "l3_canonical_music_report.hpp"
#include "l3_known_solution_generator.hpp"
#include "l3_known_solution_headroom.hpp"
#include "l3_known_solution_stereo_energy.hpp"
#include "l3_known_solution_dynamics.hpp"
#include "l3_global_spectral_eq_fit.hpp"
#include "l3_global_spectral_eq_repair.hpp"
#include "l3_global_spectral_d10_proxy.hpp"
#include "internal/l3_canonical_m19_predictive_gain.hpp"
#include "l3_work_dynamics_witness.hpp"
#include "internal/l3_project_p2_draft_preference.hpp"
#include "internal/l3_ordinary_expanded_project_draft.hpp"
#include "internal/l3_canonical_ordinary_additions.hpp"
#include "internal/l3_canonical_clean_session_checkpoint.hpp"
#include "internal/l3_canonical_clean_apply_request.hpp"
#include "internal/l3_canonical_clean_product_review.hpp"
#include "internal/l3_canonical_clean_product_action.hpp"
#include "internal/l3_canonical_product_ui_projection.hpp"
#include "internal/l3_canonical_product_ui_admission.hpp"
#include "internal/l3_project_amount_preference.hpp"
#include "internal/l3_canonical_actual_verification_job.hpp"
#include "internal/l3_canonical_pcm_comparison.hpp"
#include "internal/offline_process_memory.hpp"
#include "internal/l3_native_quality_names.hpp"
#include "internal/l3_native_binding_residual_audit.hpp"
#include "internal/l3_m08_native_gold_proximity.hpp"
#include "internal/l3_native_candidate_safety_audit.hpp"
#include "internal/l3_native_automatch_worker.hpp"
#include "internal/l3_native_residual_reconcile.hpp"
#include "internal/l3_native_residual_priority.hpp"
#include "internal/l3_native_component_frequency.hpp"
#include "internal/m18_product_project_save_binding.hpp"
#include "internal/m18_product_controller_binding.hpp"
#include "internal/m18_product_upstream_binding.hpp"
#include "internal/m18_product_complete_binding.hpp"
#include "internal/m22_verified_master_preview_parity.hpp"
#include "internal/m22_product_preview_admission.hpp"
#include "internal/m22_product_chain_epoch_capture_candidate.hpp"
#include "internal/m22_product_verified_dispatch.hpp"
#include "m18_terminal_sample_codec.hpp"
#include "internal/m21_product_owner_analysis.hpp"
#include "internal/m21_product_publication_inbox.hpp"
#include "internal/m21_product_qt_readiness_bridge.hpp"
#include "internal/m21_product_analysis_handoff.hpp"
#include "internal/m21_private_product_analysis_coordinator.hpp"
#include "m21_product_status_view_model.hpp"
#include "internal/m21_product_spectrum_evidence.hpp"
#include "internal/m18_private_product_export_action.hpp"
#include "internal/m23_alpha_diagnostic_report.hpp"
#include "m18_product_export_view_model.hpp"
#include "terminal_audio_session_gate.hpp"
#include "terminal_private_publication_coordinator.hpp"
#include "terminal_private_render_controller.hpp"
#include "terminal_private_product_session.hpp"
#include "terminal_candidate_gate.hpp"
#include "source_selection_view_model.hpp"
#include "gold_selection_view_model.hpp"
#include "audition_source_selector.hpp"
#include "audition_region_view_model.hpp"
#include "dsp_chain_adapter_model.hpp"
#include "stereo_ms_view_model.hpp"
#include "eq_view_model.hpp"
#include "gain_view_model.hpp"
#include "mastering_chain_state.hpp"
#include "mastering_preview_controller.hpp"
#include "playback_transport_view_model.hpp"
#include <rgsml/core/uuid.hpp>
#include <rgsml/core/sha256.hpp>
#include "internal/l3_m10_exact_native_graph_content.hpp"
#include <rgsml/dsp/module_parameter_codec.hpp>
#include <rgsml/dsp/transient_shaper_parameters.hpp>
#include <rgsml/dsp/dynamic_eq_parameters.hpp>
#include <rgsml/dsp/module_registry.hpp>
#include <rgsml/audio/audio_buffer.hpp>
#include <rgsml/audio/wav_reader.hpp>
#include <rgsml/render/render_request.hpp>
#include <rgsml/render/render_preview.hpp>
#include <rgsml/project/project_repository.hpp>
#include <rgsml/platform/windows/windows_resource_reader.hpp>
#include <rgsml/platform/windows/windows_resource_writer.hpp>

#include "../../unit/audio/wav_test_support.hpp"
#include "../../unit/platform/fake_playback_service.hpp"

#include <QRegularExpression>
#include <QStringList>
#include <QFile>
#include <QCryptographicHash>
#include <QFileInfo>
#include <QDir>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>
#include "master_output_rate_state.hpp"
#include <rgsml/project/master_output_rate_preference.hpp>
#include <QUrl>

#include <array>
#include <span>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <limits>
#include <string>
#include <stdexcept>
#include <thread>
#include <future>
#include <optional>
#include <filesystem>
#include <vector>
#include <utility>
#include <type_traits>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>

// Preflight carriers can be constructed, but an M12 Product receipt
// cannot be forged with a default constructor or aggregate initialization.
// Only actual Qt Product publication/readback owns its private constructor.
static_assert(!std::is_default_constructible_v<
    rgsml::app::l3_automatch::m12_frozen::
        M12ProductMaterializationReceipt>);
static_assert(!std::is_aggregate_v<
    rgsml::app::l3_automatch::m12_frozen::
        M12ProductMaterializationReceipt>);
static_assert(!std::is_default_constructible_v<
    rgsml::app::l3_automatch::m13_frozen::
        M13ImmutableProductFreshProbeRequest>);
static_assert(!std::is_aggregate_v<
    rgsml::app::l3_automatch::m13_frozen::
        M13ImmutableProductFreshProbeRequest>);

static_assert(std::is_same_v<
    decltype(&rgsml::app::internal::M18ProductCompleteBinding::bind),
    rgsml::core::Status (*)(
        rgsml::app::internal::M18ProductCompleteBinding::Controllers,
        const rgsml::app::internal::M18ProductCompleteBinding::Fanout&)>);

namespace rgsml::tests {
namespace {

[[nodiscard]] QString wav(QTemporaryDir& dir, const QString& name, int seed,
    std::uint32_t sampleRate = 48'000U,
    std::size_t frameCount = 256U)
{
    std::vector<std::int64_t> samples(frameCount);
    for (std::size_t i = 0; i < samples.size(); ++i)
        samples[i] = (static_cast<std::int64_t>(i) + seed) % 100;
    const auto data = wav_support::make_wav(1U, 16U, 1U, sampleRate,
        wav_support::pcm_payload(samples, 16U));
    const auto path = dir.filePath(name);
    QFile file{path};
    if (!file.open(QIODevice::WriteOnly | QIODevice::NewOnly) ||
        file.write(reinterpret_cast<const char*>(data.data()),
            static_cast<qint64>(data.size())) != static_cast<qint64>(data.size())) return {};
    file.close();
    return path;
}

// Genuine two-channel PCM16 SOURCE for the M22 real Product four-DSP
// Full/Preview/Final SRC/M17/M18 integration regression. A physical WAV is
// intentionally decoded via the same WindowsResourceReader as the Product;
// test vectors are not promoted as independent production realizations.
[[nodiscard]] QString stereo_wav_for_m22(
    QTemporaryDir& dir,const QString& name,std::uint32_t sampleRate,
    std::size_t frameCount)
{
    std::vector<std::int64_t> interleaved(frameCount*2U);
    for(std::size_t i=0;i<frameCount;++i) {
        const auto t=static_cast<double>(i);
        const auto pulse=(i%503U)==0U?10000.0:0.0;
        const auto left=10000.0*std::sin(t*0.031)
                       +3500.0*std::cos(t*0.009)+pulse;
        const auto right=9000.0*std::sin(t*0.044)
                       -3200.0*std::cos(t*0.012)-pulse*0.5;
        interleaved[2U*i]=static_cast<std::int64_t>(std::llround(left));
        interleaved[2U*i+1U]=static_cast<std::int64_t>(std::llround(right));
    }
    const auto bytes=wav_support::make_wav(
        1U,16U,2U,sampleRate,wav_support::pcm_payload(interleaved,16U));
    const auto path=dir.filePath(name);
    QFile file{path};
    if(!file.open(QIODevice::WriteOnly|QIODevice::NewOnly)
       ||file.write(reinterpret_cast<const char*>(bytes.data()),
                     static_cast<qint64>(bytes.size()))
            !=static_cast<qint64>(bytes.size()))return {};
    file.close();
    return path;
}

[[nodiscard]] core::Result<project::ProjectSnapshot> load_project(const QString& path)
{
    const auto utf8 = path.toUtf8().toStdString();
    const auto name = QFileInfo{path}.fileName().toUtf8().toStdString();
    auto reference = platform::windows::WindowsResourceReader::make_read_reference(utf8, name);
    if (!reference) return core::Result<project::ProjectSnapshot>::failure(*reference.error());
    auto reader = platform::windows::WindowsResourceReader::open_read_only(*reference.value());
    if (!reader) return core::Result<project::ProjectSnapshot>::failure(*reader.error());
    return project::ProjectRepository::open(std::move(*reader.value()));
}

[[nodiscard]] core::Status write_project(const QString& path,
                                         const project::ProjectSnapshot& snapshot)
{
    const auto utf8 = path.toUtf8().toStdString();
    const auto name = QFileInfo{path}.fileName().toUtf8().toStdString();
    auto reference = platform::windows::WindowsResourceWriter::make_write_reference(utf8, name);
    if (!reference) return core::Status::failure(*reference.error());
    auto writer = platform::windows::WindowsResourceWriter::open_create_new(*reference.value());
    if (!writer) return core::Status::failure(*writer.error());
    return project::ProjectRepository::save_create_new(snapshot,
        std::move(*writer.value()), [utf8, name]() {
            auto ref = platform::windows::WindowsResourceReader::make_read_reference(utf8, name);
            if (!ref) return core::Result<std::unique_ptr<core::IResourceReader>>::failure(*ref.error());
            auto reader = platform::windows::WindowsResourceReader::open_read_only(*ref.value());
            if (!reader) return core::Result<std::unique_ptr<core::IResourceReader>>::failure(*reader.error());
            return core::Result<std::unique_ptr<core::IResourceReader>>::success(
                std::move(*reader.value()));
        });
}

struct Session final {
    FakePlaybackService* observed;
    app::PlaybackTransportViewModel transport;
    app::SourceSelectionViewModel source;
    app::AuditionSourceSelector selector;
    app::GoldSelectionViewModel gold;
    app::AuditionRegionViewModel region;
    app::AuditionRegionViewModel referenceRegion;
    core::Uuid chainId;
    dsp::ModuleInstanceId gainId;
    dsp::ModuleInstanceId eqId;
    dsp::ModuleInstanceId compId;
    std::unique_ptr<app::MasteringChainState> masteringChainState;
    std::unique_ptr<app::MasteringPreviewController> previewController;
    std::unique_ptr<app::GainViewModel> gainViewModel;
    std::unique_ptr<app::EqViewModel> eqViewModel;
    std::unique_ptr<app::CompressorViewModel> compViewModel;
    std::unique_ptr<app::StereoMsViewModel> stereoViewModel;
    std::unique_ptr<app::DspChainAdapterModel> adapterModel;
    app::ProjectSessionViewModel project;

    explicit Session(app::ProjectSessionViewModel::UuidFactory uuidFactory = {}, bool nativeManualEditors = false,
                     bool optionalMbeq = false)
        : observed(new FakePlaybackService()),
          transport(std::unique_ptr<core::IAudioPlaybackService>(observed)),
          source(), selector(&transport), gold(&selector), region(&transport),
          referenceRegion(&transport,nullptr,true),
          chainId(*core::Uuid::parse("10000000-0000-4000-8000-000000000001").value()),
          gainId(*dsp::ModuleInstanceId::from_uuid(*core::Uuid::parse("10000000-0000-4000-8000-000000000010").value()).value()),
          eqId(*dsp::ModuleInstanceId::from_uuid(*core::Uuid::parse("10000000-0000-4000-8000-000000000020").value()).value()),
          compId(*dsp::ModuleInstanceId::from_uuid(*core::Uuid::parse("10000000-0000-4000-8000-000000000030").value()).value()),
          masteringChainState([this,optionalMbeq] {
              auto registry = dsp::ModuleRegistry::create_dsp_package_v1();
              if(optionalMbeq)
                  registry=dsp::ModuleRegistry::with_multiband_eq(std::move(*registry.value()));
              auto state = app::MasteringChainState::create_default(*registry.value(), chainId, gainId, eqId, compId);
              return std::make_unique<app::MasteringChainState>(std::move(*state.value()));
          }()),
          previewController(std::make_unique<app::MasteringPreviewController>(masteringChainState.get())),
          gainViewModel(std::make_unique<app::GainViewModel>(masteringChainState.get(), previewController.get())),
          eqViewModel(std::make_unique<app::EqViewModel>(masteringChainState.get(), previewController.get())),
          compViewModel(std::make_unique<app::CompressorViewModel>(masteringChainState.get(), previewController.get())),
          stereoViewModel(nativeManualEditors?std::make_unique<app::StereoMsViewModel>(masteringChainState.get(),previewController.get()):nullptr),
          adapterModel(std::make_unique<app::DspChainAdapterModel>(
              gainViewModel.get(), eqViewModel.get(), compViewModel.get(), masteringChainState.get(),
              QStringLiteral("Mastering"), nullptr, stereoViewModel.get(), false, nullptr, nullptr, nullptr,
              nativeManualEditors?previewController.get():nullptr)),
          project(&source, &gold, &region, &transport, masteringChainState.get(),
                  gainViewModel.get(), eqViewModel.get(), adapterModel.get(), previewController.get(),
                  std::move(uuidFactory))
    {
        project.set_reference_region_view_model(&referenceRegion);
        if(nativeManualEditors)
            adapterModel->bindLinkedEditorActivity(&selector,&transport);
        selector.set_source_loop_provider([this] {
            return region.loop_enabled()?region.region():std::nullopt;
        });
        selector.set_reference_loop_provider([this] {
            return referenceRegion.loop_enabled()
                ?referenceRegion.region():std::nullopt;
        });
        QObject::connect(&gold,&app::GoldSelectionViewModel::changed,
            &referenceRegion,[this,lastRevision=std::uint64_t{0}]() mutable {
                const auto revision=gold.selection_revision();
                if(revision==lastRevision)return;
                lastRevision=revision;
                const auto* resource=gold.gold_resource();
                if(resource) {
                    const auto& info=resource->wav_info();
                    referenceRegion.source_committed(
                        info.frame_count(),info.audio_format().sample_rate());
                } else referenceRegion.clear_independent_reference();
            });
        transport.set_pcm_prepare_handler(
            [this](
                audio::AudioBufferView view,
                std::shared_ptr<const void>,
                std::optional<core::RealizationId>) {
            observed->state = core::PlaybackState::STOPPED;
            observed->position = view.absolute_start_frame();
            observed->duration = *core::FrameCount::create(
                view.absolute_end_frame().value()).value();
            return core::Status::success();
        });
        source.set_source_committed_handler([this](const core::ResourceReference& ref) {
            auto count = core::FrameCount::create(source.frame_count());
            auto rate = core::SampleRate::create(source.sample_rate_hz());
            if (count && rate) region.source_committed(*count.value(), *rate.value());
            const auto prepared = selector.source_committed(ref);
            if (prepared) {
                (void)selector.switch_to(app::AuditionTarget::PREPARED);
                if (!project.is_committing_project_open()) {
                    adapterModel->resetForNewSource();
                }
            }
            gold.sourceChanged();
        });
    }
};

// M18-only checked integration route for the native ProjectSession
// fixture. All legacy M17 tests above continue using Session's original
// void callback when no physical Product batch has been installed.
void install_m18_checked_source_dispatch(
    Session& session,app::MasterOutputRateState& outputRate)
{
    session.source.set_private_m18_checked_source_committed_handler(
        [&session,&outputRate](
            const core::ResourceReference& source)->core::Status {
            const auto frames=core::FrameCount::create(
                session.source.frame_count());
            const auto sampleRate=core::SampleRate::create(
                session.source.sample_rate_hz());
            if(!frames||!sampleRate)
                return core::Status::failure(core::Error{
                    core::ErrorCode::InvalidState,
                    "M18_CHECKED_SOURCE_FORMAT_NOT_VALID"});
            if(!outputRate.try_source_committed_for_m18(
                   session.source.sample_rate_hz()))
                return core::Status::failure(core::Error{
                    core::ErrorCode::InvalidState,
                    "M18_CHECKED_SOURCE_RATE_REFUSED"});
            session.region.source_committed(
                *frames.value(),*sampleRate.value());
            const auto prepared=session.selector.source_committed(source);
            if(!prepared)return prepared;
            const auto switchStatus=session.selector.switch_to(
                app::AuditionTarget::PREPARED);
            if(!switchStatus)return switchStatus;
            if(!session.project.is_committing_project_open())
                session.adapterModel->resetForNewSource();
            if(session.stereoViewModel)
                session.stereoViewModel->setSignalFormat(
                    static_cast<double>(session.source.sample_rate_hz()),session.source.channel_count());
            session.gold.sourceChanged();
            return core::Status::success();
        });
}

}  // namespace

class ProjectSessionTest final : public QObject {
    Q_OBJECT
private slots:
    void sharedOfflinePreferencePreservesLegacyAndOneLiveRequest();
    void source_save_open_existing_fail();
    void rpRuntimePreparedCannotSaveAsUnrepairedSource();
    void rpDcPrototypeArchiveRoundtrip();
    void rpProjectReplacementRequiresOrdinaryParkedOwner();
    void rpRestorePhysicalEpochAdmitsOnePreparedChild();
    void rpOrdinaryProjectCommitRetiresPreviewWithOneEpoch();
    void rpPairedTransportReusesSourceControlsWithoutCanonicalRegionMutation();
    void m12LinkedTicketCannotSaveManualOnlyAndOrdinaryOpenRevokes();
    void m13FreshProtectedPopulationUsesActualNotPredictedCandidate();
    void m12RealProductAtomicMaterializationUndoRedoAndSaveAs_data();
    void m12RealProductAtomicMaterializationUndoRedoAndSaveAs();
    void m18FreshStartupBindsBeforeFirstSourceSelection();
    void nativeMeasuredWinnerUsesRealQtM12AndM13_data();
    void nativeMeasuredWinnerUsesRealQtM12AndM13();
    void m18CanonicalWavPreferenceSurvivesSaveAsAndProjectOpen();
    void autoMatchAmountsSurviveSaveAsAndProjectOpen();
    void autoMatchMeasuredReportingPreservesAvailableDomains();
    void autoMatchProductRouteNeverCreatesNewLegacyOnOrdinaryDefault();
    void m18GoldReplacementAndClearDeniedBeforeSelectorMutation();
    void m18SingleUpstreamBundleRejectsBusyWorkerAndDuplicateBinding();
    void m18CompleteRealProductBinderRequiresVerifiedM17BeforeUserConsent();
    void m18RealProductVerifiedMasterToPcm24AndFloat32WavAck();
    void m18VerifiedEpochSurvivesOnlyAlreadyVerifiedManualReturn();
    void m22LiveProductCrossRateQ0M17PreviewFullExportAndRevocation();
    void m18RegionGateCannotSelfUninstallOrCrossThread();
    void m18ProjectMutationDeniedBeforeOpenOrSavePublication();
    void m18ProjectOpenBatchMustNotLeaveSaveAsUnguarded();
    void m18ProductSharedEpochSaveAsHoldsActualFilePublicationLease();
    void m18ActualProjectOpenAndSaveUseOneSharedProductEpoch();
    void m18AuditionGateSetterCannotSelfUninstallOrCrossThread();
    void m18ActualSourcePickerAndAuditionUseOnePhysicalProductBatch();
    void m18ActualProjectOpenCheckedSourceFailureCannotPublishReady();
    void m18SaveBatchMissingOrThrowingFailsClosed();
    void m18SaveOnlyPolicyCannotOpenProjectWithoutEpoch();
    void m18NestedProjectCommandsRefusedDuringSaveBatch();
    void m18NestedProjectCommandsRefusedDuringOpenBatch();
    void m18ProjectOpenBatchKeepsWorkerLockAcrossNestedSourceCommit();
    void master_rate_save_open_and_invalid_atomic();
    void gold_region_roundtrip();
    void reference_region_and_independent_loop_project_roundtrip();
    void missing_source_preflight_preserves_live_session();
    void clear_region_and_replace_source_save_as();
    void invalid_gold_and_hardlink_preflight_preserve_session();
    void region_bounds_and_degraded_opaque_preservation();
    void externally_opened_invalid_processing_rejected_atomically();
    void mastering_chain_normal_save();
    void mastering_chain_repeated_save();
    void mastering_chain_source_replacement_regression();
    void supported_b4_open_and_viewmodel_refresh();
    void open_save_as_identity_revision_preservation();
    void atomic_rejection();
    void legacy_pre_b4_materialization_and_save_as();
    void legacy_two_module_gain_eq_migration();
    void future_opaque_preservation_and_non_degraded_b4();
    void source_reset_vs_project_open();
    void stereo_ms_four_module_project_roundtrip_and_atomic_rejection();
    void product_default_stereo_ms_project_save_open_save_identity();
    void expanded_ordinary_editors_save_open_and_atomic_rejection();
    void ordinary_extra_removal_owner_undo_redo_and_reopen();
    void all_expanded_ordinary_editor_families_archive_roundtrip();
    void product_manual_match_dsps_project_roundtrip();
    void product_manual_match_transfer_transaction_data();
    void product_manual_match_transfer_transaction();
    void p2_fifth_module_project_roundtrip_and_atomic_rejection();
    void product_p2_slot_session_and_project_roundtrip_data();
    void product_p2_slot_session_and_project_roundtrip();
};


void ProjectSessionTest::
m18CanonicalWavPreferenceSurvivesSaveAsAndProjectOpen()
{
    using project::M18MasterWavPreferenceCodec;
    using project::M18MasterWavEncoding;
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const auto sourcePath=wav(dir,QStringLiteral("m18-preference-source.wav"),41);
    QVERIFY(!sourcePath.isEmpty());
    const auto firstPath=dir.filePath(QStringLiteral("m18-f32.rgsml"));
    const auto secondPath=dir.filePath(QStringLiteral("m18-pcm24.rgsml"));
    Session original;
    original.source.selectSource(QUrl::fromLocalFile(sourcePath));
    QVERIFY(original.source.has_source());
    QCOMPARE(original.project.m18_wav_encoding_index(),0);
    QVERIFY(original.project.chooseM18WavEncoding(1));
    QCOMPARE(original.project.m18_wav_encoding_index(),1);
    original.project.saveProjectAs(QUrl::fromLocalFile(firstPath));
    QVERIFY2(QFileInfo::exists(firstPath),
             original.project.error_message().toUtf8().constData());
    auto saved=load_project(firstPath);
    QVERIFY(saved);
    auto format=M18MasterWavPreferenceCodec::read(
        saved.value()->document().output);
    QVERIFY(format);
    QVERIFY(format.value()->has_value());
    QCOMPARE(format.value()->value().encoding,
             M18MasterWavEncoding::IEEE_FLOAT32);
    QVERIFY(!format.value()->value().pcm24_dither_seed);
    QVERIFY(project::MasterOutputRatePreference::only_known_fields(
        saved.value()->document().output));

    Session reopened;
    reopened.project.openProject(QUrl::fromLocalFile(firstPath));
    QVERIFY2(reopened.source.has_source(),
             reopened.project.error_message().toUtf8().constData());
    QVERIFY(!reopened.project.degraded());
    QCOMPARE(reopened.project.m18_wav_encoding_index(),1);
    // New confirmed PCM24 setting must restore an exact native uint64
    // seed, not an imprecise JSON floating-point or leftover Float32 seed.
    QVERIFY(reopened.project.chooseM18WavEncoding(0));
    QCOMPARE(reopened.project.m18_wav_encoding_index(),0);
    QCOMPARE(reopened.project.m18_pcm24_seed(),
             M18MasterWavPreferenceCodec::default_pcm24_seed());
    reopened.project.saveProjectAs(QUrl::fromLocalFile(secondPath));
    QVERIFY2(QFileInfo::exists(secondPath),
             reopened.project.error_message().toUtf8().constData());
    auto persisted=load_project(secondPath);
    QVERIFY(persisted);
    const auto pcm=M18MasterWavPreferenceCodec::read(
        persisted.value()->document().output);
    QVERIFY(pcm);
    QVERIFY(pcm.value()->has_value());
    QCOMPARE(pcm.value()->value().encoding,
             M18MasterWavEncoding::PCM24_TPDF);
    QCOMPARE(pcm.value()->value().pcm24_dither_seed.value(),
             M18MasterWavPreferenceCodec::default_pcm24_seed());
    QVERIFY(project::MasterOutputRatePreference::only_known_fields(
        persisted.value()->document().output));
}

void ProjectSessionTest::sharedOfflinePreferencePreservesLegacyAndOneLiveRequest()
{
    using namespace rgsml::app::offline;
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QSettings settings(dir.filePath(QStringLiteral("profile.ini")),QSettings::IniFormat);
    const auto legacy=QStringLiteral("AutoMatch/ProcessingProfile");
    const auto global=QStringLiteral("Offline/ProcessingProfile");
    settings.setValue(legacy,QStringLiteral("balanced"));
    ProcessingProfilePreference owner(settings);
    QCOMPARE(owner.key(),QStringLiteral("balanced"));
    QVERIFY(!settings.contains(global));
    const auto am=owner.request(), ah=owner.request();
    QVERIFY(am==ah);
    QVERIFY(owner.toggle(QStringLiteral("high-performance"),settings));
    QVERIFY(am->requested()==ProcessingProfile::high_performance);
    QVERIFY(ah->requested()==ProcessingProfile::high_performance);
    QCOMPARE(settings.value(global).toString(),QStringLiteral("high-performance"));
    QVERIFY(!owner.toggle(QStringLiteral("invalid"),settings));
    QVERIFY(!owner.toggle(QStringLiteral("auto"),settings));
    QCOMPARE(owner.key(),QStringLiteral("high-performance"));
    ProcessingProfilePreference reopened(settings);
    QCOMPARE(reopened.key(),QStringLiteral("high-performance"));
    QVERIFY(owner.toggle(QStringLiteral("high-performance"),settings));
    QVERIFY(ah->requested()==ProcessingProfile::automatic);
    ProcessingProfilePreference automatic(settings);
    QCOMPARE(automatic.key(),QStringLiteral("auto"));
    QCOMPARE(settings.value(legacy).toString(),QStringLiteral("balanced"));
    settings.setValue(global,QStringLiteral("invalid"));
    ProcessingProfilePreference invalid(settings);
    QCOMPARE(invalid.key(),QStringLiteral("auto"));
}

void ProjectSessionTest::autoMatchProductRouteNeverCreatesNewLegacyOnOrdinaryDefault()
{
    namespace a=app::l3_automatch;
    using S=app::ProjectSessionViewModel::M12CurrentMatchState;
    using M=a::ProductRouteMode;
    using R=a::ProductSearchRoute;
    QVERIFY(a::select_product_search_route(M::canonical_default,S::none,true)==R::canonical);
    QVERIFY(a::select_product_search_route(M::canonical_default,S::none,false)==R::refused);
    QVERIFY(a::select_product_search_route(M::canonical_default,S::active,false)==R::existing_legacy);
    QVERIFY(a::select_product_search_route(M::canonical_default,S::suspended,false)==R::existing_legacy);
    QVERIFY(a::select_product_search_route(M::canonical_default,S::stale,false)==R::refused);
    QVERIFY(a::select_product_search_route(M::canonical_default,S::manual_transfer,false)==R::refused);
    QVERIFY(a::select_product_search_route(M::canonical_preview,S::active,false)==R::refused);
    QVERIFY(a::select_product_search_route(M::canonical_preview,S::none,true)==R::canonical);
    QVERIFY(a::select_product_search_route(M::legacy_research,S::none,false)==R::existing_legacy);
}

void ProjectSessionTest::autoMatchMeasuredReportingPreservesAvailableDomains()
{
    namespace a=app::l3_automatch;
    namespace m=a::m08_frozen;
    const m::AmountConfig amount{0.8,{0.9,0.0,0.95,0.9},1U};
    m::NativeProximityPopulationResult measured;
    measured.canonical_population_current=true;
    for(const auto domain:{0U,2U,3U}){
        measured.domains[domain].requested=true;
        measured.domains[domain].effective_coverage=0.9;
        measured.domains[domain].proximity={0.5,m::ProximityReason::comparable};
    }
    const auto results=a::measured_ui_reporting(amount,measured);
    QCOMPARE(results.size(),qsizetype{5});
    QCOMPARE(results[0].toMap().value(QStringLiteral("requestedDomainCount")).toUInt(),3U);
    QVERIFY(results[0].toMap().value(QStringLiteral("available")).toBool());
    QCOMPARE(results[0].toMap().value(QStringLiteral("achieved")).toDouble(),50.0);
    QVERIFY(!results[2].toMap().value(QStringLiteral("available")).toBool());
    QVERIFY(!results[2].toMap().contains(QStringLiteral("achieved")));
    QCOMPARE(results[2].toMap().value(QStringLiteral("requested")).toDouble(),0.0);
    QCOMPARE(results[1].toMap().value(QStringLiteral("achieved")).toDouble(),50.0);
    measured.domains[2].proximity={};
    const auto partial=a::measured_ui_reporting(amount,measured);
    QCOMPARE(partial.size(),qsizetype{5});
    QVERIFY(!partial[0].toMap().contains(QStringLiteral("achieved")));
    QVERIFY(!partial[3].toMap().contains(QStringLiteral("achieved")));
    QCOMPARE(partial[4].toMap().value(QStringLiteral("achieved")).toDouble(),50.0);
    measured.domains[0].proximity={0.0,m::ProximityReason::comparable};
    const auto realZero=a::measured_ui_reporting(amount,measured);
    QVERIFY(realZero[1].toMap().value(QStringLiteral("available")).toBool());
    QCOMPARE(realZero[1].toMap().value(QStringLiteral("achieved")).toDouble(),0.0);
    measured.domains[0].effective_coverage=0.2;
    QVERIFY(a::measured_ui_reporting(amount,measured).isEmpty());
    measured.canonical_population_current=false;
    QVERIFY(a::measured_ui_reporting(amount,measured).isEmpty());
}

void ProjectSessionTest::autoMatchAmountsSurviveSaveAsAndProjectOpen()
{
    namespace a=rgsml::app::l3_automatch;
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const auto sourcePath=wav(dir,QStringLiteral("amount-preference-source.wav"),41);
    QVERIFY(!sourcePath.isEmpty());
    const auto legacyPath=dir.filePath(QStringLiteral("legacy.rgsml"));
    const auto firstPath=dir.filePath(QStringLiteral("amounts.rgsml"));
    const auto secondPath=dir.filePath(QStringLiteral("amounts-edited.rgsml"));
    const QVariantList defaults{100,100,100,100,100};
    const QVariantList chosen{80,90,0,95,90};
    const QVariantList second{0,31,42,53,64};
    Session original;
    original.source.selectSource(QUrl::fromLocalFile(sourcePath));
    QVERIFY(original.source.has_source());
    QCOMPARE(original.project.auto_match_amounts(),defaults);
    original.project.saveProjectAs(QUrl::fromLocalFile(legacyPath));
    QVERIFY2(QFileInfo::exists(legacyPath),qPrintable(original.project.error_message()));
    const auto legacy=load_project(legacyPath);
    QVERIFY(legacy);
    const auto missing=a::read_project_amounts(legacy.value()->document().extensions);
    QVERIFY(missing&&!missing.value()->has_value());
    QVERIFY(original.project.setAutoMatchAmounts(chosen));
    QVERIFY(!original.project.setAutoMatchAmounts(QVariantList{80,90,101,95,90}));
    QVERIFY(!original.project.setAutoMatchAmounts(QVariantList{80,90,0.5,95,90}));
    QVERIFY(!original.project.setAutoMatchAmounts(QVariantList{80,90,0,95}));
    QCOMPARE(original.project.auto_match_amounts(),chosen);
    original.project.saveProjectAs(QUrl::fromLocalFile(firstPath));
    QVERIFY2(QFileInfo::exists(firstPath),qPrintable(original.project.error_message()));
    const auto first=load_project(firstPath);
    QVERIFY(first);
    const auto stored=a::read_project_amounts(first.value()->document().extensions);
    QVERIFY(stored&&stored.value()->has_value());
    QVERIFY(stored.value()->value()==(a::ProjectAmounts{80,90,0,95,90}));
    QVERIFY(a::only_known_amount_extensions(first.value()->document().extensions));
    Session reopened;
    QSignalSpy restored(&reopened.project,&app::ProjectSessionViewModel::autoMatchAmountsRestored);
    reopened.project.openProject(QUrl::fromLocalFile(firstPath));
    QVERIFY2(reopened.project.error_message().isEmpty(),qPrintable(reopened.project.error_message()));
    QVERIFY(!reopened.project.degraded());
    QCOMPARE(restored.count(),1);
    QCOMPARE(reopened.project.auto_match_amounts(),chosen);
    QVERIFY(reopened.project.setAutoMatchAmounts(second));
    QCOMPARE(restored.count(),1);
    reopened.project.saveProjectAs(QUrl::fromLocalFile(secondPath));
    QVERIFY2(QFileInfo::exists(secondPath),qPrintable(reopened.project.error_message()));
    reopened.project.openProject(QUrl::fromLocalFile(secondPath));
    QVERIFY2(reopened.project.error_message().isEmpty(),qPrintable(reopened.project.error_message()));
    QCOMPARE(restored.count(),2);
    QCOMPARE(reopened.project.auto_match_amounts(),second);
    reopened.project.openProject(QUrl::fromLocalFile(legacyPath));
    QVERIFY2(reopened.project.error_message().isEmpty(),qPrintable(reopened.project.error_message()));
    QCOMPARE(restored.count(),3);
    QCOMPARE(reopened.project.auto_match_amounts(),defaults);
    const auto unknown=project::OpaqueJsonValue::parse(R"({"future":{"untouched":true}})");
    QVERIFY(unknown);
    const auto updated=a::with_project_amounts(*unknown.value(),a::ProjectAmounts{0,31,42,53,64});
    QVERIFY(updated);
    QVERIFY(!a::only_known_amount_extensions(*updated.value()));
    QVERIFY(updated.value()->canonical_utf8().find("untouched")!=std::string::npos);
    const auto invalid=project::OpaqueJsonValue::parse(R"({"rgsml.autoMatchAmounts.v1":[0,1,2,3,101]})");
    QVERIFY(invalid&&!a::read_project_amounts(*invalid.value()));
    auto invalidDoc=first.value()->document();
    invalidDoc.extensions=*invalid.value();
    const auto invalidSnapshot=project::ProjectSnapshot::create(std::move(invalidDoc),
        first.value()->optional_entries());
    QVERIFY(invalidSnapshot);
    const auto invalidPath=dir.filePath(QStringLiteral("invalid-amounts.rgsml"));
    QVERIFY(write_project(invalidPath,*invalidSnapshot.value()));
    QVERIFY(reopened.project.setAutoMatchAmounts(chosen));
    const auto priorName=reopened.project.project_display_name();
    const auto priorLocator=reopened.source.source_resource()->reference().locator();
    reopened.project.openProject(QUrl::fromLocalFile(invalidPath));
    QCOMPARE(reopened.project.error_message(),QStringLiteral("L3_PROJECT_AUTOMATCH_AMOUNTS_INVALID"));
    QCOMPARE(reopened.project.auto_match_amounts(),chosen);
    QCOMPARE(reopened.project.project_display_name(),priorName);
    QCOMPARE(reopened.source.source_resource()->reference().locator(),priorLocator);
    QCOMPARE(restored.count(),3);
}

void ProjectSessionTest::nativeMeasuredWinnerUsesRealQtM12AndM13_data()
{
    QTest::addColumn<std::uint32_t>("nativeRateHz");
    // Ordinary macro runs use one row. Qualification may request all
    // six in-process, or one isolated rate per independent CI job.
    constexpr std::array<std::pair<std::uint32_t,const char*>,6> rates{{
        {44100U,"44k1"},{48000U,"48k"},{88200U,"88k2"},
        {96000U,"96k"},{176400U,"176k4"},{192000U,"192k"}}};
    const auto selected=qEnvironmentVariable("RGSML_L3_E2E_RATE");
    const bool all=qEnvironmentVariableIntValue("RGSML_L3_ALL_RATE_E2E")==1;
    QVERIFY2(selected.isEmpty()||!all,
        "Choose a single rate OR the all-rate qualification mode");
    bool emitted=false;
    for(const auto& [hz,tag]:rates) {
        if(all||(!selected.isEmpty()&&selected==QString::number(hz))||
           (selected.isEmpty()&&hz==48000U)) {
            QTest::newRow(tag)<<hz;
            emitted=true;
        }
    }
    QVERIFY2(emitted,"Unknown RGSML_L3_E2E_RATE; no default-rate fallback");
}

void ProjectSessionTest::nativeMeasuredWinnerUsesRealQtM12AndM13()
{
    QFETCH(std::uint32_t,nativeRateHz);
    namespace a=app::l3_automatch;
    namespace m12=a::m12_frozen;
    namespace m13=a::m13_frozen;
    using app::internal::M18ProductCompleteBinding;
    using platform::windows::internal::M18ProductExportIdentity;
    using platform::windows::internal::M18ProductEpochTicketAuthority;
    using platform::windows::internal::M18OwnerMutationFanout;
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const bool mbeqApplySmoke=qEnvironmentVariableIntValue("RGSML_L3_MBEQ_PRODUCT_APPLY_SMOKE")==1;
    const bool mbeqJointSmoke=qEnvironmentVariableIntValue("RGSML_L3_MBEQ_PRODUCT_JOINT_SMOKE")==1;
    QVERIFY(!mbeqJointSmoke||mbeqApplySmoke);
    const unsigned fixtureSeconds=mbeqJointSmoke?72U:12U;
    const bool defaultChainSmoke=qEnvironmentVariableIntValue("RGSML_L3_DEFAULT_CHAIN_SEQUENTIAL_SMOKE")==1;
    const auto knownGenerate=qEnvironmentVariable("RGSML_L3_KNOWN_SOLUTION_GENERATE");
    const bool stereoSmoke=!knownGenerate.isEmpty()||defaultChainSmoke||mbeqApplySmoke||qEnvironmentVariableIntValue("RGSML_L3_CANONICAL_STEREO_SMOKE")==1;
    // Physically separate PCM24 resources, with an EXACT 5:4 sample
    // ratio. Independent PCM16 rounding of source and reference can
    // alter very low-power protected tonal/temporal components.
    const auto writeTone=[&](const QString& name,std::int64_t multiplier) {
        std::vector<std::int64_t> samples(static_cast<std::size_t>(nativeRateHz)*fixtureSeconds);
        // Exact shared deterministic broadband excitation, including the
        // 8–16 kHz slope and low-power fractional-octave bands. Pure
        // low-frequency tones cannot attest all requested tonal features.
        std::uint32_t noiseState=UINT32_C(0x4d595df4);
        for(std::size_t i=0;i<samples.size();++i) {
            const double t=static_cast<double>(i)/static_cast<double>(nativeRateHz);
            constexpr double tau=6.2831853071795864769;
            // Long Joint fixture: active duration for D02 plus varied
            // envelope and real attack events for microdynamics. Short
            // positive Tonal regression remains byte-identical.
            const double envelope=mbeqJointSmoke?
                (0.50+0.20*std::sin(tau*0.08*t)+0.10*std::sin(tau*0.8*t)
                    +0.18*std::exp(-std::fmod(t,0.5)/0.045)):
                0.7+0.3*std::sin(tau*0.8*t);
            noiseState^=noiseState<<13U;
            noiseState^=noiseState>>17U;
            noiseState^=noiseState<<5U;
            const double noise=2.0*static_cast<double>(noiseState)/4294967295.0-1.0;
            // The physical-like Tonal row has a deliberately different
            // spectral shape, not merely a level difference.
            const double upper=defaultChainSmoke&&multiplier==5?0.065:0.04;
            const double v=envelope*(0.12*std::sin(tau*55.0*t)+
                0.08*std::sin(tau*440.0*t)+upper*std::sin(tau*2200.0*t)+0.065*noise);
            samples[i]=static_cast<std::int64_t>(std::llround(v*2097152.0))*multiplier;
        }
        // Keep the existing mono and legacy controls bit-identical.
        // Opt-in stereo uses a one-sample delayed, attenuated right
        // channel, with integer arithmetic preserving the 5:4 ratio.
        if(stereoSmoke){
            std::vector<std::int64_t> interleaved;
            interleaved.reserve(samples.size()*2U);
            for(std::size_t i=0;i<samples.size();++i){
                interleaved.push_back(samples[i]);
                const auto prior=samples[i==0U?0U:i-1U]/multiplier;
                interleaved.push_back((prior*3/4)*multiplier);
            }
            samples=std::move(interleaved);
        }
        const auto bytes=wav_support::make_wav(1U,24U,stereoSmoke?2U:1U,nativeRateHz,
            wav_support::pcm_payload(samples,24U));
        const auto path=dir.filePath(name);
        QFile file{path};
        if(!file.open(QIODevice::WriteOnly|QIODevice::NewOnly)||
           file.write(reinterpret_cast<const char*>(bytes.data()),
             static_cast<qint64>(bytes.size()))!=static_cast<qint64>(bytes.size()))return QString{};
        file.close();return path;
    };
    const auto musicSource=qEnvironmentVariable("RGSML_L3_BENCH_SOURCE_WAV");
    const auto musicReference=qEnvironmentVariable("RGSML_L3_BENCH_REFERENCE_WAV");
    if(!knownGenerate.isEmpty()){
        // Generator-only process. No session, engine, or native search
        // ever sees the typed oracle. The synthetic smoke is not music.
        QVERIFY(musicReference.isEmpty());
        if(knownGenerate=="headroom-preflight"){
            QVERIFY(!musicSource.isEmpty());
            QVERIFY(known_solution::headroom_preflight(musicSource,nativeRateHz));
        }else if(knownGenerate=="smoke"){
            QVERIFY(musicSource.isEmpty());
            const auto source=writeTone(QStringLiteral("known-solution-source.wav"),4);
            QVERIFY(!source.isEmpty());
            for(const auto& name:{QStringLiteral("identity"),QStringLiteral("gain"),QStringLiteral("stereo")})
                QVERIFY(known_solution::generate(source,dir.filePath(name+".wav"),name,nativeRateHz));
        }else{
            QVERIFY(!musicSource.isEmpty());
            const auto destination=qEnvironmentVariable("RGSML_L3_KNOWN_SOLUTION_OUTPUT");
            QVERIFY(!destination.isEmpty());
            QVERIFY(known_solution::generate(musicSource,destination,knownGenerate,nativeRateHz));
        }
        return;
    }
    const bool fullTrackBenchmark=!musicSource.isEmpty()||!musicReference.isEmpty();
    const auto replayMode=qEnvironmentVariable("RGSML_AM_PAR_REPLAY_MODE",QStringLiteral("parallel"));
    const bool rateQualification=!fullTrackBenchmark&&qEnvironmentVariableIntValue("RGSML_AM_PAR_RATE_QUALIFICATION")==1;
    const bool concurrentReplay=(fullTrackBenchmark||rateQualification)&&replayMode==QStringLiteral("parallel");
    const bool blockedReplay=rateQualification&&replayMode==QStringLiteral("blocked");
    const bool requestConcurrent=concurrentReplay||blockedReplay;
    if(rateQualification){
        QVERIFY2(replayMode==QStringLiteral("serial")||replayMode==QStringLiteral("parallel")||blockedReplay,"Invalid rate qualification mode");
        qInfo("AM-PAR rate fixture mode=%s Fs=%u",qPrintable(replayMode),static_cast<unsigned>(nativeRateHz));
    }
    if(fullTrackBenchmark) {
        QVERIFY2(replayMode==QStringLiteral("serial")||replayMode==QStringLiteral("parallel"),
            "Invalid replay mode");
        qInfo("AM-PAR replay mode: %s",qPrintable(replayMode));
        QVERIFY2(!musicSource.isEmpty()&&!musicReference.isEmpty(),
            "Supply both benchmark WAV paths, never substitute a synthetic resource");
        QVERIFY2(qEnvironmentVariable("RGSML_L3_E2E_RATE")==QString::number(nativeRateHz),
            "Benchmark requires one explicit native source rate");
        const QFileInfo sourceInfo{musicSource},referenceInfo{musicReference};
        QVERIFY(sourceInfo.isAbsolute()&&sourceInfo.isFile()&&sourceInfo.isReadable());
        QVERIFY(referenceInfo.isAbsolute()&&referenceInfo.isFile()&&referenceInfo.isReadable());
        QVERIFY(sourceInfo.canonicalFilePath()!=referenceInfo.canonicalFilePath());
    }
    const auto sourcePath=fullTrackBenchmark?musicSource:
        writeTone(defaultChainSmoke?QStringLiteral("l3 default (Source) 44.wav"):QStringLiteral("l3-native-source.wav"),4);
    const auto referencePath=fullTrackBenchmark?musicReference:mbeqApplySmoke?
        dir.filePath(QStringLiteral("mbeq-product-oracle.wav")):
        writeTone(defaultChainSmoke?QStringLiteral("l3 default (Reference) 44.wav"):QStringLiteral("l3-native-reference.wav"),5);
    QVERIFY(!sourcePath.isEmpty()&&!referencePath.isEmpty());
    if(mbeqApplySmoke){
        QVERIFY(!fullTrackBenchmark&&!defaultChainSmoke&&nativeRateHz==48000U);
        QVERIFY(known_solution::generate(sourcePath,referencePath,QStringLiteral("peq-multi-cut"),nativeRateHz));
    }
    // Separate benchmark process: use the actual six ordinary slots
    // before acquiring M18 ownership. Never modify the legacy A/B fixture.
    const bool canonicalVmSmoke=!fullTrackBenchmark&&qEnvironmentVariableIntValue("RGSML_L3_CANONICAL_VIEWMODEL_SMOKE")==1;
    const bool mixedOrdinaryMode=qEnvironmentVariableIntValue("RGSML_L3_MIXED_ORDINARY_SEARCH")==1;
    const bool mixedOrdinaryMusic=fullTrackBenchmark&&mixedOrdinaryMode;
    const bool sequentialMusic=qEnvironmentVariableIntValue("RGSML_L3_SEQUENTIAL_MUSIC")==1;
    QVERIFY(!sequentialMusic||mixedOrdinaryMusic);
    const bool sequentialV2=qEnvironmentVariableIntValue("RGSML_L3_SEQUENTIAL_V2")==1;
    QVERIFY(!sequentialV2||sequentialMusic);
    const bool sequentialV2Product=qEnvironmentVariableIntValue("RGSML_L3_SEQUENTIAL_V2_PRODUCT")==1;
    QVERIFY(!sequentialV2Product||sequentialV2);
    const bool loudnessFirst=qEnvironmentVariableIntValue("RGSML_L3_SEQUENTIAL_LOUDNESS_FIRST")==1;
    QVERIFY(!loudnessFirst||sequentialV2);
    const bool mixedOrdinarySmoke=!fullTrackBenchmark&&mixedOrdinaryMode;
    QVERIFY(!mixedOrdinaryMusic||(nativeRateHz==44100U&&
        qEnvironmentVariableIntValue("RGSML_L3_CANONICAL_MUSIC_DIAGNOSTIC")==1&&
        qEnvironmentVariableIntValue("RGSML_L3_CANONICAL_VIEWMODEL")==1));
    QVERIFY(!mbeqApplySmoke||(canonicalVmSmoke&&mixedOrdinarySmoke));
    const bool existingInstanceSmoke=(mixedOrdinarySmoke&&!defaultChainSmoke&&!mbeqApplySmoke)||
        qEnvironmentVariableIntValue("RGSML_L3_EXISTING_INSTANCE_SEARCH")==1;
    QVERIFY(!defaultChainSmoke||(canonicalVmSmoke&&mixedOrdinarySmoke&&stereoSmoke&&
        nativeRateHz==44100U&&!existingInstanceSmoke));
    QVERIFY(!existingInstanceSmoke||(canonicalVmSmoke&&!stereoSmoke&&nativeRateHz==48000U&&
        (mixedOrdinaryMode||(qEnvironmentVariableIntValue("RGSML_L3_LEGACY_ORDINARY_RECOVERY")==1&&
        qEnvironmentVariableIntValue("RGSML_AM_ENDPOINT_DIRECT_TEST")==1))));
    QVERIFY(!stereoSmoke||canonicalVmSmoke);
    const bool editorSmoke=qEnvironmentVariableIntValue("RGSML_L3_CANONICAL_EDITOR_SMOKE")==1;
    QVERIFY(!editorSmoke||(canonicalVmSmoke&&stereoSmoke&&nativeRateHz==48000U));
    const bool canonicalMusic=(fullTrackBenchmark&&qEnvironmentVariableIntValue("RGSML_L3_CANONICAL_MUSIC_DIAGNOSTIC")==1)||canonicalVmSmoke;
    const bool v2Replay=qEnvironmentVariableIntValue("RGSML_L3_V2_RESEARCH_AB")==1;
    const bool matchedOnly=qEnvironmentVariableIntValue("RGSML_L3_KNOWN_SOLUTION_MATCHED_AB")==1;
    const auto oracleCase=qEnvironmentVariable("RGSML_L3_KNOWN_SOLUTION_ORACLE");
    QVERIFY(!(matchedOnly&&!oracleCase.isEmpty()));
    QVERIFY((!matchedOnly&&oracleCase.isEmpty())||v2Replay);
    QVERIFY(oracleCase.isEmpty()||(known_solution::supported_case(oracleCase)&&oracleCase!="identity"));
    QVERIFY(!v2Replay||(fullTrackBenchmark&&canonicalMusic&&!canonicalVmSmoke&&!mixedOrdinaryMode&&
        qEnvironmentVariableIntValue("RGSML_L3_CANONICAL_VIEWMODEL")!=1&&
        qEnvironmentVariableIntValue("RGSML_L3_CANONICAL_LIVE_OWNER")!=1));
    const auto terminalRecovery=qEnvironmentVariable("RGSML_L3_RECOVERY_TERMINAL",QStringLiteral("off"));
    QVERIFY(terminalRecovery==QStringLiteral("off")||terminalRecovery==QStringLiteral("drive")||
        terminalRecovery==QStringLiteral("input"));
    const bool recoveryP2=terminalRecovery!=QStringLiteral("off");
    const bool topologyRecovery=qEnvironmentVariableIntValue("RGSML_L3_RECOVERY_TOPOLOGY_AB")==1;
    QVERIFY(!topologyRecovery||(canonicalMusic&&fullTrackBenchmark&&!canonicalVmSmoke&&!recoveryP2&&
        qEnvironmentVariableIntValue("RGSML_L3_CANONICAL_LIVE_OWNER")!=1&&
        qEnvironmentVariableIntValue("RGSML_L3_CANONICAL_VIEWMODEL")!=1&&
        qEnvironmentVariableIntValue("RGSML_L3_FULL_AMOUNT_CONTROL")!=1));
    QVERIFY(!recoveryP2||(canonicalMusic&&fullTrackBenchmark&&!canonicalVmSmoke&&
        qEnvironmentVariableIntValue("RGSML_L3_CANONICAL_LIVE_OWNER")!=1&&
        qEnvironmentVariableIntValue("RGSML_L3_CANONICAL_VIEWMODEL")!=1&&
        qEnvironmentVariableIntValue("RGSML_L3_FULL_AMOUNT_CONTROL")!=1));
    const bool protectedP2Owner=qEnvironmentVariableIntValue("RGSML_L3_CANONICAL_PROTECTED_P2_OWNER")==1;
    QVERIFY(!v2Replay||(!protectedP2Owner&&!recoveryP2&&!topologyRecovery));
    QVERIFY((!recoveryP2&&!topologyRecovery)||!protectedP2Owner);
    QVERIFY(!protectedP2Owner||(canonicalMusic&&fullTrackBenchmark&&
        qEnvironmentVariableIntValue("RGSML_L3_CANONICAL_LIVE_OWNER")==1));
    Session session{{},canonicalMusic};
    if(canonicalMusic) {
        const auto makeId=[](const char* value){return *dsp::ModuleInstanceId::from_uuid(*core::Uuid::parse(value).value()).value();};
        const auto stereo=makeId("e6200000-0000-4000-8000-000000000001");
        const auto dynamic=makeId("e6200000-0000-4000-8000-000000000002");
        const auto transient=makeId("e6200000-0000-4000-8000-000000000003");
        auto baseRegistry=dsp::ModuleRegistry::create_dsp_package_v1();QVERIFY(baseRegistry);
        auto withDynamic=dsp::ModuleRegistry::with_dynamic_eq_offline(std::move(*baseRegistry.value()));QVERIFY(withDynamic);
        auto withTransient=dsp::ModuleRegistry::with_transient_shaper_offline(std::move(*withDynamic.value()));QVERIFY(withTransient);
        const bool legacyOrdinaryRecovery=v2Replay||mixedOrdinaryMode||qEnvironmentVariableIntValue("RGSML_L3_LEGACY_ORDINARY_RECOVERY")==1;
        if(protectedP2Owner||recoveryP2||topologyRecovery||legacyOrdinaryRecovery||editorSmoke){
            // Match normal Product's actual factory capability. Keep six
            // initial instances; P2 is not preinstalled to rescue the test.
            auto withP2=(legacyOrdinaryRecovery||editorSmoke)?
                dsp::ModuleRegistry::with_streaming_true_peak_automatch(std::move(*withTransient.value())):
                dsp::ModuleRegistry::with_streaming_true_peak_preview(std::move(*withTransient.value()));
            QVERIFY(withP2);
            withTransient=std::move(withP2);
        }
        // V2 music must expose the same optional MBEQ capability as Product.
        // Do not install a default MBEQ node or change legacy V1 fixtures.
        if(v2Replay||mbeqApplySmoke){
            auto withMbeq=dsp::ModuleRegistry::with_multiband_eq(std::move(*withTransient.value()));
            QVERIFY(withMbeq);
            withTransient=std::move(withMbeq);
        }
        auto ordinary=app::MasteringChainState::create_product_default(*withTransient.value(),
            session.chainId,session.gainId,session.eqId,session.compId,stereo);QVERIFY(ordinary);
        const auto de=dsp::DynamicEqParameters::create_default(*core::Uuid::parse("e6200000-0000-4000-8000-000000000004").value());
        const auto ts=dsp::TransientShaperParameters::create_default();QVERIFY(de&&ts);
        auto extended=app::MasteringChainState::with_manual_match_dsps(std::move(*ordinary.value()),
            dynamic,*de.value(),transient,*ts.value());QVERIFY(extended);
        session.masteringChainState->adopt_chain_after_authorized_project_open(std::move(*extended.value()));
        session.adapterModel->refreshFromAuthority();
        QCOMPARE(session.masteringChainState->module_count(),std::size_t{6});
        if(v2Replay||mbeqApplySmoke){
            QVERIFY(session.masteringChainState->registry_snapshot()->has_factory(a::canonical::multiband_eq_type));
            qInfo("V2 music owner: optional MBEQ factory present, six initial instances");
        }
        if(legacyOrdinaryRecovery){
            QVERIFY(a::canonical::ordinary_streaming_registry_complete(*session.masteringChainState->registry_snapshot()));
            QVERIFY(!session.masteringChainState->streaming_p2_preview_instance_id());
            qInfo("Legacy ordinary recovery: seven live MANUAL DSP factories, six initial instances");
        }
        QVERIFY(session.masteringChainState->chain().instances()[2].user_bypass());
        QVERIFY(session.masteringChainState->chain().instances()[3].user_bypass());
        QVERIFY(session.masteringChainState->chain().instances()[5].user_bypass());
    }
    QVERIFY(!session.source.has_source());
    app::MasterOutputRateState rate;
    QCOMPARE(rate.rate_revision(),UINT64_C(0));
    session.project.set_master_output_rate_state(&rate);
    install_m18_checked_source_dispatch(session,rate);
    auto registry=dsp::ModuleRegistry::create_dsp_package_v1();
    QVERIFY(registry);
    auto id=dsp::ModuleInstanceId::from_uuid(
        *core::Uuid::parse(
            "ac180000-0000-4000-8000-000000000018").value());
    QVERIFY(id);
    auto terminal=app::TerminalLimiterState::create_default(
        *registry.value(),*id.value());
    QVERIFY(terminal);
    app::TerminalCandidateGate candidates;
    app::TerminalPrivateRenderController renderer{
        candidates,*terminal.value(),
        [&session]{return session.selector.prepared_realization_snapshot();},
        [&session]{return session.selector.processed_realization_snapshot();},
        [&session]{return session.selector.processed_realization_id();},
        [&session]{return session.masteringChainState->chain();}};
    app::TerminalAudioSessionGate device{
        candidates,*session.observed,
        [](audio::AudioBufferView,std::shared_ptr<const void>,
           core::RealizationId)->core::Status {
            return core::Status::failure(core::Error{
                core::ErrorCode::InvalidState,
                "M18_FIRST_SOURCE_NO_VERIFIED_DEVICE"});
        }};
    app::TerminalPrivatePublicationCoordinator publisher{
        candidates,device,session.transport,
        [](auto,auto,auto)->core::Result<core::RealizationId> {
            return core::Result<core::RealizationId>::failure(
                core::Error{core::ErrorCode::InvalidState,
                            "M18_FIRST_SOURCE_NO_PUBLISHED_MASTER"});
        }};
    app::TerminalPrivateProductSession m17{
        renderer,publisher,candidates,session.transport,
        [&session]{return session.selector.prepared_realization_snapshot();},
        [&session]{return session.selector.processed_realization_snapshot();},
        [&session]{return session.selector.processed_realization_id();},
        [&session]{return session.region.loop_enabled()?session.region.region():std::nullopt;},
        [&session]{return session.selector.active_target()==app::AuditionTarget::PROCESSED;}};
    const M18ProductExportIdentity initial{
        1U,1U,1U,session.masteringChainState->chain().revision(),
        nativeRateHz,rate.rate_revision()};
    auto owner=std::make_shared<M18ProductEpochTicketAuthority>(1U,initial);
    M18OwnerMutationFanout fanout{owner,1U,initial};
    app::internal::M18ProductUpstreamBinding::Controllers upstream{
        session.project,session.source,rate,
        *session.masteringChainState,session.selector,session.region,
        session.gold,*terminal.value()};
    M18ProductCompleteBinding::Controllers controllers{
        upstream,m17,candidates};
    QVERIFY(M18ProductCompleteBinding::bind(controllers,fanout));
    QVERIFY(M18ProductCompleteBinding::installed(controllers));
    QVERIFY(!M18ProductCompleteBinding::can_offer_verified_master(
        controllers,fanout));
    const auto initialSnapshot=fanout.current_owner_snapshot();
    QVERIFY(initialSnapshot);


    if(v2Replay)qInfo("V2 AB checkpoint: source selection begin");
    session.source.selectSource(QUrl::fromLocalFile(sourcePath));
    QVERIFY(session.source.has_source());
    if(v2Replay)qInfo("V2 AB checkpoint: reference selection begin");
    session.gold.selectGold(QUrl::fromLocalFile(referencePath));
    QVERIFY(session.gold.has_gold());
    if(v2Replay)qInfo("V2 AB checkpoint: source and reference selected");
    QCOMPARE(session.source.sample_rate_hz(),static_cast<qint64>(nativeRateHz));
    QVERIFY(session.gold.gold_resource());
    if(!fullTrackBenchmark)
        QCOMPARE(session.gold.gold_resource()->wav_info().audio_format().sample_rate().value(),
                 static_cast<std::int64_t>(nativeRateHz));
    QVERIFY(session.source.source_resource());
    const auto& sourceWav=session.source.source_resource()->wav_info();
    const auto& referenceWav=session.gold.gold_resource()->wav_info();
    const auto benchmarkSourceFrames=sourceWav.frame_count().value();
    if(fullTrackBenchmark) {
        QVERIFY(sourceWav.audio_format().channel_count()==2U);
        QVERIFY(referenceWav.audio_format().channel_count()==2U);
        QVERIFY(benchmarkSourceFrames>0);
        QVERIFY(referenceWav.frame_count().value()>0);
    }else {
        QCOMPARE(benchmarkSourceFrames,static_cast<std::int64_t>(nativeRateHz)*fixtureSeconds);
        QCOMPARE(referenceWav.frame_count().value(),static_cast<std::int64_t>(nativeRateHz)*fixtureSeconds);
        QCOMPARE(sourceWav.audio_format().channel_count(),stereoSmoke?2U:1U);
        QCOMPARE(referenceWav.audio_format().channel_count(),stereoSmoke?2U:1U);
        QCOMPARE(sourceWav.encoded_sample_format(),audio::WavSampleFormat::PCM_S24);
        QCOMPARE(referenceWav.encoded_sample_format(),mbeqApplySmoke?
            audio::WavSampleFormat::IEEE_F64:audio::WavSampleFormat::PCM_S24);
    }
    if(canonicalMusic) {
        // Source commit resets every ordinary DSP, including a newly
        // allocated flat PEQ band ID. Pin the ID AFTER that reset,
        // before any preview/baseline/owner capture. Product unchanged.
        const auto neutralBand=dsp::EqBandParameters::create(
            *core::Uuid::parse("e6200000-0000-4000-8000-000000000005").value(),
            true,dsp::EqFilterType::BELL,dsp::EqRouting::STEREO,
            dsp::BellPayload{1000.0,0.0,0.707});
        QVERIFY(neutralBand);
        const auto neutralEq=dsp::ParametricEqParameters::create({*neutralBand.value()});
        QVERIFY(neutralEq);
        QVERIFY(session.masteringChainState->set_parametric_eq_parameters(*neutralEq.value()));
        session.eqViewModel->refreshFromAuthority();
        QVERIFY(session.masteringChainState->parametric_eq_parameters()==*neutralEq.value());
    }
    if(protectedP2Owner||recoveryP2||defaultChainSmoke||v2Replay||mbeqApplySmoke){
        const auto terminalId=dsp::ModuleInstanceId::from_uuid(
            *core::Uuid::parse("e6200000-0000-4000-8000-000000000006").value());
        const auto settings=dsp::StreamingTruePeakLimiterParameters::create((recoveryP2||v2Replay||mbeqApplySmoke)?0.0:-1.0,0.0,2);
        QVERIFY(terminalId&&settings);
        QVERIFY(session.masteringChainState->acquire_manual_p2(*terminalId.value(),*settings.value()));
        session.adapterModel->refreshFromAuthority();
        QCOMPARE(session.masteringChainState->module_count(),std::size_t{7});
        QVERIFY(session.masteringChainState->chain().instances().back().active());
        if(recoveryP2||defaultChainSmoke||v2Replay||mbeqApplySmoke)QVERIFY(session.masteringChainState->set_user_bypass(*terminalId.value(),true));
    }
    // This is deliberately a pure gain fixture. Preserve the MANUAL
    // nodes but make their bypass identity explicit before capture.
    if(!defaultChainSmoke&&!v2Replay&&!mbeqApplySmoke){
        QVERIFY(session.masteringChainState->set_user_bypass(session.gainId,true));
        QVERIFY(session.masteringChainState->set_user_bypass(session.eqId,true));
    }else{
        QVERIFY(session.masteringChainState->set_user_bypass(session.gainId,false));
        QVERIFY(session.masteringChainState->set_user_bypass(session.eqId,false));
    }
    if(mbeqJointSmoke){
        // Independent populated-owner Joint fixture, not an AutoMatch
        // publication receipt. The short fixture separately proves real
        // initial Apply and subsequent Sequential on its accepted graph.
        namespace can=a::canonical;
        std::vector<dsp::EqBandParameters> bands;
        for(std::size_t i=0;i<27U;++i){
            core::Uuid::Bytes bytes{};bytes[0]=0xec;bytes[6]=0x40;bytes[8]=0x80;
            bytes[15]=static_cast<std::uint8_t>(i+1U);
            const auto band=dsp::EqBandParameters::create(core::Uuid{bytes},true,
                dsp::EqFilterType::BELL,dsp::EqRouting::STEREO,
                dsp::BellPayload{80.0*std::pow(150.0,static_cast<double>(i)/26.0),-0.12,1.4});
            QVERIFY(band);bands.push_back(*band.value());
        }
        const auto eq=dsp::MultiBandEqParameters::create(bands);QVERIFY(eq);
        const auto instance=dsp::ModuleInstanceId::from_uuid(
            *core::Uuid::parse("e6200000-0000-4000-8000-000000000075").value());
        QVERIFY(instance);
        auto& currentState=*session.masteringChainState;
        const can::OrdinaryAddition add{currentState.chain().instances().size()-1U,*instance.value(),
            std::string(can::multiband_eq_type),*eq.value()};
        const auto graph=can::stage_ordinary_additions(currentState.registry_snapshot(),currentState.chain(),
            currentState.execution_bindings(),std::span<const can::OrdinaryAddition>{&add,1});
        QVERIFY(graph);
        auto staged=currentState.prepare_ordinary_additions_state(graph->chain,graph->bindings);
        QVERIFY(staged);
        QVERIFY(session.adapterModel->supports_expanded_ordinary_editors(*staged.value(),session.previewController.get()));
        currentState.adopt_chain_after_authorized_project_open(std::move(*staged.value()));
        session.adapterModel->refreshFromAuthority();
        QVERIFY(M18ProductCompleteBinding::reconcile_after_product_mutation(controllers,fanout));
        QCOMPARE(currentState.module_count(),std::size_t{8});
        qInfo("MBEQ Joint fixture: 72s varied stereo, retained typed 27-band owner");
    }
    if(existingInstanceSmoke) {
        const auto extraGainId=dsp::ModuleInstanceId::from_uuid(
            *core::Uuid::parse("e6200000-0000-4000-8000-000000000057").value());
        const auto neutralGain=dsp::GainParameters::create(0.0);
        QVERIFY(extraGainId&&neutralGain);
        auto& currentState=*session.masteringChainState;
        const std::vector<a::canonical::OrdinaryAddition> existingAdds{
            {currentState.chain().instances().size(),*extraGainId.value(),"rgsml.dsp.gain",*neutralGain.value()}};
        const auto existingGraph=a::canonical::stage_ordinary_additions(currentState.registry_snapshot(),
            currentState.chain(),currentState.execution_bindings(),existingAdds);
        QVERIFY(existingGraph);
        auto existingState=currentState.prepare_ordinary_additions_state(existingGraph->chain,existingGraph->bindings);
        QVERIFY(existingState);
        QVERIFY(session.adapterModel->supports_expanded_ordinary_editors(*existingState.value(),session.previewController.get()));
        currentState.adopt_chain_after_authorized_project_open(std::move(*existingState.value()));
        session.adapterModel->refreshFromAuthority();
        QCOMPARE(currentState.module_count(),std::size_t{7});
        QVERIFY(currentState.chain().instances().back().active());
        QVERIFY(M18ProductCompleteBinding::reconcile_after_product_mutation(controllers,fanout));
    }
    session.previewController->set_snapshot_provider([&session]{
        return session.selector.prepared_realization_snapshot();
    });
    // Exercise the same real Product publication callbacks as main.cpp.
    session.previewController->set_publisher([&session](render::RenderResult result){
        return session.selector.set_processed_realization(std::move(result));
    });
    session.previewController->set_accepted_processed_provider([&session]{
        return session.selector.processed_realization_snapshot();
    });
    // A real pre-existing PROCESSED owner is required to exercise the
    // user's PREPARED -> REFERENCE -> PROCESSED -> PREPARED sequence.
    session.previewController->request_preview();
    QTRY_VERIFY_WITH_TIMEOUT(session.project.private_m12_audition_publication()==
        app::ProjectSessionViewModel::M12AuditionPublication::ready,180000);
    QVERIFY(session.selector.switch_to(app::AuditionTarget::PREPARED));
    // A new session must admit AutoMatch before the first SaveAs.
    // Existing saved-project M12/Undo/Redo coverage remains separate.
    const auto baseline=dir.filePath(QStringLiteral("l3-native-before.rgsml"));
    QVERIFY(!QFileInfo::exists(baseline));
    const auto before=session.project.capture_private_m12_search_baseline();
    QVERIFY2(before,before?"":before.error()->message().c_str());
    const auto recaptured=session.project.capture_private_m12_search_baseline();
    QVERIFY(recaptured);
    QVERIFY(m12::m12_exact_project_snapshot_equal(*before.value(),*recaptured.value()));
    QVERIFY(!session.previewController->has_private_m12_product_preview_ticket());
    QVERIFY(!QFileInfo::exists(baseline));
    const auto& doc=before.value()->document();
    QVERIFY(doc.references.activeReferenceId&&doc.pipeline.masteringChainId);
    const auto manual=std::find_if(doc.chains.begin(),doc.chains.end(),[&](const auto& chain){
        return chain.chainId==*doc.pipeline.masteringChainId;
    });
    QVERIFY(manual!=doc.chains.end());
    QVERIFY(M18ProductCompleteBinding::reconcile_after_product_mutation(controllers,fanout));
    const auto block=core::FrameCount::create(4096);
    QVERIFY(block);
    const auto uuidOf=[](const char* value){return *core::Uuid::parse(value).value();};
    const auto planId=uuidOf("e6000000-0000-4000-8000-000000000001");
    const auto controllerId=uuidOf("e6000000-0000-4000-8000-000000000002");
    const auto linkedId=uuidOf("e6000000-0000-4000-8000-000000000003");
    const bool workWitness=qEnvironmentVariableIntValue("RGSML_L3_WORK_DYNAMICS_WITNESS")==1;
    QVERIFY(!workWitness||(fullTrackBenchmark&&canonicalMusic&&!canonicalVmSmoke));
    if(workWitness) {
        const auto fileSha=[](const QString& path)->QByteArray{
            QFile file(path);
            if(!file.open(QIODevice::ReadOnly))return {};
            QCryptographicHash sha(QCryptographicHash::Sha256);
            if(!sha.addData(&file))return {};
            return sha.result().toHex();
        };
        QCOMPARE(fileSha(sourcePath),QByteArray("7b7c734f79c76e6e5b5559a54a37f932a898a8a9a3de3259d8ddf02f760b4f8d"));
        QCOMPARE(fileSha(referencePath),QByteArray("59343c55dec42e08544280af2e019be66d6cf2cb4c6911b17253d1b4f4a9c5f7"));
    }
    const bool fullAmountControl=qEnvironmentVariableIntValue("RGSML_L3_FULL_AMOUNT_CONTROL")==1;
    const bool canonicalProductEndpoint=qEnvironmentVariableIntValue("RGSML_L3_CANONICAL_PRODUCT_ENDPOINT")==1;
    QVERIFY(!canonicalProductEndpoint||(fullAmountControl&&fullTrackBenchmark&&canonicalMusic&&
        !canonicalVmSmoke&&!protectedP2Owner&&
        qEnvironmentVariableIntValue("RGSML_L3_CANONICAL_VIEWMODEL")==1&&
        qEnvironmentVariableIntValue("RGSML_L3_CANONICAL_PRODUCT_PARITY")!=1));
    QVERIFY(!fullAmountControl||(canonicalMusic&&fullTrackBenchmark&&!canonicalVmSmoke&&!workWitness));
    QVERIFY(!v2Replay||fullAmountControl);
    auto amount=fullTrackBenchmark&&!workWitness&&!fullAmountControl?
        a::m08_frozen::AmountConfig{0.80,{0.90,0.85,0.95,0.90},1U}:
        a::m08_frozen::AmountConfig{1.0,{1.0,1.0,1.0,1.0},1U};
    std::array<bool,4> requested{fullTrackBenchmark,fullTrackBenchmark,fullTrackBenchmark,true};
    const auto v2DomainText=qEnvironmentVariable("RGSML_L3_V2_DOMAIN");
    std::optional<std::size_t> v2Domain;
    if(!v2DomainText.isEmpty()){
        QVERIFY(v2Replay&&qEnvironmentVariableIntValue("RGSML_L3_V2_PARALLEL_ONLY")==1);
        bool valid=false;
        const auto domain=v2DomainText.toInt(&valid);
        QVERIFY(valid&&domain>=0&&domain<4&&v2DomainText==QString::number(domain));
        v2Domain=static_cast<std::size_t>(domain);
        requested.fill(false);requested[*v2Domain]=true;
        amount.domains.fill(0.0);amount.domains[*v2Domain]=1.0;
    }
    if(fullTrackBenchmark&&!workWitness&&!fullAmountControl)
        qInfo("Music replay: Total=80 Tonal=90 Dynamics=85 Stereo=95 Loudness=90; source Fs=%u reference Fs=%lld; independent ceiling=0 dBTP",
            static_cast<unsigned>(nativeRateHz),
            static_cast<long long>(referenceWav.audio_format().sample_rate().value()));
    if(canonicalVmSmoke||(canonicalMusic&&qEnvironmentVariableIntValue("RGSML_L3_CANONICAL_VIEWMODEL")==1)) {
        namespace can=a::canonical;
        qInfo("Canonical VM checkpoint: before construction");
        // The large legacy action storage must not add to this already large QtTest frame.
        using EngineComposition=app::AutoMatchViewModel::EngineComposition;
        const auto engineComposition=(sequentialV2Product||mbeqApplySmoke)?EngineComposition::v2_product:
            sequentialV2?EngineComposition::v2_qualification:EngineComposition::v1;
        const auto vmOwner=std::make_unique<app::AutoMatchViewModel>(controllers,fanout,session.selector,session.gold,nullptr,mixedOrdinaryMode,sequentialV2||mbeqApplySmoke,engineComposition);
        auto& vm=*vmOwner;
        qInfo("Canonical VM checkpoint: constructed");
        vm.bind_offline_transport(session.transport);
        vm.enable_canonical_product_default();
        const auto initialPcm=session.selector.processed_realization_snapshot();
        const auto initialPrepared=session.selector.prepared_realization_snapshot();
        const auto initialBindings=session.masteringChainState->execution_bindings();
        const auto ids=[&]{
            std::vector<core::Uuid> result;
            for(const auto& node:session.masteringChainState->chain().instances())
                result.push_back(node.instance_id().uuid());
            return result;
        };
        const auto initialIds=ids();
        QVERIFY(session.stereoViewModel&&session.stereoViewModel->available());
        const auto stereoInstance=session.masteringChainState->stereo_ms_instance_id();
        QVERIFY(stereoInstance);
        session.adapterModel->selectModuleByInstanceId(QString::fromStdString(stereoInstance->to_string()));
        const auto* stereoAdapter=session.adapterModel->selected_module();
        QVERIFY(stereoAdapter&&stereoAdapter->stereo_ms_view_model()==session.stereoViewModel.get());
        QVERIFY(!stereoAdapter->linked_read_only()&&stereoAdapter->bypass_supported());
        QCOMPARE(stereoAdapter->bypass(),session.stereoViewModel->bypass());
        // Direct observers may call refresh while handling changed(). The
        // nested call must not poll another worker or emit a second signal.
        const auto refreshWithReentry=[&](auto attempt){
            unsigned notifications=0U;
            const auto connection=QObject::connect(&vm,&app::AutoMatchViewModel::changed,
                &vm,[&]{++notifications;if(notifications==1U)attempt();
                    if(notifications<4U)vm.refresh();},Qt::DirectConnection);
            vm.refresh();
            QObject::disconnect(connection);
            return notifications;
        };
        QVERIFY(initialPcm&&initialPrepared&&initialIds.size()==(mbeqJointSmoke?8U:
            (protectedP2Owner||existingInstanceSmoke||defaultChainSmoke||mbeqApplySmoke)?7U:6U));
        const auto initialProcessedId=session.selector.processed_realization_id();
        QVERIFY(initialProcessedId);
        const auto initialSmokeHash=canonicalVmSmoke?
            app::internal::native_pcm_sha256(initialPcm->view()):QString{};
        if(canonicalVmSmoke)QVERIFY(initialSmokeHash.size()==64);
        const auto initialTerminal=session.masteringChainState->chain().instances().back();
        const auto protectedTerminalCurrent=[&]{
            if(!protectedP2Owner)return true;
            const auto& nodes=session.masteringChainState->chain().instances();
            const auto bindings=session.masteringChainState->execution_bindings();
            return nodes.size()==7U&&bindings.size()==7U&&nodes.back()==initialTerminal&&
                nodes.back().active()&&bindings.back()==initialBindings.back();
        };
        QVERIFY(protectedTerminalCurrent());
        QVERIFY(vm.can_start()&&!vm.busy()&&!vm.can_adopt());
        if(mixedOrdinaryMode){
            QVERIFY(vm.direct_admission_text().isEmpty());
            const auto stable=fanout.current_owner_snapshot();QVERIFY(stable);
            QVERIFY(!vm.startProduct(1.0,1.0,1.0,1.0,1.0));
            QVERIFY(!vm.start(1.0,1.0,1.0,1.0,1.0,0.0));
            QVERIFY(!vm.start_canonical_for_qualification(1.0,1.0,1.0,1.0,1.0,0.0));
            QVERIFY(!vm.busy()&&!vm.can_adopt()&&ids()==initialIds);
            QVERIFY(session.selector.processed_realization_snapshot()==initialPcm);
            const auto unchanged=fanout.current_owner_snapshot();
            QVERIFY(unchanged&&unchanged->epoch==stable->epoch);
            qInfo("Direct ordinary Product: legacy Amount dispatch refused before owner acquisition");
            // Invalid endpoints and playing transport must not acquire an
            // owner, silently stop playback, or mutate the accepted graph.
            QVERIFY(!vm.startDomain(-1)&&!vm.startDomain(4));
            const auto stableAmounts=session.project.auto_match_amounts();
            const auto stableOwner=fanout.current_owner_snapshot();QVERIFY(stableOwner);
            QVERIFY(session.selector.switch_to(app::AuditionTarget::PREPARED));
            session.transport.playOrResume();
            QVERIFY(session.transport.is_playing()&&!vm.can_start());
            QCOMPARE(vm.direct_admission_text(),QStringLiteral("Stop playback to start AutoMatch."));
            QVERIFY(!vm.startJoint());
            for(int domain=0;domain<4;++domain)QVERIFY(!vm.startDomain(domain));
            QVERIFY(session.transport.is_playing()&&!vm.busy()&&!vm.can_adopt());
            QVERIFY(ids()==initialIds&&session.masteringChainState->execution_bindings()==initialBindings);
            QVERIFY(session.selector.processed_realization_snapshot()==initialPcm);
            QCOMPARE(session.project.auto_match_amounts(),stableAmounts);
            const auto blockedOwner=fanout.current_owner_snapshot();QVERIFY(blockedOwner);
            QCOMPARE(blockedOwner->epoch,stableOwner->epoch);
            session.transport.stop();
            QVERIFY(!session.transport.is_playing()&&vm.can_start());
            QVERIFY(vm.direct_admission_text().isEmpty());
            qInfo("Direct ordinary Product: all five endpoints blocked while playing; owner and PCM unchanged");
            // PO CI445: the audible target must not govern eligibility
            // of a stopped search over the exact ordinary DSP graph.
            QVERIFY(session.selector.active_target()==app::AuditionTarget::PREPARED);
            for(const auto target:{app::AuditionTarget::PROCESSED,app::AuditionTarget::GOLD,app::AuditionTarget::PREPARED}){
                QVERIFY(session.selector.switch_to(target));
                QVERIFY(session.selector.active_target()==target);
                const auto transport=session.transport.playback_snapshot();
                QVERIFY(transport&&transport.value()->state==core::PlaybackState::STOPPED);
                QVERIFY2(vm.can_start(),qPrintable(vm.direct_admission_text()));
                QVERIFY(!vm.busy()&&!vm.can_adopt());
                QVERIFY(ids()==initialIds&&session.masteringChainState->execution_bindings()==initialBindings);
                QVERIFY(session.selector.prepared_realization_snapshot()==initialPrepared);
                QVERIFY(session.selector.processed_realization_snapshot()==initialPcm);
            }
            qInfo("Direct ordinary Product: stopped eligibility independent of PREPARED PROCESSED REFERENCE");
        }
        if(mbeqApplySmoke){
            QVERIFY(vm.endpoint_direct_mode()&&initialIds.size()==(mbeqJointSmoke?8U:7U));
            std::size_t bands=0U;
            if(mbeqJointSmoke){
                for(const auto& binding:initialBindings)
                    if(const auto* eq=std::get_if<dsp::MultiBandEqParameters>(&binding.parameters))
                        bands+=eq->bands().size();
                QCOMPARE(bands,std::size_t{27});
            }else{
            QVERIFY2(vm.startDomain(0),qPrintable(vm.error_text()));
            QTRY_VERIFY_WITH_TIMEOUT(!vm.busy(),600000);
            QVERIFY(ids()==initialIds&&session.masteringChainState->execution_bindings()==initialBindings);
            QVERIFY(session.selector.processed_realization_snapshot()==initialPcm);
            if(!vm.can_adopt()){
                const auto status=vm.status_text();
                QVERIFY2(status==QStringLiteral("NO ADMISSIBLE CANDIDATE")||
                    status==QStringLiteral("NO IMPROVING CANDIDATE")||
                    status==QStringLiteral("NO FINAL CANDIDATE")||
                    status==QStringLiteral("NO CORRECTION REQUIRED"),
                    qPrintable(status+QStringLiteral(" / ")+vm.error_text()+QStringLiteral("\n")+vm.failure_diagnostics_text()));
                QVERIFY2(!vm.failure_diagnostics_text().contains(QStringLiteral("Host terminal: verified_candidate")),
                    qPrintable(vm.failure_diagnostics_text()));
                qInfo("MBEQ Product Apply witness: outcome=no_candidate");
                qInfo("%s",qPrintable(vm.failure_diagnostics_text()));
                return;
            }
            QVERIFY2(vm.adopt(),qPrintable(vm.error_text()));
            QTRY_VERIFY_WITH_TIMEOUT(!vm.busy(),360000);
            QVERIFY2(vm.status_text()==QStringLiteral("NUMERICAL CHECK PASSED"),
                qPrintable(vm.status_text()+QStringLiteral(" / ")+vm.error_text()+QStringLiteral("\n")+vm.failure_diagnostics_text()));
            const auto accepted=session.masteringChainState->execution_bindings();
            const auto acceptedIds=ids();
            const auto actual=session.selector.processed_realization_snapshot();QVERIFY(actual&&actual!=initialPcm);
            const auto digest=app::internal::native_pcm_sha256(actual->view());QCOMPARE(digest.size(),qsizetype{64});
            const auto report=vm.verification_diagnostics_text();
            QVERIFY(report.contains(QStringLiteral("Canonical actual numerical: 27 bindings, proximity, M16, protected and stereo PASS")));
            QVERIFY(report.contains(QStringLiteral("PROCESSED native PCM SHA256: ")+digest));
            std::size_t modules=0U;
            for(const auto& binding:accepted){
                const auto* eq=std::get_if<dsp::MultiBandEqParameters>(&binding.parameters);
                if(!eq)continue;
                ++modules;bands+=eq->bands().size();
                const auto key=QString::fromStdString(binding.instance_id.to_string());
                session.adapterModel->selectModuleByInstanceId(key);
                const auto* editor=session.adapterModel->selected_module();
                QVERIFY(editor&&editor->instance_id()==key&&!editor->linked_read_only());
                QVERIFY(editor->eq_view_model()&&editor->eq_view_model()->is_multiband());
                QCOMPARE(editor->eq_view_model()->band_count(),static_cast<int>(eq->bands().size()));
            }
            const auto archive=dir.filePath(QStringLiteral("mbeq-product-apply.rgsml"));
            session.project.saveProjectAs(QUrl::fromLocalFile(archive));
            QVERIFY2(QFileInfo::exists(archive),qPrintable(session.project.error_message()));
            session.project.openProject(QUrl::fromLocalFile(archive));
            QVERIFY2(session.project.error_message().isEmpty(),qPrintable(session.project.error_message()));
            QVERIFY(ids()==acceptedIds&&session.masteringChainState->execution_bindings()==accepted);
            QVERIFY(M18ProductCompleteBinding::reconcile_after_product_mutation(controllers,fanout));
            session.previewController->request_preview();
            QTRY_VERIFY_WITH_TIMEOUT(session.project.private_m12_audition_publication()==
                app::ProjectSessionViewModel::M12AuditionPublication::ready,180000);
            const auto reopened=session.selector.processed_realization_snapshot();QVERIFY(reopened);
            QCOMPARE(app::internal::native_pcm_sha256(reopened->view()),digest);
            qInfo("MBEQ Product Apply witness: outcome=%s modules=%zu bands=%zu archive_pcm_exact=1",
                modules?"mbeq_applied":"other_dsp_applied",modules,bands);
            qInfo("%s",qPrintable(report));
            // CI302 established this positive blind witness. Repeating
            // the endpoint is a lifecycle regression, not a score target.
            // Every previously accepted MBEQ band is immutable; only an
            // independently qualified Tonal residual may append new IDs.
            if(!modules)return;
            }
            // Joint needs a genuinely supported four-domain fixture;
            // the 12s oracle remains a strictly positive Tonal regression.
            for(const int domain:{mbeqJointSmoke?-1:0}){
                const auto beforeBindings=session.masteringChainState->execution_bindings();
                const auto beforeIds=ids();
                const auto nodes=session.masteringChainState->chain().instances();
                const std::vector<dsp::ModuleInstance> beforeNodes(nodes.begin(),nodes.end());
                const auto beforePcm=session.selector.processed_realization_snapshot();QVERIFY(beforePcm);
                vm.refresh();
                QVERIFY2(domain==0?vm.startDomain(0):vm.startJoint(),qPrintable(vm.error_text()));
                QTRY_VERIFY_WITH_TIMEOUT(!vm.busy(),600000);
                QVERIFY(ids()==beforeIds&&session.masteringChainState->execution_bindings()==beforeBindings);
                QVERIFY(session.selector.processed_realization_snapshot()==beforePcm);
                const auto* label=domain==0?"Sequential-Tonal":"Joint";
                if(!vm.can_adopt()){
                    const auto status=vm.status_text();
                    QVERIFY2(status==QStringLiteral("NO ADMISSIBLE CANDIDATE")||
                        status==QStringLiteral("NO IMPROVING CANDIDATE")||
                        status==QStringLiteral("NO FINAL CANDIDATE")||
                        status==QStringLiteral("NO CORRECTION REQUIRED")||
                        (!mbeqJointSmoke&&status==QStringLiteral("OBJECTIVE UNAVAILABLE")),
                        qPrintable(status+QStringLiteral(" / ")+vm.error_text()+QStringLiteral("\n")+vm.failure_diagnostics_text()));
                    QVERIFY2(!vm.failure_diagnostics_text().contains(QStringLiteral("Host terminal: verified_candidate")),
                        qPrintable(vm.failure_diagnostics_text()));
                    qInfo("MBEQ retained Product %s: outcome=unchanged prior_bands_exact=1",label);
                    qInfo("%s",qPrintable(vm.failure_diagnostics_text()));
                    continue;
                }
                QVERIFY2(vm.adopt(),qPrintable(vm.error_text()));
                QTRY_VERIFY_WITH_TIMEOUT(!vm.busy(),360000);
                QVERIFY2(vm.status_text()==QStringLiteral("NUMERICAL CHECK PASSED"),
                    qPrintable(vm.status_text()+QStringLiteral(" / ")+vm.error_text()+QStringLiteral("\n")+vm.failure_diagnostics_text()));
                const auto next=session.masteringChainState->execution_bindings();
                const auto nextNodes=session.masteringChainState->chain().instances();
                std::size_t preserved=0U,appended=0U;
                for(std::size_t i=0;i<beforeBindings.size();++i){
                    const auto* prior=std::get_if<dsp::MultiBandEqParameters>(&beforeBindings[i].parameters);
                    if(!prior)continue;
                    const auto found=std::find_if(next.begin(),next.end(),[&](const auto& binding){
                        return binding.instance_id==beforeBindings[i].instance_id;
                    });
                    QVERIFY(found!=next.end());
                    const auto k=static_cast<std::size_t>(found-next.begin());
                    QVERIFY(nextNodes[k]==beforeNodes[i]);
                    const auto* now=std::get_if<dsp::MultiBandEqParameters>(&found->parameters);
                    QVERIFY(now&&now->bands().size()>=prior->bands().size()&&now->bands().size()<=32U);
                    QVERIFY(std::equal(prior->bands().begin(),prior->bands().end(),now->bands().begin()));
                    preserved+=prior->bands().size();appended+=now->bands().size()-prior->bands().size();
                }
                QVERIFY(preserved>=bands);
                const auto pcm=session.selector.processed_realization_snapshot();QVERIFY(pcm&&pcm!=beforePcm);
                const auto hash=app::internal::native_pcm_sha256(pcm->view());
                QVERIFY(vm.verification_diagnostics_text().contains(QStringLiteral("PROCESSED native PCM SHA256: ")+hash));
                qInfo("MBEQ retained Product %s: outcome=applied prior_bands_exact=1 preserved=%zu appended=%zu",
                    label,preserved,appended);
            }
            const auto finalBindings=session.masteringChainState->execution_bindings();
            const auto finalIds=ids();
            const auto finalPcm=session.selector.processed_realization_snapshot();QVERIFY(finalPcm);
            const auto finalDigest=app::internal::native_pcm_sha256(finalPcm->view());
            const auto finalArchive=dir.filePath(QStringLiteral("mbeq-product-retained.rgsml"));
            session.project.saveProjectAs(QUrl::fromLocalFile(finalArchive));
            QVERIFY2(QFileInfo::exists(finalArchive),qPrintable(session.project.error_message()));
            session.project.openProject(QUrl::fromLocalFile(finalArchive));
            QVERIFY2(session.project.error_message().isEmpty(),qPrintable(session.project.error_message()));
            QVERIFY(ids()==finalIds&&session.masteringChainState->execution_bindings()==finalBindings);
            QVERIFY(M18ProductCompleteBinding::reconcile_after_product_mutation(controllers,fanout));
            session.previewController->request_preview();
            QTRY_VERIFY_WITH_TIMEOUT(session.project.private_m12_audition_publication()==
                app::ProjectSessionViewModel::M12AuditionPublication::ready,180000);
            const auto finalReadback=session.selector.processed_realization_snapshot();QVERIFY(finalReadback);
            QCOMPARE(app::internal::native_pcm_sha256(finalReadback->view()),finalDigest);
            qInfo("MBEQ retained Product archive: exact IDs bindings PCM PASS route=%s",mbeqJointSmoke?"Joint":"Sequential-Tonal");
            return;
        }
        if(defaultChainSmoke){
            QVERIFY(vm.endpoint_direct_mode()&&initialIds.size()==7U);
            const auto initialNodes=session.masteringChainState->chain().instances();
            QVERIFY(initialNodes.front().active()&&initialNodes[1].active());
            QVERIFY(initialNodes.back().user_bypass()&&session.masteringChainState->streaming_p2_preview_instance_id());
            // Unlike the physical Product, this fake originally wired
            // prepare_pcm but NOT handoff_pcm. Applying while PROCESSED
            // is selected must exercise the replacement sink, not evade it.
            session.transport.set_pcm_prepare_handler([&session](
                audio::AudioBufferView view,std::shared_ptr<const void> lease,
                std::optional<core::RealizationId> id)->core::Status {
                if(!lease||!id||!id->value||view.frame_count().value()<=0)
                    return core::Status::failure(core::Error{core::ErrorCode::InvalidState,
                        "DEFAULT_CHAIN_TEST_PREPARE_REQUIRES_PROCESSED"});
                session.observed->state=core::PlaybackState::STOPPED;
                session.observed->position=view.absolute_start_frame();
                session.observed->duration=view.frame_count();
                session.observed->audibleRealization={core::AudibleHandoffPhase::NEW,id};
                return core::Status::success();
            });
            const auto processedHandoffs=std::make_shared<unsigned>(0U);
            session.transport.set_pcm_handoff_handler([&session,processedHandoffs](
                audio::AudioBufferView view,std::shared_ptr<const void> lease,
                std::optional<core::RealizationId> id)->core::Status {
                const auto current=session.observed->snapshot();
                if(!lease||!id||!id->value||!current||!current.value()->duration||
                   current.value()->state!=core::PlaybackState::STOPPED||
                   current.value()->audibleRealization.phase!=core::AudibleHandoffPhase::NEW||
                   current.value()->audibleRealization.realizationId!=session.selector.processed_realization_id()||
                   current.value()->audibleRealization.realizationId==id||
                   current.value()->position<view.absolute_start_frame()||
                   current.value()->position>view.absolute_end_frame()||
                   view.frame_count().value()<=0)
                    return core::Status::failure(core::Error{core::ErrorCode::InvalidState,
                        "DEFAULT_CHAIN_TEST_HANDOFF_REQUIRES_CURRENT_PROCESSED"});
                session.observed->duration=view.frame_count();
                session.observed->audibleRealization={core::AudibleHandoffPhase::NEW,id};
                ++*processedHandoffs;
                return core::Status::success();
            });
            QVERIFY(session.selector.switch_to(app::AuditionTarget::PROCESSED));
            QCOMPARE(session.observed->audibleRealization.realizationId,initialProcessedId);
            QVERIFY2(vm.startDomain(0),qPrintable(vm.error_text()));
            QTRY_VERIFY_WITH_TIMEOUT(!vm.busy(),180000);
            QVERIFY(ids()==initialIds&&session.masteringChainState->execution_bindings()==initialBindings);
            QVERIFY(session.selector.processed_realization_snapshot()==initialPcm);
            if(vm.can_adopt()){
                QVERIFY2(vm.adopt(),qPrintable(vm.error_text()));
                QTRY_VERIFY_WITH_TIMEOUT(!vm.busy(),180000);
                QVERIFY2(vm.status_text()==QStringLiteral("NUMERICAL CHECK PASSED"),
                    qPrintable(vm.status_text()+QStringLiteral(" / ")+vm.error_text()+QStringLiteral("\n")+vm.failure_diagnostics_text()));
                QVERIFY(vm.can_copy_verification_diagnostics());
                QVERIFY(*processedHandoffs>=1U);
                QVERIFY(session.selector.processed_realization_id()!=initialProcessedId);
                QCOMPARE(session.observed->audibleRealization.realizationId,session.selector.processed_realization_id());
                qInfo("Physical-like default seven-DSP Tonal: actual numerical PASS");
            }else{
                QVERIFY2((vm.status_text()==QStringLiteral("NO ADMISSIBLE CANDIDATE")||vm.status_text()==QStringLiteral("NO IMPROVING CANDIDATE")||vm.status_text()==QStringLiteral("NO FINAL CANDIDATE"))||
                    vm.status_text()==QStringLiteral("NO CORRECTION REQUIRED"),
                    qPrintable(vm.status_text()+QStringLiteral(" / ")+vm.error_text()+QStringLiteral("\n")+vm.failure_diagnostics_text()));
                QVERIFY(!vm.can_copy_verification_diagnostics());
                qInfo("Physical-like default seven-DSP Tonal: legitimate measured negative; Fixed retained");
            }
            return;
        }
        if(mixedOrdinaryMusic){
            QVERIFY(vm.endpoint_direct_mode()&&!canonicalVmSmoke&&!protectedP2Owner&&!canonicalProductEndpoint);
            const auto initialDigest=app::internal::native_pcm_sha256(initialPcm->view());
            QVERIFY(initialDigest.size()==64);
            const auto graphDigest=[&]()->QString {
                const auto registry=session.masteringChainState->registry_snapshot();
                if(!registry)return {};
                const auto bytes=a::m10_frozen::exact_native_graph_content(
                    session.masteringChainState->chain(),session.masteringChainState->execution_bindings(),*registry);
                if(!bytes||bytes->empty())return {};
                return QString::fromStdString(core::sha256_hex(std::as_bytes(std::span{*bytes})));
            };
            const auto initialGraph=graphDigest();QCOMPARE(initialGraph.size(),qsizetype{64});
            qInfo("Mixed ordinary music: initial PCM=%s slots=%zu",qPrintable(initialDigest),initialIds.size());
            qInfo("Mixed ordinary graph: initial SHA256=%s",qPrintable(initialGraph));
            // One changed-path qualification on the pinned musical pair.
            // Joint and subsequent Sequential are distinct user actions,
            // not two independent legacy optimizer campaigns.
            // The opt-in Sequential campaign uses real accepted Product
            // graphs across five user actions, not independent Fixed owners.
            const std::vector<int> domainActions=sequentialMusic?
                (loudnessFirst?std::vector<int>{3,0,1,2,0}:std::vector<int>{0,1,2,3,0}):std::vector<int>{-1,0};
            const std::array<const char*,4> domainNames{"Tonal","Dynamics","Stereo","Loudness"};
            std::size_t actionOrdinal=0U;
            for(const auto domain:domainActions) {
                ++actionOrdinal;
                const auto beforeIds=ids();
                const auto beforeBindings=session.masteringChainState->execution_bindings();
                const auto beforeNodes=session.masteringChainState->chain().instances();
                const std::vector<dsp::ModuleInstance> beforeInstances(beforeNodes.begin(),beforeNodes.end());
                const auto beforePcm=session.selector.processed_realization_snapshot();QVERIFY(beforePcm);
                const auto beforeDigest=app::internal::native_pcm_sha256(beforePcm->view());
                const std::string phaseNameStorage=sequentialMusic?
                    "Sequential-"+std::to_string(actionOrdinal)+"-"+domainNames[static_cast<std::size_t>(domain)]:
                    (domain<0?"Joint":"Sequential-Tonal");
                const auto* phaseName=phaseNameStorage.c_str();
                const auto priorGraph=graphDigest();QCOMPARE(priorGraph.size(),qsizetype{64});
                QVERIFY(domain<0?vm.startJoint():vm.startDomain(domain));
                QTRY_VERIFY_WITH_TIMEOUT(!vm.busy(),1500000);
                QVERIFY(ids()==beforeIds&&session.masteringChainState->execution_bindings()==beforeBindings);
                QVERIFY(session.selector.processed_realization_snapshot()==beforePcm);
                QCOMPARE(graphDigest(),priorGraph);
                if(!vm.can_adopt()) {
                    const auto status=vm.status_text();
                    // A host-verified proposal must not silently become
                    // a musical no-candidate result at the live-owner seam.
                    if(sequentialV2) {
                        const auto failure=vm.failure_diagnostics_text();
                        QVERIFY2(!failure.contains(QStringLiteral("Host terminal: verified_candidate")),
                            qPrintable(status+QStringLiteral(" / ")+vm.error_text()+QStringLiteral("\n")+failure));
                    }
                    if(sequentialMusic&&status==QStringLiteral("OBJECTIVE UNAVAILABLE")){
                        QVERIFY(vm.error_text()==QStringLiteral("L3_CANONICAL_OBJECTIVE_UNAVAILABLE"));
                        QVERIFY(!vm.can_copy_verification_diagnostics());
                        qInfo("Mixed ordinary music %s: outcome=objective_unavailable unchanged PCM=%s scores=unavailable,unavailable,unavailable,unavailable,unavailable slots=%zu",
                            phaseName,qPrintable(beforeDigest),beforeIds.size());
                        qInfo("Mixed ordinary graph %s: before=%s after=%s elapsed=%s",phaseName,
                            qPrintable(priorGraph),qPrintable(graphDigest()),qPrintable(vm.elapsed_time_text()));
                        qInfo("Mixed ordinary music negative diagnostics:\n%s",qPrintable(vm.failure_diagnostics_text()));
                        continue;
                    }
                    QVERIFY2((status==QStringLiteral("NO ADMISSIBLE CANDIDATE")||status==QStringLiteral("NO IMPROVING CANDIDATE")||status==QStringLiteral("NO FINAL CANDIDATE"))||
                        status==QStringLiteral("NO CORRECTION REQUIRED"),
                        qPrintable(status+QStringLiteral(" / ")+vm.error_text()+QStringLiteral("\n")+vm.failure_diagnostics_text()));
                    const auto global=vm.global_unchanged_match();
                    QCOMPARE(global.size(),qsizetype{5});
                    QVERIFY(global.front().toMap().value(QStringLiteral("requestedDomainCount")).toUInt()==4U);
                    QStringList scores;
                    for(const auto& item:global){
                        const auto row=item.toMap();
                        scores.append(row.value(QStringLiteral("available")).toBool()?
                            QString::number(row.value(QStringLiteral("achieved")).toDouble(),'g',17):
                            QStringLiteral("unavailable"));
                    }
                    qInfo("Mixed ordinary music %s: outcome=%s unchanged PCM=%s scores=%s slots=%zu",phaseName,
                        status==QStringLiteral("NO CORRECTION REQUIRED")?"no_correction":"no_candidate",
                        qPrintable(beforeDigest),qPrintable(scores.join(QLatin1Char(','))),beforeIds.size());
                    qInfo("Mixed ordinary graph %s: before=%s after=%s elapsed=%s",phaseName,
                        qPrintable(priorGraph),qPrintable(graphDigest()),qPrintable(vm.elapsed_time_text()));
                    qInfo("Mixed ordinary music negative diagnostics:\n%s",qPrintable(vm.failure_diagnostics_text()));
                    continue;
                }
                QVERIFY(vm.adopt());
                QTRY_VERIFY_WITH_TIMEOUT(!vm.busy(),600000);
                QVERIFY2(vm.status_text()==QStringLiteral("NUMERICAL CHECK PASSED"),
                    qPrintable(vm.status_text()+QStringLiteral(" / ")+vm.error_text()));
                const auto afterIds=ids();
                const auto afterBindings=session.masteringChainState->execution_bindings();
                const auto afterNodes=session.masteringChainState->chain().instances();
                QVERIFY(afterIds.size()>=beforeIds.size()&&afterBindings.size()==afterIds.size());
                // Independent explicit family oracle for all four buttons.
                // Do not call direct_endpoint_permissions() here: the
                // integration witness must detect errors in that policy too.
                const auto familyAllowed=[domain](can::Slot slot){
                    switch(domain){
                    case 0:return slot==can::Slot::peq||slot==can::Slot::dynamic_eq;
                    case 1:return slot==can::Slot::dynamic_eq||slot==can::Slot::transient||slot==can::Slot::compressor;
                    case 2:return slot==can::Slot::peq||slot==can::Slot::stereo;
                    case 3:return slot==can::Slot::input_gain||slot==can::Slot::p2;
                    default:return domain==-1;
                    }
                };
                for(std::size_t k=0;k<afterNodes.size();++k){
                    const auto prior=std::find_if(beforeInstances.begin(),beforeInstances.end(),[&](const auto& node){
                        return node.instance_id()==afterNodes[k].instance_id();
                    });
                    if(prior!=beforeInstances.end()){
                        const auto priorIndex=static_cast<std::size_t>(prior-beforeInstances.begin());
                        if(*prior==afterNodes[k]&&beforeBindings[priorIndex]==afterBindings[k])continue;
                    }
                    const auto slot=can::slot_for_type(afterNodes[k].module_type_id());
                    QVERIFY2(slot&&familyAllowed(*slot),"Direct button changed an unrequested DSP family");
                }
                if(afterIds.size()==beforeIds.size()){
                    QVERIFY(afterIds==beforeIds);
                    if(domain==0)for(std::size_t k=0;k<afterNodes.size();++k) {
                        if(beforeBindings[k]==afterBindings[k])continue;
                        const auto slot=can::slot_for_type(afterNodes[k].module_type_id());
                        QVERIFY(slot==can::Slot::peq||slot==can::Slot::dynamic_eq);
                    }
                }else {
                    std::size_t retained=0U;
                    for(std::size_t k=0;k<afterNodes.size();++k){
                        if(retained<beforeInstances.size()&&afterNodes[k].instance_id()==beforeInstances[retained].instance_id()){
                            QVERIFY(afterNodes[k]==beforeInstances[retained]&&afterBindings[k]==beforeBindings[retained]);
                            ++retained;
                        }else if(domain==0){
                            const auto slot=can::slot_for_type(afterNodes[k].module_type_id());
                            QVERIFY(slot==can::Slot::peq||slot==can::Slot::dynamic_eq);
                        }
                    }
                    QCOMPARE(retained,beforeInstances.size());
                }
                const auto afterPcm=session.selector.processed_realization_snapshot();QVERIFY(afterPcm);
                const auto digest=app::internal::native_pcm_sha256(afterPcm->view());QVERIFY(digest.size()==64);
                const auto global=vm.global_actual_match();QCOMPARE(global.size(),qsizetype{5});
                QCOMPARE(global.front().toMap().value(QStringLiteral("requestedDomainCount")).toUInt(),4U);
                QStringList scores;
                for(const auto& item:global){
                    const auto row=item.toMap();
                    scores.append(row.value(QStringLiteral("available")).toBool()?
                        QString::number(row.value(QStringLiteral("achieved")).toDouble(),'g',17):
                        QStringLiteral("unavailable"));
                }
                const auto report=vm.verification_diagnostics_text();
                QVERIFY(report.contains(QStringLiteral("Engine route: shared ordinary search")));
                QVERIFY(report.contains(QStringLiteral("Canonical actual numerical: 27 bindings, proximity, M16, protected and stereo PASS")));
                QVERIFY(report.contains(QStringLiteral("PROCESSED native PCM SHA256: ")+digest));
                qInfo("Mixed ordinary music %s: outcome=actual_numerical_pass PCM=%s scores=%s slots=%zu",
                    phaseName,qPrintable(digest),qPrintable(scores.join(QLatin1Char(','))),afterIds.size());
                const auto acceptedGraph=graphDigest();QCOMPARE(acceptedGraph.size(),qsizetype{64});
                QVERIFY(acceptedGraph!=priorGraph);
                qInfo("Mixed ordinary graph %s: before=%s after=%s elapsed=%s",phaseName,
                    qPrintable(priorGraph),qPrintable(acceptedGraph),qPrintable(vm.elapsed_time_text()));
                qInfo("Mixed ordinary music verification:\n%s",qPrintable(report));
            }
            const auto finalGraph=graphDigest();QCOMPARE(finalGraph.size(),qsizetype{64});
            const auto finalNodes=session.masteringChainState->chain().instances();
            const std::vector<dsp::ModuleInstance> finalInstances(finalNodes.begin(),finalNodes.end());
            const auto finalIds=ids();
            const auto finalBindings=session.masteringChainState->execution_bindings();
            const auto finalPcm=session.selector.processed_realization_snapshot();QVERIFY(finalPcm);
            const auto finalDigest=app::internal::native_pcm_sha256(finalPcm->view());
            const auto archive=dir.filePath(QStringLiteral("mixed-ordinary-music.rgsml"));
            session.project.saveProjectAs(QUrl::fromLocalFile(archive));
            QVERIFY2(QFileInfo::exists(archive),qPrintable(session.project.error_message()));
            const auto disk=load_project(archive);QVERIFY(disk);
            const auto& mixedDocument=disk.value()->document();
            QVERIFY(std::none_of(mixedDocument.chains.begin(),mixedDocument.chains.end(),[](const auto& chain){
                return chain.segment=="REF_LINKED";
            }));
            session.project.openProject(QUrl::fromLocalFile(archive));
            QVERIFY2(session.project.error_message().isEmpty(),qPrintable(session.project.error_message()));
            QVERIFY(ids()==finalIds&&session.masteringChainState->execution_bindings()==finalBindings);
            const auto reopenedNodes=session.masteringChainState->chain().instances();
            QVERIFY(std::equal(reopenedNodes.begin(),reopenedNodes.end(),finalInstances.begin(),finalInstances.end()));
            QVERIFY(M18ProductCompleteBinding::reconcile_after_product_mutation(controllers,fanout));
            session.previewController->request_preview();
            QTRY_VERIFY_WITH_TIMEOUT(session.project.private_m12_audition_publication()==
                app::ProjectSessionViewModel::M12AuditionPublication::ready,180000);
            const auto reopenedMixed=session.selector.processed_realization_snapshot();QVERIFY(reopenedMixed);
            QCOMPARE(app::internal::native_pcm_sha256(reopenedMixed->view()),finalDigest);
            qInfo("Mixed ordinary music: archive reopened exact IDs bindings PCM=%s",qPrintable(finalDigest));
            const auto reopenedGraph=graphDigest();QCOMPARE(reopenedGraph.size(),qsizetype{64});
            // Exact typed identity includes revision. Record both revisions'
            // digests without treating archive carrier revision as a metric.
            qInfo("Mixed ordinary graph: archive before=%s reopened=%s nodes bindings and PCM identical",
                qPrintable(finalGraph),qPrintable(reopenedGraph));
            return;
        }
        if(existingInstanceSmoke){
            QVERIFY(vm.endpoint_direct_mode());
            // Only the extra Gain is active. The original primary Gain
            // stays bypassed; Sequential must update the extra by ID.
            const auto priorNodes=session.masteringChainState->chain().instances();
            const std::vector<dsp::ModuleInstance> existingPriorInstances(priorNodes.begin(),priorNodes.end());
            QVERIFY(existingPriorInstances.front().user_bypass()&&existingPriorInstances.back().active());
            // This is a new, unsaved live expanded ordinary graph. The
            // existing leased baseline already carries the primary IDs and
            // was independently restored by current_snapshot().
            QVERIFY(!QFileInfo::exists(baseline));
            QVERIFY(session.project.private_canonical_clean_route_available(mixedOrdinaryMode));
            QVERIFY2(vm.startDomain(3),qPrintable(vm.error_text()+QStringLiteral("\n")+vm.failure_diagnostics_text()));
            QTRY_VERIFY_WITH_TIMEOUT(!vm.busy(),180000);
            QVERIFY2(vm.can_adopt(),qPrintable(vm.status_text()+QStringLiteral(" / ")+vm.error_text()+QStringLiteral("\n")+vm.failure_diagnostics_text()));
            QVERIFY(ids()==initialIds&&session.masteringChainState->execution_bindings()==initialBindings);
            QVERIFY(session.selector.processed_realization_snapshot()==initialPcm);
            if(mixedOrdinarySmoke)
                QVERIFY(vm.review_text().contains(QStringLiteral("Update: gain"))||
                    vm.review_text().contains(QStringLiteral("Add:")));
            else {
                QVERIFY(vm.review_text().contains(QStringLiteral("Update: gain")));
                QVERIFY(!vm.review_text().contains(QStringLiteral("Add:")));
            }
            QVERIFY(vm.adopt());
            QTRY_VERIFY_WITH_TIMEOUT(!vm.busy(),180000);
            QVERIFY2(vm.status_text()==QStringLiteral("NUMERICAL CHECK PASSED"),
                qPrintable(vm.status_text()+QStringLiteral(" / ")+vm.error_text()));
            QVERIFY(vm.can_copy_verification_diagnostics());
            const auto acceptedIds=ids();
            const auto acceptedBindings=session.masteringChainState->execution_bindings();
            const auto acceptedNodes=session.masteringChainState->chain().instances();
            QCOMPARE(acceptedBindings.size(),acceptedNodes.size());
            if(acceptedIds==initialIds) {
                for(std::size_t i=0;i<acceptedNodes.size();++i){
                    QVERIFY(acceptedNodes[i]==existingPriorInstances[i]);
                    if(i+1U<acceptedNodes.size())QVERIFY(acceptedBindings[i]==initialBindings[i]);
                }
                QVERIFY(acceptedBindings.back()!=initialBindings.back());
            }else{
                QVERIFY(mixedOrdinarySmoke&&acceptedIds.size()>initialIds.size());
                std::size_t retained=0U;
                for(std::size_t i=0;i<acceptedNodes.size();++i) {
                    if(retained<existingPriorInstances.size()&&acceptedNodes[i].instance_id()==existingPriorInstances[retained].instance_id()){
                        QVERIFY(acceptedNodes[i]==existingPriorInstances[retained]&&acceptedBindings[i]==initialBindings[retained]);
                        ++retained;
                    }else{
                        const auto editorId=QString::fromStdString(acceptedNodes[i].instance_id().to_string());
                        session.adapterModel->selectModuleByInstanceId(editorId);
                        const auto* editor=session.adapterModel->selected_module();
                        QVERIFY(editor&&editor->instance_id()==editorId&&!editor->linked_read_only()&&editor->bypass_supported());
                    }
                }
                QCOMPARE(retained,existingPriorInstances.size());
            }
            const auto acceptedPcm=session.selector.processed_realization_snapshot();
            QVERIFY(acceptedPcm&&acceptedPcm!=initialPcm);
            const auto acceptedDigest=app::internal::native_pcm_sha256(acceptedPcm->view());
            QVERIFY(acceptedDigest.size()==64);
            const auto global=vm.global_actual_match();
            QCOMPARE(global.size(),qsizetype{5});
            QCOMPARE(global.front().toMap().value(QStringLiteral("requestedDomainCount")).toUInt(),4U);
            QVERIFY(global.back().toMap().value(QStringLiteral("available")).toBool());
            const auto report=vm.verification_diagnostics_text();
            if(mixedOrdinarySmoke){
                QVERIFY(report.contains(QStringLiteral("Engine route: shared ordinary search; existing seeds=2; additive seeds=")));
                QVERIFY(!report.contains(QStringLiteral("additive seeds=0")));
            }else QVERIFY(report.contains(QStringLiteral("Engine route: existing ordinary instances; no additions")));
            QVERIFY(report.contains(QStringLiteral("Canonical actual numerical: 27 bindings, proximity, M16, protected and stereo PASS")));
            QVERIFY(report.contains(QStringLiteral("PROCESSED native PCM SHA256: ")+acceptedDigest));
            if(mixedOrdinarySmoke)qInfo("Mixed ordinary Sequential: actual numerical PASS both sources PCM=%s",qPrintable(acceptedDigest));
            else qInfo("Existing-instance Sequential: actual numerical PASS stable IDs no additions PCM=%s",qPrintable(acceptedDigest));
            // A second direct action uses the last accepted ordinary graph.
            // A bounded negative result is valid; never require an invented
            // improvement. If another candidate is offered, cancel review.
            QVERIFY(vm.startDomain(3));
            QTRY_VERIFY_WITH_TIMEOUT(!vm.busy(),180000);
            if(vm.can_adopt()){
                vm.cancel();
                QVERIFY(vm.status_text()==QStringLiteral("CANCELLED")&&!vm.can_adopt());
                QVERIFY(vm.global_review_match().isEmpty()&&vm.global_actual_match().isEmpty());
                const auto retained=vm.global_unchanged_match();
                QCOMPARE(retained.size(),qsizetype{5});
                QCOMPARE(retained.front().toMap().value(QStringLiteral("requestedDomainCount")).toUInt(),4U);
                // Rejecting a review returns to the measured accepted
                // Fixed, not to the proposed candidate's percentages.
                for(qsizetype i=0;i<retained.size();++i){
                    const auto old=global.at(i).toMap(),now=retained.at(i).toMap();
                    QCOMPARE(now.value(QStringLiteral("available")),old.value(QStringLiteral("available")));
                    if(old.value(QStringLiteral("available")).toBool())
                        QVERIFY(std::abs(now.value(QStringLiteral("achieved")).toDouble()-
                            old.value(QStringLiteral("achieved")).toDouble())<1e-8);
                }
            }
            else QVERIFY2((vm.status_text()==QStringLiteral("NO ADMISSIBLE CANDIDATE")||vm.status_text()==QStringLiteral("NO IMPROVING CANDIDATE")||vm.status_text()==QStringLiteral("NO FINAL CANDIDATE"))||
                vm.status_text()==QStringLiteral("NO CORRECTION REQUIRED"),
                qPrintable(vm.status_text()+QStringLiteral(" / ")+vm.failure_diagnostics_text()));
            QVERIFY(ids()==acceptedIds&&session.masteringChainState->execution_bindings()==acceptedBindings);
            QVERIFY(session.selector.processed_realization_snapshot()==acceptedPcm);
            const auto existingArchive=dir.filePath(QStringLiteral("existing-instance-sequential.rgsml"));
            session.project.saveProjectAs(QUrl::fromLocalFile(existingArchive));
            QVERIFY2(QFileInfo::exists(existingArchive),qPrintable(session.project.error_message()));
            const auto savedExisting=load_project(existingArchive);QVERIFY(savedExisting);
            const auto& existingDocument=savedExisting.value()->document();
            QVERIFY(std::none_of(existingDocument.chains.begin(),existingDocument.chains.end(),[](const auto& chain){
                return chain.segment=="REF_LINKED";
            }));
            session.project.openProject(QUrl::fromLocalFile(existingArchive));
            QVERIFY2(session.project.error_message().isEmpty(),qPrintable(session.project.error_message()));
            QVERIFY(ids()==acceptedIds&&session.masteringChainState->execution_bindings()==acceptedBindings);
            QVERIFY(M18ProductCompleteBinding::reconcile_after_product_mutation(controllers,fanout));
            session.previewController->request_preview();
            QTRY_VERIFY_WITH_TIMEOUT(session.project.private_m12_audition_publication()==
                app::ProjectSessionViewModel::M12AuditionPublication::ready,180000);
            const auto reopenedExisting=session.selector.processed_realization_snapshot();QVERIFY(reopenedExisting);
            QCOMPARE(app::internal::native_pcm_sha256(reopenedExisting->view()),acceptedDigest);
            if(mixedOrdinarySmoke)qInfo("Mixed ordinary Sequential: subsequent Fixed retained and archive reopened exact IDs bindings PCM");
            else qInfo("Existing-instance Sequential: subsequent Fixed retained and archive reopened exact IDs bindings PCM");
            // The existing-instance-only witness has not materialized P2.
            // A user can install it on this saved expanded project without
            // another SaveAs before the next ordinary AutoMatch action.
            if(!mixedOrdinarySmoke){
                QVERIFY(!session.masteringChainState->streaming_p2_preview_instance_id());
                const auto p2Id=dsp::ModuleInstanceId::from_uuid(
                    *core::Uuid::parse("e6200000-0000-4000-8000-000000000006").value());
                const auto p2Params=dsp::StreamingTruePeakLimiterParameters::create(-1.0,0.0,2);
                QVERIFY(p2Id&&p2Params);
                QVERIFY(session.masteringChainState->acquire_manual_p2(*p2Id.value(),*p2Params.value()));
                session.adapterModel->refreshFromAuthority();
                QVERIFY(M18ProductCompleteBinding::reconcile_after_product_mutation(controllers,fanout));
                session.previewController->request_preview();
                QTRY_VERIFY_WITH_TIMEOUT(session.project.private_m12_audition_publication()==
                    app::ProjectSessionViewModel::M12AuditionPublication::ready,180000);
                auto expectedIds=acceptedIds;
                expectedIds.push_back(p2Id.value()->uuid());
                QVERIFY(ids()==expectedIds);
                QVERIFY(session.project.private_canonical_clean_route_available());
                const auto extended=session.project.capture_private_m12_search_baseline(false);
                QVERIFY2(extended,extended?"":extended.error()->message().c_str());
                const auto restored=can::stage_expanded_ordinary_project_restore(*extended.value(),
                    session.masteringChainState->registry_snapshot());
                QVERIFY(restored&&restored->execution_bindings()==session.masteringChainState->execution_bindings());
                QVERIFY(restored->streaming_p2_preview_instance_id()==std::optional<dsp::ModuleInstanceId>{*p2Id.value()});
                qInfo("Existing-instance Sequential: user installed P2 after expanded reopen; next Fixed admitted without SaveAs");
            }
            return;
        }
        if(qEnvironmentVariableIntValue("RGSML_L3_LEGACY_ORDINARY_RECOVERY")==1){
            // One historical-WAV search on the actual owner, not a second
            // singleton search or the entire unrelated canonical campaign.
            QVERIFY(fullTrackBenchmark&&!canonicalVmSmoke&&!protectedP2Owner&&!canonicalProductEndpoint);
            const auto priorNodes=session.masteringChainState->chain().instances();
            const std::vector<dsp::ModuleInstance> legacyPriorInstances(priorNodes.begin(),priorNodes.end());
            QVERIFY(vm.startProduct(0.8,0.9,0.85,0.95,0.9));
            QTRY_VERIFY_WITH_TIMEOUT(!vm.busy(),2400000);
            QVERIFY(ids()==initialIds&&session.masteringChainState->execution_bindings()==initialBindings);
            QVERIFY(session.selector.processed_realization_snapshot()==initialPcm);
            QVERIFY2(vm.can_adopt(),qPrintable(vm.status_text()+QStringLiteral(" / ")+vm.error_text()+QStringLiteral("\n")+vm.failure_diagnostics_text()));
            QVERIFY(vm.adopt());
            QTRY_VERIFY_WITH_TIMEOUT(!vm.busy(),600000);
            QVERIFY2(vm.status_text()==QStringLiteral("NUMERICAL CHECK PASSED"),
                qPrintable(vm.status_text()+QStringLiteral(" / ")+vm.error_text()));
            QVERIFY(vm.can_copy_verification_diagnostics());
            QVERIFY(!session.previewController->has_private_m12_product_preview_ticket());
            const auto nodes=session.masteringChainState->chain().instances();
            const auto appliedBindings=session.masteringChainState->execution_bindings();
            QVERIFY(nodes.size()>legacyPriorInstances.size()&&nodes.size()==appliedBindings.size());
            std::size_t old=0;
            for(std::size_t i=0;i<nodes.size();++i){
                const auto& node=nodes[i];
                QVERIFY(node.owner()==dsp::ModuleOwner::USER&&node.link_state()==dsp::ModuleLinkState::UNLINKED);
                if(old<legacyPriorInstances.size()&&node.instance_id()==legacyPriorInstances[old].instance_id()){
                    QVERIFY(node==legacyPriorInstances[old]&&appliedBindings[i]==initialBindings[old]);++old;
                }else{
                    const auto legacyEditorId=QString::fromStdString(node.instance_id().to_string());
                    session.adapterModel->selectModuleByInstanceId(legacyEditorId);
                    const auto* editor=session.adapterModel->selected_module();
                    QVERIFY(editor&&editor->instance_id()==legacyEditorId&&!editor->linked_read_only()&&editor->bypass_supported());
                }
            }
            QCOMPARE(old,legacyPriorInstances.size());
            const auto recoveredP2=session.masteringChainState->streaming_p2_preview_instance_id();
            if(recoveredP2){
                const auto p2EditorId=QString::fromStdString(recoveredP2->to_string());
                session.adapterModel->selectModuleByInstanceId(p2EditorId);
                const auto* p2Editor=session.adapterModel->selected_module();
                QVERIFY(p2Editor&&p2Editor->instance_id()==p2EditorId&&
                    p2Editor->editor_content_key()==QStringLiteral("STREAMING_TRUE_PEAK_LIMITER")&&
                    p2Editor->bypass_supported()&&!p2Editor->linked_read_only());
                qInfo("Legacy ordinary recovery: real editable streaming limiter ID=%s",qPrintable(p2EditorId));
            }
            const auto actual=session.selector.processed_realization_snapshot();QVERIFY(actual&&actual!=initialPcm);
            const auto digest=app::internal::native_pcm_sha256(actual->view());QVERIFY(digest.size()==64);
            const auto report=vm.verification_diagnostics_text();
            QVERIFY(report.contains(QStringLiteral("PROCESSED native PCM SHA256: ")+digest));
            QVERIFY(report.contains(QStringLiteral("Canonical actual numerical: 27 bindings, proximity, M16, protected and stereo PASS")));
            const auto measured=vm.achieved_match();QCOMPARE(measured.size(),qsizetype{5});
            QStringList scores;
            for(const auto& item:measured){
                const auto row=item.toMap();
                QVERIFY(row.value(QStringLiteral("available")).toBool());
                const auto value=row.value(QStringLiteral("achieved")).toDouble();
                QVERIFY(std::isfinite(value));
                scores.append(QString::number(value,'g',17));
            }
            const auto added=nodes.size()-legacyPriorInstances.size();
            qInfo("Legacy ordinary recovery: actual numerical PASS added=%zu pcm=%s scores=%s",
                added,qPrintable(digest),qPrintable(scores.join(QLatin1Char(','))));
            qInfo("Legacy ordinary recovery verification:\n%s",qPrintable(report));
            const auto appliedIds=ids();
            const auto archive=dir.filePath(QStringLiteral("legacy-ordinary-recovery.rgsml"));
            session.project.saveProjectAs(QUrl::fromLocalFile(archive));
            QVERIFY2(QFileInfo::exists(archive),qPrintable(session.project.error_message()));
            const auto disk=load_project(archive);QVERIFY(disk);
            const auto& legacyArchiveDocument=disk.value()->document();
            QVERIFY(std::none_of(legacyArchiveDocument.chains.begin(),legacyArchiveDocument.chains.end(),[](const auto& chain){return chain.segment=="REF_LINKED";}));
            session.project.openProject(QUrl::fromLocalFile(archive));
            QVERIFY2(session.project.error_message().isEmpty(),qPrintable(session.project.error_message()));
            QVERIFY(ids()==appliedIds&&session.masteringChainState->execution_bindings()==appliedBindings);
            QVERIFY(M18ProductCompleteBinding::reconcile_after_product_mutation(controllers,fanout));
            session.previewController->request_preview();
            QTRY_VERIFY_WITH_TIMEOUT(session.project.private_m12_audition_publication()==
                app::ProjectSessionViewModel::M12AuditionPublication::ready,180000);
            const auto reopened=session.selector.processed_realization_snapshot();QVERIFY(reopened);
            QCOMPARE(app::internal::native_pcm_sha256(reopened->view()),digest);
            qInfo("Legacy ordinary recovery: archive reopened exact IDs, bindings and PCM");
            if(recoveredP2){
                session.adapterModel->selectModuleByInstanceId(QString::fromStdString(recoveredP2->to_string()));
                auto* recoveredEditor=qobject_cast<app::StreamingTruePeakPreviewModuleAdapter*>(
                    session.adapterModel->selected_module());
                QVERIFY(recoveredEditor&&!recoveredEditor->bypass());
                const auto originalParams=session.masteringChainState->streaming_p2_preview_parameters();
                recoveredEditor->setBypass(true);
                QVERIFY(session.masteringChainState->streaming_p2_preview_instance_id()==recoveredP2);
                QVERIFY(session.masteringChainState->streaming_p2_preview_parameters()==originalParams);
                QVERIFY(ids()==appliedIds);
                QVERIFY(session.masteringChainState->is_bypassed(*recoveredP2).value()&&
                    *session.masteringChainState->is_bypassed(*recoveredP2).value());
                qInfo("Legacy ordinary recovery: streaming limiter bypass retains real ID and parameters");
            }
            return;
        }
        if(canonicalProductEndpoint){
            // Deliberate full-Amount real Product experiment, not the
            // isolated diagnostic and not another synthetic GUI suite.
            // Every pair starts on its own neutral ordinary owner.
            qInfo("Canonical Product endpoint configuration total=100 tonal=100 dynamics=100 stereo=100 loudness=100 ceiling_db_tp=0");
            QVERIFY(vm.startProduct(1.0,1.0,1.0,1.0,1.0));
            QTRY_VERIFY_WITH_TIMEOUT(!vm.busy(),900000);
            QVERIFY(ids()==initialIds&&session.masteringChainState->execution_bindings()==initialBindings);
            QVERIFY(session.selector.processed_realization_snapshot()==initialPcm);
            QVERIFY(session.selector.prepared_realization_snapshot()==initialPrepared);
            if(!vm.can_adopt()){
                const auto status=vm.status_text();
                QVERIFY2(status==QStringLiteral("NO CORRECTION REQUIRED")||
                         (status==QStringLiteral("NO ADMISSIBLE CANDIDATE")||status==QStringLiteral("NO IMPROVING CANDIDATE")||status==QStringLiteral("NO FINAL CANDIDATE")),
                         qPrintable(status+QStringLiteral(" / ")+vm.error_text()));
                QVERIFY(vm.achieved_match().isEmpty()&&!vm.can_copy_verification_diagnostics());
                const auto unchanged=vm.global_unchanged_match();
                // This is authenticated Fixed reporting, not an Apply receipt.
                QCOMPARE(unchanged.size(),qsizetype{5});
                QCOMPARE(unchanged.front().toMap().value(QStringLiteral("requestedDomainCount")).toUInt(),4U);
                QVERIFY(vm.global_actual_match().isEmpty()&&vm.global_review_match().isEmpty());
                qInfo("Canonical Product endpoint negative diagnostics:\n%s",qPrintable(vm.failure_diagnostics_text()));
                qInfo("Canonical Product endpoint outcome=%s",status==QStringLiteral("NO CORRECTION REQUIRED")?
                    "fixed_already_satisfies":"no_qualified_candidate");
                return;
            }
            QVERIFY(vm.adopt());
            QTRY_VERIFY_WITH_TIMEOUT(!vm.busy(),360000);
            QCOMPARE(vm.status_text(),QStringLiteral("NUMERICAL CHECK PASSED"));
            QVERIFY(vm.can_copy_verification_diagnostics());
            QVERIFY(ids()==initialIds&&protectedTerminalCurrent());
            QVERIFY(session.selector.prepared_realization_snapshot()==initialPrepared);
            const auto actual=session.selector.processed_realization_snapshot();
            QVERIFY(actual&&actual!=initialPcm);
            const auto digest=app::internal::native_pcm_sha256(actual->view());
            QVERIFY(digest.size()==64);
            const auto measured=vm.achieved_match();
            QCOMPARE(measured.size(),qsizetype{5});
            QStringList scores;
            for(const auto& item:measured){
                const auto row=item.toMap();
                QCOMPARE(row.value(QStringLiteral("requested")).toDouble(),100.0);
                scores.append(row.value(QStringLiteral("available")).toBool()?
                    QString::number(row.value(QStringLiteral("achieved")).toDouble(),'g',17):
                    QStringLiteral("unavailable"));
            }
            const auto report=vm.verification_diagnostics_text();
            QVERIFY(report.contains(QStringLiteral("PROCESSED native PCM SHA256: ")+digest));
            QVERIFY(report.contains(QStringLiteral("Canonical actual numerical: 27 bindings, proximity, M16, protected and stereo PASS")));
            qInfo("Canonical Product endpoint verification:\n%s",qPrintable(report));
            qInfo("Canonical Product endpoint actual pcm=%s scores=%s",qPrintable(digest),
                qPrintable(scores.join(QLatin1Char(','))));
            qInfo("Canonical Product endpoint outcome=actual_numerical_pass");
            return;
        }
        const auto epoch=fanout.current_owner_snapshot();
        QVERIFY(epoch);
        QVERIFY(session.project.private_canonical_clean_route_available());
        const auto afterAdmission=fanout.current_owner_snapshot();
        QVERIFY(afterAdmission&&afterAdmission->epoch==epoch->epoch);
        qInfo("Canonical VM checkpoint: initial owner and route admitted");
        QVERIFY(!vm.startProduct(0.0,0.90,0.85,0.95,0.90));
        const auto afterZero=fanout.current_owner_snapshot();
        QVERIFY(afterZero&&afterZero->epoch==epoch->epoch);
        QVERIFY(!vm.busy()&&ids()==initialIds&&session.selector.processed_realization_snapshot()==initialPcm);
        QVERIFY(!vm.startProduct(0.8,0.0,0.0,0.0,0.0));
        const auto tiny=(std::numeric_limits<double>::denorm_min)();
        QVERIFY(!vm.startProduct(tiny,0.125,0.0,0.0,0.0));
        QVERIFY(vm.error_text().contains(QStringLiteral("underflow")));
        const auto afterTiny=fanout.current_owner_snapshot();
        QVERIFY(afterTiny&&afterTiny->epoch==epoch->epoch);
        QVERIFY(!vm.busy()&&ids()==initialIds&&session.selector.processed_realization_snapshot()==initialPcm);
        QVERIFY(!vm.adopt());
        QVERIFY(vm.startProduct(0.8,0.9,0.85,0.95,0.9));
        QVERIFY(vm.busy()&&vm.can_cancel()&&vm.breathing_active()&&!vm.can_adopt());
        QVERIFY(!vm.startProduct(0.8,0.9,0.85,0.95,0.9));
        qInfo("Canonical VM checkpoint: first search dispatched");
        vm.cancel();
        QTRY_VERIFY_WITH_TIMEOUT(!vm.busy(),180000);
        qInfo("Canonical VM checkpoint: cancellation joined");
        QCOMPARE(vm.status_text(),QStringLiteral("CANCELLED"));
        QVERIFY(ids()==initialIds&&session.selector.processed_realization_snapshot()==initialPcm);
        if(canonicalVmSmoke){
            bool nestedStart=false;
            QCOMPARE(refreshWithReentry([&]{nestedStart=vm.startProduct(0.8,0.9,0.85,0.95,0.9);}),1U);
            QVERIFY(!nestedStart);
            QVERIFY(!vm.breathing_active()&&!vm.can_cancel());
            const auto stableEpoch=fanout.current_owner_snapshot();
            QVERIFY(stableEpoch);
            QVERIFY(!vm.startDomain(-1));
            QVERIFY(!vm.startDomain(4));
            if(qEnvironmentVariableIntValue("RGSML_L3_LEGACY_ORDINARY_RECOVERY")!=1){
                QVERIFY(!vm.startJoint());
                QVERIFY(!vm.startDomain(0));
                QVERIFY(vm.error_text().contains(QStringLiteral("ordinary recovery route")));
            }
            const auto afterInvalidDomain=fanout.current_owner_snapshot();
            QVERIFY(afterInvalidDomain&&afterInvalidDomain->epoch==stableEpoch->epoch);
            QVERIFY(!vm.busy()&&!vm.can_adopt()&&ids()==initialIds);
            QVERIFY(session.selector.processed_realization_snapshot()==initialPcm);
            QVERIFY(!vm.startProduct(-0.1,0.9,0.85,0.95,0.9));
            QVERIFY(!vm.startProduct(1.0,1.01,0.85,0.95,0.9));
            QVERIFY(!vm.startProduct(1.0,0.9,std::numeric_limits<double>::quiet_NaN(),0.95,0.9));
            // Every Amount input is independently validated before any owner
            // acquisition, not just Total or a single representative domain.
            const std::array<double,5> invalidAmounts{
                -0.01,1.01,std::numeric_limits<double>::quiet_NaN(),
                std::numeric_limits<double>::infinity(),
                -std::numeric_limits<double>::infinity()};
            for(std::size_t slot=0;slot<5U;++slot){
                for(const auto invalid:invalidAmounts){
                    std::array<double,5> values{0.8,0.9,0.85,0.95,0.9};
                    values[slot]=invalid;
                    QVERIFY(!vm.startProduct(values[0],values[1],values[2],values[3],values[4]));
                    const auto rejectedOwner=fanout.current_owner_snapshot();
                    QVERIFY(rejectedOwner&&rejectedOwner->epoch==stableEpoch->epoch);
                    QVERIFY(!vm.busy()&&!vm.can_adopt()&&!vm.breathing_active());
                    QVERIFY(session.selector.processed_realization_snapshot()==initialPcm);
                    QVERIFY(ids()==initialIds);
                }
            }
            qInfo("Canonical ViewModel smoke invalid Amount matrix Fs=%u slots=5 cases=25",static_cast<unsigned>(nativeRateHz));
            const auto afterInvalidSettings=fanout.current_owner_snapshot();
            QVERIFY(afterInvalidSettings&&afterInvalidSettings->epoch==stableEpoch->epoch);
            QVERIFY(!vm.busy()&&!vm.breathing_active()&&!vm.can_cancel());
            QVERIFY(vm.can_start()&&!vm.can_adopt()&&vm.achieved_match().isEmpty());
            QVERIFY(!vm.can_undo()&&!vm.can_redo());
            QVERIFY(vm.verification_diagnostics_text().isEmpty());
            QVERIFY(!vm.can_copy_verification_diagnostics());
            QVERIFY(session.selector.prepared_realization_snapshot()==initialPrepared);
            QVERIFY(session.selector.processed_realization_snapshot()==initialPcm);
            QVERIFY(session.masteringChainState->execution_bindings()==initialBindings);
            QCOMPARE(initialPcm->view().format().sample_rate().value(),static_cast<std::int64_t>(nativeRateHz));
            QCOMPARE(initialPcm->view().frame_count().value(),benchmarkSourceFrames);
            QCOMPARE(initialPcm->view().format().channel_count(),stereoSmoke?2U:1U);
            if(stereoSmoke){
                const auto left=initialPcm->view().channel(0U);
                const auto right=initialPcm->view().channel(1U);
                QVERIFY(left&&right);
                const auto leftSamples=*left.value();
                const auto rightSamples=*right.value();
                QVERIFY(leftSamples.size()==rightSamples.size()&&!leftSamples.empty());
                QVERIFY(!std::equal(leftSamples.begin(),leftSamples.end(),rightSamples.begin()));
                qInfo("Canonical ViewModel stereo smoke Fs=%u channels=2 frames=%lld",
                    static_cast<unsigned>(nativeRateHz),static_cast<long long>(benchmarkSourceFrames));
            }
            const auto pcmHash=app::internal::native_pcm_sha256(initialPcm->view());
            QCOMPARE(pcmHash,initialSmokeHash);
            QCOMPARE(session.selector.processed_realization_id(),initialProcessedId);
            qInfo("Canonical ViewModel smoke native Fs=%u frames=%lld slots=%zu PCM SHA256=%s",
                static_cast<unsigned>(nativeRateHz),static_cast<long long>(benchmarkSourceFrames),
                initialIds.size(),qPrintable(pcmHash));
            qInfo("Canonical ViewModel smoke: owner, zero, busy, cancellation and unchanged ordinary PCM");
            // Owner-level persistence at each native rate after a cancelled
            // operation: no detached solver graph or historical result may
            // enter the ordinary project archive.
            const QVariantList smokeAmounts{60,71,82,93,54};
            QVERIFY(session.project.setAutoMatchAmounts(smokeAmounts));
            // Rejected persistence writes must leave the five user
            // preferences intact before the native-rate archive transaction.
            for(qsizetype slot=0;slot<smokeAmounts.size();++slot){
                for(const QVariant& invalid:QVariantList{-1,101,0.5}){
                    auto rejected=smokeAmounts;
                    rejected[slot]=invalid;
                    QVERIFY(!session.project.setAutoMatchAmounts(rejected));
                    QCOMPARE(session.project.auto_match_amounts(),smokeAmounts);
                }
            }
            QVERIFY(!session.project.setAutoMatchAmounts(QVariantList{60,71,82,93}));
            QCOMPARE(session.project.auto_match_amounts(),smokeAmounts);
            QVERIFY(session.selector.processed_realization_snapshot()==initialPcm);
            QVERIFY(ids()==initialIds&&session.masteringChainState->execution_bindings()==initialBindings);
            const auto smokePath=dir.filePath(QStringLiteral("canonical-rate-smoke.rgsml"));
            session.project.saveProjectAs(QUrl::fromLocalFile(smokePath));
            QVERIFY2(QFileInfo::exists(smokePath),qPrintable(session.project.error_message()));
            const auto smokeArchive=load_project(smokePath);
            QVERIFY(smokeArchive);
            const auto persistedAmounts=a::read_project_amounts(smokeArchive.value()->document().extensions);
            QVERIFY(persistedAmounts&&persistedAmounts.value()->has_value());
            QVERIFY(persistedAmounts.value()->value()==(a::ProjectAmounts{60,71,82,93,54}));
            const auto& archiveChains=smokeArchive.value()->document().chains;
            QVERIFY(std::none_of(archiveChains.begin(),archiveChains.end(),[](const auto& chain){
                return chain.segment=="REF_LINKED";
            }));
            session.project.openProject(QUrl::fromLocalFile(smokePath));
            QVERIFY2(session.project.error_message().isEmpty(),qPrintable(session.project.error_message()));
            QTRY_COMPARE_WITH_TIMEOUT(vm.status_text(),QStringLiteral("READY"),10000);
            QCOMPARE(session.project.auto_match_amounts(),smokeAmounts);
            QCOMPARE(session.source.sample_rate_hz(),static_cast<qint64>(nativeRateHz));
            QCOMPARE(rate.master_rate_hz(),static_cast<qint64>(nativeRateHz));
            QVERIFY(ids()==initialIds);
            QVERIFY(session.masteringChainState->execution_bindings()==initialBindings);
            QVERIFY(!vm.can_adopt()&&!vm.can_undo()&&!vm.can_redo());
            QVERIFY(vm.achieved_match().isEmpty()&&vm.verification_diagnostics_text().isEmpty());
            QVERIFY(M18ProductCompleteBinding::reconcile_after_product_mutation(controllers,fanout));
            session.previewController->request_preview();
            QTRY_VERIFY_WITH_TIMEOUT(session.project.private_m12_audition_publication()==
                app::ProjectSessionViewModel::M12AuditionPublication::ready,180000);
            const auto smokeReopened=session.selector.processed_realization_snapshot();
            QVERIFY(smokeReopened);
            QVERIFY(smokeReopened->view().format()==initialPcm->view().format());
            QCOMPARE(app::internal::native_pcm_sha256(smokeReopened->view()),initialSmokeHash);
            QVERIFY(vm.can_start()&&!vm.busy());
            // The product route must remain unavailable while transport
            // is playing, including after a saved project is reopened.
            QVERIFY(session.selector.switch_to(app::AuditionTarget::PREPARED));
            session.transport.playOrResume();
            QVERIFY(session.transport.is_playing());
            QVERIFY(!session.project.private_canonical_clean_route_available());
            QVERIFY(!vm.startProduct(0.8,0.9,0.85,0.95,0.9));
            QVERIFY(!vm.busy()&&!vm.can_adopt());
            QVERIFY(!vm.breathing_active()&&!vm.can_cancel());
            QVERIFY(vm.achieved_match().isEmpty()&&vm.verification_diagnostics_text().isEmpty());
            QVERIFY(session.transport.is_playing());
            QVERIFY(session.selector.processed_realization_snapshot()==smokeReopened);
            QCOMPARE(app::internal::native_pcm_sha256(smokeReopened->view()),initialSmokeHash);
            QVERIFY(ids()==initialIds&&session.masteringChainState->execution_bindings()==initialBindings);
            QCOMPARE(session.project.auto_match_amounts(),smokeAmounts);
            session.transport.stop();
            QVERIFY(!session.transport.is_playing());
            QVERIFY(session.project.private_canonical_clean_route_available());
            qInfo("Canonical ViewModel smoke archive Fs=%u restored amounts and ordinary PCM SHA256=%s",
                static_cast<unsigned>(nativeRateHz),qPrintable(initialSmokeHash));
            if(editorSmoke){
                // Toggle each real ordinary adapter and prove that the typed
                // chain, rather than a detached visual state, owns bypass.
                for(std::size_t slot=0;slot<initialIds.size();++slot){
                    const auto& node=session.masteringChainState->chain().instances()[slot];
                    const auto instance=QString::fromStdString(node.instance_id().to_string());
                    const bool originalBypass=node.user_bypass();
                    session.adapterModel->selectModuleByInstanceId(instance);
                    auto* adapter=session.adapterModel->selected_module();
                    QVERIFY(adapter&&adapter->instance_id()==instance&&adapter->bypass_supported());
                    QVERIFY(!adapter->linked_read_only());
                    QCOMPARE(adapter->bypass(),originalBypass);
                    adapter->setBypass(!originalBypass);
                    session.adapterModel->selectModuleByInstanceId(instance);
                    adapter=session.adapterModel->selected_module();
                    QVERIFY(adapter);
                    QCOMPARE(adapter->bypass(),!originalBypass);
                    QCOMPARE(session.masteringChainState->chain().instances()[slot].user_bypass(),!originalBypass);
                    QVERIFY(ids()==initialIds&&!vm.can_adopt()&&!vm.can_undo()&&!vm.can_redo());
                    QVERIFY(vm.achieved_match().isEmpty()&&vm.verification_diagnostics_text().isEmpty());
                    QTRY_VERIFY_WITH_TIMEOUT(session.project.private_m12_audition_publication()==
                        app::ProjectSessionViewModel::M12AuditionPublication::ready,180000);
                }
                qInfo("Canonical editor smoke: six ordinary bypass controls use actual typed owner");
                std::vector<bool> expectedBypass;
                for(const auto& node:session.masteringChainState->chain().instances())
                    expectedBypass.push_back(node.user_bypass());
                const bool gainBypass=session.gainViewModel->bypass();
                const double auditGain=session.gainViewModel->gain_db()==1.25?-1.25:1.25;
                QVERIFY(session.gainViewModel->setGainDb(auditGain));
                QCOMPARE(session.gainViewModel->gain_db(),auditGain);
                QCOMPARE(session.gainViewModel->bypass(),gainBypass);
                QTRY_VERIFY_WITH_TIMEOUT(session.project.private_m12_audition_publication()==
                    app::ProjectSessionViewModel::M12AuditionPublication::ready,180000);
                qInfo("Canonical editor smoke: Input Gain typed parameter mutation");
                session.eqViewModel->refreshFromAuthority();
                session.eqViewModel->selectBand(0);
                QVERIFY(session.eqViewModel->gain_applicable());
                const bool eqBypass=session.eqViewModel->bypass();
                const double auditEqGain=session.eqViewModel->gain()==2.25?-2.25:2.25;
                session.eqViewModel->setDraftGain(auditEqGain);
                QVERIFY(session.eqViewModel->commitDraft());
                QCOMPARE(session.eqViewModel->gain(),auditEqGain);
                QCOMPARE(session.eqViewModel->bypass(),eqBypass);
                QTRY_VERIFY_WITH_TIMEOUT(session.project.private_m12_audition_publication()==
                    app::ProjectSessionViewModel::M12AuditionPublication::ready,180000);
                qInfo("Canonical editor smoke: Parametric EQ typed parameter mutation");
                session.compViewModel->refreshFromAuthority();
                const bool compBypass=session.compViewModel->bypass();
                const double auditRatio=session.compViewModel->ratio()==2.5?3.5:2.5;
                session.compViewModel->setRatio(auditRatio);
                QCOMPARE(session.compViewModel->ratio(),auditRatio);
                QCOMPARE(session.compViewModel->bypass(),compBypass);
                QTRY_VERIFY_WITH_TIMEOUT(session.project.private_m12_audition_publication()==
                    app::ProjectSessionViewModel::M12AuditionPublication::ready,180000);
                qInfo("Canonical editor smoke: Compressor typed parameter mutation");
                const auto deInstance=session.masteringChainState->dynamic_eq_instance_id();
                QVERIFY(deInstance);
                const auto deIdText=QString::fromStdString(deInstance->to_string());
                session.adapterModel->selectModuleByInstanceId(deIdText);
                auto* auditDe=qobject_cast<app::ManualDynamicEqModuleAdapter*>(session.adapterModel->selected_module());
                QVERIFY(auditDe&&auditDe->manual_editable());
                const bool deBypass=auditDe->bypass();
                const auto deParams=session.masteringChainState->dynamic_eq_parameters();
                QVERIFY(deParams&&!deParams->bands().empty());
                const auto deBand=QString::fromStdString(deParams->bands().front().spec().band_id.to_string());
                const double auditDeGain=deParams->bands().front().spec().control.base_gain_db==1.5?-1.5:1.5;
                QVERIFY(auditDe->editBandNumber(deBand,QStringLiteral("gain"),auditDeGain));
                session.adapterModel->selectModuleByInstanceId(deIdText);
                auditDe=qobject_cast<app::ManualDynamicEqModuleAdapter*>(session.adapterModel->selected_module());
                QVERIFY(auditDe&&session.masteringChainState->dynamic_eq_parameters());
                QCOMPARE(auditDe->bypass(),deBypass);
                QCOMPARE(session.masteringChainState->dynamic_eq_parameters()->bands().front().spec().control.base_gain_db,auditDeGain);
                QTRY_VERIFY_WITH_TIMEOUT(session.project.private_m12_audition_publication()==
                    app::ProjectSessionViewModel::M12AuditionPublication::ready,180000);
                qInfo("Canonical editor smoke: Dynamic EQ typed parameter mutation");
                const auto tsInstance=session.masteringChainState->transient_shaper_instance_id();
                QVERIFY(tsInstance);
                const auto tsIdText=QString::fromStdString(tsInstance->to_string());
                session.adapterModel->selectModuleByInstanceId(tsIdText);
                auto* auditTs=qobject_cast<app::ManualTransientShaperModuleAdapter*>(session.adapterModel->selected_module());
                QVERIFY(auditTs&&auditTs->manual_editable());
                const bool tsBypass=auditTs->bypass();
                const double auditAttack=auditTs->attack_amount_db()==1.5?-1.5:1.5;
                QVERIFY(auditTs->setAttackAmountDb(auditAttack));
                session.adapterModel->selectModuleByInstanceId(tsIdText);
                auditTs=qobject_cast<app::ManualTransientShaperModuleAdapter*>(session.adapterModel->selected_module());
                QVERIFY(auditTs);
                QCOMPARE(auditTs->attack_amount_db(),auditAttack);
                QCOMPARE(auditTs->bypass(),tsBypass);
                QTRY_VERIFY_WITH_TIMEOUT(session.project.private_m12_audition_publication()==
                    app::ProjectSessionViewModel::M12AuditionPublication::ready,180000);
                qInfo("Canonical editor smoke: Transient Shaper typed parameter mutation");
                session.stereoViewModel->refreshFromAuthority();
                const bool stereoBypass=session.stereoViewModel->bypass();
                const double auditMid=session.stereoViewModel->mid_gain_db()==1.0?-1.0:1.0;
                QVERIFY(session.stereoViewModel->setDraftMidGainDb(auditMid));
                QVERIFY(session.stereoViewModel->commitDraft());
                QCOMPARE(session.stereoViewModel->mid_gain_db(),auditMid);
                QCOMPARE(session.stereoViewModel->bypass(),stereoBypass);
                QTRY_VERIFY_WITH_TIMEOUT(session.project.private_m12_audition_publication()==
                    app::ProjectSessionViewModel::M12AuditionPublication::ready,180000);
                QVERIFY(ids()==initialIds&&!vm.can_adopt()&&!vm.can_undo()&&!vm.can_redo());
                qInfo("Canonical editor smoke: Stereo M/S typed parameter mutation");
                const auto bypassBindings=session.masteringChainState->execution_bindings();
                const auto bypassPcm=session.selector.processed_realization_snapshot();
                QVERIFY(bypassPcm&&bypassPcm->view().format().channel_count()==2U);
                const auto bypassHash=app::internal::native_pcm_sha256(bypassPcm->view());
                QVERIFY(bypassHash.size()==64);
                for(std::size_t slot=0;slot<initialIds.size();++slot)
                    QCOMPARE(session.masteringChainState->chain().instances()[slot].user_bypass(),static_cast<bool>(expectedBypass[slot]));
                const auto bypassPath=dir.filePath(QStringLiteral("canonical-bypass-audit.rgsml"));
                session.project.saveProjectAs(QUrl::fromLocalFile(bypassPath));
                QVERIFY2(QFileInfo::exists(bypassPath),qPrintable(session.project.error_message()));
                const auto bypassArchive=load_project(bypassPath);
                QVERIFY(bypassArchive);
                const auto& bypassDoc=bypassArchive.value()->document();
                QVERIFY(bypassDoc.pipeline.masteringChainId);
                const auto savedChain=std::find_if(bypassDoc.chains.begin(),bypassDoc.chains.end(),[&](const auto& chain){
                    return chain.chainId==*bypassDoc.pipeline.masteringChainId;
                });
                QVERIFY(savedChain!=bypassDoc.chains.end()&&savedChain->modules.size()==initialIds.size());
                for(std::size_t slot=0;slot<initialIds.size();++slot){
                    QCOMPARE(savedChain->modules[slot].instanceId,initialIds[slot]);
                    QCOMPARE(savedChain->modules[slot].userBypass,static_cast<bool>(expectedBypass[slot]));
                }
                session.project.openProject(QUrl::fromLocalFile(bypassPath));
                QVERIFY2(session.project.error_message().isEmpty(),qPrintable(session.project.error_message()));
                QTRY_COMPARE_WITH_TIMEOUT(vm.status_text(),QStringLiteral("READY"),10000);
                QVERIFY(ids()==initialIds&&session.masteringChainState->execution_bindings()==bypassBindings);
                QCOMPARE(session.project.auto_match_amounts(),smokeAmounts);
                QCOMPARE(session.gainViewModel->gain_db(),auditGain);
                session.eqViewModel->selectBand(0);
                QCOMPARE(session.eqViewModel->gain(),auditEqGain);
                QCOMPARE(session.compViewModel->ratio(),auditRatio);
                QCOMPARE(session.stereoViewModel->mid_gain_db(),auditMid);
                QVERIFY(session.masteringChainState->dynamic_eq_parameters());
                QCOMPARE(session.masteringChainState->dynamic_eq_parameters()->bands().front().spec().control.base_gain_db,auditDeGain);
                session.adapterModel->selectModuleByInstanceId(tsIdText);
                const auto* reopenedTs=qobject_cast<app::ManualTransientShaperModuleAdapter*>(session.adapterModel->selected_module());
                QVERIFY(reopenedTs);
                QCOMPARE(reopenedTs->attack_amount_db(),auditAttack);
                qInfo("Canonical editor smoke: six ordinary typed parameter values restored by actual editors");
                for(std::size_t slot=0;slot<initialIds.size();++slot){
                    const auto& node=session.masteringChainState->chain().instances()[slot];
                    session.adapterModel->selectModuleByInstanceId(QString::fromStdString(node.instance_id().to_string()));
                    const auto* adapter=session.adapterModel->selected_module();
                    QVERIFY(adapter);
                    QCOMPARE(adapter->bypass(),static_cast<bool>(expectedBypass[slot]));
                    QCOMPARE(node.user_bypass(),static_cast<bool>(expectedBypass[slot]));
                }
                QVERIFY(M18ProductCompleteBinding::reconcile_after_product_mutation(controllers,fanout));
                session.previewController->request_preview();
                QTRY_VERIFY_WITH_TIMEOUT(session.project.private_m12_audition_publication()==
                    app::ProjectSessionViewModel::M12AuditionPublication::ready,180000);
                const auto reopenedBypass=session.selector.processed_realization_snapshot();
                QVERIFY(reopenedBypass);
                QCOMPARE(app::internal::native_pcm_sha256(reopenedBypass->view()),bypassHash);
                QVERIFY(!vm.can_adopt()&&!vm.can_undo()&&!vm.can_redo());
                qInfo("Canonical editor smoke: six bypass states persisted, identical typed bindings and native PCM");
                const auto stableRevision=session.masteringChainState->chain().revision();
                const auto stableOwner=fanout.current_owner_snapshot();
                QVERIFY(stableOwner);
                for(std::size_t slot=0;slot<initialIds.size();++slot){
                    const auto instance=QString::fromStdString(session.masteringChainState->chain().instances()[slot].instance_id().to_string());
                    session.adapterModel->selectModuleByInstanceId(instance);
                    auto* adapter=session.adapterModel->selected_module();
                    QVERIFY(adapter);
                    adapter->setBypass(adapter->bypass());
                    QCOMPARE(session.masteringChainState->chain().revision(),stableRevision);
                    const auto afterNoop=fanout.current_owner_snapshot();
                    QVERIFY(afterNoop&&afterNoop->epoch==stableOwner->epoch);
                    QVERIFY(session.selector.processed_realization_snapshot()==reopenedBypass);
                }
                qInfo("Canonical editor smoke: no-op bypass preserves chain revision, owner epoch and PCM");
                // Real sealed render sidecars, actual Product selector and
                // transport, with only the physical endpoint replaced by FakePlaybackService.
                const auto deActive=session.masteringChainState->is_bypassed(*deInstance);
                const auto tsActive=session.masteringChainState->is_bypassed(*tsInstance);
                QVERIFY(deActive&&tsActive&&!*deActive.value()&&!*tsActive.value());
                session.transport.set_pcm_prepare_handler([&session](audio::AudioBufferView view,
                    std::shared_ptr<const void>,std::optional<core::RealizationId> id){
                    session.observed->state=core::PlaybackState::STOPPED;
                    session.observed->position=view.absolute_start_frame();
                    session.observed->duration=view.frame_count();
                    session.observed->loop.reset();
                    session.observed->audibleRealization={};
                    if(id)session.observed->audibleRealization={core::AudibleHandoffPhase::NEW,id};
                    return core::Status::success();
                });
                QVERIFY(session.selector.switch_to(app::AuditionTarget::PREPARED));
                QVERIFY(session.selector.switch_to(app::AuditionTarget::PROCESSED));
                const auto activityId=session.selector.processed_realization_id();
                QVERIFY(activityId);
                const auto activity=[&](const QString& instance){
                    session.adapterModel->selectModuleByInstanceId(instance);
                    const auto* adapter=session.adapterModel->selected_module();
                    return adapter?adapter->linked_activity():QVariantMap{};
                };
                const auto activityFrame=core::FrameIndex{static_cast<std::int64_t>(nativeRateHz)*6};
                QVERIFY(session.transport.seek_source_frame(activityFrame));
                session.transport.playOrResume();
                QVERIFY(session.transport.is_playing());
                const auto deActivity=activity(deIdText);
                const auto tsActivity=activity(tsIdText);
                for(const auto& item:{deActivity,tsActivity}){
                    QVERIFY(item.value(QStringLiteral("available")).toBool());
                    QCOMPARE(item.value(QStringLiteral("realizationId")).toString(),QString::number(activityId->value));
                    QCOMPARE(item.value(QStringLiteral("sampleRateHz")).toInt(),static_cast<int>(nativeRateHz));
                    QCOMPARE(item.value(QStringLiteral("audibleFrame")).toDouble(),static_cast<double>(activityFrame.value()));
                    const auto buckets=item.value(QStringLiteral("buckets")).toList();
                    QVERIFY(!buckets.isEmpty());
                    for(const auto& bucket:buckets)
                        QVERIFY(bucket.toMap().value(QStringLiteral("frameEndExclusive")).toDouble()<=static_cast<double>(activityFrame.value()));
                }
                QVERIFY(deActivity.value(QStringLiteral("bandCount")).toInt()>0);
                QCOMPARE(tsActivity.value(QStringLiteral("bandCount")).toInt(),0);
                qInfo("Canonical editor smoke: actual Dynamic EQ and Transient Shaper Activity is current and audible-frame bounded");
                session.transport.pause();
                QCOMPARE(activity(deIdText).value(QStringLiteral("stateText")).toString(),QStringLiteral("PAUSED"));
                QCOMPARE(activity(tsIdText).value(QStringLiteral("stateText")).toString(),QStringLiteral("PAUSED"));
                // Exercise the real transport polling path, without exposing
                // its private refresh implementation just for a test.
                QSignalSpy clockChanges(&session.transport,&app::PlaybackTransportViewModel::linkedActivityClockChanged);
                QVERIFY(clockChanges.isValid());
                session.observed->audibleRealization={core::AudibleHandoffPhase::NEW,
                    core::RealizationId{activityId->value+1U}};
                QTRY_VERIFY_WITH_TIMEOUT(clockChanges.count()>0,2000);
                QVERIFY(activity(deIdText).isEmpty()&&activity(tsIdText).isEmpty());
                clockChanges.clear();
                session.observed->audibleRealization={};
                QTRY_VERIFY_WITH_TIMEOUT(clockChanges.count()>0,2000);
                QVERIFY(activity(deIdText).isEmpty()&&activity(tsIdText).isEmpty());
                clockChanges.clear();
                session.observed->audibleRealization={core::AudibleHandoffPhase::NEW,activityId};
                QTRY_VERIFY_WITH_TIMEOUT(clockChanges.count()>0,2000);
                QVERIFY(!activity(deIdText).isEmpty()&&!activity(tsIdText).isEmpty());
                QVERIFY(session.transport.seek_source_frame(core::FrameIndex{0}));
                QVERIFY(activity(deIdText).isEmpty()&&activity(tsIdText).isEmpty());
                QVERIFY(session.transport.seek_source_frame(activityFrame));
                QVERIFY(!activity(deIdText).isEmpty()&&!activity(tsIdText).isEmpty());
                session.transport.stop();
                QVERIFY(activity(deIdText).isEmpty()&&activity(tsIdText).isEmpty());
                QVERIFY(session.selector.switch_to(app::AuditionTarget::PREPARED));
                session.transport.playOrResume();
                QVERIFY(activity(deIdText).isEmpty()&&activity(tsIdText).isEmpty());
                session.transport.stop();
                qInfo("Canonical editor smoke: Activity invalidated on stale audible ID, missing handoff, seek zero, stop and PREPARED");
                // Extend the same owner/editor/archive fixture to the seventh
                // ordinary family. No second optimizer or music campaign.
                const auto p2Id=dsp::ModuleInstanceId::from_uuid(
                    *core::Uuid::parse("e6200000-0000-4000-8000-000000000006").value());
                const auto p2Defaults=dsp::StreamingTruePeakLimiterParameters::create(-1.0,0.0,2);
                QVERIFY(p2Id&&p2Defaults);
                QVERIFY(!session.masteringChainState->streaming_p2_preview_instance_id());
                QVERIFY(session.masteringChainState->acquire_manual_p2(*p2Id.value(),*p2Defaults.value()));
                session.adapterModel->refreshFromAuthority();
                QVERIFY(M18ProductCompleteBinding::reconcile_after_product_mutation(controllers,fanout));
                auto sevenIds=initialIds;
                sevenIds.push_back(p2Id.value()->uuid());
                QVERIFY(ids()==sevenIds);
                const auto p2Text=QString::fromStdString(p2Id.value()->to_string());
                session.adapterModel->selectModuleByInstanceId(p2Text);
                auto* p2Editor=qobject_cast<app::StreamingTruePeakPreviewModuleAdapter*>(session.adapterModel->selected_module());
                QVERIFY(p2Editor&&p2Editor->bypass_supported()&&!p2Editor->linked_read_only()&&!p2Editor->bypass());
                p2Editor->setDriveDb(1.25);
                session.adapterModel->selectModuleByInstanceId(p2Text);
                p2Editor=qobject_cast<app::StreamingTruePeakPreviewModuleAdapter*>(session.adapterModel->selected_module());
                QVERIFY(p2Editor&&!p2Editor->bypass());
                QCOMPARE(p2Editor->drive_db(),1.25);
                QCOMPARE(p2Editor->ceiling_db_tp(),-1.0);
                QCOMPARE(p2Editor->margin_percent(),2);
                const auto p2Edited=session.masteringChainState->streaming_p2_preview_parameters();
                QVERIFY(p2Edited);
                QCOMPARE(p2Edited->drive_db(),1.25);
                session.previewController->request_preview();
                QTRY_VERIFY_WITH_TIMEOUT(session.project.private_m12_audition_publication()==
                    app::ProjectSessionViewModel::M12AuditionPublication::ready,180000);
                const auto activeSeven=session.selector.processed_realization_snapshot();
                QVERIFY(activeSeven);
                const auto activeSevenHash=app::internal::native_pcm_sha256(activeSeven->view());
                QCOMPARE(activeSevenHash.size(),qsizetype{64});
                const auto sevenBindings=session.masteringChainState->execution_bindings();
                // Reacquire after asynchronous publication; a model refresh
                // may have replaced the selected adapter.
                session.adapterModel->selectModuleByInstanceId(p2Text);
                p2Editor=qobject_cast<app::StreamingTruePeakPreviewModuleAdapter*>(session.adapterModel->selected_module());
                QVERIFY(p2Editor&&!p2Editor->bypass());
                p2Editor->setBypass(true);
                QVERIFY(ids()==sevenIds);
                QVERIFY(session.masteringChainState->streaming_p2_preview_instance_id()==std::optional<dsp::ModuleInstanceId>{*p2Id.value()});
                QVERIFY(session.masteringChainState->streaming_p2_preview_parameters()==p2Edited);
                const auto p2Bypass=session.masteringChainState->is_bypassed(*p2Id.value());
                QVERIFY(p2Bypass&&*p2Bypass.value());
                QTRY_VERIFY_WITH_TIMEOUT(session.project.private_m12_audition_publication()==
                    app::ProjectSessionViewModel::M12AuditionPublication::ready,180000);
                const auto bypassSeven=session.selector.processed_realization_snapshot();
                QVERIFY(bypassSeven);
                const auto bypassSevenHash=app::internal::native_pcm_sha256(bypassSeven->view());
                QCOMPARE(bypassSevenHash.size(),qsizetype{64});
                const auto bypassSevenBindings=session.masteringChainState->execution_bindings();
                const auto sevenArchive=dir.filePath(QStringLiteral("canonical-seven-dsp-audit.rgsml"));
                session.project.saveProjectAs(QUrl::fromLocalFile(sevenArchive));
                QVERIFY2(QFileInfo::exists(sevenArchive),qPrintable(session.project.error_message()));
                session.project.openProject(QUrl::fromLocalFile(sevenArchive));
                QVERIFY2(session.project.error_message().isEmpty(),qPrintable(session.project.error_message()));
                QVERIFY(ids()==sevenIds&&session.masteringChainState->execution_bindings()==bypassSevenBindings);
                session.adapterModel->selectModuleByInstanceId(p2Text);
                p2Editor=qobject_cast<app::StreamingTruePeakPreviewModuleAdapter*>(session.adapterModel->selected_module());
                QVERIFY(p2Editor&&p2Editor->bypass());
                QCOMPARE(p2Editor->drive_db(),1.25);
                QCOMPARE(p2Editor->ceiling_db_tp(),-1.0);
                QCOMPARE(p2Editor->margin_percent(),2);
                QVERIFY(M18ProductCompleteBinding::reconcile_after_product_mutation(controllers,fanout));
                session.previewController->request_preview();
                QTRY_VERIFY_WITH_TIMEOUT(session.project.private_m12_audition_publication()==
                    app::ProjectSessionViewModel::M12AuditionPublication::ready,180000);
                const auto reopenedSeven=session.selector.processed_realization_snapshot();
                QVERIFY(reopenedSeven);
                QCOMPARE(app::internal::native_pcm_sha256(reopenedSeven->view()),bypassSevenHash);
                session.adapterModel->selectModuleByInstanceId(p2Text);
                p2Editor=qobject_cast<app::StreamingTruePeakPreviewModuleAdapter*>(session.adapterModel->selected_module());
                QVERIFY(p2Editor&&p2Editor->bypass());
                p2Editor->setBypass(false);
                QTRY_VERIFY_WITH_TIMEOUT(session.project.private_m12_audition_publication()==
                    app::ProjectSessionViewModel::M12AuditionPublication::ready,180000);
                const auto reenabledSeven=session.selector.processed_realization_snapshot();
                QVERIFY(reenabledSeven);
                QVERIFY(ids()==sevenIds&&session.masteringChainState->execution_bindings()==sevenBindings);
                QCOMPARE(app::internal::native_pcm_sha256(reenabledSeven->view()),activeSevenHash);
                qInfo("Canonical editor smoke: seventh ordinary P2 typed drive, bypass, archive and reenabled PCM PASS");
                return;
            }
            if(nativeRateHz==44100U){
                // Exercise project replacement while a search worker owns
                // the previous immutable capture. No event-loop pump may
                // install its review in the replacement project.
                QVERIFY(vm.startProduct(0.8,0.9,0.85,0.95,0.9));
                QVERIFY(vm.busy());
                bool boundaryObserved=false,boundaryClosed=false;
                const auto observer=QObject::connect(&session.project,
                    &app::ProjectSessionViewModel::autoMatchAmountsRestored,&vm,[&]{
                        boundaryObserved=true;
                        boundaryClosed=!vm.can_start()&&!vm.can_adopt()&&
                            vm.achieved_match().isEmpty()&&vm.search_preview_match().isEmpty()&&
                            vm.verification_diagnostics_text().isEmpty()&&
                            vm.status_text()==QStringLiteral("PROJECT CHANGED / RESETTING");
                    },Qt::DirectConnection);
                session.project.openProject(QUrl::fromLocalFile(smokePath));
                QObject::disconnect(observer);
                QVERIFY2(session.project.error_message().isEmpty(),qPrintable(session.project.error_message()));
                QVERIFY(boundaryObserved&&boundaryClosed);
                QTRY_VERIFY_WITH_TIMEOUT(!vm.busy()&&vm.status_text()==QStringLiteral("READY"),180000);
                QVERIFY(!vm.can_adopt()&&!vm.can_undo()&&!vm.can_redo());
                QVERIFY(vm.achieved_match().isEmpty()&&vm.verification_diagnostics_text().isEmpty());
                QVERIFY(M18ProductCompleteBinding::reconcile_after_product_mutation(controllers,fanout));
                session.previewController->request_preview();
                QTRY_VERIFY_WITH_TIMEOUT(session.project.private_m12_audition_publication()==
                    app::ProjectSessionViewModel::M12AuditionPublication::ready,180000);
                const auto replacement=session.selector.processed_realization_snapshot();
                QVERIFY(replacement&&replacement!=smokeReopened);
                QCOMPARE(app::internal::native_pcm_sha256(replacement->view()),initialSmokeHash);
                QVERIFY(ids()==initialIds&&session.masteringChainState->execution_bindings()==initialBindings);
                qInfo("Canonical ViewModel smoke active replacement: previous worker retired, identical saved PCM and no stale report");
            }
            return;
        }
        QVERIFY(vm.search_preview_match().isEmpty());
        bool sawCoherentPreview=false;
        qulonglong previousPreviewRevision=0;
        const auto previewObserver=QObject::connect(&vm,&app::AutoMatchViewModel::changed,&vm,[&]{
            const auto rows=vm.search_preview_match();
            if(rows.isEmpty())return;
            QCOMPARE(rows.size(),qsizetype{5});
            QVERIFY(vm.achieved_match().isEmpty());
            const auto first=rows.front().toMap();
            const auto revision=first.value(QStringLiteral("revision")).toULongLong();
            const auto phase=first.value(QStringLiteral("phase")).toString();
            QVERIFY(revision>0&&revision>=previousPreviewRevision);
            QVERIFY(phase==QStringLiteral("seed")||phase==QStringLiteral("idir"));
            double sum=0.0;
            bool complete=true;
            for(qsizetype i=0;i<rows.size();++i){
                const auto row=rows[i].toMap();
                QCOMPARE(row.value(QStringLiteral("revision")).toULongLong(),revision);
                QCOMPARE(row.value(QStringLiteral("phase")).toString(),phase);
                const bool available=row.value(QStringLiteral("available")).toBool();
                QCOMPARE(row.contains(QStringLiteral("rawPercentage")),available);
                if(available){
                    const double pct=row.value(QStringLiteral("rawPercentage")).toDouble();
                    QVERIFY(std::isfinite(pct));
                    if(i>0)sum+=pct;
                }else if(i>0)complete=false;
            }
            QCOMPARE(first.value(QStringLiteral("available")).toBool(),complete);
            if(complete)QVERIFY(std::abs(first.value(QStringLiteral("rawPercentage")).toDouble()-sum/4.0)<1e-8);
            previousPreviewRevision=revision;
            sawCoherentPreview=true;
        });
        QVERIFY(vm.startProduct(0.8,0.9,0.85,0.95,0.9));
        qInfo("Canonical VM checkpoint: second search dispatched");
        QTRY_VERIFY_WITH_TIMEOUT(!vm.busy(),900000);
        QObject::disconnect(previewObserver);
        QVERIFY(vm.search_preview_match().isEmpty());
        if(fullTrackBenchmark)QVERIFY(sawCoherentPreview);
        qInfo("Canonical VM checkpoint: second search joined");
        QVERIFY2(vm.can_adopt(),qPrintable(vm.status_text()+QStringLiteral(" / ")+vm.error_text()));
        qInfo("Canonical VM checkpoint: review admitted");
        const auto reviewText=vm.review_text();
        qInfo("Canonical VM checkpoint: review text built");
        const auto reviewMetrics=vm.review_metrics_text();
        qInfo("Canonical VM checkpoint: review metrics built");
        bool nestedApply=false;
        QCOMPARE(refreshWithReentry([&]{nestedApply=vm.adopt();}),1U);
        QVERIFY(!nestedApply);
        QVERIFY(vm.can_adopt()&&!vm.busy());
        QCOMPARE(vm.review_text(),reviewText);
        QCOMPARE(vm.review_metrics_text(),reviewMetrics);
        QVERIFY(!reviewText.isEmpty()&&!reviewMetrics.isEmpty());
        QVERIFY(!vm.review_text().contains(QStringLiteral("Add:")));
        QVERIFY(vm.achieved_match().isEmpty()&&!vm.can_undo()&&!vm.can_redo());
        QVERIFY(vm.verification_diagnostics_text().isEmpty());
        const auto globalReview=vm.global_review_match();
        QCOMPARE(globalReview.size(),qsizetype{5});
        QCOMPARE(globalReview.front().toMap().value(QStringLiteral("requestedDomainCount")).toUInt(),4U);
        QVERIFY(vm.global_actual_match().isEmpty());
        QVERIFY(ids()==initialIds&&session.masteringChainState->execution_bindings()==initialBindings);
        QVERIFY(session.selector.processed_realization_snapshot()==initialPcm);
        qInfo("Canonical ViewModel search: actual startProduct, cancellation, explicit review, no publication");
        QVERIFY(vm.adopt());
        qInfo("Canonical VM checkpoint: Apply dispatched");
        QTRY_VERIFY_WITH_TIMEOUT(!vm.busy(),360000);
        qInfo("Canonical VM checkpoint: verification joined");
        QCOMPARE(vm.status_text(),QStringLiteral("NUMERICAL CHECK PASSED"));
        QVERIFY(vm.can_copy_verification_diagnostics());
        QCOMPARE(vm.achieved_match().size(),qsizetype{5});
        QVERIFY(!vm.verification_note().isEmpty()&&ids()==initialIds);
        QVERIFY(!session.previewController->has_private_m12_product_preview_ticket());
        const auto appliedPcm=session.selector.processed_realization_snapshot();
        const auto appliedBindings=session.masteringChainState->execution_bindings();
        QVERIFY(appliedPcm&&appliedPcm!=initialPcm&&appliedBindings!=initialBindings);
        QVERIFY(protectedTerminalCurrent());
        QVERIFY(session.selector.prepared_realization_snapshot()==initialPrepared);
        const auto measuredAchieved=vm.achieved_match();
        const auto globalAchieved=vm.global_actual_match();
        QCOMPARE(globalAchieved.size(),qsizetype{5});
        QCOMPARE(globalAchieved.front().toMap().value(QStringLiteral("requestedDomainCount")).toUInt(),4U);
        for(qsizetype i=0;i<globalAchieved.size();++i){
            const auto actualRow=globalAchieved[i].toMap();
            const auto selectedRow=measuredAchieved[i].toMap();
            QCOMPARE(actualRow.value(QStringLiteral("available")),selectedRow.value(QStringLiteral("available")));
            QCOMPARE(actualRow.value(QStringLiteral("achieved")),selectedRow.value(QStringLiteral("achieved")));
        }
        QVERIFY(vm.global_review_match().isEmpty());
        {
            const auto verification=vm.verification_diagnostics_text();
            const auto actualDigest=app::internal::native_pcm_sha256(appliedPcm->view());
            QVERIFY(!actualDigest.isEmpty());
            QVERIFY(verification.contains(QStringLiteral("PROCESSED native PCM SHA256: ")+actualDigest));
            QVERIFY(verification.contains(QStringLiteral("not formal qualification")));
            QVERIFY(verification.contains(QStringLiteral("Canonical actual numerical: 27 bindings, proximity, M16, protected and stereo PASS")));
            const auto view=appliedPcm->view();
            const auto geometry=QStringLiteral("PCM binary64 native endian, channel-major; rate=%1 Hz; channels=%2; frames=%3")
                .arg(view.format().sample_rate().value()).arg(view.format().channel_count()).arg(view.frame_count().value());
            QVERIFY(verification.contains(geometry));
            QCOMPARE(view.format().sample_rate().value(),static_cast<std::int64_t>(nativeRateHz));
            QCOMPARE(view.format().channel_count(),sourceWav.audio_format().channel_count());
            QCOMPARE(view.frame_count().value(),benchmarkSourceFrames);
            QVERIFY(actualDigest.size()==64);
            qInfo("Canonical ViewModel Apply native Fs=%u channels=%zu frames=%lld PCM SHA256=%s",
                static_cast<unsigned>(nativeRateHz),static_cast<std::size_t>(view.format().channel_count()),
                static_cast<long long>(benchmarkSourceFrames),qPrintable(actualDigest));
            QVERIFY(verification.contains(QStringLiteral("Additional phases: 0 peak repair / 0 tonal gain")));
            if(verification.contains(QStringLiteral("IDIR: ")))
                QVERIFY(verification.contains(QStringLiteral("IDIR coupled gain: 0 proposed blocks, 0 dispatched blocks, 0 trials, 0 measured, 0 accepted")));
            static constexpr const char* domainNames[]={"Total","Tonal","Dynamics","Stereo","Loudness"};
            for(qsizetype i=0;i<measuredAchieved.size();++i){
                const auto row=measuredAchieved[i].toMap();
                const auto expected=QStringLiteral("%1: requested %2%, target %3%, achieved %4")
                    .arg(QString::fromLatin1(domainNames[i]))
                    .arg(row.value(QStringLiteral("requested")).toDouble(),0,'f',2)
                    .arg(row.value(QStringLiteral("target")).toDouble(),0,'f',2)
                    .arg(row.value(QStringLiteral("available")).toBool()?
                        QString::number(row.value(QStringLiteral("achieved")).toDouble(),'f',2)+QStringLiteral("%"):
                        QStringLiteral("unavailable"));
                QVERIFY(verification.contains(expected));
            }
            // QTEST_GUILESS_MAIN has no clipboard. The exact same report path is
            // used by the real Product GUI without requiring GUI services here.
            QVERIFY(!vm.copyVerificationDiagnostics());
        }
        bool nestedUndo=false;
        QCOMPARE(refreshWithReentry([&]{nestedUndo=vm.undo();}),1U);
        QVERIFY(!nestedUndo);
        QVERIFY(vm.can_copy_verification_diagnostics());
        QCOMPARE(vm.achieved_match(),measuredAchieved);
        QVERIFY(session.selector.processed_realization_snapshot()==appliedPcm);
        qInfo("Canonical ViewModel Apply: actual ordinary DSPs, five measured Achieved, no linked ticket");
        if(qEnvironmentVariableIntValue("RGSML_L3_CANONICAL_PRODUCT_PARITY")==1) {
            // Focused benchmark: stop at real Apply/M13, not another full
            // archive/export/Undo suite already covered by the ordinary arm.
            const auto verification=vm.verification_diagnostics_text();
            const auto concurrency=QRegularExpression(QStringLiteral(
                "Parallel seed companions: ([0-9]+); serial fallbacks: ([0-9]+)")).match(verification);
            QVERIFY(concurrency.hasMatch());
            const bool parallel=qEnvironmentVariableIntValue("RGSML_AM_PAR_IDLE_QUALIFICATION")==1;
            const auto companions=concurrency.captured(1).toUInt();
            const auto fallbacks=concurrency.captured(2).toUInt();
            if(!parallel)QVERIFY(companions==0U&&fallbacks==0U);
            QStringList scores;
            for(const auto& item:measuredAchieved) {
                const auto row=item.toMap();
                QVERIFY(row.value(QStringLiteral("available")).toBool());
                scores.append(QString::number(row.value(QStringLiteral("achieved")).toDouble(),'g',17));
            }
            qInfo("Canonical Product parity result: pcm=%s scores=%s",
                qPrintable(app::internal::native_pcm_sha256(appliedPcm->view())),
                qPrintable(scores.join(QLatin1Char(','))));
            qInfo("Canonical Product parity concurrency: requested=%d companions=%u fallbacks=%u",
                parallel?2:1,companions,fallbacks);
            qInfo("Canonical Product parity timing: %s",qPrintable(vm.elapsed_time_text()));
            // Retain the same measured phase ledger that the physical
            // Product exposes to the user. No additional render or replay.
            qInfo("Canonical Product parity diagnostics:\n%s",qPrintable(verification));
            return;
        }
        // M19/M20/M21 must measure the actual canonical publication, not
        // PREPARED or a detached solver render. Retain the old capture
        // through Undo to prove that obsolete PROCESSED data cannot return.
        using CanonicalAnalysis=app::internal::M21ProductAnalysisHandoff;
        using AnalysisColumn=app::m21_private::Column;
        using AnalysisLifecycle=app::m21_private::Lifecycle;
        QVERIFY(session.project.private_m21_processed_scope_current(appliedPcm));
        const auto analysisJob=CanonicalAnalysis::capture_on_owner(controllers,fanout,
            session.selector,session.gold,AnalysisColumn::processed);
        QVERIFY(analysisJob&&analysisJob.value()->render);
        QVERIFY(analysisJob.value()->render->processed==appliedPcm);
        QVERIFY(analysisJob.value()->render->prepared==initialPrepared);
        QVERIFY(analysisJob.value()->render->processed_realization_id==session.selector.processed_realization_id());
        auto analysisWorker=std::async(std::launch::async,[&analysisJob]{
            return CanonicalAnalysis::measure_on_worker(*analysisJob.value());
        });
        const auto measuredProcessed=analysisWorker.get();
        QVERIFY(measuredProcessed);
        auto analysisInbox=std::make_unique<app::internal::M21ProductPublicationInbox>();
        QVERIFY(CanonicalAnalysis::publish_on_owner(controllers,fanout,session.selector,
            session.gold,*analysisInbox,*analysisJob.value(),*measuredProcessed.value()));
        {
            const auto view=analysisInbox->view_current(controllers,fanout,session.selector,session.gold);
            const auto& column=view.columns[static_cast<std::size_t>(AnalysisColumn::processed)];
            QVERIFY(column&&column->lifecycle==AnalysisLifecycle::current);
            QVERIFY(column->metrics[0].unrounded&&column->metrics[1].unrounded&&column->metrics[3].unrounded);
            QVERIFY(column->metrics[5].unrounded);
            QVERIFY(!column->average_spectrum.empty());
            QCOMPARE(column->scope_frames,static_cast<std::uint64_t>(appliedPcm->view().frame_count().value()));
            QCOMPARE(column->resource_identity,measuredProcessed.value()->resource_identity);
        }
        app::M21ProductStatusViewModel analysisUi{controllers,fanout,session.selector,session.gold,*analysisInbox};
        QVERIFY(analysisUi.selectPanelSource(0,QStringLiteral("PROCESSED")));
        QVERIFY(analysisUi.selectPanelSource(1,QStringLiteral("PROCESSED")));
        {
            const auto readouts=analysisUi.analysis_readouts();
            const auto levels=readouts.value(QStringLiteral("m19")).toMap();
            const auto stereo=readouts.value(QStringLiteral("m20")).toMap();
            const auto psd=readouts.value(QStringLiteral("m20StaticPsd")).toList();
            QVERIFY(levels.value(QStringLiteral("lufs")).isValid());
            QVERIFY(stereo.value(QStringLiteral("width")).isValid());
            QCOMPARE(levels.value(QStringLiteral("lufs")).toDouble(),*measuredProcessed.value()->metrics[0].unrounded);
            QCOMPARE(stereo.value(QStringLiteral("width")).toDouble(),*measuredProcessed.value()->metrics[5].unrounded);
            QVERIFY(!psd.isEmpty());
            QCOMPARE(psd.size(),static_cast<qsizetype>(measuredProcessed.value()->average_spectrum.size()));
            QVERIFY(analysisUi.phase6_release_readouts().isEmpty());
        }
        qInfo("Canonical ViewModel analyzers: actual PROCESSED Levels, Spectrum and Stereo admitted");
        QTRY_VERIFY_WITH_TIMEOUT(vm.can_undo(),180000);
        QVERIFY(!vm.can_redo());
        QVERIFY(vm.undo());
        QTRY_VERIFY_WITH_TIMEOUT(vm.can_redo(),180000);
        QCOMPARE(vm.status_text(),QStringLiteral("READY"));
        QVERIFY(vm.achieved_match().isEmpty()&&!vm.can_copy_verification_diagnostics());
        QVERIFY(vm.verification_diagnostics_text().isEmpty());
        QVERIFY(ids()==initialIds&&session.masteringChainState->execution_bindings()==initialBindings);
        QVERIFY(vm.global_actual_match().isEmpty()&&vm.global_review_match().isEmpty()&&vm.global_unchanged_match().isEmpty());
        const auto undone=session.selector.processed_realization_snapshot();
        QVERIFY(undone);
        const auto undoParity=can::compare_pcm(initialPcm->view(),undone->view());
        QVERIFY(undoParity&&undoParity->bit_identical());
        QVERIFY(protectedTerminalCurrent());
        {
            const auto view=analysisInbox->view_current(controllers,fanout,session.selector,session.gold);
            const auto& old=view.columns[static_cast<std::size_t>(AnalysisColumn::processed)];
            QVERIFY(old&&old->lifecycle==AnalysisLifecycle::stale);
            QVERIFY(!CanonicalAnalysis::publish_on_owner(controllers,fanout,session.selector,
                session.gold,*analysisInbox,*analysisJob.value(),*measuredProcessed.value()));
            analysisUi.refresh();
            const auto staleReadouts=analysisUi.analysis_readouts();
            QVERIFY(!staleReadouts.value(QStringLiteral("m19")).toMap().value(QStringLiteral("lufs")).isValid());
            QVERIFY(!staleReadouts.value(QStringLiteral("m20")).toMap().value(QStringLiteral("width")).isValid());
            QVERIFY(staleReadouts.value(QStringLiteral("m20StaticPsd")).toList().isEmpty());
        }
        QVERIFY(vm.redo());
        QTRY_VERIFY_WITH_TIMEOUT(vm.can_undo(),180000);
        QCOMPARE(vm.status_text(),QStringLiteral("READY"));
        QVERIFY(ids()==initialIds&&session.masteringChainState->execution_bindings()==appliedBindings);
        const auto redone=session.selector.processed_realization_snapshot();
        QVERIFY(redone);
        const auto redoParity=can::compare_pcm(appliedPcm->view(),redone->view());
        QVERIFY(redoParity&&redoParity->bit_identical());
        QVERIFY(protectedTerminalCurrent());
        QVERIFY(vm.achieved_match().isEmpty());
        QVERIFY(session.project.private_canonical_clean_route_available());
        QVERIFY(vm.verification_diagnostics_text().isEmpty());
        qInfo("Canonical ViewModel history: Undo Redo bit-identical; Achieved retired");
        const auto redoAnalysis=CanonicalAnalysis::capture_on_owner(controllers,fanout,
            session.selector,session.gold,AnalysisColumn::processed);
        QVERIFY(redoAnalysis&&redoAnalysis.value()->render&&redoAnalysis.value()->render->processed==redone);
        QVERIFY(!CanonicalAnalysis::Owner::same_render_observation(
            *analysisJob.value()->render,*redoAnalysis.value()->render,AnalysisColumn::processed));
        QVERIFY(!analysisInbox->accept_completed_unchanged_render(controllers,fanout,session.selector,
            *analysisJob.value()->render,*measuredProcessed.value()));
        const auto rebound=analysisInbox->rebind_unchanged_independent_scopes(
            controllers,fanout,session.selector,session.gold);
        QVERIFY(!rebound[static_cast<std::size_t>(AnalysisColumn::processed)]);
        qInfo("Canonical ViewModel analyzers: old measurement stale across Undo/Redo, fresh owner required");

        // Edit the ordinary Input Gain through its real editor, not a
        // solver-owned module. A manual mutation must retire AutoMatch
        // history rather than let Undo overwrite the user's fine tuning.
        const auto oldGain=session.gainViewModel->gain_db();
        const auto editedGain=oldGain>0.0?oldGain-0.5:oldGain+0.5;
        QVERIFY(session.gainViewModel->setGainDb(editedGain));
        QCOMPARE(session.gainViewModel->gain_db(),editedGain);
        if(session.gainViewModel->bypass())session.gainViewModel->setBypass(false);
        QVERIFY(!session.gainViewModel->bypass());
        QVERIFY(ids()==initialIds);
        QVERIFY(!vm.can_undo()&&!vm.can_redo());
        QVERIFY(vm.achieved_match().isEmpty()&&!vm.can_copy_verification_diagnostics());
        QVERIFY(vm.verification_diagnostics_text().isEmpty());
        QTRY_VERIFY_WITH_TIMEOUT(session.project.private_m12_audition_publication()==
            app::ProjectSessionViewModel::M12AuditionPublication::ready,180000);
        const auto edited=session.selector.processed_realization_snapshot();
        QVERIFY(edited&&edited!=redone);
        const auto editedParity=can::compare_pcm(redone->view(),edited->view());
        QVERIFY(editedParity&&!editedParity->bit_identical());
        QVERIFY(session.project.private_canonical_clean_route_available());
        QVERIFY(!session.previewController->has_private_m12_product_preview_ticket());
        // Verify the ordinary editor adapters against the real owner/preview
        // after AutoMatch, not just their standalone typed parameter unit tests.
        const auto deId=session.masteringChainState->dynamic_eq_instance_id();
        const auto tsId=session.masteringChainState->transient_shaper_instance_id();
        QVERIFY(deId&&tsId);
        const auto chooseDe=[&]{
            session.adapterModel->selectModuleByInstanceId(QString::fromStdString(deId->to_string()));
            return qobject_cast<app::ManualDynamicEqModuleAdapter*>(session.adapterModel->selected_module());
        };
        const auto chooseTs=[&]{
            session.adapterModel->selectModuleByInstanceId(QString::fromStdString(tsId->to_string()));
            return qobject_cast<app::ManualTransientShaperModuleAdapter*>(session.adapterModel->selected_module());
        };
        auto* deEditor=chooseDe();
        QVERIFY(deEditor&&deEditor->manual_editable()&&deEditor->preview_supported()&&!deEditor->linked_read_only());
        const auto deBefore=session.masteringChainState->dynamic_eq_parameters();
        QVERIFY(deBefore&&!deBefore->bands().empty());
        const auto band=QString::fromStdString(deBefore->bands().front().spec().band_id.to_string());
        const auto baseGain=deBefore->bands().front().spec().control.base_gain_db;
        const double changedBase=baseGain==2.0?-2.0:2.0;
        QVERIFY(deEditor->editBandNumber(band,QStringLiteral("gain"),changedBase));
        deEditor=chooseDe();
        QVERIFY(deEditor);
        if(deEditor->bypass())deEditor->setBypass(false);
        deEditor=chooseDe();
        QVERIFY(deEditor&&!deEditor->bypass());
        QVERIFY(session.masteringChainState->dynamic_eq_parameters()->bands().front().spec().control.base_gain_db==changedBase);
        QTRY_VERIFY_WITH_TIMEOUT(session.project.private_m12_audition_publication()==
            app::ProjectSessionViewModel::M12AuditionPublication::ready&&
            session.selector.processed_realization_snapshot()!=edited,180000);
        const auto dePcm=session.selector.processed_realization_snapshot();
        QVERIFY(dePcm&&ids()==initialIds);
        QVERIFY(!vm.can_undo()&&!vm.can_redo()&&vm.achieved_match().isEmpty());
        auto* tsEditor=chooseTs();
        QVERIFY(tsEditor&&tsEditor->manual_editable()&&tsEditor->preview_supported()&&!tsEditor->linked_read_only());
        const double changedAttack=tsEditor->attack_amount_db()==2.0?-2.0:2.0;
        QVERIFY(tsEditor->setAttackAmountDb(changedAttack));
        tsEditor=chooseTs();
        QVERIFY(tsEditor);
        if(tsEditor->bypass())tsEditor->setBypass(false);
        tsEditor=chooseTs();
        QVERIFY(tsEditor&&!tsEditor->bypass());
        QCOMPARE(tsEditor->attack_amount_db(),changedAttack);
        QTRY_VERIFY_WITH_TIMEOUT(session.project.private_m12_audition_publication()==
            app::ProjectSessionViewModel::M12AuditionPublication::ready&&
            session.selector.processed_realization_snapshot()!=dePcm,180000);
        const auto finalEdited=session.selector.processed_realization_snapshot();
        QVERIFY(finalEdited&&ids()==initialIds);
        QVERIFY(!vm.can_undo()&&!vm.can_redo()&&vm.achieved_match().isEmpty()&&!vm.can_copy_verification_diagnostics());
        QVERIFY(!session.previewController->has_private_m12_product_preview_ticket());
        const auto finalBindings=session.masteringChainState->execution_bindings();
        QVERIFY(protectedTerminalCurrent());
        const QVariantList savedAmounts{67,81,73,92,55};
        QVERIFY(session.project.setAutoMatchAmounts(savedAmounts));
        qInfo("Canonical ViewModel fine tuning: native ordinary Dynamic EQ and Transient Shaper, stable IDs and fresh publication");
        const auto editedPath=dir.filePath(QStringLiteral("canonical-viewmodel-fine-tuned.rgsml"));
        session.project.saveProjectAs(QUrl::fromLocalFile(editedPath));
        QVERIFY2(QFileInfo::exists(editedPath),qPrintable(session.project.error_message()));
        bool restoredBoundary=false,retiredAtBoundary=false;
        const auto openObserver=QObject::connect(&session.project,&app::ProjectSessionViewModel::autoMatchAmountsRestored,
            &vm,[&]{
                restoredBoundary=true;
                retiredAtBoundary=!vm.can_start()&&!vm.can_adopt()&&!vm.can_undo()&&!vm.can_redo()&&
                    vm.review_text().isEmpty()&&vm.review_metrics_text().isEmpty()&&
                    vm.achieved_match().isEmpty()&&!vm.can_copy_verification_diagnostics()&&
                    vm.verification_diagnostics_text().isEmpty()&&
                    vm.status_text()==QStringLiteral("PROJECT CHANGED / RESETTING")&&
                    vm.error_text().isEmpty()&&vm.elapsed_time_text().isEmpty()&&vm.transfer_text().isEmpty();
            },Qt::DirectConnection);
        session.project.openProject(QUrl::fromLocalFile(editedPath));
        QObject::disconnect(openObserver);
        QVERIFY2(session.project.error_message().isEmpty(),qPrintable(session.project.error_message()));
        QVERIFY(restoredBoundary&&retiredAtBoundary);
        QTRY_COMPARE_WITH_TIMEOUT(vm.status_text(),QStringLiteral("READY"),10000);
        QVERIFY(vm.elapsed_time_text().isEmpty()&&vm.error_text().isEmpty()&&vm.transfer_text().isEmpty());
        QVERIFY(vm.verification_diagnostics_text().isEmpty()&&!vm.can_copy_verification_diagnostics());
        QVERIFY(!vm.can_undo()&&!vm.can_redo()&&vm.achieved_match().isEmpty());
        QVERIFY(ids()==initialIds);
        QCOMPARE(session.gainViewModel->gain_db(),editedGain);
        QCOMPARE(session.project.auto_match_amounts(),savedAmounts);
        QVERIFY(session.masteringChainState->execution_bindings()==finalBindings);
        deEditor=chooseDe();
        tsEditor=chooseTs();
        QVERIFY(deEditor&&tsEditor&&!deEditor->bypass()&&!tsEditor->bypass());
        QCOMPARE(tsEditor->attack_amount_db(),changedAttack);
        QVERIFY(M18ProductCompleteBinding::reconcile_after_product_mutation(controllers,fanout));
        session.previewController->request_preview();
        QTRY_VERIFY_WITH_TIMEOUT(session.project.private_m12_audition_publication()==
            app::ProjectSessionViewModel::M12AuditionPublication::ready,180000);
        const auto editedReopen=session.selector.processed_realization_snapshot();
        QVERIFY(editedReopen);
        const auto editedRoundtrip=can::compare_pcm(finalEdited->view(),editedReopen->view());
        QVERIFY(editedRoundtrip&&editedRoundtrip->bit_identical());
        QVERIFY(protectedTerminalCurrent());
        // Observe the actual transport seam after the final reopen, without
        // replacing the selector or rendering a second audition candidate.
        const auto reopenedPrepared=session.selector.prepared_realization_snapshot();
        const auto reopenedProcessedId=session.selector.processed_realization_id();
        QVERIFY(reopenedPrepared&&reopenedProcessedId);
        {
            QVERIFY(session.project.private_m21_processed_scope_current(editedReopen));
            const auto reopenAnalysis=CanonicalAnalysis::capture_on_owner(controllers,fanout,
                session.selector,session.gold,AnalysisColumn::processed);
            QVERIFY(reopenAnalysis&&reopenAnalysis.value()->render);
            QVERIFY(reopenAnalysis.value()->render->processed==editedReopen);
            QVERIFY(reopenAnalysis.value()->render->prepared==reopenedPrepared);
            QVERIFY(reopenAnalysis.value()->render->processed_realization_id==reopenedProcessedId);
            auto freshWorker=std::async(std::launch::async,[&reopenAnalysis]{
                return CanonicalAnalysis::measure_on_worker(*reopenAnalysis.value());
            });
            const auto freshAnalysis=freshWorker.get();
            QVERIFY(freshAnalysis);
            QVERIFY(freshAnalysis.value()->resource_identity!=measuredProcessed.value()->resource_identity);
            auto wrongIdentity=*freshAnalysis.value();
            wrongIdentity.resource_identity=measuredProcessed.value()->resource_identity;
            QVERIFY(!CanonicalAnalysis::publish_on_owner(controllers,fanout,session.selector,session.gold,
                *analysisInbox,*reopenAnalysis.value(),wrongIdentity));
            auto wrongFrames=*freshAnalysis.value();
            ++wrongFrames.scope_frames;
            QVERIFY(!CanonicalAnalysis::publish_on_owner(controllers,fanout,session.selector,session.gold,
                *analysisInbox,*reopenAnalysis.value(),wrongFrames));
            // Identity/geometry are correct, but the numeric payload is not.
            // Rejection must not consume the live generation before the
            // independently measured genuine worker result arrives.
            auto wrongNumeric=*freshAnalysis.value();
            wrongNumeric.metrics[0].unrounded=std::numeric_limits<double>::quiet_NaN();
            QVERIFY(!CanonicalAnalysis::publish_on_owner(controllers,fanout,session.selector,session.gold,
                *analysisInbox,*reopenAnalysis.value(),wrongNumeric));
            QVERIFY(CanonicalAnalysis::publish_on_owner(controllers,fanout,session.selector,session.gold,
                *analysisInbox,*reopenAnalysis.value(),*freshAnalysis.value()));
            QVERIFY(!CanonicalAnalysis::publish_on_owner(controllers,fanout,session.selector,session.gold,
                *analysisInbox,*reopenAnalysis.value(),*freshAnalysis.value()));
            const auto current=analysisInbox->view_current(controllers,fanout,session.selector,session.gold);
            const auto& column=current.columns[static_cast<std::size_t>(AnalysisColumn::processed)];
            QVERIFY(column&&column->lifecycle==AnalysisLifecycle::current);
            QCOMPARE(column->resource_identity,freshAnalysis.value()->resource_identity);
            QCOMPARE(column->scope_frames,static_cast<std::uint64_t>(editedReopen->view().frame_count().value()));
            QVERIFY(!column->average_spectrum.empty());
            analysisUi.refresh();
            const auto updated=analysisUi.analysis_readouts();
            const auto levels=updated.value(QStringLiteral("m19")).toMap();
            const auto stereo=updated.value(QStringLiteral("m20")).toMap();
            QVERIFY(column->metrics[0].unrounded&&column->metrics[5].unrounded);
            QVERIFY(levels.value(QStringLiteral("lufs")).isValid()&&stereo.value(QStringLiteral("width")).isValid());
            QCOMPARE(levels.value(QStringLiteral("lufs")).toDouble(),*column->metrics[0].unrounded);
            QCOMPARE(stereo.value(QStringLiteral("width")).toDouble(),*column->metrics[5].unrounded);
            QVERIFY(!updated.value(QStringLiteral("m20StaticPsd")).toList().isEmpty());
            qInfo("Canonical ViewModel analyzers: fresh PROCESSED measured and published after manual fine tuning and reopen");
        }
        unsigned prepareCalls=0U;
        std::shared_ptr<const void> transportOwner;
        std::optional<core::RealizationId> transportId;
        std::optional<audio::AudioBufferView> transportView;
        session.transport.set_pcm_prepare_handler([&](audio::AudioBufferView view,
                std::shared_ptr<const void> lifetime,std::optional<core::RealizationId> id){
            ++prepareCalls;transportOwner=std::move(lifetime);transportId=id;transportView=view;
            session.observed->state=core::PlaybackState::STOPPED;
            session.observed->position=view.absolute_start_frame();
            session.observed->duration=*core::FrameCount::create(view.absolute_end_frame().value()).value();
            return core::Status::success();
        });
        QVERIFY(session.selector.switch_to(app::AuditionTarget::PREPARED));
        const auto beforeProcessedSwitch=prepareCalls;
        QVERIFY(session.selector.switch_to(app::AuditionTarget::PROCESSED));
        QCOMPARE(prepareCalls,beforeProcessedSwitch+1U);
        QVERIFY(transportOwner.get()==editedReopen.get()&&transportId==reopenedProcessedId&&transportView);
        const auto transported=can::compare_pcm(editedReopen->view(),*transportView);
        QVERIFY(transported&&transported->bit_identical());
        for(std::size_t channel=0;channel<transportView->format().channel_count();++channel){
            const auto sent=transportView->channel(channel);
            const auto accepted=editedReopen->view().channel(channel);
            QVERIFY(sent&&accepted&&sent.value()->data()==accepted.value()->data());
        }
        QVERIFY(session.selector.active_target()==app::AuditionTarget::PROCESSED);
        QVERIFY(session.selector.processed_realization_snapshot()==editedReopen);
        QVERIFY(session.selector.processed_realization_id()==reopenedProcessedId);
        const auto beforePreparedSwitch=prepareCalls;
        QVERIFY(session.selector.switch_to(app::AuditionTarget::PREPARED));
        QCOMPARE(prepareCalls,beforePreparedSwitch+1U);
        QVERIFY(transportOwner.get()==reopenedPrepared.get()&&!transportId&&transportView);
        const auto transportedPrepared=can::compare_pcm(reopenedPrepared->view(),*transportView);
        QVERIFY(transportedPrepared&&transportedPrepared->bit_identical());
        const auto differentTargets=can::compare_pcm(editedReopen->view(),*transportView);
        QVERIFY(differentTargets&&!differentTargets->bit_identical());
        QVERIFY(session.selector.processed_realization_snapshot()==editedReopen);
        QVERIFY(session.selector.processed_realization_id()==reopenedProcessedId);
        // A/B during playback must keep the SOURCE clock and resume the
        // same transport state, not seek the new buffer back to zero.
        const auto cue=core::FrameIndex{editedReopen->view().absolute_start_frame().value()+257};
        QVERIFY(cue<editedReopen->view().absolute_end_frame());
        QVERIFY(session.transport.seek_source_frame(cue));
        session.transport.playOrResume();
        QVERIFY(session.transport.is_playing());
        const auto beforePlayingSwitch=prepareCalls;
        QVERIFY(session.selector.switch_to(app::AuditionTarget::PROCESSED));
        QCOMPARE(prepareCalls,beforePlayingSwitch+1U);
        QVERIFY(session.transport.is_playing());
        QCOMPARE(session.transport.position_frames(),static_cast<qint64>(cue.value()));
        QVERIFY(transportOwner.get()==editedReopen.get()&&transportId==reopenedProcessedId);
        QVERIFY(session.selector.switch_to(app::AuditionTarget::PREPARED));
        QVERIFY(session.transport.is_playing());
        QCOMPARE(session.transport.position_frames(),static_cast<qint64>(cue.value()));
        QVERIFY(transportOwner.get()==reopenedPrepared.get()&&!transportId);
        session.transport.stop();
        QVERIFY(!session.transport.is_playing());
        // Restore the fixture handler before its local observers go out of scope.
        session.transport.set_pcm_prepare_handler([&session](audio::AudioBufferView view,
                std::shared_ptr<const void>,std::optional<core::RealizationId>){
            session.observed->state=core::PlaybackState::STOPPED;
            session.observed->position=view.absolute_start_frame();
            session.observed->duration=*core::FrameCount::create(view.absolute_end_frame().value()).value();
            return core::Status::success();
        });
        qInfo("Canonical ViewModel transport: exact accepted PROCESSED owner, ID and binary64 channel storage delivered");
        // M17 must start from the final accepted ordinary chain publication,
        // never from a detached solver result or a PREPARED audition buffer.
        QVERIFY(M18ProductCompleteBinding::reconcile_after_product_mutation(controllers,fanout));
        const auto outputRate=core::SampleRate::create(rate.master_rate_hz());
        QVERIFY(outputRate);
        QVERIFY(!M18ProductCompleteBinding::can_offer_verified_master(controllers,fanout));
        const auto masterInput=candidates.capture(reopenedPrepared,editedReopen,reopenedProcessedId,
            session.masteringChainState->chain(),*terminal.value(),*outputRate.value());
        QVERIFY2(masterInput,masterInput?"":masterInput.error()->message().c_str());
        QVERIFY(masterInput.value()->prepared_owner==reopenedPrepared);
        QVERIFY(masterInput.value()->manual_owner==editedReopen);
        QCOMPARE(masterInput.value()->manual_realization_id.value,reopenedProcessedId->value);
        QCOMPARE(masterInput.value()->manual_chain_revision,session.masteringChainState->chain().revision());
        QCOMPARE(masterInput.value()->full_source_frames.value(),editedReopen->view().frame_count().value());
        QCOMPARE(masterInput.value()->output_rate.value(),rate.master_rate_hz());
        QVERIFY(!candidates.staged());
        QVERIFY(!M18ProductCompleteBinding::can_offer_verified_master(controllers,fanout));
        QVERIFY(session.selector.processed_realization_snapshot()==editedReopen);
        QVERIFY(protectedTerminalCurrent());
        {
            // Frozen independent Export limiter starts bypassed. Test the
            // real rate-domain bridge with that state, not a second render
            // of the ordinary chain. No active M17 or WAV consent here.
            QVERIFY(masterInput.value()->terminal_bypassed);
            const auto manualChain=session.masteringChainState->chain();
            const auto exportChain=terminal.value()->chain();
            const auto exportBindings=terminal.value()->execution_bindings();
            const auto sourceRate=editedReopen->view().format().sample_rate();
            auto bridgeWorker=std::async(std::launch::async,[&]{
                return render::render_true_peak_limiter_owned_same_rate_candidate(
                    editedReopen,manualChain,masterInput.value()->full_source_frames,
                    masterInput.value()->manual_chain_revision,sourceRate,exportChain,
                    exportBindings,*registry.value(),*block.value());
            });
            const auto bridged=bridgeWorker.get();
            QVERIFY2(bridged,bridged?"":bridged.error()->message().c_str());
            QVERIFY(bridged.value()->manual_owner==editedReopen);
            QVERIFY(!bridged.value()->used_candidate_src);
            QVERIFY(bridged.value()->terminal.checked.terminal.bypassed);
            QVERIFY(!bridged.value()->terminal.checked.final_check);
            QVERIFY(bridged.value()->terminal.checked.terminal.applied_gain_frames.empty());
            const auto output=bridged.value()->terminal.checked.terminal.compensated_pcm.view();
            const auto fullFrames=masterInput.value()->full_source_frames;
            const auto sameRate=can::compare_same_rate_export_input(editedReopen->view(),output,fullFrames);
            QVERIFY(sameRate&&sameRate->bit_identical());
            QVERIFY(!can::compare_pcm(editedReopen->view(),output));
            QVERIFY(!can::compare_same_rate_export_input(output,editedReopen->view(),fullFrames));
            QVERIFY(!can::compare_same_rate_export_input(editedReopen->view(),editedReopen->view(),fullFrames));
            const auto shortCount=core::FrameCount::create(fullFrames.value()-1);
            QVERIFY(shortCount);
            QVERIFY(!can::compare_same_rate_export_input(editedReopen->view(),output,*shortCount.value()));
            QVERIFY(!candidates.staged());
            QVERIFY(!M18ProductCompleteBinding::can_offer_verified_master(controllers,fanout));
            qInfo("Canonical ViewModel export predecessor: native same-rate M17 bypass bridge bit-identical; no M16 or export receipt");
        }
        qInfo("Canonical ViewModel export predecessor: exact accepted PROCESSED and current chain captured; no export authority");
        {
            // One real deferred M17 render per music replay: ordinary arm
            // uses identity rate, protected P2 arm uses original Q0 SRC.
            // Neither reruns the ordinary DSP chain.
            session.transport.set_pcm_prepare_handler([&session](audio::AudioBufferView view,
                    std::shared_ptr<const void> lease,std::optional<core::RealizationId> realizationId)->core::Status{
                if(!lease)return core::Status::failure(core::Error{
                    core::ErrorCode::InvalidState,"CANONICAL_EXPORT_REQUIRES_PCM_OWNER"});
                session.observed->state=core::PlaybackState::STOPPED;
                session.observed->position=view.absolute_start_frame();
                session.observed->duration=view.frame_count();
                session.observed->loop.reset();
                session.observed->audibleRealization={core::AudibleHandoffPhase::NEW,realizationId};
                return core::Status::success();
            });
            QVERIFY(session.selector.switch_to(app::AuditionTarget::PROCESSED));
            QVERIFY(terminal.value()->set_ceiling_db_tp(-1.0));
            QVERIFY(terminal.value()->set_user_bypass(false));
            const auto originalRate=editedReopen->view().format().sample_rate();
            if(protectedP2Owner){
                renderer.set_original_q0_fir_root(std::filesystem::path{RGSML_M22_SOURCE_DIR}/"resources"/"fir");
                QVERIFY2(renderer.full_original_q0_family_ready(),"Missing authenticated original Q0 FIR family");
                rate.set_original_q0_family_ready(true);
                const qint64 targetHz=originalRate.value()==44100?48000:44100;
                QVERIFY(rate.m17_candidate_rate_admissible(targetHz));
                QVERIFY(rate.choose_master_rate(targetHz));
                QCOMPARE(rate.master_rate_hz(),targetHz);
                QVERIFY(session.selector.processed_realization_snapshot()==editedReopen);
                QVERIFY(protectedTerminalCurrent());
            }
            QVERIFY(M18ProductCompleteBinding::reconcile_after_product_mutation(controllers,fanout));
            const auto masterRate=core::SampleRate::create(rate.master_rate_hz());
            QVERIFY(masterRate);
            QCOMPARE(*masterRate.value()!=originalRate,protectedP2Owner);
            const auto originalProcessedHash=app::internal::native_pcm_sha256(editedReopen->view());
            QVERIFY(!originalProcessedHash.isEmpty());
            const auto invocationsBefore=renderer.render_invocation_count();
            const auto begin=m17.request_private(*masterRate.value(),true);
            QVERIFY2(begin,begin?"":begin.error()->message().c_str());
            QTRY_VERIFY_WITH_TIMEOUT(m17.status()!=QStringLiteral("RENDERING"),300000);
            QCOMPARE(m17.status(),QStringLiteral("READY_TO_INSTALL"));
            QCOMPARE(renderer.render_invocation_count(),invocationsBefore+1U);
            const auto verified=m17.capture_m18_verified_stage_for_worker(*masterRate.value());
            QVERIFY(verified&&verified==candidates.staged());
            QVERIFY(verified->rendered.manual_owner==editedReopen);
            QVERIFY(verified->prepared_owner==reopenedPrepared);
            QVERIFY(verified->original_manual_realization_id==*reopenedProcessedId);
            QCOMPARE(verified->accepted_ceiling_db_tp,-1.0);
            QCOMPARE(verified->rendered.used_candidate_src,protectedP2Owner);
            QCOMPARE(verified->rendered.src_kernel_sha256.empty(),!protectedP2Owner);
            QVERIFY(protectedTerminalCurrent());
            QVERIFY(!verified->rendered.terminal.checked.terminal.bypassed);
            QVERIFY(verified->rendered.terminal.checked.final_check);
            QVERIFY(M18ProductCompleteBinding::can_offer_verified_master(controllers,fanout));
            QVERIFY(session.selector.processed_realization_snapshot()==editedReopen);
            QVERIFY(session.masteringChainState->execution_bindings()==finalBindings);
            qInfo("Canonical ViewModel export active M17: exact ordinary predecessor, one real worker render and M16 checked master");
            using Dispatch=app::internal::M22ProductVerifiedDispatch;
            using ExportPhase=app::internal::M18PrivateAsyncExportSession::Phase;
            auto exporter=std::make_unique<app::internal::M18PrivateProductExportAction>(controllers,fanout);
            const auto master=verified->rendered.terminal.checked.terminal.compensated_pcm.view();
            QCOMPARE(master.format().sample_rate(),*masterRate.value());
            if(!protectedP2Owner)QCOMPARE(master.frame_count(),editedReopen->view().frame_count());
            using ExportWitness=app::internal::M22ProductChainEpochCaptureCandidate;
            const auto nativeWitness=ExportWitness::capture(controllers,fanout,verified);
            QVERIFY(nativeWitness&&ExportWitness::still_current(controllers,fanout,*nativeWitness.value()));
            const auto& witness=nativeWitness.value()->immutable_chain_witness;
            QCOMPARE(witness.manual_source_hz,originalRate.value());
            QCOMPARE(witness.final_master_hz,masterRate.value()->value());
            QCOMPARE(witness.complete_source_frames,editedReopen->view().frame_count().value());
            QCOMPARE(witness.actual_master_frames,master.frame_count().value());
            QCOMPARE(witness.used_original_q0,protectedP2Owner);
            QCOMPARE(witness.frozen_original_q0_sha256,verified->rendered.src_kernel_sha256);
            QVERIFY(!nativeWitness.value()->authorizes_release());
            if(protectedP2Owner){
                QVERIFY(master.frame_count()!=editedReopen->view().frame_count());
                qInfo("Canonical ViewModel export SRC: native complete SOURCE and OUTPUT EOS, authenticated Q0, protected P2 unchanged");
            }
            const auto path=dir.filePath(QStringLiteral("canonical-export-f32.wav"));
            const auto destination=platform::windows::WindowsResourceWriter::make_write_reference(
                path.toUtf8().toStdString(),"canonical-export-f32.wav");
            QVERIFY(destination);
            QVERIFY(!Dispatch::begin_full(controllers,fanout,*exporter,verified,*destination.value(),
                audio::WavSampleFormat::IEEE_F32,std::nullopt,-1.0,false));
            QVERIFY(!QFileInfo::exists(path));
            QVERIFY(Dispatch::begin_full(controllers,fanout,*exporter,verified,*destination.value(),
                audio::WavSampleFormat::IEEE_F32,std::nullopt,-1.0,true));
            QTRY_VERIFY_WITH_TIMEOUT(exporter->snapshot().phase==ExportPhase::VERIFIED_DELIVERED||
                exporter->snapshot().phase==ExportPhase::FAILED,300000);
            QCOMPARE(exporter->snapshot().phase,ExportPhase::VERIFIED_DELIVERED);
            QCOMPARE(exporter->snapshot().encoded_frames,static_cast<std::uint64_t>(master.frame_count().value()));
            QVERIFY(QFileInfo::exists(path));
            QVERIFY(exporter->snapshot().verified_file_size_bytes);
            QVERIFY(!exporter->snapshot().verified_encoded_sha256.empty());
            const auto verifyReadback=[&](const QString& filePath,audio::WavSampleFormat sampleFormat,
                    std::optional<std::uint64_t> seed){
                const auto ref=platform::windows::WindowsResourceReader::make_read_reference(
                    filePath.toUtf8().toStdString(),QFileInfo{filePath}.fileName().toUtf8().toStdString());
                QVERIFY(ref);
                auto handle=platform::windows::WindowsResourceReader::open_read_only(*ref.value());
                QVERIFY(handle);
                auto reader=audio::WavReader::open(std::move(*handle.value()));
                QVERIFY(reader);
                const auto info=reader.value()->get()->info();
                QCOMPARE(info.encoded_sample_format(),sampleFormat);
                QCOMPARE(info.audio_format(),master.format());
                QCOMPARE(info.frame_count(),master.frame_count());
                // Bound readback memory independently of the music length.
                // Compare every decoded sample, not just selected anchors.
                constexpr std::int64_t blockFrames=16384;
                std::uint64_t compared=0U,differences=0U;
                for(std::int64_t first=0;first<info.frame_count().value();){
                    const auto n=core::FrameCount::create(std::min(blockFrames,info.frame_count().value()-first));
                    QVERIFY(n);
                    auto decoded=audio::AudioBuffer::create(info.audio_format(),
                        audio::FrameDomainId::SOURCE_PROCESSING_RATE,core::FrameIndex{first},*n.value());
                    QVERIFY(decoded);
                    const auto read=reader.value()->get()->read_frames(core::FrameIndex{first},decoded.value()->mutable_view());
                    QVERIFY(read&&*read.value()==*n.value());
                    for(std::size_t channel=0;channel<master.format().channel_count();++channel){
                        const auto original=master.channel(channel);
                        const auto observed=decoded.value()->view().channel(channel);
                        QVERIFY(original&&observed);
                        for(std::size_t local=0;local<observed.value()->size();++local){
                            const auto absolute=static_cast<std::uint64_t>(first)+local;
                            const auto v=(*original.value())[static_cast<std::size_t>(absolute)];
                            double expected=static_cast<double>(static_cast<float>(v));
                            if(seed){
                                const auto quantized=audio::internal::m18_quantize_pcm24(v,*seed,absolute,
                                    static_cast<std::uint32_t>(channel));
                                if(quantized.status!=audio::internal::M18CodecStatus::OK){++differences;continue;}
                                expected=static_cast<double>(quantized.code)/8388608.0;
                            }
                            if(std::bit_cast<std::uint64_t>(expected)!=
                                std::bit_cast<std::uint64_t>((*observed.value())[local]))++differences;
                            ++compared;
                        }
                    }
                    first+=n.value()->value();
                }
                QVERIFY(reader.value()->get()->close());
                QCOMPARE(compared,static_cast<std::uint64_t>(info.frame_count().value())*info.audio_format().channel_count());
                QCOMPARE(differences,UINT64_C(0));
            };
            verifyReadback(path,audio::WavSampleFormat::IEEE_F32,std::nullopt);
            QCOMPARE(renderer.render_invocation_count(),invocationsBefore+1U);
            QVERIFY(exporter->acknowledge());
            QVERIFY(M18ProductCompleteBinding::can_offer_verified_master(controllers,fanout));
            QVERIFY(!ExportWitness::still_current(controllers,fanout,*nativeWitness.value()));
            const auto secondWitness=ExportWitness::capture(controllers,fanout,verified);
            QVERIFY(secondWitness&&ExportWitness::still_current(controllers,fanout,*secondWitness.value()));
            qInfo("Canonical ViewModel export F32: explicit consent, real M18 transaction, verified delivery without second M17 render");
            // A second explicit consent uses the SAME verified master;
            // the PCM24 path must dither by absolute frame and channel.
            constexpr std::uint64_t ditherSeed=UINT64_C(0x7d910351cbd3a661);
            const auto pcmPath=dir.filePath(QStringLiteral("canonical-export-pcm24.wav"));
            const auto pcmDest=platform::windows::WindowsResourceWriter::make_write_reference(
                pcmPath.toUtf8().toStdString(),"canonical-export-pcm24.wav");
            QVERIFY(pcmDest);
            QVERIFY(Dispatch::begin_full(controllers,fanout,*exporter,verified,*pcmDest.value(),
                audio::WavSampleFormat::PCM_S24,ditherSeed,-1.0,true));
            QTRY_VERIFY_WITH_TIMEOUT(exporter->snapshot().phase==ExportPhase::VERIFIED_DELIVERED||
                exporter->snapshot().phase==ExportPhase::FAILED,300000);
            QCOMPARE(exporter->snapshot().phase,ExportPhase::VERIFIED_DELIVERED);
            QCOMPARE(exporter->snapshot().encoded_frames,static_cast<std::uint64_t>(master.frame_count().value()));
            verifyReadback(pcmPath,audio::WavSampleFormat::PCM_S24,ditherSeed);
            QVERIFY(exporter->acknowledge());
            QCOMPARE(renderer.render_invocation_count(),invocationsBefore+1U);
            QVERIFY(m17.capture_m18_verified_stage_for_worker(*masterRate.value())==verified);
            QVERIFY(session.selector.processed_realization_snapshot()==editedReopen);
            QVERIFY(session.masteringChainState->execution_bindings()==finalBindings);
            qInfo("Canonical ViewModel export PCM24: independent consent, absolute-frame Philox and complete disk readback");
            // A rate change is not a new DSP decision. It must withdraw
            // the old verified master without replacing SOURCE PROCESSED.
            // The first witness was already retired by export consent.
            // Recapture a genuinely CURRENT witness before testing rate
            // mutation; otherwise stale rejection would be vacuous.
            QVERIFY(!ExportWitness::still_current(controllers,fanout,*secondWitness.value()));
            const auto beforeRateChange=ExportWitness::capture(controllers,fanout,verified);
            QVERIFY(beforeRateChange&&ExportWitness::still_current(controllers,fanout,*beforeRateChange.value()));
            const auto priorRateRevision=rate.rate_revision();
            const auto alternativeHz=protectedP2Owner?originalRate.value():
                (originalRate.value()==44100?48000:44100);
            QVERIFY(rate.choose_master_rate(alternativeHz));
            QVERIFY(rate.rate_revision()>priorRateRevision);
            QVERIFY(M18ProductCompleteBinding::reconcile_after_product_mutation(controllers,fanout));
            QVERIFY(!M18ProductCompleteBinding::can_offer_verified_master(controllers,fanout));
            QVERIFY(!ExportWitness::still_current(controllers,fanout,*beforeRateChange.value()));
            const auto stalePath=dir.filePath(QStringLiteral("canonical-export-stale.wav"));
            const auto staleDest=platform::windows::WindowsResourceWriter::make_write_reference(
                stalePath.toUtf8().toStdString(),"canonical-export-stale.wav");
            QVERIFY(staleDest);
            QVERIFY(!Dispatch::begin_full(controllers,fanout,*exporter,verified,*staleDest.value(),
                audio::WavSampleFormat::IEEE_F32,std::nullopt,-1.0,true));
            QVERIFY(!QFileInfo::exists(stalePath));
            QCOMPARE(renderer.render_invocation_count(),invocationsBefore+1U);
            QVERIFY(session.selector.processed_realization_snapshot()==editedReopen);
            QVERIFY(session.masteringChainState->execution_bindings()==finalBindings);
            QVERIFY(protectedTerminalCurrent());
            QCOMPARE(app::internal::native_pcm_sha256(editedReopen->view()),originalProcessedHash);
            qInfo("Canonical ViewModel export rate change: stale master refused before writing, ordinary PCM and protected P2 unchanged");
        }
        qInfo("Canonical ViewModel fine tuning: ordinary editor, obsolete history retired, exact PCM archive reopen");
        if(protectedP2Owner)qInfo("Canonical ViewModel protected P2: actual start/Apply/M13/Undo/Redo/fine tuning/archive, terminal unchanged");
        return;
    }
    QVERIFY(!a::begin_native_qt_product_session_on_owner(session.project,controllers,fanout,
        session.selector,session.gold,amount,requested,0.0,*block.value(),planId,planId,linkedId));
    const auto operation=a::begin_native_qt_product_session_on_owner(session.project,controllers,fanout,
        session.selector,session.gold,amount,requested,0.0,*block.value(),planId,controllerId,linkedId);
    QVERIFY2(operation,operation?"":operation.error()->message().c_str());
    QVERIFY(m12::m12_exact_project_snapshot_equal(*before.value(),operation.value()->baseline));
    const auto* captured=&operation.value()->capture;
    const auto& policy=operation.value()->policy;
    QVERIFY(std::find(operation.value()->protected_ids.begin(),operation.value()->protected_ids.end(),
        session.gainId.uuid())!=operation.value()->protected_ids.end());
    QCOMPARE(policy.exact_generation.size(),std::size_t{64});
    const auto samePolicy=a::build_current_native_qt_product_policy(*captured,
        policy.amount,policy.requested,0.0);
    QVERIFY(samePolicy);
    QCOMPARE(samePolicy->exact_generation,policy.exact_generation);
    QVERIFY(samePolicy->accepted_dependencies==policy.accepted_dependencies);
    const auto differentCeiling=a::build_current_native_qt_product_policy(*captured,
        policy.amount,policy.requested,-1.0);
    QVERIFY(differentCeiling);
    QVERIFY(differentCeiling->exact_generation!=policy.exact_generation);
    auto differentAmount=policy.amount;differentAmount.domains[3]=0.5;
    const auto differentPolicy=a::build_current_native_qt_product_policy(*captured,
        differentAmount,policy.requested,0.0);
    QVERIFY(differentPolicy);
    QVERIFY(differentPolicy->exact_generation!=policy.exact_generation);
    differentAmount.global=1.01;
    QVERIFY(!a::build_current_native_qt_product_policy(*captured,
        differentAmount,policy.requested,0.0));
    QVERIFY(!a::build_current_native_qt_product_policy(*captured,
        policy.amount,policy.requested,0.1));
    if(v2Replay) {
        namespace can=a::canonical;
        namespace m10=a::m10_frozen;
        // One immutable full-track population for all four arms. No
        // live Apply, no UI-dependent result, no historical proxy scores.
        qInfo("V2 AB checkpoint: native replay setup");
        const auto beforePcm=session.selector.processed_realization_snapshot();
        const auto beforeBindings=session.masteringChainState->execution_bindings();
        const auto owners=can::capture_canonical_live_registry_scope(*captured);QVERIFY(owners);
        const auto base=can::capture(owners->frozen_registry,owners->frozen_manual,owners->frozen_manual_bindings);
        QVERIFY(base&&base->inventory.has_p2()&&base->chain.instances().size()==7U);
        QVERIFY(base->chain.instances()[0].active()&&base->chain.instances()[1].active()&&
            base->chain.instances().back().user_bypass());
        const auto pair=a::measure_product_qt_original_pair_native_worker(captured->current,
            captured->common_spec.prepared,captured->common_spec.reference,captured->common_spec.common,
            policy.definitions.exact_density_floor,policy.file_based_lra_policy_attested,
            policy.file_based_lra_policy_attested,nullptr,nullptr);
        QVERIFY(pair);
        auto spec=captured->common_spec.prepared;
        QVERIFY(a::bind_product_native_fft_metadata(spec,nativeRateHz));
        QVERIFY(a::bind_original_pair_profile_common(spec,*pair.value()));
        const auto ticket=captured->current.job.ticket_identity();
        const auto fixed=m10::measure_current_product_fixed(*owners,*pair.value(),spec,
            policy.exact_generation,ticket,captured->linked_revision,policy.exact_current_endpoint_safety_attested,
            policy.file_based_lra_policy_attested,[&](const a::M10P2FullNativeEvidence& measured){
                return m10::build_current_native_definitions(policy.definitions,*pair.value(),measured,
                    owners->current_owner,ticket,spec);
            },nullptr);
        QVERIFY(fixed);
        const auto fixedDigest=can::numerical_population_digest(fixed->measured_fixed);
        QCOMPARE(fixedDigest.size(),std::size_t{64});
        qInfo("V2 AB checkpoint: immutable Fixed measured");
        QVERIFY(fixed->measured_fixed_tonal_spectrum&&fixed->original_definition_authority);
        const auto& tonalSource=*fixed->measured_fixed_tonal_spectrum;
        const auto& tonalDefs=*fixed->original_definition_authority;
        const auto predictedFixed=can::predict_m20_tonal(tonalSource,tonalDefs.t02_t06.exact_common,
            tonalDefs.t02_t06.exact_accepted_density_floor,tonalDefs.t01.authoritative_primary_grid);
        const auto predictionTargets=predictedFixed?can::tonal_prediction_targets(*fixed,policy.amount,*predictedFixed):std::nullopt;
        qInfo("V2 AB M20 predictor fixed bins=%zu t01_cells=%zu target_cells=%zu available=%d",
            tonalSource.mean_linear_psd.size(),predictedFixed?predictedFixed->t01_db.size():0U,
            predictionTargets?predictionTargets->size():0U,predictionTargets?1:0);
        // The real replay must actually supply usable spectral input;
        // a silent predictor fallback is not a successful qualification.
        if(policy.requested[0])QVERIFY(predictedFixed&&predictionTargets&&!predictionTargets->empty());
        const auto fixedProximity=a::m08_frozen::measure_native_gold_proximity(fixed->measured_fixed,policy.requested,true);
        QVERIFY(fixedProximity.canonical_population_current);
        qInfo("V2 AB fixed sha256=%s graph=%s total_cap=32 amount=1 ceiling=0",
            fixedDigest.c_str(),can::music_report::graph_digest(base->graph_identity).c_str());
        can::music_report::proximity("AB-fixed",fixedProximity);
        // Use the frozen M08 close-population evidence, not a new
        // percentage cutoff or a proxy constructed from aggregate scores.
        const auto reportKnownDistances=[](const char* role,const a::m08_frozen::NativeProximityPopulationResult& value){
            const auto nan=std::numeric_limits<double>::quiet_NaN();
            for(std::size_t domain=0;domain<value.distances.size();++domain){
                const auto& d=value.distances[domain];
                const auto& report=value.domains[domain];
                qInfo("Known solution distance: role=%s domain=%zu requested=%d current=%d complete=%d p_close=%d c_close=%d coverage=%.17g baseline=%.17g candidate=%.17g",
                    role,domain,report.requested?1:0,d.producer_current?1:0,
                    d.required_candidate_components_present?1:0,
                    d.prepared_already_within_frozen_close?1:0,d.candidate_within_frozen_close?1:0,
                    report.effective_coverage.value_or(nan),
                    d.baseline_to_gold_distance.value_or(nan),d.candidate_to_gold_distance.value_or(nan));
            }
        };
        if(matchedOnly||!oracleCase.isEmpty()){
            QVERIFY(!v2Domain);
            reportKnownDistances("AB-fixed",fixedProximity);
            const auto decodedSource=known_solution::decode(sourcePath);
            const auto decodedReference=known_solution::decode(referencePath);
            QVERIFY(decodedSource&&decodedReference&&beforePcm&&owners->current_prepared);
            QVERIFY(known_solution::same_pcm(decodedSource->view(),owners->current_prepared->view()));
            QVERIFY(known_solution::same_pcm(decodedSource->view(),beforePcm->view()));
            const auto inputHash=app::internal::native_pcm_sha256(owners->current_prepared->view());
            const auto fixedHash=app::internal::native_pcm_sha256(beforePcm->view());
            const auto referenceHash=app::internal::native_pcm_sha256(decodedReference->view());
            QVERIFY(inputHash.size()==64&&fixedHash.size()==64&&referenceHash.size()==64);
            qInfo("Known solution replay PCM: source=%s fixed=%s reference=%s",
                qPrintable(inputHash),qPrintable(fixedHash),qPrintable(referenceHash));
            const auto matchedGate=a::m11_frozen::assess_native_fixed_targets(*fixed,policy.amount,policy.requested);
            QVERIFY(matchedGate.valid_current);
            if(!matchedGate.all_requested_targets_met){
                const auto objective=m10::diagnostic_native_target_loss(*fixed,fixed->measured_fixed,
                    policy.amount,matchedGate.corrective);
                if(const auto evidence=m10::classify_native_unavailable_objective(matchedGate,objective)){
                    for(std::size_t domain=0;domain<4U;++domain){
                        if(!matchedGate.corrective[domain])continue;
                        const auto& e=(*evidence)[domain];
                        qInfo("Known solution blocked objective: domain=%zu missing=%zu met=%zu residual=%zu coverage=%.17g",
                            domain,e.missing,e.met,e.residual,e.coverage);
                    }
                    QVERIFY(base->matches(session.masteringChainState->chain(),session.masteringChainState->execution_bindings()));
                    QVERIFY(session.selector.processed_realization_snapshot()==beforePcm);
                    QVERIFY(session.masteringChainState->execution_bindings()==beforeBindings);
                    QVERIFY(a::native_qt_search_still_current_on_owner(controllers,fanout,session.selector,session.gold,*captured));
                    if(!oracleCase.isEmpty())qInfo("Known solution oracle: terminal=objective_unavailable");
                    else qInfo("Known solution blind: terminal=objective_unavailable calls=0");
                    qInfo("Known solution blocked complete: unchanged owner, no search or Product publication");
                    return;
                }
            }
            if(qEnvironmentVariableIntValue("RGSML_L3_GLOBAL_SPECTRAL_EQ")==1){
                QVERIFY(matchedOnly||oracleCase=="peq-cut"||oracleCase=="peq-multi-cut");
                const auto nodes=base->chain.instances();
                QVERIFY(!nodes.empty()&&nodes.back().user_bypass());
                QVERIFY(can::slot_for_type(nodes.back().module_type_id())==can::Slot::p2);
                // Fixed output equals input PCM above; with only the
                // default bypassed terminal following these additions,
                // all linear response predictions share this insertion.
                const auto gap=nodes.size()-1U;
                if(qEnvironmentVariableIntValue("RGSML_L3_GLOBAL_SPECTRAL_REPAIR")==1){
                    QVERIFY(matchedOnly);
                    namespace ge=known_solution::global_eq;
                    std::size_t calls=0U;
                    const auto skipped=[](const std::string& role,const char* terminal){
                        qInfo("Mission D2R result: role=%s terminal=%s",role.c_str(),terminal);
                    };
                    const bool predictive=qEnvironmentVariableIntValue("RGSML_L3_GLOBAL_SPECTRAL_PREDICTIVE")==1;
                    const bool finishing=predictive&&qEnvironmentVariableIntValue("RGSML_L3_GLOBAL_SPECTRAL_FINISH")==1;
                    const std::vector<std::size_t> caps=predictive&&!finishing?
                        std::vector<std::size_t>{6U,24U,32U}:std::vector<std::size_t>{24U,32U};
                    for(const std::size_t cap:caps){
                        const auto prefix=std::string("D2R-")+std::to_string(cap);
                        const auto fit=ge::fit(*fixed,policy.amount,cap,predictive);
                        const auto runStage=[&](const std::string& role,double factor,
                            const std::optional<dsp::StereoMsParameters>& repair)
                            ->std::optional<can::NativeDraftQualification>{
                            if(!fit||fit->blocks.empty()){
                                skipped(role,"prediction_unavailable");return {};
                            }
                            const auto cascade=ge::scaled_cascade(*fit,factor);
                            if(!cascade){
                                skipped(role,"prediction_unavailable");return {};
                            }
                            const auto energy=ge::cascade_energy_db(*fixed,*cascade);
                            if(!energy){
                                skipped(role,"prediction_unavailable");return {};
                            }
                            auto gainTrim=can::m19_predictive_gain_trim(*fixed,policy.amount,
                                policy.requested,policy.independent_ceiling_db_tp,*energy);
                            // CI280 isolated a +0.22623 dBTP residual on
                            // the full 32-cap graph. Reuse its exact EQ,
                            // trim scalar gain only, with a small reserve.
                            // This is a fixed-pair diagnostic, not Product policy.
                            if(finishing&&cap==32U){
                                if(!gainTrim){skipped(role,"prediction_unavailable");return {};}
                                *gainTrim-=0.35;
                            }
                            std::vector<can::OrdinaryAddition> additions;
                            const auto append=[&](can::Slot slot,const dsp::ModuleParameterPayload& payload){
                                core::Uuid::Bytes bytes{};bytes[0]=0xee;bytes[6]=0x40;bytes[8]=0x80;
                                bytes[15]=static_cast<std::uint8_t>(additions.size()+1U);
                                const auto id=dsp::ModuleInstanceId::from_uuid(core::Uuid{bytes});
                                if(!id)return false;
                                additions.push_back({gap,*id.value(),std::string(can::slot_types[*can::slot_index(slot)]),payload});
                                return true;
                            };
                            std::size_t active=0U;
                            for(const auto& eqBlock:*cascade){
                                active+=eqBlock.bands().size();
                                if(!append(can::Slot::peq,eqBlock)){
                                    skipped(role,"graph_refused");return {};
                                }
                            }
                            if(active==0U||active>cap){
                                skipped(role,"prediction_unavailable");return {};
                            }
                            if(gainTrim&&*gainTrim!=0.0){
                                const auto gain=dsp::GainParameters::create(*gainTrim);
                                if(!gain||!append(can::Slot::input_gain,*gain.value())){
                                    skipped(role,"graph_refused");return {};
                                }
                            }
                            if(repair&&!append(can::Slot::stereo,*repair)){
                                skipped(role,"graph_refused");return {};
                            }
                            qInfo("Mission D2R proposal: role=%s cap=%zu active=%zu strength=%.17g energy_db=%.17g trim_available=%d trim_db=%.17g stereo=%d cutoff=%.17g width=%.17g",
                                role.c_str(),cap,active,factor,*energy,gainTrim?1:0,gainTrim.value_or(0.0),
                                repair?1:0,repair?repair->mono_bass_cutoff_hz():0.0,
                                repair?repair->low_band_width_percent():100.0);
                            const auto job=can::NativeDraftJob::create_additions(*base,additions,*owners,operation.value()->protected_ids);
                            if(!job){
                                skipped(role,"graph_refused");return {};
                            }
                            std::string refusal;
                            ++calls;
                            auto witness=can::qualify_native_draft(*job,*owners,*pair.value(),*fixed,spec,
                                policy.exact_generation,policy.amount,policy.requested,policy.independent_ceiling_db_tp,
                                policy.file_based_lra_policy_attested,nullptr,can::QualificationPass::fresh_replay,&refusal);
                            if(!witness){
                                skipped(role,"unavailable");
                                qInfo("Mission D2R refusal: role=%s reason=%s",role.c_str(),refusal.c_str());
                                return {};
                            }
                            qInfo("Mission D2R result: role=%s terminal=%s pcm=%s peak_pass=%d protected_pass=%d stereo_pass=%d peak_linear=%.17g",
                                role.c_str(),witness->admissible_diagnostic()?"admissible":"rejected",
                                witness->fresh_pcm_sha256.c_str(),witness->safety.peak.passes()?1:0,
                                witness->safety.protected_k.is_admissible()?1:0,
                                (!witness->safety.stereo_required||(witness->safety.stereo&&witness->safety.stereo->passes_hard_gate()))?1:0,
                                witness->full_m16_peak.value_or(-1.0));
                            can::music_report::proximity(role.c_str(),witness->proximity);
                            reportKnownDistances(role.c_str(),witness->proximity);
                            can::music_report::observation(role.c_str(),0U,can::summarize_attempt(*witness));
                            return witness;
                        };
                        if(predictive){
                            const auto predicted=fit?(finishing?
                                ge::project_d10(*fixed,policy.amount,*fit,cap==24U?0.95:1.0):
                                ge::select_d10(*fixed,policy.amount,*fit)):std::nullopt;
                            if(predicted&&predicted->tonal_excess<=1e-9&&predicted->max_d10_excess<=1e-9&&
                               predicted->tonal_loss+1e-9<fit->zero_loss){
                                const auto role=prefix+(predicted->strength==1.0?"-full":"-backoff");
                                qInfo("Mission D2P selection: role=%s strength=%.17g loss=%.17g zero_loss=%.17g tonal_excess=%.17g d10_excess=%.17g protected_count=%zu",
                                    role.c_str(),predicted->strength,predicted->tonal_loss,fit->zero_loss,
                                    predicted->tonal_excess,predicted->max_d10_excess,predicted->protected_count);
                                for(const auto& cell:predicted->protected_values)
                                    qInfo("Mission D2P D10: role=%s component=%zu predicted=%.17g",role.c_str(),cell.first,cell.second);
                                if(predicted->strength==1.0)(void)runStage(prefix+"-full",1.0,{});
                                else skipped(prefix+"-full","not_applicable");
                                skipped(prefix+"-stereo","not_applicable");
                                if(predicted->strength<1.0)(void)runStage(prefix+"-backoff",predicted->strength,{});
                                else skipped(prefix+"-backoff","not_applicable");
                                skipped(prefix+"-backoff-stereo","not_applicable");
                            }else{
                                skipped(prefix+"-full","prediction_unavailable");
                                skipped(prefix+"-stereo","not_applicable");
                                skipped(prefix+"-backoff","not_applicable");
                                skipped(prefix+"-backoff-stereo","not_applicable");
                            }
                            continue;
                        }
                        const auto parent=runStage(prefix+"-full",1.0,{});
                        std::optional<can::NativeDraftQualification> repaired;
                        if(parent){
                            const auto correction=ge::low_end_repair(*parent);
                            if(correction)repaired=runStage(prefix+"-stereo",1.0,correction);
                            else skipped(prefix+"-stereo","not_applicable");
                        }else skipped(prefix+"-stereo","parent_unavailable");
                        const auto* bestMeasured=repaired?&*repaired:parent?&*parent:nullptr;
                        double factor=1.0;
                        bool backoffAvailable=bestMeasured!=nullptr;
                        if(bestMeasured&&!bestMeasured->admissible_diagnostic()){
                            for(const auto* attempt:std::array<const can::NativeDraftQualification*,2>{parent?&*parent:nullptr,repaired?&*repaired:nullptr}){
                                if(!attempt||attempt->safety.protected_k.is_admissible())continue;
                                const auto bound=ge::protected_backoff(*attempt);
                                if(!bound){backoffAvailable=false;break;}
                                factor=(std::min)(factor,*bound);
                            }
                            // When only a physical gate remains, make a
                            // single bounded half-strength alternative.
                            if(factor>=1.0)factor=0.5;
                        }
                        if(backoffAvailable&&factor<1.0&&bestMeasured&&!bestMeasured->admissible_diagnostic()){
                            const auto reduced=runStage(prefix+"-backoff",factor,{});
                            const auto correction=reduced?ge::low_end_repair(*reduced):std::nullopt;
                            if(correction)(void)runStage(prefix+"-backoff-stereo",factor,correction);
                            else skipped(prefix+"-backoff-stereo",reduced?"not_applicable":"parent_unavailable");
                        }else{
                            skipped(prefix+"-backoff",backoffAvailable?"not_needed":"parent_unavailable");
                            skipped(prefix+"-backoff-stereo","not_applicable");
                        }
                    }
                    QVERIFY(calls<=(finishing?2U:predictive?3U:8U));
                    QVERIFY(base->matches(session.masteringChainState->chain(),session.masteringChainState->execution_bindings()));
                    QVERIFY(session.selector.processed_realization_snapshot()==beforePcm);
                    QVERIFY(session.masteringChainState->execution_bindings()==beforeBindings);
                    QVERIFY(a::native_qt_search_still_current_on_owner(controllers,fanout,session.selector,session.gold,*captured));
                    qInfo("Mission D2R complete: calls=%zu unchanged Fixed, no search",calls);
                    return;
                }
                for(const std::size_t cap:{6U,12U,24U,32U}){
                    const auto role=std::string("D2-")+std::to_string(cap);
                    const auto fit=known_solution::global_eq::fit(*fixed,policy.amount,cap);
                    if(!fit){
                        qInfo("Mission D2 result: role=%s terminal=prediction_unavailable",role.c_str());
                        continue;
                    }
                    std::size_t active=0U;
                    for(const auto& eqBlock:fit->blocks)active+=eqBlock.bands().size();
                    QVERIFY(active<=cap&&fit->blocks.size()<=(cap+5U)/6U);
                    const auto trim=can::m19_predictive_gain_trim(*fixed,policy.amount,policy.requested,
                        policy.independent_ceiling_db_tp,fit->energy_delta_db);
                    qInfo("Mission D2 fit: role=%s cap=%zu active=%zu blocks=%zu evaluations=%zu zero_loss=%.17g loss=%.17g penalty=%.17g guard_excess=%.17g energy_db=%.17g trim_available=%d trim_db=%.17g elapsed_ms=%lld",
                        role.c_str(),cap,active,fit->blocks.size(),fit->evaluations,fit->zero_loss,fit->loss,fit->penalty,
                        fit->guard_excess,fit->energy_delta_db,trim?1:0,trim.value_or(0.0),fit->elapsed_ms);
                    if(!active){
                        qInfo("Mission D2 result: role=%s terminal=no_nonzero_filter",role.c_str());
                        continue;
                    }
                    std::vector<can::OrdinaryAddition> additions;
                    const auto append=[&](can::Slot slot,const dsp::ModuleParameterPayload& payload){
                        core::Uuid::Bytes bytes{};bytes[0]=0xee;bytes[6]=0x40;bytes[8]=0x80;
                        bytes[15]=static_cast<std::uint8_t>(additions.size()+1U);
                        const auto id=dsp::ModuleInstanceId::from_uuid(core::Uuid{bytes});
                        if(!id)return false;
                        additions.push_back({gap,*id.value(),std::string(can::slot_types[*can::slot_index(slot)]),payload});
                        return true;
                    };
                    for(const auto& eqBlock:fit->blocks)QVERIFY(append(can::Slot::peq,eqBlock));
                    if(trim&&*trim!=0.0){
                        const auto gain=dsp::GainParameters::create(*trim);
                        QVERIFY(gain&&append(can::Slot::input_gain,*gain.value()));
                    }
                    const auto job=can::NativeDraftJob::create_additions(*base,additions,*owners,operation.value()->protected_ids);
                    if(!job){
                        qInfo("Mission D2 result: role=%s terminal=graph_refused",role.c_str());
                        continue;
                    }
                    std::string refusal;
                    const auto witness=can::qualify_native_draft(*job,*owners,*pair.value(),*fixed,spec,
                        policy.exact_generation,policy.amount,policy.requested,policy.independent_ceiling_db_tp,
                        policy.file_based_lra_policy_attested,nullptr,can::QualificationPass::fresh_replay,&refusal);
                    if(!witness){
                        qInfo("Mission D2 result: role=%s terminal=unavailable",role.c_str());
                        qInfo("Mission D2 refusal: role=%s reason=%s",role.c_str(),refusal.c_str());
                        continue;
                    }
                    qInfo("Mission D2 result: role=%s terminal=%s pcm=%s peak_pass=%d protected_pass=%d stereo_pass=%d peak_linear=%.17g",
                        role.c_str(),witness->admissible_diagnostic()?"admissible":"rejected",witness->fresh_pcm_sha256.c_str(),
                        witness->safety.peak.passes()?1:0,witness->safety.protected_k.is_admissible()?1:0,
                        (!witness->safety.stereo_required||(witness->safety.stereo&&witness->safety.stereo->passes_hard_gate()))?1:0,
                        witness->full_m16_peak.value_or(-1.0));
                    can::music_report::proximity(role.c_str(),witness->proximity);
                    reportKnownDistances(role.c_str(),witness->proximity);
                    can::music_report::observation(role.c_str(),0U,can::summarize_attempt(*witness));
                }
                QVERIFY(base->matches(session.masteringChainState->chain(),session.masteringChainState->execution_bindings()));
                QVERIFY(session.selector.processed_realization_snapshot()==beforePcm);
                QVERIFY(session.masteringChainState->execution_bindings()==beforeBindings);
                QVERIFY(a::native_qt_search_still_current_on_owner(controllers,fanout,session.selector,session.gold,*captured));
                qInfo("Mission D2 complete: four band caps, unchanged Fixed, no search");
                return;
            }
            if(!oracleCase.isEmpty()&&qEnvironmentVariableIntValue("RGSML_L3_KNOWN_SOLUTION_DYNAMICS")==1){
                QVERIFY(oracleCase=="dynamic-eq"||oracleCase=="compressor"||oracleCase=="transient");
                const auto proposals=known_solution::dynamics_proposals(oracleCase,*fixed,policy.amount,policy.requested);
                QVERIFY(proposals.size()<=2U);
                qInfo("Mission E proposals: count=%zu",proposals.size());
                for(const auto& proposal:proposals){
                    const auto position=base->inventory.positions[*can::slot_index(proposal.slot)];
                    QVERIFY(position);
                    const can::SlotEdit edit{proposal.slot,base->chain.instances()[*position].instance_id(),proposal.payload,false};
                    const auto draft=can::draft_by_instance(*base,std::span<const can::SlotEdit>{&edit,1});
                    QVERIFY(draft);
                    const auto job=can::NativeDraftJob::create(*base,*draft,*owners);
                    QVERIFY(job);
                    std::string refusal;
                    const auto witness=can::qualify_native_draft(*job,*owners,*pair.value(),*fixed,spec,
                        policy.exact_generation,policy.amount,policy.requested,policy.independent_ceiling_db_tp,
                        policy.file_based_lra_policy_attested,nullptr,can::QualificationPass::fresh_replay,&refusal);
                    if(!witness){
                        qInfo("Mission E result: role=%s terminal=unavailable",proposal.role);
                        qInfo("Mission E refusal: role=%s reason=%s",proposal.role,refusal.c_str());
                        continue;
                    }
                    qInfo("Mission E result: role=%s terminal=%s pcm=%s peak_pass=%d protected_pass=%d stereo_pass=%d",
                        proposal.role,witness->admissible_diagnostic()?"admissible":"rejected",witness->fresh_pcm_sha256.c_str(),
                        witness->safety.peak.passes()?1:0,witness->safety.protected_k.is_admissible()?1:0,
                        (!witness->safety.stereo_required||(witness->safety.stereo&&witness->safety.stereo->passes_hard_gate()))?1:0);
                    can::music_report::proximity(proposal.role,witness->proximity);
                    reportKnownDistances(proposal.role,witness->proximity);
                    can::music_report::observation(proposal.role,0U,can::summarize_attempt(*witness));
                }
                QVERIFY(base->matches(session.masteringChainState->chain(),session.masteringChainState->execution_bindings()));
                QVERIFY(session.selector.processed_realization_snapshot()==beforePcm);
                QVERIFY(session.masteringChainState->execution_bindings()==beforeBindings);
                QVERIFY(a::native_qt_search_still_current_on_owner(controllers,fanout,session.selector,session.gold,*captured));
                qInfo("Mission E complete: unchanged Fixed, no search");
                return;
            }
            if(!oracleCase.isEmpty()&&qEnvironmentVariableIntValue("RGSML_L3_KNOWN_SOLUTION_STEREO_ENERGY")==1){
                // Test-only experiment: same authenticated Fixed and Gold,
                // same native DSP and admission for the two alternatives.
                QVERIFY(oracleCase=="stereo");
                QVERIFY(known_solution::stereo_energy_seed_contract());
                const auto sourceEnergy=known_solution::stereo_energy(beforePcm->view());
                const auto targetEnergy=known_solution::stereo_energy(decodedReference->view());
                QVERIFY(sourceEnergy&&targetEnergy);
                const auto width=sourceEnergy->width(),targetWidth=targetEnergy->width();
                QVERIFY(width&&targetWidth);
                qInfo("Mission C baseline: width=%.17g target_width=%.17g energy=%.17g target_energy=%.17g",
                    *width,*targetWidth,sourceEnergy->total(),targetEnergy->total());
                const auto position=base->inventory.positions[*can::slot_index(can::Slot::stereo)];
                QVERIFY(position);
                const bool spectral=qEnvironmentVariableIntValue("RGSML_L3_KNOWN_SOLUTION_SPECTRAL_STEREO")==1;
                for(const bool neutral:{false,true}){
                    if(spectral&&!neutral)continue;
                    const char* role=spectral?"D-spectral":neutral?"C-neutral":"C-symmetric";
                    std::optional<known_solution::SpectralStereoSeed> coordinated;
                    auto seed=known_solution::stereo_energy_seed(*width,*targetWidth,neutral);
                    if(spectral){
                        const auto geometry=a::m09_frozen::derive_native_fixed_seed_geometry(*fixed,*pair.value(),spec,nativeRateHz);
                        if(geometry)coordinated=known_solution::spectral_stereo_seed(*fixed,policy.amount,*geometry,*width,*targetWidth);
                        seed=coordinated?std::optional<known_solution::StereoEnergySeed>{coordinated->broadband}:std::nullopt;
                        if(coordinated)qInfo("Mission D spectral: center_hz=%.17g shelf_db=%.17g high_residual_db=%.17g cells=%zu",
                            coordinated->center_hz,coordinated->shelf_db,coordinated->high_residual_db,coordinated->supported_high_cells);
                    }
                    if(!seed){
                        qInfo("Mission C result: role=%s terminal=unreachable",role);
                        continue;
                    }
                    qInfo("Mission C seed: role=%s mid_db=%.17g side_db=%.17g mute=%d limited=%d",
                        role,seed->mid_db,seed->side_db,seed->mute?1:0,seed->limited?1:0);
                    const auto payload=dsp::StereoMsParameters::create(seed->mid_db,seed->side_db,seed->mute);
                    QVERIFY(payload);
                    std::vector<can::SlotEdit> edits;
                    if(coordinated){
                        const auto eqPosition=base->inventory.positions[*can::slot_index(can::Slot::peq)];
                        QVERIFY(eqPosition);
                        edits.push_back({can::Slot::peq,base->chain.instances()[*eqPosition].instance_id(),coordinated->side_eq,false});
                    }
                    edits.push_back({can::Slot::stereo,base->chain.instances()[*position].instance_id(),*payload.value(),false});
                    const auto draft=can::draft_by_instance(*base,edits);
                    QVERIFY(draft);
                    const auto job=can::NativeDraftJob::create(*base,*draft,*owners);
                    QVERIFY(job);
                    std::string refusal;
                    const auto witness=can::qualify_native_draft(*job,*owners,*pair.value(),*fixed,spec,
                        policy.exact_generation,policy.amount,policy.requested,policy.independent_ceiling_db_tp,
                        policy.file_based_lra_policy_attested,nullptr,can::QualificationPass::fresh_replay,&refusal);
                    if(!witness){
                        qInfo("Mission C result: role=%s terminal=unavailable",role);
                        qInfo("Mission C refusal: role=%s reason=%s",role,refusal.c_str());
                        continue;
                    }
                    // Measure full-track energy on a separately rendered
                    // exact graph; never attribute unmatched PCM to witness.
                    const auto req=render::RenderRequest::create(owners->current_prepared->view(),
                        owners->current_prepared->view().absolute_range(),draft->chain,draft->bindings,owners->maximum_block_frames);
                    QVERIFY(req);
                    const auto pcm=render::render_preview(*req.value(),*owners->frozen_registry);
                    QVERIFY(pcm);
                    const auto digest=app::internal::native_pcm_sha256(pcm.value()->view()).toStdString();
                    QCOMPARE(digest,witness->fresh_pcm_sha256);
                    const auto actual=known_solution::stereo_energy(pcm.value()->view());
                    QVERIFY(actual&&actual->width());
                    qInfo("Mission C result: role=%s terminal=%s pcm=%s width=%.17g energy=%.17g energy_delta_db=%.17g peak_pass=%d protected_pass=%d stereo_pass=%d",
                        role,witness->admissible_diagnostic()?"admissible":"rejected",digest.c_str(),*actual->width(),
                        actual->total(),10.0*std::log10(actual->total()/sourceEnergy->total()),
                        witness->safety.peak.passes()?1:0,witness->safety.protected_k.is_admissible()?1:0,
                        (!witness->safety.stereo_required||(witness->safety.stereo&&witness->safety.stereo->passes_hard_gate()))?1:0);
                    can::music_report::proximity(role,witness->proximity);
                    reportKnownDistances(role,witness->proximity);
                    can::music_report::observation(role,0U,can::summarize_attempt(*witness));
                }
                QVERIFY(base->matches(session.masteringChainState->chain(),session.masteringChainState->execution_bindings()));
                QVERIFY(session.selector.processed_realization_snapshot()==beforePcm);
                QVERIFY(session.masteringChainState->execution_bindings()==beforeBindings);
                QVERIFY(a::native_qt_search_still_current_on_owner(controllers,fanout,session.selector,session.gold,*captured));
                if(spectral)qInfo("Mission D complete: one spectral alternative, unchanged Fixed, no search");
                else qInfo("Mission C complete: two alternatives, unchanged Fixed, no search");
                return;
            }
            if(!oracleCase.isEmpty()&&qEnvironmentVariableIntValue("RGSML_L3_KNOWN_SOLUTION_HEADROOM_ORACLE")==1){
                // Same authenticated P/G/F as the ordinary oracle. Test-only
                // known graphs; no permission change or solver hint.
                QVERIFY(oracleCase=="stereo"||oracleCase=="dynamic-eq"||oracleCase=="compressor");
                const auto gate=a::m11_frozen::assess_native_fixed_targets(*fixed,policy.amount,policy.requested);
                QVERIFY(gate.valid_current&&!gate.all_requested_targets_met);
                const auto nodes=base->chain.instances();
                QVERIFY(!nodes.empty()&&can::slot_for_type(nodes.back().module_type_id())==can::Slot::p2&&!nodes.back().active());
                for(const double h:{0.0,3.0,4.0,6.0}){
                    auto additions=known_solution::headroom_graph(oracleCase,h,h);
                    QVERIFY(additions);
                    for(auto& add:*additions)add.original_gap=nodes.size()-1U;
                    const auto job=can::NativeDraftJob::create_additions(*base,*additions,*owners,operation.value()->protected_ids);
                    if(!job){
                        qInfo("Headroom native oracle: case=%s attenuation=%.1f terminal=graph_refused",qPrintable(oracleCase),h);
                        continue;
                    }
                    std::string refusal;
                    const auto witness=can::qualify_native_draft(*job,*owners,*pair.value(),*fixed,spec,
                        policy.exact_generation,policy.amount,policy.requested,policy.independent_ceiling_db_tp,
                        policy.file_based_lra_policy_attested,nullptr,can::QualificationPass::fresh_replay,&refusal);
                    if(!witness){
                        qInfo("Headroom native oracle: case=%s attenuation=%.1f terminal=unavailable",qPrintable(oracleCase),h);
                        qInfo("Headroom native oracle refusal: %s",refusal.c_str());
                        continue;
                    }
                    const auto role=QString("AH-%1").arg(h,0,'f',0).toStdString();
                    qInfo("Headroom native oracle: case=%s attenuation=%.1f terminal=%s exact_pcm=%d pcm=%s peak_pass=%d protected_pass=%d stereo_pass=%d",
                        qPrintable(oracleCase),h,witness->admissible_diagnostic()?"admissible":"rejected",
                        witness->fresh_pcm_sha256==referenceHash.toStdString()?1:0,witness->fresh_pcm_sha256.c_str(),
                        witness->safety.peak.passes()?1:0,witness->safety.protected_k.is_admissible()?1:0,
                        (!witness->safety.stereo_required||(witness->safety.stereo&&witness->safety.stereo->passes_hard_gate()))?1:0);
                    can::music_report::proximity(role.c_str(),witness->proximity);
                    reportKnownDistances(role.c_str(),witness->proximity);
                    can::music_report::observation(role.c_str(),0U,can::summarize_attempt(*witness));
                }
                QVERIFY(base->matches(session.masteringChainState->chain(),session.masteringChainState->execution_bindings()));
                QVERIFY(session.selector.processed_realization_snapshot()==beforePcm);
                QVERIFY(a::native_qt_search_still_current_on_owner(controllers,fanout,session.selector,session.gold,*captured));
                qInfo("Headroom native oracle complete: four conditions, unchanged Fixed, no search");
                return;
            }
            if(!oracleCase.isEmpty()){
                // Separate invocation: no search or engine receives this
                // known payload. Rebuild on the exact immutable Fixed graph.
                const auto additions=known_solution::case_additions(oracleCase);
                QVERIFY(additions&&!additions->empty());
                std::vector<can::SlotEdit> edits;
                for(const auto& add:*additions){
                    const auto family=can::slot_for_type(add.type);
                    QVERIFY(family);
                    const auto position=base->inventory.positions[*can::slot_index(*family)];
                    QVERIFY(position);
                    edits.push_back({*family,base->chain.instances()[*position].instance_id(),add.parameters,false});
                }
                const auto draft=can::draft_by_instance(*base,edits);
                QVERIFY(draft);
                const auto gate=a::m11_frozen::assess_native_fixed_targets(*fixed,policy.amount,policy.requested);
                QVERIFY(gate.valid_current);
                if(gate.all_requested_targets_met){
                    qInfo("Known solution oracle: terminal=fixed_already_satisfies");
                    return;
                }
                const auto job=can::NativeDraftJob::create(*base,*draft,*owners);
                QVERIFY(job);
                std::string refusal;
                const auto witness=can::qualify_native_draft(*job,*owners,*pair.value(),*fixed,spec,
                    policy.exact_generation,policy.amount,policy.requested,policy.independent_ceiling_db_tp,
                    policy.file_based_lra_policy_attested,nullptr,can::QualificationPass::fresh_replay,&refusal);
                if(!witness){
                    qInfo("Known solution oracle: terminal=unavailable");
                    qInfo("Known solution oracle refusal: %s",refusal.c_str());
                }else{
                    const bool exact=witness->fresh_pcm_sha256==referenceHash.toStdString();
                    qInfo("Known solution oracle: terminal=%s exact_pcm=%d pcm=%s peak_pass=%d protected_pass=%d stereo_pass=%d",
                        witness->admissible_diagnostic()?"admissible":"rejected",exact?1:0,witness->fresh_pcm_sha256.c_str(),
                        witness->safety.peak.passes()?1:0,witness->safety.protected_k.is_admissible()?1:0,
                        (!witness->safety.stereo_required||(witness->safety.stereo&&witness->safety.stereo->passes_hard_gate()))?1:0);
                    can::music_report::proximity("AB-oracle",witness->proximity);
                    reportKnownDistances("AB-oracle",witness->proximity);
                    // Capture the exact native veto reason and protection
                    // evidence, not an inference from the aggregate score.
                    const auto oracleObservation=can::summarize_attempt(*witness);
                    can::music_report::observation("known-oracle",0U,oracleObservation);
                }
                QVERIFY(base->matches(session.masteringChainState->chain(),session.masteringChainState->execution_bindings()));
                QVERIFY(session.selector.processed_realization_snapshot()==beforePcm);
                QVERIFY(a::native_qt_search_still_current_on_owner(controllers,fanout,session.selector,session.gold,*captured));
                qInfo("Known solution oracle complete: no search or Product publication");
                return;
            }
        }
        if(v2Domain){
            const auto global=a::m08_frozen::measure_native_gold_proximity(
                fixed->measured_fixed,std::array<bool,4>{true,true,true,true},true);
            QVERIFY(global.canonical_population_current);
            can::music_report::proximity("AB-fixed-global",global);
            qInfo("V2 endpoint scope domain=%zu requested_mask=%u",*v2Domain,1U<<static_cast<unsigned>(*v2Domain));
            const auto gate=a::m11_frozen::assess_native_fixed_targets(*fixed,policy.amount,policy.requested);
            QVERIFY(gate.valid_current);
            qInfo("V2 endpoint M11 fixed gate all_met=%d corrective_mask=%u",gate.all_requested_targets_met?1:0,
                (gate.corrective[0]?1U:0U)|(gate.corrective[1]?2U:0U)|(gate.corrective[2]?4U:0U)|(gate.corrective[3]?8U:0U));
            if(!gate.all_requested_targets_met){
                std::string objectiveFailure;
                const auto objective=m10::diagnostic_native_target_loss(*fixed,fixed->measured_fixed,
                    policy.amount,gate.corrective,&objectiveFailure);
                qInfo("V2 endpoint Fixed objective status=%u measured=%d detail=%s",
                    static_cast<unsigned>(objective.status),objective.valid_measured()?1:0,objectiveFailure.c_str());
                for(std::size_t d=0;d<4U;++d)
                    qInfo("V2 endpoint Fixed objective domain=%zu loss=%.17g coverage=%.17g",d,
                        objective.domain_loss[d].value_or(std::numeric_limits<double>::quiet_NaN()),
                        objective.effective_coverage[d].value_or(std::numeric_limits<double>::quiet_NaN()));
                if(!objective.valid_measured()){
                    const auto guards=a::m11_frozen::bind_native_fixed_to_candidate(*fixed,fixed->measured_fixed,policy.amount);
                    QVERIFY(guards);
                    std::size_t k=0;
                    for(std::size_t i=0;i<fixed->measured_fixed.size();++i){
                        const auto& binding=a::m07_frozen::kBindings[i];
                        for(const auto& component:fixed->measured_fixed[i].configured){
                            QVERIFY(k<guards->size());
                            const auto& guard=(*guards)[k++];
                            if(!gate.corrective[static_cast<std::size_t>(binding.domain)])continue;
                            qInfo("V2 endpoint Fixed objective binding=%s protected=%d required=%d support=%.17g P=%.17g G=%.17g F=%.17g",
                                std::string(binding.binding_id).c_str(),guard.protected_by_m11_mask?1:0,
                                guard.required_in_frozen_k?1:0,component.paired_native_support,
                                guard.prepared_z,guard.gold_z,guard.fixed_z);
                        }
                    }
                    QCOMPARE(k,guards->size());
                    // A supported, protected-only objective plus unavailable
                    // source evidence is neither a failed render nor a full match.
                    // Do not enter search, fabricate zero loss or authorize Apply.
                    const auto d=*v2Domain;
                    if(const auto evidence=m10::classify_native_unavailable_objective(gate,objective)){
                        const auto& e=(*evidence)[d];
                        QVERIFY(e.missing>0U&&e.met>0U&&e.residual==0U);
                        QVERIFY(base->matches(session.masteringChainState->chain(),session.masteringChainState->execution_bindings()));
                        QVERIFY(session.selector.processed_realization_snapshot()==beforePcm);
                        QVERIFY(session.masteringChainState->execution_bindings()==beforeBindings);
                        QVERIFY(a::native_qt_search_still_current_on_owner(controllers,fanout,session.selector,session.gold,*captured));
                        qInfo("V2 endpoint blocked evidence domain=%zu missing=%zu met=%zu residual=%zu coverage=%.17g unchanged_owner=1",
                            d,e.missing,e.met,e.residual,e.coverage);
                        qInfo("V2 endpoint terminal=objective_unavailable domain=%zu calls=0",d);
                        return;
                    }
                }
            }
            if(gate.all_requested_targets_met){
                QVERIFY(base->matches(session.masteringChainState->chain(),session.masteringChainState->execution_bindings()));
                QVERIFY(session.selector.processed_realization_snapshot()==beforePcm);
                QVERIFY(session.masteringChainState->execution_bindings()==beforeBindings);
                QVERIFY(a::native_qt_search_still_current_on_owner(controllers,fanout,session.selector,session.gold,*captured));
                qInfo("V2 endpoint terminal=fixed_already_satisfies domain=%zu calls=0",*v2Domain);
                return;
            }
        }
        using T=m10::Transform;
        const a::m09_frozen::NativeP2CoordinatePolicy p2Policy{
            {T::additive_or_linear,-12.0,0.0,0.0,1.0},
            {T::additive_or_linear,-6.0,6.0,0.0,1.0}};
        // Full qualification is still the default for direct invocations.
        // Focused CI explicitly opts into the single parallel V2 arm.
        const bool focusedParallel=qEnvironmentVariableIntValue("RGSML_L3_V2_PARALLEL_ONLY")==1;
        // Mission A: two blind arms on the same host, same native budget
        // and permissions; neither the historical 8-seed arm nor the
        // parallel parity rerun is necessary for the diagnostic question.

        QVERIFY(!(focusedParallel&&matchedOnly));
        const auto headroomText=qEnvironmentVariable("RGSML_L3_KNOWN_SOLUTION_BLIND_HEADROOM");
        bool headroomOk=false;
        const double headroomDb=headroomText.isEmpty()?0.0:headroomText.toDouble(&headroomOk);
        const bool headroomExperiment=!headroomText.isEmpty();
        QVERIFY(!headroomExperiment||(headroomOk&&matchedOnly&&
            (headroomDb==0.0||headroomDb==3.0||headroomDb==4.0||headroomDb==6.0)));

        qInfo("V2 AB mode=%s",matchedOnly?"known-solution-matched":focusedParallel?"parallel-only":"full-parity");
        std::vector<std::string> serialWitness;
        long long serialWallMs=0;
        for(unsigned arm=matchedOnly?1U:focusedParallel?3U:0U;arm<(matchedOnly?3U:4U);++arm) {
            const bool v2=arm>=2U;
            const bool parallelArm=arm==3U;
            const char* label=arm==0U?"V1-8":arm==1U?"V1-16":parallelArm?"V2-16-parallel":"V2-16";
            const auto engine=can::resolve_engine(v2?"V2":"V1",1U,can::EngineScope::qualification);
            QVERIFY(engine);
            auto budget=arm==0U?can::SearchBudget{}:can::v2_seed_budget();
            if(headroomExperiment)budget.total_attempts=28U;
            budget.refinement.max_attempts=12U;
            budget.refinement.coordinate_pair_blocks=true;
            budget.refinement.balanced_residual_priority=true;
            QVERIFY(can::valid_search_budget(budget));
            QCOMPARE(budget.total_attempts,headroomExperiment?28U:32U);
            QCOMPARE(budget.reserved_fresh_attempts,1U);
            QCOMPARE(budget.seed_attempts,arm==0U?8U:16U);
            qInfo("V2 AB budget arm=%s total=%u seed=%u idir=%u fresh_reserved=%u",label,
                budget.total_attempts,budget.seed_attempts,budget.refinement.max_attempts,budget.reserved_fresh_attempts);
            can::SeedPermissions allow;allow.allow_payload_change.fill(true);allow.allow_activation.fill(true);
            allow.allow_ordinary_additions=true;
            allow.allow_existing_activation=matchedOnly||v2;
            allow.allow_existing_band_addition=matchedOnly||v2;
            if(matchedOnly)qInfo("Known solution matched policy: arm=%s activation=%d band_addition=%d ordinary_addition=%d serial=1",
                label,allow.allow_existing_activation?1:0,allow.allow_existing_band_addition?1:0,allow.allow_ordinary_additions?1:0);
            unsigned serial=0U;
            const auto allocate=[&] {
                core::Uuid::Bytes bytes{};bytes[0]=0xe7;
                const auto n=++serial;
                bytes[12]=static_cast<std::uint8_t>(n>>24U);
                bytes[13]=static_cast<std::uint8_t>(n>>16U);
                bytes[14]=static_cast<std::uint8_t>(n>>8U);
                bytes[15]=static_cast<std::uint8_t>(n);
                return core::Uuid{bytes};
            };
            std::optional<can::SeedBatchRuntime> parallelRuntime;
            std::optional<can::SeedParallelContext> parallelContext;
            if(parallelArm){
                const auto view=owners->current_prepared->view();
                const auto envelope=rgsml::app::offline::analysis_pair_qualification_envelope(
                    static_cast<std::uint64_t>(view.frame_count().value()),
                    static_cast<std::uint64_t>(view.format().channel_count()));
                QVERIFY(envelope);
                parallelRuntime.emplace(*envelope);QVERIFY(parallelRuntime->begin());
                parallelContext.emplace(can::SeedParallelContext{*parallelRuntime,{},[]{
                    return rgsml::app::offline::current_resource_sample(true);
                }});
            }
            const auto started=std::chrono::steady_clock::now();
            const char* diagnosticStage="not_started";
            can::OperatingHeadroomExperiment operatingHeadroom{headroomDb};
            const auto run=can::run_mixed_ordinary_native_search(*base,*owners,*pair.value(),*fixed,spec,
                policy.exact_generation,policy.amount,policy.requested,policy.independent_ceiling_db_tp,
                policy.file_based_lra_policy_attested,budget,allow,allocate,operation.value()->protected_ids,
                p2Policy,nullptr,parallelContext?&*parallelContext:nullptr,nullptr,*engine,&diagnosticStage,
                headroomExperiment?&operatingHeadroom:nullptr);
            qInfo("V2 AB search stage arm=%s stage=%s run=%d experiment=%d seeds=%zu",label,diagnosticStage,
                run?1:0,run&&run->experiment?1:0,run?run->stream.entries.size():0U);
            const auto wallMs=static_cast<long long>(a::native_elapsed_ms(started));
            QVERIFY(run&&run->experiment&&!run->authorizes_apply());
            const auto& result=*run->experiment;
            const auto summary=result.host_summary();
            QVERIFY(summary.reconciled()&&result.total_attempts()<=budget.total_attempts);
            QVERIFY(!result.search.cancelled&&!result.search.screen.trials.empty());
            qInfo("V2 AB arm=%s terminal=%s seed_cap=%u seeds=%zu existing=%zu additive=%zu calls=%zu receipts=%zu fresh=%zu wall_ms=%lld",
                label,can::engine_terminal_name(summary.terminal),budget.seed_attempts,run->stream.entries.size(),
                run->stream.existing,run->stream.additive,result.total_attempts(),summary.receipts,summary.fresh_attempts,
                static_cast<long long>(a::native_elapsed_ms(started)));
            QVERIFY(run->stream.entries.size()<=budget.seed_attempts);
            if(headroomExperiment){
                QVERIFY(operatingHeadroom.prefix_attempts<=can::OperatingHeadroomExperiment::prefix_cap);
                QVERIFY(result.total_attempts()+operatingHeadroom.prefix_attempts<=32U);
                qInfo("Headroom blind: arm=%s attenuation=%.1f gain_authority=%d prefixes=%u replaced=%u native_calls=%zu combined_cap=32",
                    label,headroomDb,operatingHeadroom.gain_authority?1:0,operatingHeadroom.prefix_attempts,
                    operatingHeadroom.replaced,result.total_attempts());
            }
            QVERIFY(v2||!run->stream.predictive_tonal);
            if(matchedOnly){
                const auto reportAttempt=[&](const char* phase,std::size_t index,bool measured,bool admitted,
                    const std::optional<can::AttemptObservation>& observation){
                    qInfo("Known solution trial: arm=%s phase=%s index=%zu measured=%d admitted=%d observed=%d peak_pass=%d protected_pass=%d stereo_pass=%d",
                        label,phase,index,measured?1:0,admitted?1:0,observation?1:0,
                        observation&&observation->peak_pass?1:0,observation&&observation->protected_pass?1:0,
                        observation&&observation->stereo_pass?1:0);
                    if(!observation)return;
                    const auto nan=std::numeric_limits<double>::quiet_NaN();
                    for(std::size_t domain=0;domain<observation->native_distances.size();++domain){
                        const auto& d=observation->native_distances[domain];
                        qInfo("Known solution trial distance: arm=%s phase=%s index=%zu domain=%zu requested=%d current=%d complete=%d p_close=%d c_close=%d coverage=%.17g baseline=%.17g candidate=%.17g",
                            label,phase,index,domain,policy.requested[domain]?1:0,
                            observation->native_population_current&&d.producer_current?1:0,
                            d.required_candidate_components_present?1:0,
                            d.prepared_already_within_frozen_close?1:0,d.candidate_within_frozen_close?1:0,
                            observation->native_coverage[domain].value_or(nan),
                            d.baseline_to_gold_distance.value_or(nan),d.candidate_to_gold_distance.value_or(nan));
                    }
                };
                for(const auto& trial:result.search.screen.trials)
                    reportAttempt("seed",trial.stream_index,trial.measured,trial.admissible,trial.observation);
                if(result.search.complements){
                    const auto& trials=result.search.complements->attempts;
                    for(std::size_t i=0;i<trials.size();++i)
                        reportAttempt("complement",i,trials[i].trial.measured,trials[i].trial.admissible,trials[i].trial.observation);
                }
                const auto reportIDIR=[&](const char* phase,const can::IDIRLedger& ledger){
                    for(std::size_t i=0;i<ledger.attempts.size();++i){
                        const auto& trial=ledger.attempts[i];
                        reportAttempt(phase,i,trial.measured,trial.admissible,trial.observation);
                    }
                };
                if(result.search.refinement)reportIDIR("idir",result.search.refinement->ledger);
                if(result.search.discarded_refinement)reportIDIR("idir_discarded",*result.search.discarded_refinement);
                if(result.fresh){
                    const auto& e=result.fresh->evidence();
                    reportAttempt("fresh",0U,e.target.valid_measured(),
                        result.host_verified_proposal_ready(),can::summarize_attempt(e));
                }
            }
            const auto& audit=run->stream.predictive_audit;
            if(v2){
                const auto fallback=std::numeric_limits<double>::quiet_NaN();
                qInfo("V2 AB M20 predictor audit arm=%s state=%u prefixes=%zu bank_proposals=%zu scored=%zu decoded=%zu improved=%zu zero_loss=%.17g parent_loss=%.17g best_loss=%.17g",
                    label,static_cast<unsigned>(audit.state),audit.native_prefixes,audit.bank_proposals,
                    audit.scored,audit.decoded,audit.improved,audit.zero_loss.value_or(fallback),
                    audit.parent_loss.value_or(fallback),audit.best_loss.value_or(fallback));
                QVERIFY((audit.state==can::PredictiveTonalState::inserted)==run->stream.predictive_tonal.has_value());
                QVERIFY(audit.bank_proposals<=budget.seed_attempts);
                QVERIFY(!audit.global_inserted||(audit.global_ready&&run->stream.predictive_tonal));
                qInfo("V2 AB D2 global Tonal arm=%s ready=%d inserted=%d",label,audit.global_ready?1:0,audit.global_inserted?1:0);
            }
            if(run->stream.predictive_tonal){
                const auto logProtectedCell=[&](std::size_t trial,const can::AttemptObservation& o){
                    // Shadow rows retain exact measured Fixed/candidate
                    // values and native allowance. Report every actual veto,
                    // not the first canonical index alone.
                    if(o.protection_shadow){
                        std::size_t vetoes=0U;
                        for(const auto& row:o.protection_shadow->rows){
                            const auto& g=row.guard;
                            if(!g.protected_by_m11_mask||!row.v1_excess||
                               *row.v1_excess<=g.artistic_soft_margin)continue;
                            ++vetoes;
                            const auto& binding=a::m07_frozen::kBindings[row.binding_index];
                            qInfo("V2 AB M20 predictor M11 veto arm=%s trial=%zu binding=%s component=%zu selector=%s fixed=%.17g reference=%.17g candidate=%.17g excess=%.17g margin=%.17g scale=%.17g",
                                label,trial,std::string(binding.binding_id).c_str(),row.component_index,row.selector.c_str(),
                                g.fixed_z,g.gold_z,g.candidate_z,*row.v1_excess,g.artistic_soft_margin,row.scale);
                        }
                        qInfo("V2 AB M20 predictor M11 veto count arm=%s trial=%zu count=%zu",label,trial,vetoes);
                    }
                    const auto bad=o.protected_reason.first_bad_canonical_index;
                    if(!bad)return;
                    auto offset=*bad;
                    for(const auto& slot:fixed->measured_fixed){
                        if(offset<slot.configured.size()){
                            qInfo("V2 AB M20 predictor protected cell arm=%s trial=%zu binding=%s component=%zu selector=%s",
                                label,trial,slot.binding_id.c_str(),offset,slot.configured[offset].candidate_native.selector.c_str());
                            return;
                        }
                        offset-=slot.configured.size();
                    }
                };
                const auto& p=*run->stream.predictive_tonal;
                QVERIFY(p.stream_index<run->stream.entries.size()&&p.final_proxy_loss<p.initial_proxy_loss);
                const auto found=std::find_if(result.search.screen.trials.begin(),result.search.screen.trials.end(),
                    [&](const auto& t){return t.stream_index==p.stream_index;});
                QVERIFY(found!=result.search.screen.trials.end());
                if(found->observation){
                    const auto& o=*found->observation;
                    qInfo("V2 AB M20 predictor safety arm=%s index=%zu peak_pass=%d protected_pass=%d stereo_pass=%d peak_reason=%u protected_reason=%u peak_linear=%.17g",
                        label,p.stream_index,o.peak_pass?1:0,o.protected_pass?1:0,o.stereo_pass?1:0,
                        static_cast<unsigned>(o.peak_reason),static_cast<unsigned>(o.protected_reason.reason),
                        o.full_m16_peak.value_or(std::numeric_limits<double>::quiet_NaN()));
                    logProtectedCell(p.stream_index,o);
                }
                qInfo("V2 AB M20 predictor arm=%s index=%zu initial_loss=%.17g final_loss=%.17g energy_db=%.17g measured=%d admitted=%d tonal_pct=%.17g",
                    label,p.stream_index,p.initial_proxy_loss,p.final_proxy_loss,p.estimated_energy_change_db,
                    found->measured?1:0,found->admissible?1:0,
                    found->observation?100.0*found->observation->domain_proximity[0].value_or(std::numeric_limits<double>::quiet_NaN()):std::numeric_limits<double>::quiet_NaN());
                QVERIFY(p.compensated_stream_index.has_value()==p.compensation_gain_db.has_value());
                if(p.compensated_stream_index){
                    QVERIFY(*p.compensated_stream_index<run->stream.entries.size()&&*p.compensated_stream_index!=p.stream_index);
                    const auto coupled=std::find_if(result.search.screen.trials.begin(),result.search.screen.trials.end(),
                        [&](const auto& t){return t.stream_index==*p.compensated_stream_index;});
                    QVERIFY(coupled!=result.search.screen.trials.end());
                    if(coupled->observation){
                        const auto& o=*coupled->observation;
                        qInfo("V2 AB M20 predictor safety arm=%s index=%zu peak_pass=%d protected_pass=%d stereo_pass=%d peak_reason=%u protected_reason=%u peak_linear=%.17g",
                            label,*p.compensated_stream_index,o.peak_pass?1:0,o.protected_pass?1:0,o.stereo_pass?1:0,
                            static_cast<unsigned>(o.peak_reason),static_cast<unsigned>(o.protected_reason.reason),
                            o.full_m16_peak.value_or(std::numeric_limits<double>::quiet_NaN()));
                        logProtectedCell(*p.compensated_stream_index,o);
                    }
                    qInfo("V2 AB M20 predictor M19 coupled arm=%s index=%zu gain_db=%.17g admitted=%d tonal_pct=%.17g loudness_pct=%.17g",
                        label,*p.compensated_stream_index,*p.compensation_gain_db,coupled->admissible?1:0,
                        coupled->observation?100.0*coupled->observation->domain_proximity[0].value_or(std::numeric_limits<double>::quiet_NaN()):std::numeric_limits<double>::quiet_NaN(),
                        coupled->observation?100.0*coupled->observation->domain_proximity[3].value_or(std::numeric_limits<double>::quiet_NaN()):std::numeric_limits<double>::quiet_NaN());
                }else qInfo("V2 AB M20 predictor M19 coupled arm=%s no_alternate=1",label);
                QVERIFY(p.backoff_stream_index.has_value()==p.backoff_fraction.has_value());
                if(p.backoff_stream_index){
                    QVERIFY(*p.backoff_stream_index<run->stream.entries.size()&&
                        *p.backoff_stream_index!=p.stream_index&&p.compensated_stream_index!=p.backoff_stream_index);
                    const auto trial=std::find_if(result.search.screen.trials.begin(),result.search.screen.trials.end(),
                        [&](const auto& t){return t.stream_index==*p.backoff_stream_index;});
                    QVERIFY(trial!=result.search.screen.trials.end());
                    const auto missing=std::numeric_limits<double>::quiet_NaN();
                    qInfo("V2 AB M20 predictor backoff arm=%s index=%zu fraction=%.17g measured=%d admitted=%d tonal_pct=%.17g",
                        label,*p.backoff_stream_index,*p.backoff_fraction,trial->measured?1:0,trial->admissible?1:0,
                        trial->observation?100.0*trial->observation->domain_proximity[0].value_or(missing):missing);
                    if(trial->observation){
                        const auto& o=*trial->observation;
                        qInfo("V2 AB M20 predictor safety arm=%s index=%zu peak_pass=%d protected_pass=%d stereo_pass=%d peak_reason=%u protected_reason=%u peak_linear=%.17g",
                            label,*p.backoff_stream_index,o.peak_pass?1:0,o.protected_pass?1:0,o.stereo_pass?1:0,
                            static_cast<unsigned>(o.peak_reason),static_cast<unsigned>(o.protected_reason.reason),
                            o.full_m16_peak.value_or(missing));
                        logProtectedCell(*p.backoff_stream_index,o);
                    }
                }else qInfo("V2 AB M20 predictor backoff arm=%s no_alternate=1",label);
            }else qInfo("V2 AB M20 predictor arm=%s no_alternate=1",label);
            const auto complementCount=result.search.complements?result.search.complements->attempts.size():0U;
            QVERIFY(complementCount<=(v2?3U:0U));
            const auto repairCount=result.search.mbeq_repairs?result.search.mbeq_repairs->attempts.size():0U;
            QVERIFY(repairCount<=(v2?2U:0U));
            if(v2){
                const auto& mbeqAudit=run->stream.mbeq_audit;
                qInfo("V2 AB MBEQ proposal arm=%s state=%u index=%lld capacity=%zu active=%zu strength=%.17g zero=%.17g proxy=%.17g reused=%d free=%zu",
                    label,static_cast<unsigned>(mbeqAudit.state),mbeqAudit.stream_index?static_cast<long long>(*mbeqAudit.stream_index):-1LL,
                    mbeqAudit.capacity,mbeqAudit.active_bands,mbeqAudit.strength,mbeqAudit.zero_loss,mbeqAudit.proxy_cost,
                    mbeqAudit.reused_existing?1:0,mbeqAudit.reuse_capacity);
                qInfo("V2 AB MBEQ repair arm=%s attempts=%zu winner=%d",label,repairCount,
                    result.search.mbeq_repairs&&result.search.mbeq_repairs->winner?1:0);
                if(result.search.mbeq_repairs)for(const auto& item:result.search.mbeq_repairs->attempts)
                    qInfo("V2 AB MBEQ repair trial arm=%s parent=%zu strength=%.17g measured=%d admitted=%d",
                        label,item.proposal.parent_index,item.proposal.strength,item.trial.measured?1:0,item.trial.admissible?1:0);
            }
            qInfo("V2 AB complement arm=%s attempts=%zu winner=%d idir_attempts=%zu",label,complementCount,
                result.search.complements&&result.search.complements->winner?1:0,
                result.search.refinement_attempts());
            std::size_t guided=0U,guidedAdmitted=0U,guidedAccepted=0U;
            if(result.search.refinement)for(const auto& attempt:result.search.refinement->ledger.attempts){
                if(!attempt.m20_guided)continue;
                ++guided;
                if(attempt.admissible)++guidedAdmitted;
                if(attempt.accepted)++guidedAccepted;
            }
            if(result.search.discarded_refinement)for(const auto& attempt:result.search.discarded_refinement->attempts){
                if(!attempt.m20_guided)continue;
                ++guided;
                if(attempt.admissible)++guidedAdmitted;
                if(attempt.accepted)++guidedAccepted;
            }
            QVERIFY(guidedAccepted<=guidedAdmitted&&guidedAdmitted<=guided);
            QVERIFY(v2||guided==0U);
            qInfo("V2 AB M20 guidance arm=%s attempts=%zu admitted=%zu accepted=%zu",
                label,guided,guidedAdmitted,guidedAccepted);
            if(v2){
                std::vector<std::string> witness{can::engine_terminal_name(summary.terminal),
                    std::to_string(result.total_attempts()),std::to_string(summary.receipts),
                    std::to_string(summary.fresh_attempts)};
                for(const auto& entry:run->stream.entries){
                    QVERIFY(entry.candidate);
                    witness.push_back(can::music_report::graph_digest(entry.candidate->candidate_identity));
                }
                if(result.search.complements){
                    const auto& complement=*result.search.complements;
                    QVERIFY(complement.joined_attempts<=complement.attempts.size());
                    QVERIFY(complement.companion_completed<=complement.joined_attempts);
                    if(!parallelArm)QVERIFY(complement.joined_attempts==0U);
                    for(std::size_t complementIndex=0;complementIndex<complement.attempts.size();++complementIndex){
                        const auto& attempt=complement.attempts[complementIndex];
                        const auto& p=attempt.proposal;
                        const auto missing=std::numeric_limits<double>::quiet_NaN();
                        qInfo("V2 AB M20 predictor complement arm=%s parent=%zu donor=%zu transplant=%d tonal_advantage_pct=%.17g measured=%d admitted=%d tonal_pct=%.17g loudness_pct=%.17g",
                            label,p.parent_index,p.complement_index,p.tonal_transplant?1:0,100.0*p.tonal_advantage,
                            attempt.trial.measured?1:0,attempt.trial.admissible?1:0,
                            attempt.trial.observation?100.0*attempt.trial.observation->domain_proximity[0].value_or(missing):missing,
                            attempt.trial.observation?100.0*attempt.trial.observation->domain_proximity[3].value_or(missing):missing);
                        qInfo("V2 AB complement decision arm=%s index=%zu selected=%d balanced_loss=%.17g dynamics_pct=%.17g stereo_pct=%.17g peak_pass=%d protected_pass=%d stereo_pass=%d",
                            label,complementIndex,complement.winner&&*complement.winner==complementIndex?1:0,
                            attempt.trial.balanced_target.value_or(missing),
                            attempt.trial.observation?100.0*attempt.trial.observation->domain_proximity[1].value_or(missing):missing,
                            attempt.trial.observation?100.0*attempt.trial.observation->domain_proximity[2].value_or(missing):missing,
                            attempt.trial.observation&&attempt.trial.observation->peak_pass?1:0,
                            attempt.trial.observation&&attempt.trial.observation->protected_pass?1:0,
                            attempt.trial.observation&&attempt.trial.observation->stereo_pass?1:0);
                        qInfo("V2 AB complement stereo donor arm=%s index=%zu advantage_pct=%.17g transplant=%d",
                            label,complementIndex,100.0*p.stereo_advantage,p.stereo_transplant?1:0);
                        if(p.coexistence_stereo_donor){
                            QVERIFY(v2&&p.tonal_transplant&&p.stereo_transplant);
                            QVERIFY(*p.coexistence_stereo_donor<run->stream.entries.size());
                            QVERIFY(*p.coexistence_stereo_donor!=p.complement_index);
                            qInfo("V2 AB complement coexistence arm=%s parent=%zu tonal_donor=%zu stereo_donor=%zu measured=%d admitted=%d",
                                label,p.parent_index,p.complement_index,*p.coexistence_stereo_donor,
                                attempt.trial.measured?1:0,attempt.trial.admissible?1:0);
                            witness.push_back(std::to_string(*p.coexistence_stereo_donor));
                        }
                        if(attempt.trial.observation&&!attempt.trial.observation->protected_pass){
                            const auto& observed=*attempt.trial.observation;
                            qInfo("V2 AB complement protection arm=%s index=%zu reason=%u",
                                label,complementIndex,static_cast<unsigned>(observed.protected_reason.reason));
                            if(observed.protection_shadow){
                                for(const auto& row:observed.protection_shadow->rows){
                                    const auto& g=row.guard;
                                    if(!g.protected_by_m11_mask||!row.v1_excess||
                                       *row.v1_excess<=g.artistic_soft_margin||
                                       row.binding_index>=a::m07_frozen::kBindings.size())continue;
                                    const auto& binding=a::m07_frozen::kBindings[row.binding_index];
                                    qInfo("V2 AB complement M11 veto arm=%s index=%zu binding=%s component=%zu selector=%s fixed=%.17g reference=%.17g candidate=%.17g excess=%.17g margin=%.17g",
                                        label,complementIndex,std::string(binding.binding_id).c_str(),row.component_index,
                                        row.selector.c_str(),g.fixed_z,g.gold_z,g.candidate_z,*row.v1_excess,g.artistic_soft_margin);
                                }
                            }
                            if(observed.protected_reason.first_bad_canonical_index){
                                auto offset=*observed.protected_reason.first_bad_canonical_index;
                                for(const auto& slot:fixed->measured_fixed){
                                    if(offset<slot.configured.size()){
                                        qInfo("V2 AB complement protected cell arm=%s index=%zu binding=%s component=%zu selector=%s",
                                            label,complementIndex,slot.binding_id.c_str(),offset,slot.configured[offset].candidate_native.selector.c_str());
                                        break;
                                    }
                                    offset-=slot.configured.size();
                                }
                            }
                        }
                        witness.push_back(std::to_string(p.stereo_transplant));
                        witness.push_back(std::to_string(p.tonal_transplant));
                        witness.push_back(can::music_report::graph_digest(attempt.proposal.draft.candidate_identity));
                        witness.push_back(std::to_string(attempt.trial.measured));
                        witness.push_back(std::to_string(attempt.trial.admissible));
                    }
                    witness.push_back(complement.winner?std::to_string(*complement.winner):"no-complement-winner");
                    qInfo("V2 AB complement workers arm=%s joined=%zu companion=%zu fallback=%zu",
                        label,complement.joined_attempts,complement.companion_completed,complement.serial_fallbacks);
                }
                std::size_t joined=0U,companions=0U,fallbacks=0U;
                if(result.search.refinement){
                    const auto& ledger=result.search.refinement->ledger;
                    QVERIFY(ledger.reconciled());
                    const auto eligibleMask=ledger.eligible_slot_mask.value_or(0U);
                    qInfo("V2 AB IDIR eligibility arm=%s mask=%u peq=%d deq=%d passes=%u stop=%u",
                        label,static_cast<unsigned>(eligibleMask),
                        (eligibleMask&(1U<<static_cast<unsigned>(can::Slot::peq)))?1:0,
                        (eligibleMask&(1U<<static_cast<unsigned>(can::Slot::dynamic_eq)))?1:0,
                        static_cast<unsigned>(ledger.passes),static_cast<unsigned>(ledger.stop));
                    joined=ledger.joined_attempts;companions=ledger.companion_completed;fallbacks=ledger.serial_fallbacks;
                    for(std::size_t i=0;i<ledger.attempts.size();++i){
                        const auto& attempt=ledger.attempts[i];
                        const auto graph=can::music_report::graph_digest(attempt.trial_identity);
                        witness.push_back(graph);
                        witness.push_back(std::to_string(attempt.accepted));
                        qInfo("V2 AB IDIR trial arm=%s index=%zu slot=%u pass=%u measured=%d admitted=%d accepted=%d m20=%d vector=%d graph=%s",
                            label,i,static_cast<unsigned>(attempt.block),attempt.pass_index,
                            attempt.measured?1:0,attempt.admissible?1:0,attempt.accepted?1:0,attempt.m20_guided?1:0,attempt.m20_vector?1:0,graph.c_str());
                        if(attempt.observation){
                            const auto& observed=*attempt.observation;
                            qInfo("V2 AB IDIR safety arm=%s index=%zu peak_pass=%d protected_pass=%d stereo_pass=%d peak_reason=%u protected_reason=%u peak_linear=%.17g ceiling_db_tp=%.17g",
                                label,i,observed.peak_pass?1:0,observed.protected_pass?1:0,observed.stereo_pass?1:0,
                                static_cast<unsigned>(observed.peak_reason),static_cast<unsigned>(observed.protected_reason.reason),
                                observed.full_m16_peak.value_or(std::numeric_limits<double>::quiet_NaN()),
                                observed.independent_ceiling.value_or(std::numeric_limits<double>::quiet_NaN()));
                            for(std::size_t d=0;d<4U;++d)
                                qInfo("V2 AB IDIR domain arm=%s index=%zu slot=%u domain=%zu raw_pct=%.17g",
                                    label,i,static_cast<unsigned>(attempt.block),d,
                                    100.0*observed.domain_proximity[d].value_or(std::numeric_limits<double>::quiet_NaN()));
                        }
                    }
                }
                if(result.search.discarded_refinement){
                    const auto& discarded=*result.search.discarded_refinement;
                    QVERIFY(discarded.reconciled());
                    QVERIFY(result.search.route_comparison);
                    QVERIFY(result.search.complements&&result.search.complements->alternate_domain);
                    const auto focus=*result.search.complements->alternate_domain;
                    QVERIFY(focus==0U||focus==2U);
                    witness.push_back(std::to_string(focus));
                    qInfo("V2 AB IDIR alternate focus arm=%s domain=%zu",label,focus);
                    const auto& comparison=*result.search.route_comparison;
                    QVERIFY(comparison.primary_attempts<=comparison.primary_cap&&comparison.alternate_attempts<=comparison.alternate_cap);
                    QCOMPARE(comparison.primary_attempts+comparison.alternate_attempts,result.search.refinement_attempts());
                    QVERIFY(comparison.primary_attempts+comparison.alternate_cap<=12U);
                    const auto missing=std::numeric_limits<double>::quiet_NaN();
                    qInfo("V2 AB IDIR alternate comparison arm=%s primary_cap=%u primary_used=%zu alternate_cap=%u alternate_used=%zu primary_cost=%.17g alternate_cost=%.17g",
                        label,comparison.primary_cap,comparison.primary_attempts,comparison.alternate_cap,comparison.alternate_attempts,
                        comparison.primary_total?comparison.primary_total->total:missing,
                        comparison.alternate_total?comparison.alternate_total->total:missing);
                    for(std::size_t domain=0;domain<4U;++domain)
                        qInfo("V2 AB IDIR alternate comparison domain arm=%s domain=%zu primary_refined_pct=%.17g alternate_refined_pct=%.17g",
                            label,domain,100.0*comparison.primary_proximity[domain].value_or(missing),
                            100.0*comparison.alternate_proximity[domain].value_or(missing));
                    QVERIFY(result.search.refinement);
                    QCOMPARE(result.search.qualification_attempts,result.search.screen.trials.size()+complementCount+
                        repairCount+result.search.refinement_attempts());
                    QVERIFY(result.search.refinement_attempts()<=12U);
                    joined+=discarded.joined_attempts;companions+=discarded.companion_completed;fallbacks+=discarded.serial_fallbacks;
                    witness.push_back(std::to_string(result.search.tonal_alternate_selected));
                    qInfo("V2 AB IDIR alternate arm=%s selected=%d discarded_attempts=%zu kept_attempts=%zu discarded_mask=%u",
                        label,result.search.tonal_alternate_selected?1:0,discarded.attempts.size(),
                        result.search.refinement->ledger.attempts.size(),discarded.eligible_slot_mask.value_or(0U));
                    for(std::size_t i=0;i<discarded.attempts.size();++i){
                        const auto& attempt=discarded.attempts[i];
                        const auto graph=can::music_report::graph_digest(attempt.trial_identity);
                        witness.push_back(graph);witness.push_back(std::to_string(attempt.accepted));
                        qInfo("V2 AB IDIR alternate trial arm=%s index=%zu slot=%u measured=%d admitted=%d accepted=%d m20=%d graph=%s",
                            label,i,static_cast<unsigned>(attempt.block),attempt.measured?1:0,attempt.admissible?1:0,
                            attempt.accepted?1:0,attempt.m20_guided?1:0,graph.c_str());
                        if(attempt.observation)for(std::size_t domain=0;domain<4U;++domain)
                            qInfo("V2 AB IDIR alternate domain arm=%s index=%zu domain=%zu raw_pct=%.17g",
                                label,i,domain,100.0*attempt.observation->domain_proximity[domain].value_or(std::numeric_limits<double>::quiet_NaN()));
                    }
                }
                if(result.host_verified_proposal_ready()){
                    QVERIFY(result.fresh&&result.selected_candidate);
                    witness.push_back(can::music_report::graph_digest(result.selected_candidate->candidate_identity));
                    witness.push_back(result.fresh->evidence().fresh_pcm_sha256);
                }
                qInfo("V2 AB IDIR workers arm=%s joined=%zu companion=%zu fallback=%zu wall_ms=%lld",
                    label,joined,companions,fallbacks,wallMs);
                if(!parallelArm){
                    QVERIFY(joined==0U&&companions==0U);
                    serialWitness=std::move(witness);serialWallMs=wallMs;
                }else{
                    QVERIFY(parallelRuntime&&parallelRuntime->clean());
                    if(focusedParallel){
                        QVERIFY(serialWitness.empty());
                        qInfo("V2 AB parallel only runtime_clean=1 idir_companion_witnessed=%d parallel_ms=%lld",
                            companions>0U?1:0,wallMs);
                    }else{
                        QVERIFY(!serialWitness.empty()&&witness==serialWitness);
                        qInfo("V2 AB parallel parity exact=1 idir_companion_witnessed=%d serial_ms=%lld parallel_ms=%lld",
                            companions>0U?1:0,serialWallMs,wallMs);
                    }
                }
            }
            // Topology telemetry only: inspect actual seed drafts, not the
            // nominal generator family. No additional renders or scoring.
            const auto eqBands=[](const auto& binding)->std::size_t {
                if(const auto* eq=std::get_if<dsp::ParametricEqParameters>(&binding.parameters))return eq->bands().size();
                if(const auto* eq=std::get_if<dsp::DynamicEqParameters>(&binding.parameters))return eq->bands().size();
                return 0U;
            };
            for(std::size_t i=0;i<run->stream.entries.size();++i){
                const auto& seed=run->stream.entries[i];
                QVERIFY(seed.candidate);
                const auto& draft=*seed.candidate;
                std::size_t newNodes=0U,activated=0U,retainedBandGrowth=0U,active=0U,bands=0U;
                for(std::size_t n=0;n<draft.bindings.size();++n){
                    const auto& node=draft.chain.instances()[n];
                    const auto count=eqBands(draft.bindings[n]);
                    if(node.active()){++active;bands+=count;}
                    bool retained=false;
                    for(std::size_t k=0;k<base->bindings.size();++k){
                        const auto& prior=base->chain.instances()[k];
                        if(prior.instance_id()!=node.instance_id())continue;
                        retained=true;
                        if(!prior.active()&&node.active())++activated;
                        const auto priorBandCount=eqBands(base->bindings[k]);
                        if(count>priorBandCount)retainedBandGrowth+=count-priorBandCount;
                        break;
                    }
                    if(!retained)++newNodes;
                }
                qInfo("V2 AB seed arm=%s index=%zu graph=%s new_nodes=%zu activated_retained=%zu retained_band_growth=%zu active=%zu active_eq_bands=%zu",
                    label,i,can::music_report::graph_digest(draft.candidate_identity).c_str(),
                    newNodes,activated,retainedBandGrowth,active,bands);
            }
            for(const auto& trial:result.search.screen.trials){
                qInfo("V2 AB trial arm=%s index=%zu measured=%d admissible=%d",label,trial.stream_index,
                    trial.measured?1:0,trial.admissible?1:0);
                if(trial.observation){
                    const auto& o=*trial.observation;
                    qInfo("V2 AB trial safety arm=%s index=%zu peak_pass=%d protected_pass=%d stereo_pass=%d peak_reason=%u protected_reason=%u peak_linear=%.17g",
                        label,trial.stream_index,o.peak_pass?1:0,o.protected_pass?1:0,o.stereo_pass?1:0,
                        static_cast<unsigned>(o.peak_reason),static_cast<unsigned>(o.protected_reason.reason),
                        o.full_m16_peak.value_or(std::numeric_limits<double>::quiet_NaN()));
                    for(std::size_t d=0;d<4U;++d)
                        qInfo("V2 AB trial domain arm=%s index=%zu domain=%zu raw_pct=%.17g",label,trial.stream_index,d,
                            100.0*o.domain_proximity[d].value_or(std::numeric_limits<double>::quiet_NaN()));
                }
            }
            if(result.host_verified_proposal_ready()){
                QVERIFY(result.fresh&&result.selected_candidate&&result.selected_evidence);
                const auto& evidence=result.fresh->evidence();
                QVERIFY(result.fresh->conformance().native_numerical_evidence_passed()&&evidence.fresh_pcm_sha256.size()==64U);
                const auto& draft=*result.selected_candidate;
                QVERIFY(can::direct_endpoint_candidate_permitted(*base,draft,allow,policy.requested));
                std::size_t active=0U,peq=0U,deq=0U,bands=0U;
                for(std::size_t i=0;i<draft.bindings.size();++i){
                    if(!draft.chain.instances()[i].active())continue;
                    ++active;
                    if(const auto* eq=std::get_if<dsp::ParametricEqParameters>(&draft.bindings[i].parameters)){++peq;bands+=eq->bands().size();}
                    if(const auto* eq=std::get_if<dsp::DynamicEqParameters>(&draft.bindings[i].parameters)){++deq;bands+=eq->bands().size();}
                }
                qInfo("V2 AB verified arm=%s pcm=%s graph=%s nodes=%zu active=%zu peq=%zu deq=%zu bands=%zu peak_linear=%.17g",
                    label,evidence.fresh_pcm_sha256.c_str(),can::music_report::graph_digest(draft.candidate_identity).c_str(),
                    draft.chain.instances().size(),active,peq,deq,bands,evidence.full_m16_peak.value_or(-1.0));
                can::music_report::proximity(label,evidence.proximity);
                if(matchedOnly)reportKnownDistances(label,evidence.proximity);
                if(v2Domain){
                    const auto global=a::m08_frozen::measure_native_gold_proximity(
                        evidence.native_population,std::array<bool,4>{true,true,true,true},true);
                    QVERIFY(global.canonical_population_current);
                    can::music_report::proximity("AB-fresh-global",global);
                }
            }
            if(v2){
                const auto changedMbeq=[&](const can::CandidateDraft& graph){
                    for(std::size_t k=0;k<graph.bindings.size();++k){
                        const auto& node=graph.chain.instances()[k];
                        if(!node.active()||node.module_type_id()!=can::multiband_eq_type)continue;
                        const auto prior=std::find_if(base->bindings.begin(),base->bindings.end(),[&](const auto& binding){
                            return binding.instance_id==node.instance_id();
                        });
                        if(prior==base->bindings.end()||*prior!=graph.bindings[k]||
                           !base->chain.instances()[static_cast<std::size_t>(prior-base->bindings.begin())].active())return true;
                    }
                    return false;
                };
                std::size_t generated=0U,measured=0U,admitted=0U;
                for(std::size_t i=0;i<run->stream.entries.size();++i){
                    if(!changedMbeq(*run->stream.entries[i].candidate))continue;
                    ++generated;
                    const auto trial=std::find_if(result.search.screen.trials.begin(),result.search.screen.trials.end(),
                        [&](const auto& row){return row.stream_index==i;});
                    if(trial!=result.search.screen.trials.end()){
                        measured+=trial->measured?1U:0U;admitted+=trial->admissible?1U:0U;
                    }
                    qInfo("V2 AB MBEQ seed arm=%s index=%zu",label,i);
                }
                QVERIFY(admitted<=measured&&measured<=generated);
                qInfo("V2 AB MBEQ coverage arm=%s generated=%zu measured=%zu admitted=%zu verified_winner=%d",
                    label,generated,measured,admitted,result.host_verified_proposal_ready()&&result.selected_candidate&&
                    changedMbeq(*result.selected_candidate)?1:0);
            }
            // Exact per-family seed coverage: distinguish generation,
            // native measurement, admission and a fresh-verified winner.
            // Fixed playback alone does not count as a solver intervention.
            const auto changedFamilies=[&](const can::CandidateDraft& graph){
                std::array<bool,7> changed{};
                for(std::size_t graphIndex=0;graphIndex<graph.bindings.size();++graphIndex){
                    const auto& graphNode=graph.chain.instances()[graphIndex];
                    const auto graphSlot=can::slot_for_type(graphNode.module_type_id());
                    if(!graphSlot||!graphNode.active())continue;
                    const auto graphFamily=*can::slot_index(*graphSlot);
                    bool foundOriginal=false;
                    for(std::size_t fixedIndex=0;fixedIndex<base->bindings.size();++fixedIndex){
                        const auto& fixedNode=base->chain.instances()[fixedIndex];
                        if(fixedNode.instance_id()!=graphNode.instance_id())continue;
                        foundOriginal=true;
                        if(!fixedNode.active()||base->bindings[fixedIndex]!=graph.bindings[graphIndex])
                            changed[graphFamily]=true;
                        break;
                    }
                    if(!foundOriginal)changed[graphFamily]=true;
                }
                return changed;
            };
            std::array<std::size_t,7> generatedCoverage{},measuredCoverage{},admittedCoverage{};
            for(std::size_t seedIndex=0;seedIndex<run->stream.entries.size();++seedIndex){
                const auto changed=changedFamilies(*run->stream.entries[seedIndex].candidate);
                const auto observed=std::find_if(result.search.screen.trials.begin(),result.search.screen.trials.end(),
                    [&](const auto& item){return item.stream_index==seedIndex;});
                for(std::size_t familyIndex=0;familyIndex<changed.size();++familyIndex){
                    if(!changed[familyIndex])continue;
                    ++generatedCoverage[familyIndex];
                    qInfo("V2 AB trial family arm=%s index=%zu family=%s",
                        label,seedIndex,std::string(can::slot_types[familyIndex]).c_str());
                    if(observed==result.search.screen.trials.end())continue;
                    if(observed->measured)++measuredCoverage[familyIndex];
                    if(observed->admissible)++admittedCoverage[familyIndex];
                }
            }
            std::array<bool,7> verifiedCoverage{};
            if(result.host_verified_proposal_ready()&&result.selected_candidate)
                verifiedCoverage=changedFamilies(*result.selected_candidate);
            for(std::size_t familyIndex=0;familyIndex<generatedCoverage.size();++familyIndex){
                QVERIFY(admittedCoverage[familyIndex]<=measuredCoverage[familyIndex]);
                QVERIFY(measuredCoverage[familyIndex]<=generatedCoverage[familyIndex]);
                qInfo("V2 AB DSP coverage arm=%s family=%s generated=%zu measured=%zu admitted=%zu verified_winner=%d",
                    label,std::string(can::slot_types[familyIndex]).c_str(),generatedCoverage[familyIndex],
                    measuredCoverage[familyIndex],admittedCoverage[familyIndex],verifiedCoverage[familyIndex]?1:0);
            }
            QVERIFY(base->matches(session.masteringChainState->chain(),session.masteringChainState->execution_bindings()));
            QVERIFY(session.selector.processed_realization_snapshot()==beforePcm);
            QVERIFY(session.masteringChainState->execution_bindings()==beforeBindings);
        }
        QVERIFY(a::native_qt_search_still_current_on_owner(controllers,fanout,session.selector,session.gold,*captured));
        qInfo("V2 AB complete: matched original and Fixed populations, no Product publication");
        return;
    }
    if(workWitness) {
        namespace can=a::canonical;
        const auto beforePcm=session.selector.processed_realization_snapshot();
        const auto beforeBindings=session.masteringChainState->execution_bindings();
        can::SeedPermissions allow;allow.allow_activation.fill(true);allow.allow_payload_change.fill(true);
        allow.allow_activation[6]=false;allow.allow_payload_change[6]=false;
        const auto result=can::work_witness::replay(*captured,policy,allow,
            uuidOf("e7900000-0000-4000-8000-000000000001"));
        QVERIFY(result&&result->trials.size()==3U);
        QVERIFY(result->invocations>=3U&&result->invocations<=6U);
        qInfo("Work Dynamics fixed sha256=%s attempts=%zu amount=1 ceiling=0",
            result->fixed_population_digest.c_str(),result->invocations);
        for(std::size_t i=0;i<result->trials.size();++i) {
            const auto& t=result->trials[i];
            qInfo("Work Dynamics trial index=%zu gain=%.17g sha256=%s admitted=%d fresh=%d pcm=%s",
                i,t.gain_db,t.graph_sha256.c_str(),t.measured.admissible_diagnostic()?1:0,
                t.fresh_conforming?1:0,t.fresh_pcm_sha256.c_str());
            can::music_report::observation("work_dynamics",i,can::summarize_attempt(t.measured));
            QVERIFY(!t.measured.admissible_diagnostic()||t.fresh_conforming);
            QVERIFY(!t.measured.authorizes_apply());
        }
        QVERIFY(a::native_qt_search_still_current_on_owner(controllers,fanout,session.selector,session.gold,*captured));
        QVERIFY(session.selector.processed_realization_snapshot()==beforePcm);
        QVERIFY(session.masteringChainState->execution_bindings()==beforeBindings);
        qInfo("Work Dynamics completed: diagnostic only, live project unchanged");
        return;
    }
    if(canonicalMusic) {
        namespace can=a::canonical;
        const bool qualifyOwner=qEnvironmentVariableIntValue("RGSML_L3_CANONICAL_LIVE_OWNER")==1;
        const auto ownerScope=qualifyOwner?can::capture_canonical_live_registry_scope(*captured):std::nullopt;
        QVERIFY(!qualifyOwner||ownerScope);
        const auto owners=ownerScope?*ownerScope:captured->native_worker_scope();
        if(qualifyOwner) {
            QVERIFY(owners.frozen_registry==session.masteringChainState->registry_snapshot());
            qInfo("Canonical live-owner registry: exact original Product authority");
        }
        const auto ordinary=can::capture(owners.frozen_registry,owners.frozen_manual,owners.frozen_manual_bindings);
        QVERIFY(ordinary&&ordinary->inventory.usable());
        QCOMPARE(ordinary->inventory.has_p2(),protectedP2Owner||recoveryP2);
        if(recoveryP2)QVERIFY(ordinary->chain.instances().back().user_bypass());
        if(protectedP2Owner)QVERIFY(ordinary->chain.instances().back().active());
        const auto& capturedEq=std::get<dsp::ParametricEqParameters>(ordinary->bindings[1].parameters);
        QCOMPARE(capturedEq.bands().size(),std::size_t{1});
        QVERIFY(capturedEq.bands()[0].band_id()==uuidOf("e6200000-0000-4000-8000-000000000005"));
        const auto processed=session.selector.processed_realization_snapshot();
        const auto prepared=session.selector.prepared_realization_snapshot();
        const auto processedId=session.selector.processed_realization_id();
        QVERIFY(prepared&&processed&&processedId);
        can::SeedPermissions permission;
        permission.allow_payload_change.fill(true);permission.allow_activation.fill(true);
        permission.allow_payload_change[6]=recoveryP2;permission.allow_activation[6]=recoveryP2;
        can::ScheduledSearchPolicy research;
        research.budget.total_attempts=16U;research.budget.seed_attempts=8U;
        research.budget.refinement.max_attempts=7U;research.budget.refinement.max_passes=2U;
        research.budget.refinement.coordinate_pair_blocks=true;
        research.budget.refinement.balanced_residual_priority=true;
        research.allow_combined_stereo_hypothesis=true;
        research.diversified_joint_hypotheses=true;
        research.recovery_topology_ab=topologyRecovery;
        if(recoveryP2){
            using T=a::m10_frozen::Transform;
            research.p2_coordinates=a::m09_frozen::NativeP2CoordinatePolicy{
                {T::additive_or_linear,-12.0,0.0,0.0,1.0},
                {T::additive_or_linear,-6.0,6.0,0.0,1.0}};
            research.recovery_terminal_gain=terminalRecovery==QStringLiteral("drive")?
                can::RecoveryTerminalGain::drive:can::RecoveryTerminalGain::input;
        }
        const auto gainMode=qEnvironmentVariable("RGSML_L3_CANONICAL_GAIN_HYPOTHESES",QStringLiteral("0"));
        QVERIFY(gainMode==QStringLiteral("0")||gainMode==QStringLiteral("1"));
        research.bounded_input_gain_hypotheses=gainMode==QStringLiteral("1");
        const auto headroomMode=qEnvironmentVariable("RGSML_L3_CANONICAL_HEADROOM_GAIN",QStringLiteral("0"));
        QVERIFY(headroomMode==QStringLiteral("0")||headroomMode==QStringLiteral("1"));
        research.fixed_headroom_gain_hypotheses=headroomMode==QStringLiteral("1");
        const auto jointHeadroom=qEnvironmentVariable("RGSML_L3_CANONICAL_JOINT_HEADROOM",QStringLiteral("0"));
        QVERIFY(jointHeadroom==QStringLiteral("0")||jointHeadroom==QStringLiteral("1"));
        research.joint_headroom_gain_hypothesis=jointHeadroom==QStringLiteral("1");
        QVERIFY(!research.joint_headroom_gain_hypothesis||research.fixed_headroom_gain_hypotheses);
        QVERIFY(!research.fixed_headroom_gain_hypotheses||!research.bounded_input_gain_hypotheses);
        const auto coverageMode=qEnvironmentVariable("RGSML_L3_CANONICAL_ROLE_COVERAGE",QStringLiteral("0"));
        QVERIFY(coverageMode==QStringLiteral("0")||coverageMode==QStringLiteral("1"));
        research.standalone_role_coverage=coverageMode==QStringLiteral("1");
        const auto tonalRefitMode=qEnvironmentVariable("RGSML_L3_CANONICAL_TONAL_REFIT",QStringLiteral("0"));
        QVERIFY(tonalRefitMode==QStringLiteral("0")||tonalRefitMode==QStringLiteral("1"));
        research.robust_tonal_refit=tonalRefitMode==QStringLiteral("1");
        QVERIFY(!qualifyOwner||!research.robust_tonal_refit);
        const auto geometryMode=qEnvironmentVariable("RGSML_L3_TONAL_GEOMETRY",QStringLiteral("0"));
        QVERIFY(geometryMode==QStringLiteral("0")||geometryMode==QStringLiteral("1"));
        research.tonal_geometry=geometryMode==QStringLiteral("1");
        QVERIFY(!research.tonal_geometry||(fullAmountControl&&research.robust_tonal_refit&&!qualifyOwner));
        const auto dynamicsMode=qEnvironmentVariable("RGSML_L3_ADAPTIVE_DYNAMICS",QStringLiteral("0"));
        QVERIFY(dynamicsMode==QStringLiteral("0")||dynamicsMode==QStringLiteral("1"));
        research.adaptive_dynamics=dynamicsMode==QStringLiteral("1");
        QVERIFY(!qualifyOwner||!research.adaptive_dynamics);
        QVERIFY(!research.adaptive_dynamics||fullAmountControl);
        QVERIFY(!research.tonal_geometry||!research.adaptive_dynamics);
        const auto complementMode=qEnvironmentVariable("RGSML_L3_CANONICAL_COMPLEMENTS",QStringLiteral("0"));
        QVERIFY(complementMode==QStringLiteral("0")||complementMode==QStringLiteral("2"));
        research.budget.complement_attempts=complementMode==QStringLiteral("2")?2U:0U;
        const auto repairMode=qEnvironmentVariable("RGSML_L3_CANONICAL_PEAK_REPAIRS",QStringLiteral("0"));
        QVERIFY(repairMode==QStringLiteral("0")||repairMode==QStringLiteral("2"));
        research.budget.peak_repair_attempts=repairMode==QStringLiteral("2")?2U:0U;
        QVERIFY(!qualifyOwner||!research.budget.peak_repair_attempts);
        const auto idirMode=qEnvironmentVariable("RGSML_L3_CANONICAL_IDIR_MODE",QStringLiteral("standard"));
        QVERIFY(idirMode==QStringLiteral("standard")||idirMode==QStringLiteral("fine")||
            idirMode==QStringLiteral("coupled")||idirMode==QStringLiteral("coupled-reserved"));
        research.budget.refinement.finer_second_pass=idirMode!=QStringLiteral("standard");
        research.budget.refinement.gain_coupled_second_pass=idirMode==QStringLiteral("coupled")||
            idirMode==QStringLiteral("coupled-reserved");
        research.budget.refinement.reserve_second_pass=idirMode==QStringLiteral("coupled-reserved");
        research.refine_unchanged_active_input_gain=research.budget.refinement.gain_coupled_second_pass;
        // Isolated same-WAV budget experiment. Do not silently enlarge
        // the production policy or mix budget effects with topology changes.
        const auto budgetControl=qEnvironmentVariable("RGSML_L3_CANONICAL_BUDGET_CONTROL",QStringLiteral("16"));
        QVERIFY(budgetControl==QStringLiteral("16")||budgetControl==QStringLiteral("48"));
        if(budgetControl==QStringLiteral("48")){
            QVERIFY(fullTrackBenchmark&&!fullAmountControl&&!qualifyOwner&&!protectedP2Owner&&
                !research.bounded_input_gain_hypotheses&&!research.fixed_headroom_gain_hypotheses&&
                !research.standalone_role_coverage&&!research.robust_tonal_refit&&!research.adaptive_dynamics&&
                !research.budget.complement_attempts&&!research.budget.peak_repair_attempts&&
                idirMode==QStringLiteral("standard"));
            // Preserve the approximate seed/refinement split (8/7 vs 24/23).
            // Actual attempted counts can be lower than the cap.
            research.budget.total_attempts=48U;
            research.budget.seed_attempts=24U;
            research.budget.refinement.max_attempts=23U;
        }
        QVERIFY(can::valid_search_budget(research.budget));
        qInfo("Canonical music policy bounded_input_gain_hypotheses=%d standalone_role_coverage=%d finer_second_pass=%d gain_coupled_second_pass=%d refine_active_input_gain=%d fixed_headroom_gain_hypotheses=%d joint_headroom_gain_hypothesis=%d reserve_second_pass=%d robust_tonal_refit=%d adaptive_dynamics=%d tonal_geometry=%d",
            research.bounded_input_gain_hypotheses?1:0,research.standalone_role_coverage?1:0,
            research.budget.refinement.finer_second_pass?1:0,research.budget.refinement.gain_coupled_second_pass?1:0,
            research.refine_unchanged_active_input_gain?1:0,research.fixed_headroom_gain_hypotheses?1:0,
            research.joint_headroom_gain_hypothesis?1:0,research.budget.refinement.reserve_second_pass?1:0,research.robust_tonal_refit?1:0,research.adaptive_dynamics?1:0,research.tonal_geometry?1:0);
        research.allow_mixed_direction_proposal=policy.allow_mixed_direction_proposal;
        research.allow_crest_probe=policy.allow_crest_probe;
        unsigned serial=0U;
        const auto allocateBand=[&] {
            core::Uuid::Bytes bytes{};bytes[0]=0xe7;
            const auto n=++serial;
            bytes[12]=static_cast<std::uint8_t>(n>>24U);
            bytes[13]=static_cast<std::uint8_t>(n>>16U);
            bytes[14]=static_cast<std::uint8_t>(n>>8U);
            bytes[15]=static_cast<std::uint8_t>(n);
            return core::Uuid{bytes};
        };
        // The large test fixture also contains the legacy transaction
        // path. Do not retain native action storage on its stack.
        const auto actionOwner=std::make_unique<can::CleanProductAction>(controllers,fanout,session.selector,session.gold);
        auto& action=*actionOwner;
        using Phase=can::CleanProductAction::Phase;
        const can::ProductUiProjection ui{action};
        if(qualifyOwner) {
            QVERIFY(can::clean_ui_admitted(*operation.value())); // Existing P2 stays immutable.
            if(protectedP2Owner){
                auto forbidden=permission;
                forbidden.allow_payload_change[6]=true;
                QVERIFY(!action.begin(*operation.value(),research,forbidden,allocateBand));
                forbidden=permission;
                forbidden.allow_activation[6]=true;
                QVERIFY(!action.begin(*operation.value(),research,forbidden,allocateBand));
            }
            auto zeroAmountOperation=*operation.value();
            zeroAmountOperation.policy.amount.global=0.0;
            QVERIFY(!can::clean_ui_admitted(zeroAmountOperation));
            auto noRequestedDomains=*operation.value();
            noRequestedDomains.policy.requested.fill(false);
            QVERIFY(!can::clean_ui_admitted(noRequestedDomains));
            const auto admittedPolicy=can::clean_ui_search_policy(policy);
            QVERIFY(can::valid_search_budget(admittedPolicy.budget));
            QCOMPARE(admittedPolicy.budget.total_attempts,16U);
            QCOMPARE(admittedPolicy.budget.seed_attempts,8U);
            const auto admittedPermissions=can::clean_ui_permissions();
            QVERIFY(!admittedPermissions.allow_payload_change[6]&&!admittedPermissions.allow_activation[6]);
            QVERIFY(action.phase()==Phase::idle&&!action.busy()&&!action.review());
            QVERIFY(ui.status_text()==QStringLiteral("READY")&&!ui.busy()&&!ui.can_adopt()&&
                !ui.can_cancel()&&ui.achieved_match().isEmpty());
            QVERIFY(!action.adopt_for_qualification(true));
            QVERIFY(!action.numerical_evidence()&&!action.authorizes_release_verified());
            QVERIFY(!action.begin(*operation.value(),research,permission,{}));
            QVERIFY(action.begin(*operation.value(),research,permission,allocateBand));
            QVERIFY(action.busy()&&action.phase()==Phase::searching);
            QVERIFY(ui.busy()&&ui.can_cancel()&&!ui.can_adopt()&&ui.breathing_active());
            QVERIFY(!action.adopt_for_qualification(true));
            QVERIFY(!action.begin(*operation.value(),research,permission,allocateBand));
            action.cancel();
            QTRY_VERIFY_WITH_TIMEOUT(([&]{action.poll();return !action.busy();})(),180000);
            QVERIFY(action.phase()==Phase::cancelled&&!action.review()&&!action.numerical_evidence());
            QVERIFY(!action.diagnostic_for_qualification()&&!action.measured_amount()&&!action.measured_reporting());
            QVERIFY(a::native_qt_search_still_current_on_owner(controllers,fanout,session.selector,session.gold,*captured));
            QVERIFY(ordinary->matches(session.masteringChainState->chain(),session.masteringChainState->execution_bindings()));
            QVERIFY(session.selector.processed_realization_snapshot()==processed);
            serial=0U; // cancelled worker joined; no IDs escaped the private trial
        }
        qInfo("Canonical music configuration global=%.17g tonal=%.17g dynamics=%.17g stereo=%.17g loudness=%.17g ceiling_db_tp=%.17g",
            policy.amount.global,policy.amount.domains[0],policy.amount.domains[1],policy.amount.domains[2],
            policy.amount.domains[3],policy.independent_ceiling_db_tp);
        qInfo("Canonical music begin Fs=%u slots=%zu P2=%s total_cap=%u seed_cap=%u refinement_cap=%u fresh_cap=%u complement_cap=%u repair_cap=%u tonal_gain_cap=%u",
            static_cast<unsigned>(nativeRateHz),ordinary->bindings.size(),protectedP2Owner?"protected":recoveryP2?"isolated-recovery":"absent",research.budget.total_attempts,research.budget.seed_attempts,
            research.budget.refinement.max_attempts,research.budget.reserved_fresh_attempts,research.budget.complement_attempts,
            research.budget.peak_repair_attempts,research.budget.tonal_gain_attempts);
        // This is an isolated nonplaying qualification fixture, not a
        // live transport admission. Actual Windows resource headroom is
        // sampled on the owner for every prospective two-lane batch.
        const auto laneMode=qEnvironmentVariable("RGSML_L3_CANONICAL_SEED_LANES",QStringLiteral("1"));
        QVERIFY(laneMode==QStringLiteral("1")||laneMode==QStringLiteral("2"));
        std::optional<can::SeedBatchRuntime> seedRuntime;
        std::optional<can::SeedParallelContext> seedContext;
        if(laneMode==QStringLiteral("2")) {
            const auto view=owners.current_prepared->view();
            const auto envelope=rgsml::app::offline::analysis_pair_qualification_envelope(
                static_cast<std::uint64_t>(view.frame_count().value()),
                static_cast<std::uint64_t>(view.format().channel_count()));
            QVERIFY(envelope);
            seedRuntime.emplace(*envelope);QVERIFY(seedRuntime->begin());
            seedContext.emplace(can::SeedParallelContext{*seedRuntime,{},[]{
                return rgsml::app::offline::current_resource_sample(true);
            }});
        }
        qInfo("Canonical music recovery terminal=%s",qPrintable(terminalRecovery));
        qInfo("Canonical music concurrency requested_seed_lanes=%d dependent_idir_lanes=1",
            laneMode==QStringLiteral("2")?2:1);
        std::unique_ptr<can::QtDiagnosticResult> directDiagnostic;
        if(qualifyOwner) {
            // Live-owner profile must exercise the actual private asynchronous action,
            // with exactly one successful search and no unqualified parallel dispatch.
            QVERIFY(laneMode==QStringLiteral("1"));
            QVERIFY(action.begin(*operation.value(),research,permission,allocateBand));
            QTRY_VERIFY_WITH_TIMEOUT(([&]{action.poll();return !action.busy();})(),900000);
            QVERIFY2(action.phase()==Phase::review_ready||action.phase()==Phase::no_candidate||
                action.phase()==Phase::no_correction,action.error().c_str());
            QVERIFY(action.diagnostic_for_qualification());
            QVERIFY(!action.numerical_evidence()&&!action.measured_reporting());
            qInfo("Canonical async owner search: terminal result, no publication");
        }else if(!seedContext){
            // Serial research uses the same immutable worker API as the
            // real owner action. No Qt mutation, no new authority. Join
            // before the capture, allocator or original fixture can die.
            qInfo("Canonical diagnostic checkpoint: dispatch isolated serial worker");
            auto task=std::async(std::launch::async,[&]{
                return std::make_unique<can::QtDiagnosticResult>(can::run_qt_canonical_diagnostic(
                    *captured,policy,research,permission,allocateBand,
                    operation.value()->protected_ids,nullptr,nullptr,false));
            });
            directDiagnostic=task.get();
            qInfo("Canonical diagnostic checkpoint: isolated serial worker joined");
        }else{
            // The parallel runtime has an owner-thread admission contract.
            directDiagnostic=std::make_unique<can::QtDiagnosticResult>(can::run_qt_canonical_diagnostic(
                *captured,policy,research,permission,allocateBand,
                operation.value()->protected_ids,nullptr,&*seedContext,false));
        }
        // Keep the exact immutable worker result alive through the
        // qualification even if later owner invalidation retires its review.
        const auto diagnosticOwner=action.diagnostic_owner_for_qualification();
        QVERIFY(!qualifyOwner||diagnosticOwner);
        QVERIFY(qualifyOwner||directDiagnostic);
        if(qualifyOwner)QVERIFY(diagnosticOwner.get()==action.diagnostic_for_qualification());
        const auto& diagnostic=qualifyOwner?*diagnosticOwner:*directDiagnostic;
        QVERIFY(!seedRuntime||seedRuntime->clean());
        if(const auto memory=rgsml::app::offline::observe_process_memory())
            qInfo("Canonical music process_memory available=1 working_set=%llu peak_working_set=%llu private_commit=%llu peak_pagefile=%llu",
                static_cast<unsigned long long>(memory->working_set),
                static_cast<unsigned long long>(memory->peak_working_set),
                static_cast<unsigned long long>(memory->private_commit),
                static_cast<unsigned long long>(memory->peak_pagefile_usage));
        else qInfo("Canonical music process_memory available=0");
        qInfo("Canonical music phase=%d originals_ms=%lld fixed_ms=%lld search_ms=%lld",
            static_cast<int>(diagnostic.phase),static_cast<long long>(diagnostic.originals_ms),
            static_cast<long long>(diagnostic.fixed_ms),static_cast<long long>(diagnostic.search_ms));
        QVERIFY(!diagnostic.authorizes_apply());
        QVERIFY(diagnostic.fixed_target&&diagnostic.fixed_proximity);
        QCOMPARE(diagnostic.fixed_population_digest.size(),std::size_t{64});
        qInfo("Canonical music fingerprint role=fixed sha256=%s",diagnostic.fixed_population_digest.c_str());
        can::music_report::target("fixed",*diagnostic.fixed_target);
        can::music_report::proximity("fixed",*diagnostic.fixed_proximity);
        if(topologyRecovery) {
            QCOMPARE(diagnostic.topology_witnesses.size(),std::size_t{4});
            for(const auto& row:diagnostic.topology_witnesses) {
                qInfo("Canonical topology witness name=%s measured=%d admissible=%d fresh=%d conforming=%d reason=%s",
                    row.name.c_str(),row.measured?1:0,row.measured&&row.measured->admissible_diagnostic()?1:0,
                    row.fresh?1:0,row.fresh_conforming?1:0,row.unavailable.empty()?"none":row.unavailable.c_str());
                if(row.measured) {
                    const auto role="topology-"+row.name+"-measured";
                    can::music_report::proximity(role.c_str(),row.measured->proximity);
                    qInfo("Canonical topology peak name=%s linear=%.17g ceiling=%.17g",
                        row.name.c_str(),row.measured->full_m16_peak.value_or(-1.0),policy.independent_ceiling_db_tp);
                    const auto& safety=row.measured->safety;
                    qInfo("Canonical topology safety name=%s peak_pass=%d peak_reason=%d protected_pass=%d stereo_required=%d stereo_pass=%d stereo_reason=%d stereo_cutoff=%d",
                        row.name.c_str(),safety.peak.passes()?1:0,static_cast<int>(safety.peak.reason),
                        safety.protected_k.is_admissible()?1:0,safety.stereo_required?1:0,
                        (!safety.stereo_required||(safety.stereo&&safety.stereo->passes_hard_gate()))?1:0,
                        safety.stereo?static_cast<int>(safety.stereo->reason):-1,
                        safety.stereo&&safety.stereo->low_end_cutoff_ordinal?
                            static_cast<int>(*safety.stereo->low_end_cutoff_ordinal):-1);
                }
                if(row.fresh_conforming){
                    QVERIFY(row.fresh);
                    const auto role="topology-"+row.name+"-fresh";
                    can::music_report::proximity(role.c_str(),row.fresh->proximity);
                }
                QVERIFY(!row.authorizes_apply());
            }
        } else QVERIFY(diagnostic.topology_witnesses.empty());
        if(diagnostic.search) {
            can::music_report::scheduled(*diagnostic.search);
            const auto& result=diagnostic.search->experiment;
            QVERIFY(!result.authorizes_apply()&&result.total_attempts()<=research.budget.total_attempts);
            QVERIFY(!result.search.cancelled);
            if(result.selected_candidate) {
                if(protectedP2Owner)QVERIFY(can::protected_product_p2_unchanged(*ordinary,*result.selected_candidate));
                const auto changes=can::draft_delta(*ordinary,*result.selected_candidate);
                QVERIFY(changes);
                for(const auto& change:*changes)
                    qInfo("Canonical music changed slot=%d instance=%s bypass_before=%d bypass_after=%d",
                        static_cast<int>(change.slot),change.instance.to_string().c_str(),
                        change.prior_bypass?1:0,change.next_bypass?1:0);
            }
        }
        // No candidate is an informative negative outcome, not a
        // fabricated success or a regression of the legacy M12/M13 test.
        QVERIFY2(diagnostic.phase==can::QtDiagnosticPhase::completed,"Canonical music diagnostic unavailable; not a measured negative outcome");
        QVERIFY(diagnostic.search||diagnostic.fixed_already_satisfies);
        qInfo("Canonical music fixed already satisfies=%d",diagnostic.fixed_already_satisfies?1:0);
        QVERIFY(a::native_qt_search_still_current_on_owner(controllers,fanout,session.selector,session.gold,*captured));
        QVERIFY(ordinary->matches(session.masteringChainState->chain(),session.masteringChainState->execution_bindings()));
        QVERIFY(session.selector.prepared_realization_snapshot()==prepared);
        QVERIFY(session.selector.processed_realization_snapshot()==processed);
        QVERIFY(session.selector.processed_realization_id()==processedId);
        QVERIFY(!session.previewController->has_private_m12_product_preview_ticket());
        if(qualifyOwner) {
            if(diagnostic.search&&diagnostic.search->experiment.diagnostic_candidate_ready()) {
                QVERIFY(diagnostic.apply_fixed&&diagnostic.apply_preview);
                const auto& preview=*diagnostic.apply_preview;
                const auto& linked=preview.legacy().previous;
                const auto transaction=can::CleanApplyTransaction::prepare(preview,*before.value(),
                    *session.masteringChainState,linked,{},linkedId,owners,*diagnostic.apply_fixed,
                    policy.exact_generation,policy.amount,policy.requested,policy.independent_ceiling_db_tp,permission);
                QVERIFY(transaction&&!transaction->authorizes_apply());
                const auto checkpoint=session.project.capture_private_canonical_clean_checkpoint(*transaction,owners);
                QVERIFY2(checkpoint,checkpoint?"":checkpoint.error()->message().c_str());
                QVERIFY(!(*checkpoint.value())->authorizes_publication());
                QVERIFY((*checkpoint.value())->transaction().project().before_matches(*before.value()));
                QVERIFY(a::native_qt_search_still_current_on_owner(controllers,fanout,session.selector,session.gold,*captured));
                const auto repeated=session.project.capture_private_canonical_clean_checkpoint(*transaction,owners);
                QVERIFY(repeated);
                QVERIFY(a::native_qt_search_still_current_on_owner(controllers,fanout,session.selector,session.gold,*captured));
                QVERIFY(ordinary->matches(session.masteringChainState->chain(),session.masteringChainState->execution_bindings()));
                QVERIFY(session.selector.processed_realization_snapshot()==processed);
                QVERIFY(session.selector.processed_realization_id()==processedId);
                QVERIFY(!session.previewController->has_private_m12_product_preview_ticket());
                qInfo("Canonical live-owner checkpoint: staged, exact, nonpublishing");
                qInfo("Canonical music completed: diagnostic only, live project unchanged");
                // Separate explicit integration-only Apply, using the
                // actual Product owner and no linked preview ticket.
                const auto& candidate=*diagnostic.search->experiment.selected_candidate;
                const auto job=can::NativeDraftJob::create(*ordinary,candidate,owners);
                QVERIFY(job);
                const auto predicted=job->execute();
                QVERIFY(predicted&&job->result_has_expected_scope(*predicted.value()));
                const auto& measuredDigest=preview.fresh_pcm_sha256();
                QCOMPARE(measuredDigest.size(),std::size_t{64});
                QVERIFY(rgsml::app::internal::native_pcm_sha256(predicted.value()->view()).toStdString()==measuredDigest);
                can::CleanApplyRequest request{**checkpoint.value(),owners,*diagnostic.apply_fixed,
                    policy.exact_generation,policy.amount,policy.requested,policy.independent_ceiling_db_tp,permission,false};
                QVERIFY(!session.project.apply_private_canonical_clean_for_qualification(request));
                QVERIFY(a::native_qt_search_still_current_on_owner(controllers,fanout,session.selector,session.gold,*captured));
                const auto review=can::CleanProductReview::stage(
                    std::make_shared<const a::NativeQtProductSession>(*operation.value()),diagnosticOwner,
                    permission,session.project,*session.masteringChainState);
                QVERIFY(review&&!review->authorizes_publication());
                QVERIFY(review->result_owner()==diagnosticOwner);
                QVERIFY(&review->result()==&diagnostic);
                QVERIFY(review->transaction().project().before_matches(*before.value()));
                QVERIFY(!review->apply_for_qualification(session.project,false));
                QVERIFY(a::native_qt_search_still_current_on_owner(controllers,fanout,session.selector,session.gold,*captured));
                QVERIFY(action.review()&&!action.adopt_for_qualification(false));
                QVERIFY(ui.can_adopt()&&ui.can_cancel()&&!ui.busy()&&!ui.review_text().isEmpty());
                QVERIFY(!ui.review_text().contains(QStringLiteral("Add:"))&&ui.achieved_match().isEmpty());
                QVERIFY(a::native_qt_search_still_current_on_owner(controllers,fanout,session.selector,session.gold,*captured));
                request.explicitly_confirmed=true;
                QVERIFY2(action.adopt_for_qualification(true),action.error().c_str());
                QVERIFY(action.phase()==Phase::awaiting_publication&&action.busy());
                QVERIFY(!action.adopt_for_qualification(true)&&!action.measured_reporting());
                QVERIFY(!session.project.apply_private_canonical_clean_for_qualification(request));
                QVERIFY(!session.project.capture_private_canonical_clean_checkpoint(*transaction,owners));
                QVERIFY(!session.previewController->has_private_m12_product_preview_ticket());
                QVERIFY(session.masteringChainState->registry_snapshot()==owners.frozen_registry);
                QCOMPARE(session.masteringChainState->module_count(),ordinary->bindings.size());
                QVERIFY(session.masteringChainState->execution_bindings()==candidate.bindings);
                QTRY_VERIFY_WITH_TIMEOUT(([&]{action.poll();return !action.busy();})(),360000);
                QVERIFY2(action.phase()==Phase::numerical_pass,action.error().c_str());
                QVERIFY(action.numerical_evidence()&&action.measured_amount()&&action.measured_reporting());
                QVERIFY(ui.status_text()==QStringLiteral("NUMERICAL CHECK PASSED")&&!ui.can_adopt()&&
                    !ui.busy()&&!ui.verification_note().isEmpty());
                const auto achievedUi=ui.achieved_match();
                QCOMPARE(achievedUi.size(),qsizetype{5});
                const auto* uiPopulation=action.measured_reporting();
                const auto uiTotal=a::m08_frozen::report_requested_domains(uiPopulation->domains);
                QVERIFY(uiTotal.conditional_comparable_proximity);
                QCOMPARE(achievedUi[0].toMap().value(QStringLiteral("achieved")).toDouble(),
                    100.0*(*uiTotal.conditional_comparable_proximity));
                for(std::size_t domain=0;domain<4U;++domain){
                    QVERIFY(uiPopulation->domains[domain].proximity.raw);
                    QCOMPARE(achievedUi[static_cast<qsizetype>(domain+1U)].toMap().value(QStringLiteral("achieved")).toDouble(),
                        100.0*(*uiPopulation->domains[domain].proximity.raw));
                }
                QVERIFY(!action.authorizes_release_verified());
                qInfo("Canonical async owner Apply: independent actual evidence admitted");
                const auto actual=session.selector.processed_realization_snapshot();
                QVERIFY(actual&&actual!=processed);
                QVERIFY(session.selector.prepared_realization_snapshot()==prepared);
                const auto actualComparison=can::compare_pcm(predicted.value()->view(),actual->view());
                QVERIFY(actualComparison&&actualComparison->bit_identical());
                QVERIFY(rgsml::app::internal::native_pcm_sha256(actual->view()).toStdString()==measuredDigest);
                // Inspect the SAME action-owned publication witness. A new search
                // baseline acquires a mutation lease and legitimately retires
                // the physical epoch, so it is not a read-only evidence probe.
                const auto* actionReadback=action.actual_readback_for_qualification();
                QVERIFY(actionReadback);
                const std::optional<can::ActualProductReadback> readback{*actionReadback};
                const auto beforeReadbackEpoch=fanout.current_owner_snapshot();
                QVERIFY(beforeReadbackEpoch);
                const auto afterApply=session.project.capture_private_canonical_current_project(*readback);
                QVERIFY(afterApply&&transaction->project().after_matches(*afterApply.value()));
                QVERIFY(!session.previewController->has_private_m12_product_preview_ticket());
                qInfo("Canonical live-owner publication: actual PCM bit-identical, NOT_VERIFIED, samples=%llu",
                    static_cast<unsigned long long>(actualComparison->samples));
                const auto actualEpoch=fanout.current_owner_snapshot();
                const auto actualId=session.selector.processed_realization_id();
                QVERIFY(actualEpoch&&actualId);
                QCOMPARE(actualEpoch->epoch,beforeReadbackEpoch->epoch);
                QCOMPARE(actualEpoch->epoch,readback->publication_epoch());
                QVERIFY(action.numerical_evidence());
                QVERIFY(readback&&!readback->authorizes_verified());
                QVERIFY(session.project.private_canonical_actual_readback_current(*readback));
                QVERIFY(readback->matches(*afterApply.value(),*session.masteringChainState,actual,*actualId,actualEpoch->epoch));
                QVERIFY(!readback->matches(*afterApply.value(),*session.masteringChainState,processed,*actualId,actualEpoch->epoch));
                QVERIFY(!readback->matches(*afterApply.value(),*session.masteringChainState,actual,*actualId,0U));
                // The worker owns the historical capture, definitions,
                // immutable published PCM and copied analysis spans.
                const auto& accepted=*diagnostic.search->experiment.selected_evidence;
                auto ownedSearch=std::make_shared<const a::NativeQtProductSession>(*operation.value());
                const auto verification=can::ActualProductVerificationJob::create(*readback,ownedSearch,
                    diagnostic.apply_fixed,accepted);
                QVERIFY(verification&&!verification->authorizes_verified());
                std::atomic<bool> stopActual{true};
                QVERIFY(!verification->execute(&stopActual));
                auto wrongEvidence=accepted;
                wrongEvidence.ticket.clear();
                QVERIFY(!can::ActualProductVerificationJob::create(*readback,ownedSearch,
                    diagnostic.apply_fixed,wrongEvidence));
                const auto* evidence=action.numerical_evidence();
                QVERIFY(evidence&&evidence->passes()&&!evidence->authorizes_verified());
                QVERIFY(evidence->pcm_sha256==measuredDigest&&evidence->ticket!=accepted.ticket);
                QVERIFY(session.project.private_canonical_actual_readback_current(*readback));
                QVERIFY(session.selector.processed_realization_snapshot()==actual&&session.selector.processed_realization_id()==actualId);
                QVERIFY(session.selector.prepared_realization_snapshot()==prepared);
                qInfo("Canonical actual numerical: 27 bindings, proximity, M16, protected and stereo PASS; provisional only");
                // A/B/reference listening does not replace the exact PCM or graph.
                // The strict transaction epoch remains retired; only readback may survive.
                for(const auto target:{app::AuditionTarget::PROCESSED,app::AuditionTarget::PREPARED,
                                       app::AuditionTarget::GOLD,app::AuditionTarget::PROCESSED}) {
                    QVERIFY(session.selector.switch_to(target));
                    action.poll();
                    QVERIFY(action.phase()==Phase::numerical_pass);
                    QVERIFY(action.numerical_evidence()&&action.numerical_evidence()->pcm_sha256==measuredDigest);
                    QCOMPARE(ui.achieved_match(),achievedUi);
                    QVERIFY(session.project.private_canonical_actual_readback_current(*readback));
                    QVERIFY(session.selector.processed_realization_snapshot()==actual&&session.selector.processed_realization_id()==actualId);
                    QVERIFY(session.selector.prepared_realization_snapshot()==prepared);
                }
                QVERIFY(!fanout.canonical_epoch_probe()(readback->publication_epoch()));
                QVERIFY(fanout.canonical_epoch_probe(true)(readback->publication_epoch()));
                qInfo("Canonical audition closure: exact PCM and five scores retained across A/B/reference");
                // A later artistic amount edit is a preference, not a DSP mutation.
                const QVariantList nextAmounts{61,73,0,89,97};
                QVERIFY(session.project.setAutoMatchAmounts(nextAmounts));
                QVERIFY(action.numerical_evidence());
                const auto appliedRevision=session.masteringChainState->chain().revision();
                auto priorRender=actual;
                for(unsigned historyStep=0;historyStep<2U;++historyStep) {
                    const bool redo=historyStep!=0U;
                    const auto epoch=fanout.current_owner_snapshot();
                    QVERIFY(epoch);
                    QVERIFY(session.project.can_change_private_canonical_history(redo,epoch->epoch));
                    QVERIFY(!session.project.can_change_private_canonical_history(redo,0U));
                    QVERIFY(!session.project.can_change_private_canonical_history(!redo,epoch->epoch));
                    QVERIFY(!session.project.change_private_canonical_history_for_qualification(redo,0U));
                    QVERIFY(!session.project.change_private_canonical_history_for_qualification(!redo,epoch->epoch));
                    const auto changed=session.project.change_private_canonical_history_for_qualification(redo,epoch->epoch);
                    QVERIFY2(changed,changed?"":changed.error()->message().c_str());
                    QVERIFY(!session.project.private_canonical_actual_readback_current(*readback));
                    QVERIFY(!session.project.capture_private_canonical_current_project(*readback));
                    action.poll();
                    QVERIFY(action.phase()==Phase::stale&&!action.numerical_evidence()&&
                        !action.measured_amount()&&!action.measured_reporting());
                    QVERIFY(ui.achieved_match().isEmpty()&&ui.verification_note().isEmpty()&&!ui.can_adopt());
                    QCOMPARE(session.masteringChainState->chain().revision(),appliedRevision+historyStep+1U);
                    QVERIFY(session.masteringChainState->execution_bindings()==(redo?candidate.bindings:ordinary->bindings));
                    QVERIFY(session.masteringChainState->registry_snapshot()==owners.frozen_registry);
                    QVERIFY(!session.previewController->has_private_m12_product_preview_ticket());
                    QVERIFY(M18ProductCompleteBinding::reconcile_after_product_mutation(controllers,fanout));
                    session.previewController->request_preview();
                    QTRY_VERIFY_WITH_TIMEOUT(session.project.private_m12_audition_publication()==
                        app::ProjectSessionViewModel::M12AuditionPublication::ready,180000);
                    const auto historyRender=session.selector.processed_realization_snapshot();
                    QVERIFY(historyRender&&historyRender!=priorRender);
                    const auto comparison=can::compare_pcm(redo?predicted.value()->view():processed->view(),historyRender->view());
                    QVERIFY(comparison&&comparison->bit_identical());
                    QVERIFY(session.selector.prepared_realization_snapshot()==prepared);
                    priorRender=historyRender;
                }
                const auto afterHistory=session.project.capture_private_m12_search_baseline();
                QVERIFY(afterHistory);
                auto expectedHistory=transaction->project().proposed().document();
                const auto expectedChain=std::find_if(expectedHistory.chains.begin(),expectedHistory.chains.end(),
                    [&](const auto& chain){return chain.chainId==session.masteringChainState->chain_id();});
                QVERIFY(expectedChain!=expectedHistory.chains.end());
                expectedChain->revision=session.masteringChainState->chain().revision();
                const auto expectedHistorySnapshot=project::ProjectSnapshot::create(std::move(expectedHistory),
                    transaction->project().proposed().optional_entries());
                QVERIFY(expectedHistorySnapshot&&m12::m12_exact_project_snapshot_equal(
                    *expectedHistorySnapshot.value(),*afterHistory.value()));
                qInfo("Canonical async owner history: obsolete Achieved withdrawn");
                qInfo("Canonical live-owner history: actual Undo Redo PCM bit-identical, stable ordinary IDs");
                const auto canonicalPath=dir.filePath(QStringLiteral("canonical-live-applied.rgsml"));
                QVERIFY(!QFileInfo::exists(canonicalPath));
                session.project.saveProjectAs(QUrl::fromLocalFile(canonicalPath));
                QVERIFY2(session.project.error_message().isEmpty(),qPrintable(session.project.error_message()));
                QVERIFY(QFileInfo::exists(canonicalPath));
                const auto archiveRef=platform::windows::WindowsResourceReader::make_read_reference(
                    canonicalPath.toUtf8().toStdString(),"canonical-live-applied.rgsml");
                QVERIFY(archiveRef);
                auto archiveReader=platform::windows::WindowsResourceReader::open_read_only(*archiveRef.value());
                QVERIFY(archiveReader);
                const auto archive=project::ProjectRepository::open(std::move(*archiveReader.value()));
                QVERIFY(archive);
                auto expectedArchiveDocument=afterHistory.value()->document();
                const auto archiveAmounts=a::with_project_amounts(expectedArchiveDocument.extensions,
                    a::ProjectAmounts{61,73,0,89,97});
                QVERIFY(archiveAmounts);
                expectedArchiveDocument.extensions=*archiveAmounts.value();
                const auto expectedArchive=project::ProjectSnapshot::create(std::move(expectedArchiveDocument),
                    afterHistory.value()->optional_entries());
                QVERIFY(expectedArchive&&m12::m12_exact_project_snapshot_equal(*archive.value(),*expectedArchive.value()));
                session.project.openProject(QUrl::fromLocalFile(canonicalPath));
                QVERIFY2(session.project.error_message().isEmpty(),qPrintable(session.project.error_message()));
                QVERIFY(!session.project.degraded());
                QCOMPARE(session.project.auto_match_amounts(),nextAmounts);
                QVERIFY(!session.previewController->has_private_m12_product_preview_ticket());
                QVERIFY(session.masteringChainState->execution_bindings()==candidate.bindings);
                QVERIFY(session.masteringChainState->chain().revision()==appliedRevision+2U);
                const auto reopenedEpoch=fanout.current_owner_snapshot();
                QVERIFY(reopenedEpoch);
                QVERIFY(!session.project.can_change_private_canonical_history(false,reopenedEpoch->epoch));
                QVERIFY(!session.project.can_change_private_canonical_history(true,reopenedEpoch->epoch));
                QVERIFY(!session.project.change_private_canonical_history_for_qualification(false,reopenedEpoch->epoch));
                QVERIFY(M18ProductCompleteBinding::reconcile_after_product_mutation(controllers,fanout));
                session.previewController->request_preview();
                QTRY_VERIFY_WITH_TIMEOUT(session.project.private_m12_audition_publication()==
                    app::ProjectSessionViewModel::M12AuditionPublication::ready,180000);
                const auto reopenedPcm=session.selector.processed_realization_snapshot();
                QVERIFY(reopenedPcm);
                const auto reopenedComparison=can::compare_pcm(predicted.value()->view(),reopenedPcm->view());
                QVERIFY(reopenedComparison&&reopenedComparison->bit_identical());
                QVERIFY(rgsml::app::internal::native_pcm_sha256(reopenedPcm->view()).toStdString()==measuredDigest);
                qInfo("Canonical live-owner fresh PCM SHA256: %s",measuredDigest.c_str());
                const auto reopenedProject=session.project.capture_private_m12_search_baseline();
                QVERIFY(reopenedProject&&m12::m12_exact_project_snapshot_equal(*archive.value(),*reopenedProject.value()));
                qInfo("Canonical live-owner persistence: real .rgsml SaveAs and Open, PCM bit-identical, old history retired");
                if(protectedP2Owner){
                    QVERIFY(session.masteringChainState->chain().instances().back().active());
                    QVERIFY(session.masteringChainState->chain().instances().back()==ordinary->chain.instances().back());
                    QVERIFY(session.masteringChainState->execution_bindings().back()==ordinary->bindings.back());
                    qInfo("Protected P2 owner: unchanged terminal, actual Apply/M13/Undo/Redo/archive PCM parity");
                }
                return;
            } else {
                QVERIFY(!diagnostic.apply_fixed&&!diagnostic.apply_preview);
                qInfo("Canonical live-owner checkpoint: inconclusive-no-qualified-candidate");
                if(protectedP2Owner)qInfo("Protected P2 owner: inconclusive-no-qualified-candidate; Apply not qualified");
            }
        }
        const auto afterDiagnostic=session.project.capture_private_m12_search_baseline();
        QVERIFY(afterDiagnostic&&m12::m12_exact_project_snapshot_equal(*before.value(),*afterDiagnostic.value()));
        qInfo("Canonical music completed: diagnostic only, live project unchanged");
        return;
    }
    unsigned next=1U;
    const auto allocate=[&](){
        core::Uuid::Bytes bytes{};bytes[0]=0xd3;
        const auto serial=next++;
        bytes[12]=static_cast<std::uint8_t>(serial>>24U);
        bytes[13]=static_cast<std::uint8_t>(serial>>16U);
        bytes[14]=static_cast<std::uint8_t>(serial>>8U);
        bytes[15]=static_cast<std::uint8_t>(serial);
        return core::Uuid{bytes};
    };
    std::atomic<bool> cancelled{true};
    const auto cancelledResult=a::run_native_qt_product_session_worker(*operation.value(),allocate,&cancelled);
    QVERIFY(cancelledResult.result.phase==a::NativeAutoMatchWorkerPhase::cancelled);
    QCOMPARE(next,1U);
    QVERIFY(!a::review_native_qt_product_session_on_owner(session.project,controllers,fanout,
        session.selector,session.gold,*operation.value(),cancelledResult));
    using Action=a::NativeQtProductAction;
    Action action{controllers,fanout,session.selector,session.gold};
    QVERIFY(action.begin(*operation.value(),allocate));
    QVERIFY(action.busy());
    QVERIFY(!action.adopt());
    QVERIFY(!action.begin(*operation.value(),allocate));
    action.cancel();
    QTRY_VERIFY_WITH_TIMEOUT((action.poll(),!action.busy()),120000);
    QVERIFY(action.phase()==Action::Phase::cancelled);
    QVERIFY(!action.adopt());
    QVERIFY(!session.previewController->has_private_m12_product_preview_ticket());
    next=1U;
    auto replayOperation=*operation.value();
    // Qualification only: normal Product policy stays sequential.
    replayOperation.policy.qualify_independent_original_pair=requestConcurrent;
    replayOperation.policy.qualify_independent_analyzers=requestConcurrent;
    replayOperation.policy.qualify_independent_candidate_pairs=requestConcurrent;
    auto transportAdmission=std::make_shared<app::offline::PlaybackAdmission>();
    QTimer admissionHeartbeat;
    admissionHeartbeat.setInterval(100);
    const auto publishIdle=[&]{
        transportAdmission->publish(!blockedReplay&&app::offline::transport_idle_for_concurrency(
            session.transport.playback_snapshot()));
    };
    if(fullTrackBenchmark||rateQualification){
        publishIdle();
        QCOMPARE(transportAdmission->allows(),!blockedReplay);
        QObject::connect(&admissionHeartbeat,&QTimer::timeout,&admissionHeartbeat,publishIdle);
        QObject::connect(&session.transport,&app::PlaybackTransportViewModel::playbackChanged,
            &admissionHeartbeat,publishIdle);
        admissionHeartbeat.start();
        replayOperation.policy.playback_admission=transportAdmission;
    }
    QVERIFY(action.begin(std::move(replayOperation),allocate));
    const auto auditionPrepared=session.selector.prepared_realization_snapshot();
    const auto auditionProcessed=session.selector.processed_realization_snapshot();
    const auto auditionProcessedId=session.selector.processed_realization_id();
    QVERIFY(auditionPrepared&&auditionProcessed&&auditionProcessedId);
    for(const auto target:{app::AuditionTarget::GOLD,app::AuditionTarget::PROCESSED,
                           app::AuditionTarget::PREPARED}) {
        QVERIFY(session.selector.switch_to(target));
        QVERIFY(a::native_qt_search_still_current_on_owner(controllers,fanout,
            session.selector,session.gold,*captured));
        action.poll();
        QVERIFY(action.phase()==Action::Phase::searching||
                action.phase()==Action::Phase::candidate_ready);
        QVERIFY(session.selector.prepared_realization_snapshot()==auditionPrepared);
        QVERIFY(session.selector.processed_realization_snapshot()==auditionProcessed);
        QVERIFY(session.selector.processed_realization_id()==auditionProcessedId);
    }
    qInfo("L3 search survives PREPARED / REFERENCE / PROCESSED / PREPARED with unchanged immutable owners");
    const auto beforeNoop=fanout.current_owner_snapshot();
    QVERIFY(beforeNoop);
    const auto beforeNoopPreview=session.previewController->preview_generation();
    const auto beforeNoopBindings=session.masteringChainState->execution_bindings();
    // These are actual UI command targets (blur/Enter, graph release,
    // selected bypass button). No parameter change may consume an epoch.
    QVERIFY(session.eqViewModel->commitDraft());
    session.eqViewModel->graphRelease();
    session.gainViewModel->setBypass(session.gainViewModel->bypass());
    const auto afterNoop=fanout.current_owner_snapshot();
    QVERIFY(afterNoop);
    QCOMPARE(afterNoop->epoch,beforeNoop->epoch);
    QVERIFY(afterNoop->identity==beforeNoop->identity);
    QCOMPARE(session.previewController->preview_generation(),beforeNoopPreview);
    QVERIFY(session.masteringChainState->execution_bindings()==beforeNoopBindings);
    QVERIFY(a::native_qt_search_still_current_on_owner(controllers,fanout,
        session.selector,session.gold,*captured));
    const int searchTimeoutMs=(fullTrackBenchmark||rateQualification)?45*60*1000:180000;
    QTRY_VERIFY_WITH_TIMEOUT((action.poll(),!action.busy()),searchTimeoutMs);
    admissionHeartbeat.stop();
    const auto* completed=action.result();
    if(rateQualification&&completed){
        const auto& perf=completed->result.performance;
        qInfo("AM-PAR rate evidence Fs=%u original_pair=%d original_overlap_us=%lld companion=%u candidate_pairs=%u attempts=%u",static_cast<unsigned>(nativeRateHz),
            completed->original_pair_dedicated?1:0,static_cast<long long>(completed->original_pair_overlap_us),
            perf.shared_companion_dispatches,perf.candidate_pairs,perf.attempted);
#if defined(_WIN32) && defined(_M_X64)
        QCOMPARE(completed->original_pair_dedicated,concurrentReplay);
        if(concurrentReplay){
            QVERIFY(completed->original_pair_overlap_us>0);
            QVERIFY(perf.shared_companion_dispatches>0);
        }else QCOMPARE(perf.shared_companion_dispatches,0U);
#endif
        for(const auto& line:perf.native_trial_diagnostics)qInfo("AM-PAR rate trial %s",line.c_str());
    }
    if(fullTrackBenchmark&&completed) {
        const auto& r=completed->result;
        const auto& perf=r.performance;
        const auto& seedAudit=r.seed_quality;
        qInfo("Quality seed bank: observed=%d event_context=%d exact_stereo_insertion=%d manual_p2=%d p2_factory=%d",
            seedAudit.observed?1:0,seedAudit.exact_event_context?1:0,seedAudit.exact_fixed_stereo_insertion?1:0,
            seedAudit.manual_p2?1:0,seedAudit.p2_factory?1:0);
        if(seedAudit.observed){
            for(std::size_t i=0;i<a::native_quality_roles.size();++i)
                qInfo("Quality seed role %s alternatives=%zu",a::native_quality_roles[i].data(),seedAudit.alternatives[i]);
            for(std::size_t i=0;i<seedAudit.macro.size();++i){
                const auto& m=seedAudit.macro[i];
                qInfo("Quality compressor mode=%zu stage=%s reduction=%s coherent_groups=%u threshold_reason=%d mixed_proposal=%d",
                    i,a::native_macro_stage_name(m.stage).data(),a::native_macro_reduction_name(m.reduction_reason).data(),
                    m.coherent_groups,static_cast<int>(m.threshold_reason),m.mixed_direction_proposal?1:0);
            }
            qInfo("Quality transient observed=%d reason=%s",seedAudit.micro_observed?1:0,
                a::native_micro_reason_name(seedAudit.micro_reason).data());
            if(seedAudit.crest_probe)qInfo("Quality transient crest_probe=1 amount_db=%.9g components=%zu groups=%u",
                seedAudit.crest_probe->signed_amount_db,seedAudit.crest_probe->voting_components,seedAudit.crest_probe->voting_groups);
            else qInfo("Quality transient crest_probe=0");
            qInfo("Quality stereo insertion: standalone_required=%d standalone_observed=%d post_side_modes=%zu/%zu/%zu",
                seedAudit.standalone_preterminal_required?1:0,seedAudit.standalone_preterminal_observed?1:0,
                seedAudit.post_side_modes[0],seedAudit.post_side_modes[1],seedAudit.post_side_modes[2]);
        }
        const auto& eventAudit=r.event_context_audit;
        qInfo("Quality event context observed=%d comparable=%d",eventAudit.observed?1:0,eventAudit.exact_comparable?1:0);
        if(eventAudit.observed)for(std::size_t d=0;d<3U;++d)for(std::size_t src=0;src<3U;++src){
            const auto& observed=eventAudit.descriptor_sources[d][src];
            qInfo("Quality event D%02zu source=%zu events=%llu valid=%llu support=%.9g grade=%d",d+7U,src,
                static_cast<unsigned long long>(observed.events),static_cast<unsigned long long>(observed.valid),
                observed.support.value_or(-1.0),observed.descriptor_grade?1:0);
        }
        const auto& familyAudit=r.family_quality;
        const auto reportStage=[&](const char* label,const a::FamilyStageAudit& stage){
            qInfo("Quality family %s examined=%u legal=%u available=%u inapplicable=%u unresolved=%u retained=%u",
                label,stage.examined.families,stage.legal.families,stage.available.families,
                stage.not_applicable.families,stage.unresolved.families,stage.retained.families);
            for(std::size_t i=0;i<a::native_quality_roles.size();++i)
                if(stage.examined.roles[i]||stage.retained.roles[i])
                    qInfo("Quality family %s role=%s examined=%u legal=%u available=%u retained=%u first_exclusion=%s",
                        label,a::native_quality_roles[i].data(),stage.examined.roles[i],stage.legal.roles[i],
                        stage.available.roles[i],stage.retained.roles[i],stage.first_exclusion[i].data());
        };
        if(familyAudit.domain_observed){
            constexpr std::array<const char*,4> names{"tonal","dynamics","stereo","loudness"};
            for(std::size_t i=0;i<names.size();++i){
                QVERIFY(familyAudit.domains[i].reconciled());
                reportStage(names[i],familyAudit.domains[i]);
            }
        }
        if(familyAudit.combined_observed){
            QVERIFY(familyAudit.combined.reconciled());
            reportStage("combined",familyAudit.combined);
        }
        if(familyAudit.shortlist_observed)
            for(std::size_t i=0;i<a::native_quality_roles.size();++i)
                qInfo("Quality shortlist role=%s selected=%u available=%u",a::native_quality_roles[i].data(),
                    familyAudit.shortlisted.roles[i],familyAudit.shortlisted_available.roles[i]);
        const auto& trialAudit=perf.trial_quality;
        qInfo("Quality trial observations=%u measured=%u unknown_graph=%u",
            trialAudit.all.observations,trialAudit.all.measured,trialAudit.unknown_graph.observations);
        for(std::size_t i=0;i<a::native_quality_roles.size();++i){
            const auto& with=trialAudit.with_role[i];
            const auto& without=trialAudit.without_role[i];
            qInfo("Quality trial role=%s with=%u measured=%u without=%u measured_without=%u cost_or_safety_refused=%u",
                a::native_quality_roles[i].data(),with.observations,with.measured,without.observations,
                without.measured,with.reasons[5]);
            qInfo("Quality trial refusal role=%s unclassified=%u M16=%u stereo_evidence=%u authoritative_cost=%u",
                a::native_quality_roles[i].data(),with.refusal_stages[0],with.refusal_stages[1],
                with.refusal_stages[2],with.refusal_stages[3]);
            for(std::size_t reason=0;reason<with.authoritative_reasons.size();++reason)
                if(with.authoritative_reasons[reason])
                    qInfo("Quality trial authoritative refusal role=%s reason=%zu count=%u",
                        a::native_quality_roles[i].data(),reason,with.authoritative_reasons[reason]);
            for(std::size_t d=0;d<4;++d){
                if(with.best_domain_loss[d])
                    qInfo("Quality trial role=%s best_observed_with domain=%zu loss=%.12g",
                        a::native_quality_roles[i].data(),d,*with.best_domain_loss[d]);
                if(without.best_domain_loss[d])
                    qInfo("Quality trial role=%s best_observed_without domain=%zu loss=%.12g",
                        a::native_quality_roles[i].data(),d,*without.best_domain_loss[d]);
            }
        }
        qInfo("Original source pair dedicated worker: %d overlap_us=%lld",
            completed->original_pair_dedicated?1:0,
            static_cast<long long>(completed->original_pair_overlap_us));
#if defined(_WIN32) && defined(_M_X64)
        QCOMPARE(completed->original_pair_dedicated,concurrentReplay);
        if(concurrentReplay)QVERIFY2(completed->original_pair_overlap_us>0,
            "Original native analysis intervals did not overlap");
        else QCOMPARE(completed->original_pair_overlap_us,std::int64_t{0});
#endif
        qInfo("Music replay outcome: phase=%d worker=%d status=%d fixed=%d; original=%lld fixed=%lld seed=%lld search=%lld ms; attempted=%u admitted=%u failed=%u cached=%u P2=%u recovery=%u/%u",
            static_cast<int>(action.phase()),static_cast<int>(r.phase),
            static_cast<int>(r.search.status),static_cast<int>(r.search.fixed_gate.status),
            static_cast<long long>(completed->original_pair_ms),
            static_cast<long long>(r.timing.fixed_ms),static_cast<long long>(r.timing.seed_ms),
            static_cast<long long>(r.timing.search_ms),perf.attempted,perf.completed,perf.failed,
            perf.cache_hits,r.owned_p2_counts.attempted,perf.recovery_admitted,perf.recovery_attempted);
        if(perf.first_admissible_ms)
            qInfo("First admissible: %lld ms",static_cast<long long>(*perf.first_admissible_ms));
        std::uint32_t analyzerPairs=0;
        std::uint32_t memorySamples=0;
        std::uint64_t peakWs=0,peakPagefile=0;
        std::int64_t analyzerOverlapUs=0;
        for(const auto& line:perf.native_trial_diagnostics) {
            qInfo("%s",line.c_str());
            if(line.find(" analyzer_pair=1 ")==std::string::npos)continue;
            const auto pos=line.find(" analyzer_overlap_us=");
            if(pos==std::string::npos)continue;
            const auto overlap=std::stoll(line.substr(pos+std::string(" analyzer_overlap_us=").size()));
            if(overlap>0){
                ++analyzerPairs;analyzerOverlapUs+=overlap;
                const auto sequence=line.find(" analyzer_worker_sequence=");
                QVERIFY(sequence!=std::string::npos);
                QCOMPARE(std::stoul(line.substr(sequence+std::string(" analyzer_worker_sequence=").size())),
                    static_cast<unsigned long>(analyzerPairs));
                const auto ws=line.find(" process_peak_ws=");
                const auto page=line.find(" process_peak_pagefile=");
                if(ws!=std::string::npos&&page!=std::string::npos){
                    ++memorySamples;
                    peakWs=std::max<std::uint64_t>(peakWs,
                        std::stoull(line.substr(ws+std::string(" process_peak_ws=").size())));
                    peakPagefile=std::max<std::uint64_t>(peakPagefile,
                        std::stoull(line.substr(page+std::string(" process_peak_pagefile=").size())));
                }
            }
        }
        qInfo("Candidate analyzer pairs with actual overlap=%u overlap_us=%lld",
            analyzerPairs,static_cast<long long>(analyzerOverlapUs));
#if defined(_WIN32) && defined(_M_X64)
        if(concurrentReplay){
            QVERIFY2(analyzerPairs>0,"Candidate M20/P04 qualification did not overlap");
            QVERIFY2(perf.candidate_pairs>0,"No actual independent candidate pair was dispatched");
            QCOMPARE(perf.candidate_pair_overlaps,perf.candidate_pairs);
            QVERIFY2(perf.same_topology_candidate_pairs>0,"No same-topology independent proposal pair was dispatched");
            QVERIFY2(perf.fixed_center_candidate_pairs>0,"No fixed-center minus/plus pair was dispatched");
            QVERIFY(perf.fixed_center_candidate_pairs<=perf.same_topology_candidate_pairs);
            QVERIFY(perf.same_topology_candidate_pairs<=perf.candidate_pairs);
            QCOMPARE(perf.candidate_pair_attempts,2U*perf.candidate_pairs);
            QCOMPARE(analyzerPairs+perf.candidate_pair_attempts,perf.attempted);
            QCOMPARE(perf.shared_companion_dispatches,analyzerPairs+perf.candidate_pairs);
            QCOMPARE(perf.candidate_pair_memory_samples,perf.candidate_pairs);
            QVERIFY(perf.candidate_pair_overlap_us>0);
            QVERIFY(perf.candidate_pair_peak_ws>0&&perf.candidate_pair_peak_pagefile>0);
            QCOMPARE(memorySamples,analyzerPairs);
            QVERIFY(peakWs>0&&peakPagefile>0);
        }else{
            QCOMPARE(analyzerPairs,0U);
            QCOMPARE(analyzerOverlapUs,std::int64_t{0});
            QCOMPARE(perf.candidate_pairs,0U);
            QCOMPARE(perf.candidate_pair_attempts,0U);
            QCOMPARE(perf.same_topology_candidate_pairs,0U);
            QCOMPARE(perf.fixed_center_candidate_pairs,0U);
            QCOMPARE(perf.shared_companion_dispatches,0U);
        }
#endif
        qInfo("Distinct candidate pairs=%u attempts=%u actual_overlaps=%u overlap_us=%lld memory_samples=%u peak_ws_bytes=%llu peak_pagefile_bytes=%llu",
            perf.candidate_pairs,perf.candidate_pair_attempts,perf.candidate_pair_overlaps,
            static_cast<long long>(perf.candidate_pair_overlap_us),perf.candidate_pair_memory_samples,
            static_cast<unsigned long long>(perf.candidate_pair_peak_ws),
            static_cast<unsigned long long>(perf.candidate_pair_peak_pagefile));
        qInfo("Distinct candidate pair classes: same_topology=%u fixed_center=%u",
            perf.same_topology_candidate_pairs,perf.fixed_center_candidate_pairs);
        qInfo("Shared companion dispatches=%u",perf.shared_companion_dispatches);
        qInfo("Persistent analyzer worker calls=%u memory_samples=%u process_peak_ws_bytes=%llu process_peak_pagefile_bytes=%llu",
            analyzerPairs,memorySamples,static_cast<unsigned long long>(peakWs),
            static_cast<unsigned long long>(peakPagefile));
        if(r.fixed) {
            const auto reportLoss=[&](const char* label,const auto& population) {
                const auto loss=a::m10_frozen::diagnostic_native_target_loss(*r.fixed,population,
                    policy.amount,r.search.fixed_gate.targets.corrective);
                if(!loss.valid_measured()) {
                    qInfo("Objective %s unavailable: status=%d",label,static_cast<int>(loss.status));
                    return loss;
                }
                qInfo("Objective %s Jtarget=%.12g",label,*loss.j_target);
                constexpr std::array<const char*,4> names{"tonal","dynamics","stereo","loudness"};
                for(std::size_t d=0;d<names.size();++d)
                    if(loss.domain_loss[d])
                        qInfo("Objective %s %s loss=%.12g",label,names[d],*loss.domain_loss[d]);
                return loss;
            };
            (void)reportLoss("Fixed",r.fixed->measured_fixed);
            if(r.search.refinement&&r.search.refinement->winning_refinement_index) {
                const auto& winner=r.search.refinement->candidate_refinements[
                    *r.search.refinement->winning_refinement_index].numerical.winner;
                if(winner.native_prediction) {
                    const auto loss=reportLoss("winner",winner.native_prediction->native_population);
                    QVERIFY(loss.valid_measured());
                    QVERIFY(std::abs(*loss.j_target-winner.target_j)<1e-9);
                    const auto fixedResiduals=a::native_binding_residuals(*r.fixed,r.fixed->measured_fixed,
                        policy.amount,r.search.fixed_gate.targets.corrective);
                    const auto residual=a::native_binding_residuals(*r.fixed,winner.native_prediction->native_population,
                        policy.amount,r.search.fixed_gate.targets.corrective);
                    QVERIFY(fixedResiduals&&residual);
                    QVERIFY(a::reconcile_binding_residuals(*residual,loss));
                    const auto rankedResiduals=a::rank_native_residual_contributions(*residual,loss);
                    QVERIFY(rankedResiduals);
                    for(std::size_t rank=0;rank<std::min<std::size_t>(8,rankedResiduals->size());++rank){
                        const auto& item=(*rankedResiduals)[rank];
                        const auto binding=a::m07_frozen::kBindings[item.binding_index].binding_id;
                        qInfo("Quality residual rank %zu binding=%s contribution=%.12g",
                            rank+1,std::string(binding).c_str(),item.domain_loss_contribution);
                    }
                    const auto fixedLoss=a::m10_frozen::diagnostic_native_target_loss(*r.fixed,r.fixed->measured_fixed,
                        policy.amount,r.search.fixed_gate.targets.corrective);
                    const auto cells=a::native_component_residuals(*r.fixed,winner.native_prediction->native_population,
                        policy.amount,r.search.fixed_gate.targets.corrective,*residual);
                    QVERIFY(cells);
                    const auto attribution=a::balanced_residual_attribution(*residual,fixedLoss,loss);
                    const auto rankedCells=a::rank_native_component_residuals(*cells,*residual,fixedLoss,loss);
                    QVERIFY(attribution&&rankedCells);
                    qInfo("Quality balanced residual total=%.12g",attribution->balanced_target);
                    for(std::size_t cellRank=0;cellRank<std::min<std::size_t>(16,rankedCells->size());++cellRank) {
                        const auto& cell=(*rankedCells)[cellRank];
                        const auto name=a::m07_frozen::kBindings[cell.binding_index].binding_id;
                        const auto hz=a::locate_native_residual_frequency(*r.fixed,cell);
                        qInfo("Quality component rank=%zu binding=%s selector=%s target_minus_current=%.12g contribution=%.12g frequency_hz=%.12g",
                            cellRank+1,std::string(name).c_str(),cell.selector.c_str(),cell.target_minus_current,
                            cell.contribution,hz?hz->center_hz:-1.0);
                    }
                    for(std::size_t i=0;i<residual->size();++i){
                        const auto& f=(*fixedResiduals)[i];const auto& c=(*residual)[i];
                        const auto name=a::m07_frozen::kBindings[i].binding_id;
                        qInfo("Quality binding %s configured=%zu eligible=%zu protected=%zu unsupported=%zu",
                            std::string(name).c_str(),c.configured,c.eligible,c.protected_components,c.unsupported);
                        if(f.mean_loss&&c.mean_loss)
                            qInfo("Quality binding %s Fixed_loss=%.12g winner_loss=%.12g residual_mass=%.12g",
                                std::string(name).c_str(),*f.mean_loss,*c.mean_loss,c.residual_mass);
                    }

                    if(winner.native_prediction->independent_full_m16_linear_peak)
                        qInfo("Winning full-resource M16 linear peak=%.17g",
                            *winner.native_prediction->independent_full_m16_linear_peak);
                }
            }
        }
        if(r.search.winning_graph) {
            for(const auto& node:r.search.winning_graph->graph.linked.instances())
                qInfo("Winning DSP: %s",std::string(node.module_type_id()).c_str());
            for(const auto& binding:r.search.winning_graph->graph.bindings)
                if(const auto* gain=std::get_if<dsp::GainParameters>(&binding.parameters))
                    qInfo("Winning Gain dB=%.12g",gain->gain_db());
        }
    }
    QVERIFY2(action.phase()==Action::Phase::candidate_ready,action.error().c_str());
    QVERIFY(completed);
    qInfo("Qt native search phase=%d status=%d fixed-gate=%d originals=%d fixed=%d",
        static_cast<int>(completed->result.phase),static_cast<int>(completed->result.search.status),
        static_cast<int>(completed->result.search.fixed_gate.status),
        completed->originals?1:0,completed->result.fixed?1:0);
    QVERIFY(completed->originals&&completed->result.fixed);
    if(fullTrackBenchmark&&replayMode==QStringLiteral("parallel")) {
        const auto& fixed=*completed->result.fixed;
        const auto gate=a::m11_frozen::assess_native_fixed_targets(fixed,policy.amount,policy.requested);
        QVERIFY(gate.valid_current);
        const auto cost=a::m10_frozen::diagnostic_native_target_loss(fixed,fixed.measured_fixed,policy.amount,gate.corrective);
        const auto proximity=a::m08_frozen::measure_native_gold_proximity(fixed.measured_fixed,policy.requested,true);
        QVERIFY(cost.valid_measured()&&proximity.canonical_population_current);
        const auto numericDigest=a::canonical::numerical_population_digest(fixed.measured_fixed);
        qInfo("Canonical music fingerprint role=legacy_fixed sha256=%s",numericDigest.c_str());
        a::canonical::music_report::target("legacy_fixed",cost);
        a::canonical::music_report::proximity("legacy_fixed",proximity);
    }
    // A qualified native T01 is mandatory, not a scalar-only tonal
    // substitute. This broadband source has actual common-band power.
    const auto& t01=completed->result.fixed->measured_fixed.front();
    QVERIFY(t01.binding_id=="rgsml.reference-match.binding.tonal.t01");
    QVERIFY(!t01.configured.empty());
    const auto availableT01=std::count_if(t01.configured.begin(),t01.configured.end(),
        [](const auto& c){return c.current_valid&&c.paired_native_support>0.0&&
            c.prepared.z&&c.reference.z&&c.current_candidate_z;});
    QVERIFY(availableT01>0);
    QVERIFY(static_cast<double>(availableT01)/static_cast<double>(t01.configured.size())>=0.60);
    for(const auto& part:completed->result.fixed->measured_fixed) {
        if(part.binding_id.find(".loudness.")==std::string::npos)continue;
        for(const auto& c:part.configured)
            qInfo("Fixed %s P=%.12g G=%.12g F=%.12g support=%.6g",
                part.binding_id.c_str(),c.prepared.z.value_or(-999.0),
                c.reference.z.value_or(-999.0),c.current_candidate_z.value_or(-999.0),
                c.paired_native_support);
    }
    if(completed->result.search.refinement) {
        for(const auto& r:completed->result.search.refinement->candidate_refinements)
            qInfo("Measured ordinal=%llu nodes=%u J=%.12g Jtarget=%.12g",
                static_cast<unsigned long long>(r.exact_combined_ordinal),
                r.numerical.winner.active_owned_modules,r.numerical.winner.total_j,
                r.numerical.winner.target_j);
    }
    QVERIFY2(completed->result.search.status==a::m09_frozen::NativeProductSearchStatus::measured_candidate,
        "ordinary real Qt AutoMatch did not produce a measured winner");
    QVERIFY(completed->result.search.winning_graph&&completed->result.search.refinement);
    // Chat 109: order-only paired replay. No search/Apply/M13 authority.
    if(fullTrackBenchmark&&qEnvironmentVariableIntValue("RGSML_L3_DYNAMICS_ORDER_AB")==1) {
        const auto owners=captured->native_worker_scope();
        const auto& fixed=*completed->result.fixed;
        const auto& original=*completed->originals;
        const auto& winning=completed->result.search.winning_graph->graph;
        const auto existing=winning.linked.instances();
        QVERIFY(existing.size()==winning.bindings.size());
        const auto tid=dsp::ModuleInstanceId::from_uuid(uuidOf("e6100000-0000-4000-8000-000000000001"));
        const auto cid=dsp::ModuleInstanceId::from_uuid(uuidOf("e6100000-0000-4000-8000-000000000002"));
        QVERIFY(tid&&cid);
        const auto tnode=dsp::ModuleInstance::create({*tid.value(),"rgsml.dsp.transient-shaper",
            true,false,false,false,dsp::ModuleProvenance::REFERENCE_MATCH,
            dsp::ModuleOwner::REFERENCE_MATCH,dsp::ModuleLinkState::REF_LINKED,
            uuidOf("e6100000-0000-4000-8000-000000000003"),{}});
        const auto cnode=dsp::ModuleInstance::create({*cid.value(),"rgsml.dsp.compressor",
            true,false,false,false,dsp::ModuleProvenance::REFERENCE_MATCH,
            dsp::ModuleOwner::REFERENCE_MATCH,dsp::ModuleLinkState::REF_LINKED,
            uuidOf("e6100000-0000-4000-8000-000000000004"),{}});
        QVERIFY(tnode&&cnode&&owners.frozen_registry);
        // Keep every other winner node/payload and relative order.
        std::vector<dsp::ModuleInstance> contextNodes;
        std::vector<dsp::ModuleExecutionBinding> contextBindings;
        std::optional<std::size_t> insertion;
        for(std::size_t i=0;i<existing.size();++i) {
            const auto type=existing[i].module_type_id();
            if(type=="rgsml.dsp.compressor"||type=="rgsml.dsp.transient-shaper")continue;
            bool downstream=type=="rgsml.dsp.stereo-ms"||type=="rgsml.dsp.gain"||
                type=="rgsml.dsp.streaming-true-peak-limiter";
            if(const auto* eq=std::get_if<dsp::ParametricEqParameters>(&winning.bindings[i].parameters))
                downstream=downstream||std::any_of(eq->bands().begin(),eq->bands().end(),
                    [](const auto& band){return band.routing()==dsp::EqRouting::SIDE;});
            if(downstream&&!insertion)insertion=contextNodes.size();
            contextNodes.push_back(existing[i]);
            contextBindings.push_back(winning.bindings[i]);
        }
        const auto position=insertion.value_or(contextNodes.size());
        auto spec=captured->common_spec.prepared;
        spec.retain_native_spectral_energy=false;
        QVERIFY(a::bind_product_native_fft_metadata(spec,nativeRateHz));
        QVERIFY(a::bind_original_pair_profile_common(spec,original));
        constexpr std::array<const char*,2> orderNames{"TS-COMP","COMP-TS"};
        std::array<unsigned,2> attempts{},measured{},ceilingPass{},safetyPass{};
        std::array<std::optional<double>,2> bestCeilingPassingTarget{};
        unsigned profile=0;
        for(const double threshold:{-24.0,-18.0}) {
            for(const double attack:{-2.0,2.0}) {
                const auto t=dsp::TransientShaperParameters::create(attack,0.0);
                const auto c=dsp::CompressorParameters::create(dsp::CompressorDetectorMode::RMS,
                    dsp::CompressorChannelLink::LINKED_MAX,threshold,2.0);
                QVERIFY(t&&c);
                std::optional<a::m10_frozen::ExactCacheBytes> firstExecution;
                // Counterbalanced order, equal four-profile budget in each arm.
                for(unsigned turn=0;turn<2U;++turn) {
                    const unsigned arm=(profile+turn)%2U;
                    auto nodes=contextNodes;
                    auto bindings=contextBindings;
                    nodes.insert(nodes.begin()+static_cast<std::ptrdiff_t>(position),
                        {*tnode.value(),*cnode.value()});
                    bindings.insert(bindings.begin()+static_cast<std::ptrdiff_t>(position),
                        {{*tid.value(),*t.value()},{*cid.value(),*c.value()}});
                    if(arm==1U) {
                        std::swap(nodes[position],nodes[position+1U]);
                        std::swap(bindings[position],bindings[position+1U]);
                    }
                    const auto chain=dsp::ProcessingChain::restore(*owners.frozen_registry,
                        winning.linked.context(),winning.linked.revision(),std::move(nodes));
                    QVERIFY(chain);
                    const auto ticket=fixed.exact_fixed_ticket+"/dynamics-order-ab/"+
                        std::to_string(profile)+"/"+std::to_string(arm);
                    const auto job=a::M10P2RealNativeProductJob::create_preserving_user_terminal(
                        owners.current_owner,owners.current_prepared,owners.frozen_registry,
                        owners.frozen_manual,owners.frozen_manual_bindings,*chain.value(),bindings,
                        ticket,owners.maximum_block_frames,true);
                    QVERIFY(job);
                    QVERIFY(job.value()->exact_fixed_graph_content()==
                        std::optional<a::m10_frozen::ExactCacheBytes>{fixed.exact_fixed_graph_content});
                    const auto execution=job.value()->exact_execution_graph_content();
                    QVERIFY(execution);
                    if(turn==0U)firstExecution=execution;
                    else QVERIFY(firstExecution&&*firstExecution!=*execution);
                    ++attempts[arm];
                    const auto started=std::chrono::steady_clock::now();
                    const auto actual=a::measure_m10_p2_full_native_once(*job.value(),spec);
                    QVERIFY2(actual,actual?"":actual.error()->message().c_str());
                    const auto peak=actual.value()->m16_actual_p2_output.global_linear_peak();
                    const bool safePeak=a::m10_frozen::check_actual_p2_m16_linear_peak(
                        peak,policy.independent_ceiling_db_tp).passes();
                    if(safePeak)++ceilingPass[arm];
                    auto definitions=a::m10_frozen::resolve_original_definitions_from_fixed(
                        fixed,original,owners.current_owner,policy.exact_generation,ticket);
                    QVERIFY(definitions);
                    const auto candidateOwner=a::native_product_candidate_identity(owners.current_owner,ticket);
                    const auto bound=a::m10_frozen::bind_p2_original_native_triple_from_independent_full_pair(
                        std::move(*definitions),original,*actual.value(),candidateOwner,
                        static_cast<std::int64_t>(actual.value()->native.exact_observed_active_frames),
                        policy.file_based_lra_policy_attested);
                    QVERIFY(bound.fragments);
                    a::m07_frozen::ExactTwentySevenFeatureAssembler assembler{policy.exact_generation,true};
                    const auto admission=a::m07_frozen::collect_existing_m05m06_native_fragments(
                        assembler,*bound.fragments);
                    QVERIFY(admission.status==a::m07_frozen::NativeFragmentAdmission::accepted_complete);
                    const auto population=assembler.complete_canonical_population();
                    QVERIFY(population);
                    QVERIFY(a::m11_frozen::bind_native_fixed_to_candidate(fixed,*population,policy.amount));
                    const auto safety=a::audit_native_candidate_safety(fixed,original,*actual.value(),candidateOwner,*population,
                        policy.amount,policy.independent_ceiling_db_tp);
                    if(safety.passes())++safetyPass[arm];
                    qInfo("Dynamics order AB safety arm=%s profile=%u peak=%d protected=%d stereo=%d hard_pass=%d",
                        orderNames[arm],profile,static_cast<int>(safety.peak.reason),static_cast<int>(safety.protected_k.reason),
                        safety.stereo?static_cast<int>(safety.stereo->reason):-1,safety.passes()?1:0);
                    const auto loss=a::m10_frozen::diagnostic_native_target_loss(
                        fixed,*population,policy.amount,completed->result.search.fixed_gate.targets.corrective);
                    const auto proximity=a::m08_frozen::measure_native_gold_proximity(
                        *population,policy.requested,true);
                    QVERIFY(proximity.canonical_population_current);
                    const auto total=a::m08_frozen::report_requested_domains(proximity.domains);
                    const auto elapsed=std::chrono::duration_cast<std::chrono::milliseconds>(
                        std::chrono::steady_clock::now()-started).count();
                    qInfo("Dynamics order AB arm=%s profile=%u threshold=%.1f attack=%.1f M16_linear=%.17g ceiling_pass=%d elapsed_ms=%lld",
                        orderNames[arm],profile,threshold,attack,peak,safePeak?1:0,static_cast<long long>(elapsed));
                    if(loss.valid_measured()) {
                        ++measured[arm];
                        qInfo("Dynamics order AB target arm=%s profile=%u Jtarget=%.12g",
                            orderNames[arm],profile,*loss.j_target);
                        if(safePeak&&(!bestCeilingPassingTarget[arm]||
                            *loss.j_target<*bestCeilingPassingTarget[arm]))
                            bestCeilingPassingTarget[arm]=*loss.j_target;
                    } else qInfo("Dynamics order AB target arm=%s profile=%u unavailable=%d",
                        orderNames[arm],profile,static_cast<int>(loss.status));
                    for(std::size_t domain=0;domain<4U;++domain) {
                        const auto& value=proximity.domains[domain].proximity;
                        if(value.comparable())
                            qInfo("Dynamics order AB arm=%s profile=%u domain=%zu proximity_pct=%.9f",
                                orderNames[arm],profile,domain,100.0*(*value.raw));
                        else qInfo("Dynamics order AB arm=%s profile=%u domain=%zu unavailable=%d",
                            orderNames[arm],profile,domain,static_cast<int>(value.reason));
                        if(loss.domain_loss[domain])
                            qInfo("Dynamics order AB arm=%s profile=%u domain=%zu target_loss=%.12g",
                                orderNames[arm],profile,domain,*loss.domain_loss[domain]);
                    }
                    if(total.completeness==a::m08_frozen::GlobalCompleteness::complete&&
                        total.conditional_comparable_proximity)
                        qInfo("Dynamics order AB arm=%s profile=%u total_pct=%.9f",
                            orderNames[arm],profile,100.0*(*total.conditional_comparable_proximity));
                    else qInfo("Dynamics order AB arm=%s profile=%u total_unavailable=%d",
                        orderNames[arm],profile,static_cast<int>(total.completeness));
                }
                ++profile;
            }
        }
        QCOMPARE(attempts[0],4U);
        QCOMPARE(attempts[1],4U);
        for(unsigned arm=0;arm<2U;++arm) {
            qInfo("Dynamics order AB summary arm=%s attempted=%u measured=%u ceiling_pass=%u hard_safety_pass=%u",
                orderNames[arm],attempts[arm],measured[arm],ceilingPass[arm],safetyPass[arm]);
            if(bestCeilingPassingTarget[arm])
                qInfo("Dynamics order AB summary arm=%s best_ceiling_passing_Jtarget=%.12g",
                    orderNames[arm],*bestCeilingPassingTarget[arm]);
        }
        qInfo("Dynamics order AB completed: diagnostic only, no M11 admission or order decision");
    }
    qInfo("Qt physical %s duration=%.3f s Fs=%u: originals=%lld ms fixed=%lld ms seeds=%lld ms search=%lld ms attempts=%u",
        fullTrackBenchmark?"music benchmark":"controlled fixture",
        static_cast<double>(benchmarkSourceFrames)/static_cast<double>(nativeRateHz),
        static_cast<unsigned>(nativeRateHz),static_cast<long long>(completed->original_pair_ms),static_cast<long long>(completed->result.timing.fixed_ms),
        static_cast<long long>(completed->result.timing.seed_ms),static_cast<long long>(completed->result.timing.search_ms),
        completed->result.search.refinement->total_attempted);
    const auto& searchPerformance=completed->result.performance;
    QVERIFY(searchPerformance.first_admissible_ms.has_value());
    QVERIFY(*searchPerformance.first_admissible_ms>=completed->original_pair_ms);
    QVERIFY(searchPerformance.completed>0U);
    QVERIFY(searchPerformance.last_attempt_ms.has_value());
    QVERIFY(*searchPerformance.last_attempt_ms>=*searchPerformance.first_admissible_ms);
    QVERIFY(searchPerformance.counts_reconciled());
    QCOMPARE(searchPerformance.attempted,
        searchPerformance.completed+searchPerformance.failed);
    QCOMPARE(searchPerformance.attempted,
        completed->result.search.refinement->total_attempted);
    qInfo("Qt native search Fs=%u: first admissible=%lld ms attempted=%u completed=%u failed=%u cache hits=%u evaluator rejected=%u budget refusals=%u",
        static_cast<unsigned>(nativeRateHz),
        static_cast<long long>(*searchPerformance.first_admissible_ms),
        searchPerformance.attempted,searchPerformance.completed,
        searchPerformance.failed,searchPerformance.cache_hits,
        searchPerformance.evaluator_preflight_rejections,searchPerformance.budget_refusals);
    QVERIFY(a::native_qt_search_still_current_on_owner(controllers,fanout,session.selector,
        session.gold,*captured));
    const auto built=a::review_native_qt_product_session_on_owner(session.project,controllers,fanout,
        session.selector,session.gold,*operation.value(),*completed);
    QVERIFY(built);
    const auto& plan=*built;
    const auto repeated=a::build_native_qt_measured_plan(*captured,policy,*completed,planId,controllerId);
    QVERIFY(repeated);
    QCOMPARE(repeated->exact_plan_content_checksum,plan.exact_plan_content_checksum);
    QCOMPARE(plan.exact_plan_content_checksum.size(),std::size_t{64});
    auto changedPolicy=policy;
    changedPolicy.independent_ceiling_db_tp=-1.0;
    QVERIFY(!a::build_native_qt_measured_plan(*captured,changedPolicy,*completed,planId,controllerId));
    QVERIFY(!a::build_native_qt_measured_plan(*captured,policy,*completed,planId,planId));
    const auto protectedBindings=session.masteringChainState->execution_bindings();
    const auto beforeRejected=fanout.current_owner_snapshot();
    QVERIFY(beforeRejected);
    auto wrongPlan=plan;
    wrongPlan.plan_id=linkedId;
    QVERIFY(!a::apply_native_qt_product_session_on_owner(session.project,controllers,fanout,
        session.selector,session.gold,*operation.value(),*completed,wrongPlan));
    QVERIFY(!session.previewController->has_private_m12_product_preview_ticket());
    // The baseline capture itself uses a real Project Save lease and
    // advances the epoch. Do not invalidate this admitted candidate
    // merely to inspect a rejected command. M12 checks the exact original
    // snapshot under its exclusive lease at successful adoption.
    const auto afterRejected=fanout.current_owner_snapshot();
    QVERIFY(afterRejected);
    QCOMPARE(afterRejected->epoch,beforeRejected->epoch);
    QVERIFY(afterRejected->identity==beforeRejected->identity);
    QVERIFY(session.masteringChainState->execution_bindings()==protectedBindings);
    QVERIFY(a::native_qt_search_still_current_on_owner(controllers,fanout,session.selector,
        session.gold,*captured));
    QVERIFY(!a::capture_native_qt_product_session_verification_on_owner(session.project,
        session.gold,*operation.value(),*completed,plan,true,m13::MandatoryHardPredicate::passed));
    QVERIFY(action.reviewed());
    QCOMPARE(action.reviewed()->exact_plan_content_checksum,plan.exact_plan_content_checksum);
    // Review-ready A/B also retains the original plan and physical gate.
    for(const auto target:{app::AuditionTarget::GOLD,app::AuditionTarget::PROCESSED,
                           app::AuditionTarget::PREPARED}) {
        QVERIFY(session.selector.switch_to(target));
        action.poll();
        QVERIFY(action.phase()==Action::Phase::candidate_ready);
        QVERIFY(action.reviewed());
        QCOMPARE(action.reviewed()->exact_plan_content_checksum,plan.exact_plan_content_checksum);
    }
    QVERIFY2(action.adopt(),action.error().c_str());
    QVERIFY(action.phase()==Action::Phase::materialized);
    QVERIFY(!action.adopt());
    QVERIFY(session.previewController->has_private_m12_product_preview_ticket());
    QVERIFY(session.masteringChainState->execution_bindings()==protectedBindings);
    // Every actual linked Gain must have its own Product adapter and exact
    // read-only payload; never borrow the MANUAL Input Gain view model.
    session.adapterModel->bindLinkedEditorPreviewController(session.previewController.get());
    const auto gainEditorTicket=session.previewController->private_m12_product_preview_ticket();
    QVERIFY(gainEditorTicket&&gainEditorTicket->replay);
    for(const auto& binding:gainEditorTicket->replay->reference_bindings) {
        const auto* eq=std::get_if<dsp::ParametricEqParameters>(&binding.parameters);
        if(!eq)continue;
        app::DspModuleAdapter* row=nullptr;
        for(const auto& entry:session.adapterModel->modules()) {
            auto* candidate=entry.value<app::DspModuleAdapter*>();
            if(candidate&&candidate->instance_id()==QString::fromStdString(binding.instance_id.to_string()))row=candidate;
        }
        QVERIFY(row&&row->linked_read_only()&&!row->eq_view_model());
        QCOMPARE(row->editor_content_key(),QStringLiteral("PARAMETRIC_EQ"));
        const auto bands=row->linked_parameters().value("bands").toList();
        QCOMPARE(bands.size(),static_cast<qsizetype>(eq->bands().size()));
        for(qsizetype i=0;i<bands.size();++i) {
            const auto& exact=eq->bands()[static_cast<std::size_t>(i)];
            const auto map=bands[i].toMap();
            QCOMPARE(map.value("bandId").toString(),QString::fromStdString(exact.band_id().to_string()));
            QCOMPARE(map.value("frequency").toDouble(),std::visit([](const auto& p){return p.frequency_hz;},exact.payload()));
            QCOMPARE(map.value("enabled").toBool(),exact.enabled());
        }
        QVERIFY(!row->linkedBandResponse(-1).empty());
        QVERIFY(session.masteringChainState->execution_bindings()==protectedBindings);
    }
    for(const auto& binding:gainEditorTicket->replay->reference_bindings) {
        const auto* gain=std::get_if<dsp::GainParameters>(&binding.parameters);
        if(!gain)continue;
        const auto linked=a::inspect_current_linked_editors(*session.previewController,*session.masteringChainState);
        QVERIFY(linked);
        const auto matches=std::count_if(linked->begin(),linked->end(),[&](const auto& s){
            const auto* p=std::get_if<dsp::GainParameters>(&s.parameters);
            return p&&s.instance.instance_id()==binding.instance_id&&p->gain_db()==gain->gain_db();});
        QVERIFY(matches==1);
        const auto linkedGainId=QString::fromStdString(binding.instance_id.to_string());
        app::DspModuleAdapter* row=nullptr;
        for(const auto& entry:session.adapterModel->modules()) {
            auto* candidate=entry.value<app::DspModuleAdapter*>();
            if(candidate&&candidate->instance_id()==linkedGainId)row=candidate;
        }
        QVERIFY(row);
        QVERIFY(row->linked_read_only());
        QVERIFY(!row->gain_view_model());
        QVERIFY(!row->bypass_supported()&&!row->reset_supported()&&!row->history_supported());
        QCOMPARE(row->editor_content_key(),QStringLiteral("INPUT_GAIN"));
        const auto projected=row->linked_parameters();
        QVERIFY(projected.contains("gainDb"));
        QCOMPARE(projected.value("gainDb").toDouble(),gain->gain_db());
        const auto generation=session.previewController->preview_generation();
        row->setBypass(true);row->undo();row->redo();row->resetToDefault();
        QCOMPARE(row->linked_parameters(),projected);
        QCOMPARE(session.previewController->preview_generation(),generation);
        QVERIFY(session.masteringChainState->execution_bindings()==protectedBindings);
    }
    QVERIFY(!QFileInfo::exists(baseline));
    QVERIFY(!a::capture_native_qt_product_session_verification_on_owner(session.project,
        session.gold,*operation.value(),*completed,wrongPlan,true,m13::MandatoryHardPredicate::passed));
    QVERIFY(!a::capture_native_qt_product_session_verification_on_owner(session.project,
        session.gold,*operation.value(),*completed,plan,false,m13::MandatoryHardPredicate::passed));
    const auto freshInput=a::capture_native_qt_product_session_verification_on_owner(session.project,
        session.gold,*operation.value(),*completed,plan,true,m13::MandatoryHardPredicate::passed);
    QVERIFY(freshInput);
    const auto verificationStart=std::chrono::steady_clock::now();
    QVERIFY(action.begin_verification(m13::MandatoryHardPredicate::unavailable,true));
    QTRY_VERIFY_WITH_TIMEOUT((action.poll(),!action.busy()),(fullTrackBenchmark||rateQualification)?15*60*1000:180000);
    qInfo("Qt M13 independent verification elapsed=%lld ms",
        static_cast<long long>(std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now()-verificationStart).count()));
    const auto* verification=action.verification_result();
    QVERIFY(verification);
    const auto& fresh=verification->fresh();
    QCOMPARE(fresh.logical_verification_evaluations,1U);
    QCOMPARE(fresh.fresh_full_master_pcm.view().format().sample_rate().value(),
             static_cast<std::int64_t>(nativeRateHz));
    QCOMPARE(fresh.fresh_full_master_pcm.view().frame_count().value(),benchmarkSourceFrames);
    QCOMPARE(fresh.fresh_m16.sample_rate_hz(),static_cast<std::int64_t>(nativeRateHz));
    QCOMPARE(fresh.fresh_m19.sample_rate_hz,static_cast<std::int64_t>(nativeRateHz));
    QCOMPARE(fresh.fresh_m20.sample_rate_hz,static_cast<std::int64_t>(nativeRateHz));
    QVERIFY(fresh.additional_native);
    // Keep all assertions, and expose the actual canonical failed or
    // unavailable predicates if the end-to-end numerical gate fails.
    const auto& assessment=verification->assessment();
    qInfo("Qt fresh M13 state=%d required=%llu configured=%llu",
        static_cast<int>(assessment.state),
        static_cast<unsigned long long>(assessment.required_native_components),
        static_cast<unsigned long long>(assessment.configured_native_components));
    for(const auto& reason:assessment.canonical_reasons)
        qInfo("M13 reason=%s field=%s binding=%s predicate=%d",
            reason.code.c_str(),reason.field_path.c_str(),reason.binding_key.c_str(),
            static_cast<int>(reason.predicate));
    QVERIFY(assessment.fresh_master_execution_attested);
    QVERIFY(assessment.actual_27_binding_population_attested);
    QVERIFY(verification->assessment().same_run_proximity_attested);
    QVERIFY(verification->assessment().native_numerical_evidence_passed());
    const auto& verifiedReporting=verification->verified_reporting();
    QVERIFY(verifiedReporting.canonical_population_current);
    const auto globalReporting=a::m08_frozen::report_requested_domains(verifiedReporting.domains);
    QVERIFY(globalReporting.completeness==a::m08_frozen::GlobalCompleteness::complete);
    QVERIFY(globalReporting.conditional_comparable_proximity);
    for(std::size_t d=0;d<4;++d)if(verifiedReporting.domains[d].requested) {
        QVERIFY(verifiedReporting.domains[d].proximity.comparable());
        qInfo("Achieved domain %zu: %.9f%%",d,100.0*(*verifiedReporting.domains[d].proximity.raw));
    }
    qInfo("Achieved total: %.9f%%",100.0*(*globalReporting.conditional_comparable_proximity));
    // Real independently measured output, not predicted solver metrics.
    const auto logOutputLevel=[](const char* label,const analysis::BasicLevelValue& v){
        if(v.db)qInfo("Verified PROCESSED %s: %.9f",label,*v.db);
        else qInfo("Verified PROCESSED %s: unavailable state=%d",label,static_cast<int>(v.state));
    };
    logOutputLevel("integrated LUFS",fresh.fresh_m19.integrated_lufs);
    logOutputLevel("short-term P50 LUFS",fresh.fresh_m19.short_term_3s_p50_lufs);
    logOutputLevel("RMS dBFS",fresh.fresh_m19.full_scope_rms_dbfs);
    logOutputLevel("crest dB",fresh.fresh_m19.sample_peak_crest_db);
    logOutputLevel("true peak dBTP",fresh.fresh_m19.true_peak_db_tp);
    for(std::size_t d=0;d<4;++d) {
        const auto& dist=verifiedReporting.distances[d];
        if(dist.baseline_to_gold_distance&&dist.candidate_to_gold_distance)
            qInfo("Verified Gold distance domain %zu: PREPARED %.9f PROCESSED %.9f",
                d,*dist.baseline_to_gold_distance,*dist.candidate_to_gold_distance);
    }
    QVERIFY(action.phase()==Action::Phase::numerical_pass);
    QVERIFY(action.diagnostic());
    const auto processed=session.selector.processed_realization_snapshot();
    QVERIFY(processed);
    QVERIFY(session.previewController->published_preview_is_exact_owner(processed));
    const auto actual=processed->view();
    const auto expectedPcm=fresh.fresh_full_master_pcm.view();
    QCOMPARE(actual.format(),expectedPcm.format());
    QCOMPARE(actual.frame_count(),expectedPcm.frame_count());
    bool differentFromPrepared=false;
    QCryptographicHash processedHash(QCryptographicHash::Sha256);
    const auto prepared=session.selector.prepared_realization_snapshot();
    QVERIFY(prepared);
    for(std::size_t channel=0;channel<actual.format().channel_count();++channel) {
        const auto x=actual.channel(channel),y=expectedPcm.channel(channel),z=prepared->view().channel(channel);
        QVERIFY(x&&y&&z);
        QVERIFY(std::equal(x.value()->begin(),x.value()->end(),y.value()->begin()));
        {
            const auto bytes=std::as_bytes(*x.value());
            processedHash.addData(QByteArrayView(reinterpret_cast<const char*>(bytes.data()),
                static_cast<qsizetype>(bytes.size())));
        }
        differentFromPrepared|=!std::equal(x.value()->begin(),x.value()->end(),z.value()->begin());
    }
    QVERIFY2(differentFromPrepared,"nontrivial candidate was not published to PROCESSED");
    QVERIFY(action.current_numerical_evidence());
    const auto exactDigest=QString::fromLatin1(processedHash.result().toHex());
    QCOMPARE(session.project.private_current_linked_pcm_sha256(processed),exactDigest);
    QVERIFY(session.project.private_current_linked_pcm_sha256(prepared).isEmpty());
    if(fullTrackBenchmark||rateQualification)qInfo("AM-PAR processed PCM SHA256: %s",qPrintable(exactDigest));
    qInfo("Product audition closure: published PROCESSED equals independent M13 PCM and differs from PREPARED");
    const auto beforeDisplay=fanout.current_owner_snapshot();
    QVERIFY(beforeDisplay);
    action.poll();
    action.poll();
    const auto afterDisplay=fanout.current_owner_snapshot();
    QVERIFY(afterDisplay);
    QCOMPARE(afterDisplay->epoch,beforeDisplay->epoch);
    QVERIFY(afterDisplay->identity==beforeDisplay->identity);
    QVERIFY(action.phase()==Action::Phase::numerical_pass);
    QVERIFY(action.diagnostic());
    QVERIFY(m13::verify_m13_provisional_diagnostic_integrity(action.diagnostic()->canonical_report));
    // M12's combined REF_LINKED render does not have to share the
    // MANUAL structural revision. Real M21 coordinator must measure it
    // without substituting PREPARED or granting Phase-6 authority.
    {
        using C=app::m21_private::Column;
        using L=app::m21_private::Lifecycle;
        QVERIFY(session.project.private_m21_processed_scope_current(processed));
        QVERIFY(!session.project.private_m21_processed_scope_current(prepared));
        app::internal::M21ProductPublicationInbox inbox;
        app::M21ProductStatusViewModel status{controllers,fanout,session.selector,session.gold,inbox};
        bool allowAnalysis=false;
        app::internal::M21PrivateProductAnalysisCoordinator coordinator{
            controllers,fanout,session.selector,session.gold,inbox,
            status,[&]{return session.previewController->published_preview_matches_current_bindings();},
            [&]{return allowAnalysis;}};
        coordinator.tick();
        QVERIFY(!coordinator.busy());
        QVERIFY(status.running_analysis_role().isEmpty());
        allowAnalysis=true;
        coordinator.tick();
        QVERIFY(coordinator.busy());
        // Owner becomes busy with another offline operation. Already
        // dispatched evidence may retire but no second job may start.
        allowAnalysis=false;
        QTRY_VERIFY_WITH_TIMEOUT((coordinator.tick(),!coordinator.busy()),180000);
        QVERIFY(status.running_analysis_role().isEmpty());
        const auto retired=inbox.view_current(controllers,fanout,session.selector,session.gold);
        const auto& preparedCell=retired.columns[static_cast<std::size_t>(C::prepared)];
        QVERIFY(preparedCell&&preparedCell->lifecycle==L::current);
        QVERIFY(!retired.columns[static_cast<std::size_t>(C::processed)]);
        QVERIFY(!retired.columns[static_cast<std::size_t>(C::gold)]);
        allowAnalysis=true;
        const auto allCurrent=[&]{
            coordinator.tick();
            const auto view=inbox.view_current(controllers,fanout,session.selector,session.gold);
            for(const auto column:{C::prepared,C::processed,C::gold}){
                const auto& cell=view.columns[static_cast<std::size_t>(column)];
                if(!cell||cell->lifecycle!=L::current)return false;
            }
            return true;
        };
        QTRY_VERIFY_WITH_TIMEOUT(allCurrent(),180000);
        const auto result=inbox.view_current(controllers,fanout,session.selector,session.gold);
        const auto& measured=*result.columns[static_cast<std::size_t>(C::processed)];
        QVERIFY(measured.metrics[0].unrounded);
        QVERIFY(measured.metrics[1].unrounded);
        QVERIFY(measured.metrics[3].unrounded);
        QVERIFY(!measured.average_spectrum.empty());
        QVERIFY(fresh.fresh_m19.integrated_lufs.db);
        QVERIFY(std::abs(*measured.metrics[0].unrounded-*fresh.fresh_m19.integrated_lufs.db)<1e-8);
        QVERIFY(fresh.fresh_m19.full_scope_rms_dbfs.db);
        QVERIFY(std::abs(*measured.metrics[1].unrounded-*fresh.fresh_m19.full_scope_rms_dbfs.db)<1e-8);
        if(fullTrackBenchmark)QVERIFY(measured.metrics[5].unrounded);
        QVERIFY(!status.production_authorized());
        qInfo("M21 post-AutoMatch: PREPARED/PROCESSED/REFERENCE current; real levels and spectrum match published PCM");
    }

    if(fullTrackBenchmark) {
        for(const auto target:{app::AuditionTarget::PROCESSED,app::AuditionTarget::PREPARED,
                               app::AuditionTarget::GOLD,app::AuditionTarget::PROCESSED}) {
            QVERIFY(session.selector.switch_to(target));
            action.poll();
            QVERIFY(action.phase()==Action::Phase::numerical_pass);
            QCOMPARE(session.selector.processed_realization_snapshot(),processed);
            QCOMPARE(session.project.private_current_linked_pcm_sha256(processed),exactDigest);
        }
        qInfo("Product audition closure: A/B/reference switches retain M13 display and exact PCM");
    }
    QVERIFY(!verification->authorizes_verified());
    const auto diagnostic=session.project.seal_private_m13_actual_native_completion(*verification);
    QVERIFY2(diagnostic,diagnostic?"":diagnostic.error()->message().c_str());
    QVERIFY(m13::verify_m13_provisional_diagnostic_integrity(diagnostic.value()->canonical_report));
    QVERIFY(session.masteringChainState->execution_bindings()==protectedBindings);
    if(fullTrackBenchmark) {
        QVERIFY(session.selector.switch_to(app::AuditionTarget::PROCESSED));
        QCOMPARE(session.selector.processed_realization_snapshot(),processed);
        // The explicit re-seal above advances the physical lease; use
        // the original snapshot before this re-seal in the dedicated
        // audition transition test below instead of asserting a false pass.
        qInfo("Product audition closure: PROCESSED selector preserves published PCM owner");
        qInfo("Full-track benchmark: M12 adoption and independent M13 numerical check passed; formal qualification not granted.");
        return;
    }
    if(rateQualification){
        qInfo("AM-PAR rate fixture M12/M13 PASS Fs=%u",static_cast<unsigned>(nativeRateHz));
        return;
    }
    // A second search retains the first exact ticket until Apply and
    // never accumulates another REF_LINKED chain. Undo/Redo must restore
    // the original/new ticket, not recompute an unreviewed graph.
    const auto priorTicket=session.previewController->private_m12_product_preview_ticket();
    QVERIFY(priorTicket&&priorTicket->replay);
    const auto secondPlanId=uuidOf("e6000000-0000-4000-8000-000000000004");
    const auto replacement=a::begin_native_qt_product_session_on_owner(session.project,controllers,
        fanout,session.selector,session.gold,amount,requested,0.0,*block.value(),
        secondPlanId,controllerId,linkedId,true);
    QVERIFY2(replacement,replacement?"":replacement.error()->message().c_str());
    QVERIFY(replacement.value()->expected.exact_existing_linked_snapshot);
    QVERIFY(replacement.value()->controller_id==controllerId);
    QVERIFY(replacement.value()->linked_chain_id==linkedId);
    QCOMPARE(replacement.value()->capture.linked_revision,UINT64_C(2));
    next=100U;
    Action replaceAction{controllers,fanout,session.selector,session.gold};
    QVERIFY(replaceAction.begin(*replacement.value(),allocate));
    QTRY_VERIFY_WITH_TIMEOUT((replaceAction.poll(),!replaceAction.busy()),180000);
    QVERIFY(replaceAction.phase()==Action::Phase::candidate_ready);
    QVERIFY(replaceAction.replacing());
    QVERIFY(replaceAction.review_diff());
    QVERIFY(!replaceAction.review_diff()->nodes.empty());
    QVERIFY(!replaceAction.review_diff()->authorizes_commit());
    const auto reviewMetrics=replaceAction.review_metrics();
    QVERIFY(reviewMetrics);
    QCOMPARE(reviewMetrics->independent_ceiling_db_tp,0.0);
    QVERIFY(reviewMetrics->exact_m16_linear_peak>0.0&&reviewMetrics->exact_m16_linear_peak<=1.0);
    QVERIFY(reviewMetrics->attempted>0U);
    QVERIFY(reviewMetrics->first_admissible_ms.has_value());
    QVERIFY(reviewMetrics->last_attempt_ms.has_value());
    QVERIFY(*reviewMetrics->last_attempt_ms>=*reviewMetrics->first_admissible_ms);
    QCOMPARE(reviewMetrics->attempted,reviewMetrics->completed+reviewMetrics->failed);
    QVERIFY(!replaceAction.begin(*replacement.value(),allocate));
    QVERIFY(replaceAction.phase()==Action::Phase::candidate_ready);
    QVERIFY(session.previewController->private_m12_product_preview_ticket()==priorTicket);
    QVERIFY2(replaceAction.adopt(),replaceAction.error().c_str());
    // An older retained PCM owner must not be reauthenticated after replacement.
    QVERIFY(!session.project.private_m21_processed_scope_current(processed));
    QVERIFY(session.project.private_current_linked_pcm_sha256(processed).isEmpty());
    QVERIFY(!action.current_numerical_evidence());
    const auto replacementTicket=session.previewController->private_m12_product_preview_ticket();
    QVERIFY(replacementTicket&&replacementTicket!=priorTicket&&replacementTicket->replay);
    QVERIFY(replacementTicket->replay->plan_id==secondPlanId);
    QVERIFY(replacementTicket->replay->controller_id==controllerId);
    QVERIFY(replacementTicket->replay->linked_chain_id==linkedId);
    QCOMPARE(replacementTicket->replay->reference_linked.revision(),UINT64_C(2));
    const auto stableGain=a::m09_frozen::native_controller_role_semantic_id(
        controllerId,a::m09_frozen::IntentRole::loudness_gain);
    QVERIFY(stableGain);
    QVERIFY(stableGain==a::m09_frozen::native_controller_role_semantic_id(
        controllerId,a::m09_frozen::IntentRole::loudness_gain));
    QVERIFY(stableGain!=a::m09_frozen::native_controller_role_semantic_id(
        linkedId,a::m09_frozen::IntentRole::loudness_gain));
    QVERIFY(stableGain!=a::m09_frozen::native_controller_role_semantic_id(
        controllerId,a::m09_frozen::IntentRole::tonal_eq));
    const std::array<core::Uuid,2> foreignCollision{controllerId,*stableGain};
    a::m09_frozen::NativeOwnerAllocations collisionAllocator{allocate,foreignCollision,
        a::m09_frozen::NativeControllerRoleContext{controllerId,{},{}}};
    QVERIFY(!collisionAllocator.role(a::m09_frozen::IntentRole::loudness_gain));
    QVERIFY(collisionAllocator.failed());
    const auto oldLinked=priorTicket->replay->reference_linked.instances();
    const auto newLinked=replacementTicket->replay->reference_linked.instances();
    const auto oldGain=std::find_if(oldLinked.begin(),oldLinked.end(),
        [&](const auto& n){return n.semantic_node_id()==stableGain;});
    const auto newGain=std::find_if(newLinked.begin(),newLinked.end(),
        [&](const auto& n){return n.semantic_node_id()==stableGain;});
    QVERIFY(oldGain!=oldLinked.end()&&newGain!=newLinked.end());
    QVERIFY(oldGain->instance_id()==newGain->instance_id());
    QVERIFY(session.masteringChainState->execution_bindings()==protectedBindings);
    QVERIFY(session.project.can_undo_private_m12_materialization());
    QVERIFY(!session.project.can_redo_private_m12_materialization());
    const auto historyOwnerBefore=fanout.current_owner_snapshot();
    QVERIFY(historyOwnerBefore);
    QVERIFY(session.project.can_undo_private_m12_materialization());
    const auto historyOwnerAfter=fanout.current_owner_snapshot();
    QVERIFY(historyOwnerAfter);
    QCOMPARE(historyOwnerBefore->epoch,historyOwnerAfter->epoch);
    const auto undone=session.project.undo_private_m12_materialization();
    QVERIFY2(undone,undone?"":undone.error()->message().c_str());
    QVERIFY(session.previewController->private_m12_product_preview_ticket()==priorTicket);
    QVERIFY(session.project.can_redo_private_m12_materialization());
    const auto redone=session.project.redo_private_m12_materialization();
    QVERIFY2(redone,redone?"":redone.error()->message().c_str());
    QVERIFY(session.previewController->private_m12_product_preview_ticket()==replacementTicket);
    const auto after=dir.filePath(QStringLiteral("l3-native-after.rgsml"));
    session.project.saveProjectAs(QUrl::fromLocalFile(after));
    QVERIFY2(QFileInfo::exists(after),session.project.error_message().toUtf8().constData());
    const auto persisted=load_project(after);
    QVERIFY(persisted);
    const auto linked=std::find_if(persisted.value()->document().chains.begin(),
        persisted.value()->document().chains.end(),[&](const auto& c){return c.chainId==linkedId;});
    QVERIFY(linked!=persisted.value()->document().chains.end());
    QCOMPARE(linked->revision,UINT64_C(2));
    QCOMPARE(std::count_if(persisted.value()->document().chains.begin(),
        persisted.value()->document().chains.end(),[](const auto& c) {
            return c.stage=="MASTER"&&c.segment=="REF_LINKED";
        }),std::ptrdiff_t{1});
    QVERIFY(!linked->modules.empty());
    session.project.openProject(QUrl::fromLocalFile(after));
    QVERIFY2(!session.project.degraded(),session.project.error_message().toUtf8().constData());
    QVERIFY(session.previewController->has_private_m12_product_preview_ticket());
    QVERIFY(!session.project.seal_private_m13_actual_native_completion(*verification));
    action.poll();
    QVERIFY(action.phase()==Action::Phase::stale);
    QVERIFY(!action.diagnostic());
    const auto reopenedTicket=session.previewController->private_m12_product_preview_ticket();
    QVERIFY(reopenedTicket&&reopenedTicket->replay);
    QVERIFY(!session.project.undo_private_m12_materialization());
    // Project Open schedules a real preview publication. It legitimately
    // advances the physical M18 epoch; capture a new search only once
    // that owner transition has completed (same gate as Product UI).
    QTRY_VERIFY_WITH_TIMEOUT(session.project.private_m12_audition_publication()==
        app::ProjectSessionViewModel::M12AuditionPublication::ready,180000);
    const auto priorReconciliation=fanout.current_owner_snapshot();
    QVERIFY(priorReconciliation);
    const auto thirdPlanId=uuidOf("e6000000-0000-4000-8000-000000000005");
    const auto reopenedReplacement=a::begin_native_qt_product_session_on_owner(session.project,
        controllers,fanout,session.selector,session.gold,amount,requested,0.0,*block.value(),
        thirdPlanId,controllerId,linkedId,true);
    QVERIFY2(reopenedReplacement,reopenedReplacement?"":reopenedReplacement.error()->message().c_str());
    QCOMPARE(reopenedReplacement.value()->capture.linked_revision,UINT64_C(3));
    const auto reconciledOwner=fanout.current_owner_snapshot();
    QVERIFY(reconciledOwner);
    QCOMPARE(reconciledOwner->identity.chain_revision,session.masteringChainState->chain().revision());
    QCOMPARE(reconciledOwner->identity.master_rate_revision,rate.rate_revision());
    QVERIFY(reconciledOwner->epoch>priorReconciliation->epoch);
    QVERIFY(a::native_qt_search_still_current_on_owner(controllers,fanout,session.selector,
        session.gold,reopenedReplacement.value()->capture));
    next=200U;
    Action reopenedAction{controllers,fanout,session.selector,session.gold};
    QVERIFY(reopenedAction.begin(*reopenedReplacement.value(),allocate));
    QTRY_VERIFY_WITH_TIMEOUT((reopenedAction.poll(),!reopenedAction.busy()),180000);
    QVERIFY2(reopenedAction.phase()==Action::Phase::candidate_ready,reopenedAction.error().c_str());
    QVERIFY(session.previewController->private_m12_product_preview_ticket()==reopenedTicket);
    QVERIFY2(reopenedAction.adopt(),reopenedAction.error().c_str());
    const auto thirdTicket=session.previewController->private_m12_product_preview_ticket();
    QVERIFY(thirdTicket&&thirdTicket->replay&&thirdTicket!=reopenedTicket);
    QVERIFY(thirdTicket->replay->plan_id==thirdPlanId);
    const auto thirdNodes=thirdTicket->replay->reference_linked.instances();
    const auto thirdGain=std::find_if(thirdNodes.begin(),thirdNodes.end(),
        [&](const auto& n){return n.semantic_node_id()==stableGain;});
    QVERIFY(thirdGain!=thirdNodes.end());
    QVERIFY(thirdGain->instance_id()==oldGain->instance_id());
    QCOMPARE(thirdTicket->replay->reference_linked.revision(),UINT64_C(3));
    QVERIFY(session.project.undo_private_m12_materialization());
    QVERIFY(session.previewController->private_m12_product_preview_ticket()==reopenedTicket);
    QVERIFY(session.project.redo_private_m12_materialization());
    QVERIFY(session.previewController->private_m12_product_preview_ticket()==thirdTicket);
    // Amount zero is a separate, measured Fixed-only operation. It
    // retains the exact stored DSPs, parameters, ownership and IDs.
    session.project.request_private_m12_audition_refresh();
    QTRY_VERIFY_WITH_TIMEOUT(session.project.private_m12_audition_publication()==
        app::ProjectSessionViewModel::M12AuditionPublication::ready,180000);
    const auto zeroAmount=a::m08_frozen::AmountConfig{0.0,{1.0,1.0,1.0,1.0},2U};
    const auto zeroPlanId=uuidOf("e6000000-0000-4000-8000-000000000007");
    const auto suspension=a::begin_native_qt_product_session_on_owner(session.project,
        controllers,fanout,session.selector,session.gold,zeroAmount,requested,0.0,*block.value(),
        zeroPlanId,controllerId,linkedId,true);
    QVERIFY2(suspension,suspension?"":suspension.error()->message().c_str());
    Action suspendAction{controllers,fanout,session.selector,session.gold};
    QVERIFY(suspendAction.begin(*suspension.value(),allocate));
    QTRY_VERIFY_WITH_TIMEOUT((suspendAction.poll(),!suspendAction.busy()),180000);
    QVERIFY2(suspendAction.phase()==Action::Phase::zero_amount_prior_retained,suspendAction.error().c_str());
    QVERIFY(session.previewController->private_m12_product_preview_ticket()==thirdTicket);
    QVERIFY2(suspendAction.adopt(),suspendAction.error().c_str());
    QVERIFY(suspendAction.phase()==Action::Phase::match_suspended);
    QVERIFY(session.project.private_m12_match_state()==app::ProjectSessionViewModel::M12CurrentMatchState::suspended);
    QVERIFY(session.project.can_resume_private_m12_suspension());
    QVERIFY(!session.project.capture_private_m13_fresh_postmaterialization_probe(0.0));
    const auto suspendedTicket=session.previewController->private_m12_product_preview_ticket();
    QVERIFY(suspendedTicket&&suspendedTicket->replay&&suspendedTicket!=thirdTicket);
    QVERIFY(suspendedTicket->replay->plan_id==thirdTicket->replay->plan_id);
    QVERIFY(suspendedTicket->replay->linked_chain_id==linkedId);
    QVERIFY(suspendedTicket->replay->reference_bindings==thirdTicket->replay->reference_bindings);
    const auto oldNodes=thirdTicket->replay->reference_linked.instances();
    const auto suspendedNodes=suspendedTicket->replay->reference_linked.instances();
    QCOMPARE(suspendedNodes.size(),oldNodes.size());
    for(std::size_t i=0;i<oldNodes.size();++i) {
        QVERIFY(suspendedNodes[i].controller_suspended());
        QVERIFY(!suspendedNodes[i].active());
        QVERIFY(suspendedNodes[i].instance_id()==oldNodes[i].instance_id());
        QVERIFY(suspendedNodes[i].semantic_node_id()==oldNodes[i].semantic_node_id());
        QCOMPARE(suspendedNodes[i].user_bypass(),oldNodes[i].user_bypass());
        QCOMPARE(suspendedNodes[i].enabled(),oldNodes[i].enabled());
    }
    QVERIFY(session.masteringChainState->execution_bindings()==protectedBindings);
    QVERIFY(session.project.resume_private_m12_suspension());
    QVERIFY(session.previewController->private_m12_product_preview_ticket()==thirdTicket);
    QVERIFY(session.project.private_m12_match_state()==app::ProjectSessionViewModel::M12CurrentMatchState::active);
    QVERIFY(!session.project.can_resume_private_m12_suspension());
    QVERIFY(session.project.redo_private_m12_materialization());
    QVERIFY(session.previewController->private_m12_product_preview_ticket()==suspendedTicket);
    session.project.request_private_m12_audition_refresh();
    QTRY_VERIFY_WITH_TIMEOUT(session.project.private_m12_audition_publication()==
        app::ProjectSessionViewModel::M12AuditionPublication::ready,180000);
    const auto repeatedZeroPlan=uuidOf("e6000000-0000-4000-8000-00000000000b");
    const auto repeatedZero=a::begin_native_qt_product_session_on_owner(session.project,
        controllers,fanout,session.selector,session.gold,zeroAmount,requested,0.0,*block.value(),
        repeatedZeroPlan,controllerId,linkedId,true);
    QVERIFY2(repeatedZero,repeatedZero?"":repeatedZero.error()->message().c_str());
    Action repeatZeroAction{controllers,fanout,session.selector,session.gold};
    QVERIFY(repeatZeroAction.begin(*repeatedZero.value(),allocate));
    QTRY_VERIFY_WITH_TIMEOUT((repeatZeroAction.poll(),!repeatZeroAction.busy()),180000);
    QVERIFY(repeatZeroAction.phase()==Action::Phase::match_suspended);
    QVERIFY(!repeatZeroAction.can_adopt());
    QVERIFY(session.previewController->private_m12_product_preview_ticket()==suspendedTicket);
    QVERIFY(session.project.can_resume_private_m12_suspension());
    const auto suspendedPath=dir.filePath(QStringLiteral("l3-native-suspended.rgsml"));
    session.project.saveProjectAs(QUrl::fromLocalFile(suspendedPath));
    QVERIFY2(QFileInfo::exists(suspendedPath),session.project.error_message().toUtf8().constData());
    const auto savedSuspension=load_project(suspendedPath);
    QVERIFY(savedSuspension);
    const auto storedSuspension=std::find_if(savedSuspension.value()->document().chains.begin(),
        savedSuspension.value()->document().chains.end(),[&](const auto& c){return c.chainId==linkedId;});
    QVERIFY(storedSuspension!=savedSuspension.value()->document().chains.end());
    QCOMPARE(storedSuspension->modules.size(),suspendedNodes.size());
    QVERIFY(std::all_of(storedSuspension->modules.begin(),storedSuspension->modules.end(),
        [](const auto& node){return node.controllerSuspended;}));
    // Render the actual native suspended replay, not a mocked state bit.
    m12::M12NativeStageExecutionWitness witness;
    const auto suspendedPcm=m12::render_restored_m12_full_native_pcm_once(
        *suspendedTicket->replay,*suspendedTicket->exact_prepared_owner,*block.value(),&witness);
    QVERIFY2(suspendedPcm,suspendedPcm?"":suspendedPcm.error()->message().c_str());
    QVERIFY(m12::m12_native_stage_witness_matches_replay_plan(*suspendedTicket->replay,witness));
    auto incompleteManual=witness;
    QVERIFY(!incompleteManual.protected_manual.empty());
    incompleteManual.protected_manual.pop_back();
    QVERIFY(!m12::m12_native_stage_witness_matches_replay_plan(
        *suspendedTicket->replay,incompleteManual));
    auto incompleteLinked=witness;
    QVERIFY(!incompleteLinked.reference_linked.empty());
    incompleteLinked.reference_linked.pop_back();
    QVERIFY(!m12::m12_native_stage_witness_matches_replay_plan(
        *suspendedTicket->replay,incompleteLinked));
    auto forgedTerminal=witness;
    QVERIFY(!suspendedTicket->replay->terminal_p2);
    forgedTerminal.user_terminal_p2.push_back(witness.protected_manual.front());
    QVERIFY(!m12::m12_native_stage_witness_matches_replay_plan(
        *suspendedTicket->replay,forgedTerminal));
    auto substitutedOwner=witness;
    substitutedOwner.reference_linked.front().instance_id=witness.protected_manual.front().instance_id;
    QVERIFY(!m12::m12_native_stage_witness_matches_replay_plan(
        *suspendedTicket->replay,substitutedOwner));
    auto missingController=*suspendedTicket->replay;
    missingController.controller_id=core::Uuid{};
    auto invalidControllerWitness=witness;
    const auto invalidControllerPcm=m12::render_restored_m12_full_native_pcm_once(
        missingController,*suspendedTicket->exact_prepared_owner,*block.value(),
        &invalidControllerWitness);
    QVERIFY(!invalidControllerPcm);
    QVERIFY(invalidControllerWitness.protected_manual.empty()&&
        invalidControllerWitness.reference_linked.empty()&&
        invalidControllerWitness.user_terminal_p2.empty());
    auto cancelledWitness=witness;
    const std::atomic<bool> cancelledReplay{true};
    const auto cancelledPcm=m12::render_restored_m12_full_native_pcm_once(
        *suspendedTicket->replay,*suspendedTicket->exact_prepared_owner,*block.value(),
        &cancelledWitness,&cancelledReplay);
    QVERIFY(!cancelledPcm);
    QVERIFY(cancelledWitness.protected_manual.empty()&&cancelledWitness.reference_linked.empty()&&
        cancelledWitness.user_terminal_p2.empty());
    QVERIFY(std::all_of(witness.reference_linked.begin(),witness.reference_linked.end(),
        [](const auto& signature){return signature.disposition==render::ModuleExecutionDisposition::BYPASS_IDENTITY;}));
    const auto fixedRequest=render::RenderRequest::create(
        suspendedTicket->exact_prepared_owner->view(),
        suspendedTicket->exact_prepared_owner->view().absolute_range(),
        session.masteringChainState->chain(),protectedBindings,*block.value());
    QVERIFY(fixedRequest);
    const auto fixedPcm=render::render_preview(*fixedRequest.value(),*suspendedTicket->replay->registry_owner);
    QVERIFY(fixedPcm);
    const auto suspendedSamples=suspendedPcm.value()->view().channel(0);
    const auto fixedSamples=fixedPcm.value()->view().channel(0);
    QVERIFY(suspendedSamples&&fixedSamples);
    QCOMPARE(suspendedSamples.value()->size(),fixedSamples.value()->size());
    QVERIFY(std::equal(suspendedSamples.value()->begin(),suspendedSamples.value()->end(),fixedSamples.value()->begin()));
    // The same tone at a different amplitude has no tonal correction
    // requirement. A positive Tonal-only search should therefore offer
    // removal of the previous Loudness match, never silently remove it.
    const std::array<bool,4> tonalOnly{true,false,false,false};
    const auto tonalAmount=a::m08_frozen::AmountConfig{1.0,{1.0,0.0,0.0,0.0},3U};
    const auto fourthPlanId=uuidOf("e6000000-0000-4000-8000-000000000006");
    const auto noCorrection=a::begin_native_qt_product_session_on_owner(session.project,
        controllers,fanout,session.selector,session.gold,tonalAmount,tonalOnly,0.0,*block.value(),
        fourthPlanId,controllerId,linkedId,true);
    QVERIFY2(noCorrection,noCorrection?"":noCorrection.error()->message().c_str());
    Action clearAction{controllers,fanout,session.selector,session.gold};
    unsigned clearIds=1U;
    const auto clearAllocator=[&](){
        core::Uuid::Bytes bytes{};bytes[0]=0xd4;bytes[15]=static_cast<std::uint8_t>(clearIds++);
        return core::Uuid{bytes};
    };
    QVERIFY(clearAction.begin(*noCorrection.value(),clearAllocator));
    QTRY_VERIFY_WITH_TIMEOUT((clearAction.poll(),!clearAction.busy()),180000);
    if(const auto* outcome=clearAction.result()) {
        const auto& gate=outcome->result.search.fixed_gate;
        qInfo("No-correction fixture worker=%d search=%d gate=%d coverageT=%.9g",
            static_cast<int>(outcome->result.phase),static_cast<int>(outcome->result.search.status),
            static_cast<int>(gate.status),gate.targets.coverage[0].value_or(-1.0));
        for(std::size_t i=0;i<6U&&i<gate.targets.features.size();++i)
            qInfo("Tonal feature %u fixed status=%d",static_cast<unsigned>(i+1U),
                static_cast<int>(gate.targets.features[i].status));
    }
    QVERIFY2(clearAction.phase()==Action::Phase::no_correction_prior_retained,clearAction.error().c_str());
    QVERIFY(clearAction.can_adopt());
    const auto fixedReview=clearAction.review_metrics();
    QVERIFY(fixedReview);
    QCOMPARE(fixedReview->attempted,0U);
    QVERIFY(fixedReview->exact_m16_linear_peak>0.0&&fixedReview->exact_m16_linear_peak<=1.0);
    QVERIFY(session.previewController->private_m12_product_preview_ticket()==suspendedTicket);
    clearAction.cancel();
    QVERIFY(clearAction.phase()==Action::Phase::kept_current);
    QVERIFY(session.previewController->private_m12_product_preview_ticket()==suspendedTicket);
    QVERIFY(clearAction.begin(*noCorrection.value(),clearAllocator));
    QTRY_VERIFY_WITH_TIMEOUT((clearAction.poll(),!clearAction.busy()),180000);
    QVERIFY(clearAction.phase()==Action::Phase::no_correction_prior_retained);
    QVERIFY2(clearAction.adopt(),clearAction.error().c_str());
    QVERIFY(clearAction.phase()==Action::Phase::no_correction_cleared);
    QVERIFY(!session.previewController->has_private_m12_product_preview_ticket());
    QVERIFY(session.project.undo_private_m12_materialization());
    QVERIFY(session.previewController->private_m12_product_preview_ticket()==suspendedTicket);
    QVERIFY(session.project.redo_private_m12_materialization());
    QVERIFY(!session.previewController->has_private_m12_product_preview_ticket());
    const auto cleared=dir.filePath(QStringLiteral("l3-native-cleared.rgsml"));
    session.project.saveProjectAs(QUrl::fromLocalFile(cleared));
    QVERIFY2(QFileInfo::exists(cleared),session.project.error_message().toUtf8().constData());
    const auto clearedProject=load_project(cleared);
    QVERIFY(clearedProject);
    QVERIFY(std::none_of(clearedProject.value()->document().chains.begin(),
        clearedProject.value()->document().chains.end(),[](const auto& chain){
            return chain.segment=="REF_LINKED";
        }));
    session.project.openProject(QUrl::fromLocalFile(cleared));
    QVERIFY2(!session.project.degraded(),session.project.error_message().toUtf8().constData());
    QVERIFY(!session.previewController->has_private_m12_product_preview_ticket());
    const auto renewedPlan=uuidOf("e6000000-0000-4000-8000-000000000008");
    const auto renewed=a::begin_native_qt_product_session_on_owner(session.project,
        controllers,fanout,session.selector,session.gold,amount,requested,0.0,*block.value(),
        renewedPlan,uuidOf("e6000000-0000-4000-8000-000000000009"),
        uuidOf("e6000000-0000-4000-8000-00000000000a"),true);
    QVERIFY2(renewed,renewed?"":renewed.error()->message().c_str());
    QVERIFY(renewed.value()->controller_id==controllerId);
    QVERIFY(renewed.value()->linked_chain_id==linkedId);
    QCOMPARE(renewed.value()->capture.linked_revision,UINT64_C(4));
    session.project.openProject(QUrl::fromLocalFile(suspendedPath));
    QVERIFY2(!session.project.degraded(),session.project.error_message().toUtf8().constData());
    const auto restoredSuspension=session.previewController->private_m12_product_preview_ticket();
    QVERIFY(restoredSuspension&&restoredSuspension->replay);
    QVERIFY(restoredSuspension->replay->reference_bindings==suspendedTicket->replay->reference_bindings);
    const auto restoredNodes=restoredSuspension->replay->reference_linked.instances();
    QCOMPARE(restoredNodes.size(),suspendedNodes.size());
    QVERIFY(std::equal(restoredNodes.begin(),restoredNodes.end(),suspendedNodes.begin()));
    QVERIFY(!session.project.can_resume_private_m12_suspension());
    QVERIFY(!session.project.resume_private_m12_suspension());
    QVERIFY(!session.project.undo_private_m12_materialization());
    const auto changedReference=writeTone(QStringLiteral("l3-native-reference-replaced.wav"),6);
    QVERIFY(!changedReference.isEmpty());
    session.gold.selectGold(QUrl::fromLocalFile(changedReference));
    QVERIFY(session.gold.has_gold());
    QVERIFY(!session.previewController->has_private_m12_product_preview_ticket());
    QVERIFY(session.project.private_m12_match_state()==app::ProjectSessionViewModel::M12CurrentMatchState::stale);
    const auto staleBaseline=session.project.capture_private_m12_search_baseline(true);
    QVERIFY2(staleBaseline,staleBaseline?"":staleBaseline.error()->message().c_str());
    const auto staleTicket=session.previewController->private_m12_product_preview_ticket();
    QVERIFY(staleTicket&&staleTicket->replay);
    QVERIFY(staleTicket->replay->controller_id==controllerId);
    QVERIFY(staleTicket->replay->linked_chain_id==linkedId);
    QVERIFY(staleTicket->replay->plan_id==restoredSuspension->replay->plan_id);
    QVERIFY(staleTicket->replay->reference_id!=restoredSuspension->replay->reference_id);
    QVERIFY(staleTicket->replay->reference_bindings==restoredSuspension->replay->reference_bindings);
    const auto staleNodes=staleTicket->replay->reference_linked.instances();
    QVERIFY(std::equal(staleNodes.begin(),staleNodes.end(),restoredNodes.begin(),restoredNodes.end()));
    QVERIFY(session.project.can_save_project());
    QVERIFY(session.project.private_m12_match_state()==app::ProjectSessionViewModel::M12CurrentMatchState::stale);
    QVERIFY(!session.project.can_resume_private_m12_suspension());
    QVERIFY(!session.project.can_undo_private_m12_materialization());
    QVERIFY(!session.project.capture_private_m13_fresh_postmaterialization_probe(0.0));
    const auto stalePath=dir.filePath(QStringLiteral("l3-native-stale.rgsml"));
    session.project.saveProjectAs(QUrl::fromLocalFile(stalePath));
    QVERIFY2(QFileInfo::exists(stalePath),session.project.error_message().toUtf8().constData());
    session.project.openProject(QUrl::fromLocalFile(stalePath));
    QVERIFY2(!session.project.degraded(),session.project.error_message().toUtf8().constData());
    QVERIFY(session.project.private_m12_match_state()==app::ProjectSessionViewModel::M12CurrentMatchState::stale);
    QVERIFY(!session.project.can_resume_private_m12_suspension());
    QVERIFY(session.project.can_save_project());
    const auto staleReopened=session.previewController->private_m12_product_preview_ticket();
    QVERIFY(staleReopened&&staleReopened->replay);
    QVERIFY(staleReopened->replay->reference_bindings==staleTicket->replay->reference_bindings);
    QVERIFY(staleReopened->replay->reference_id==staleTicket->replay->reference_id);
}

void ProjectSessionTest::
m18FreshStartupBindsBeforeFirstSourceSelection()
{
    // Real app/main.cpp installs M18 with NO selected SOURCE and rate
    // revision zero. The FIRST user-selected WAV must pass through the
    // checked callback under one physical Product lease and reconcile
    // only after that lease is released. This is distinct from all
    // preproduction tests that bind after an existing SOURCE selection.
    using app::internal::M18ProductCompleteBinding;
    using platform::windows::internal::M18ProductExportIdentity;
    using platform::windows::internal::M18ProductEpochTicketAuthority;
    using platform::windows::internal::M18OwnerMutationFanout;
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const auto first=wav(dir,QStringLiteral("m18-first-source.wav"),11);
    const auto second=wav(dir,QStringLiteral("m18-second-source.wav"),12);
    QVERIFY(!first.isEmpty()&&!second.isEmpty());
    Session session;
    QVERIFY(!session.source.has_source());
    app::MasterOutputRateState rate;
    QCOMPARE(rate.rate_revision(),UINT64_C(0));
    session.project.set_master_output_rate_state(&rate);
    install_m18_checked_source_dispatch(session,rate);
    auto registry=dsp::ModuleRegistry::create_dsp_package_v1();
    QVERIFY(registry);
    auto id=dsp::ModuleInstanceId::from_uuid(
        *core::Uuid::parse(
            "ac180000-0000-4000-8000-000000000018").value());
    QVERIFY(id);
    auto terminal=app::TerminalLimiterState::create_default(
        *registry.value(),*id.value());
    QVERIFY(terminal);
    app::TerminalCandidateGate candidates;
    app::TerminalPrivateRenderController renderer{
        candidates,*terminal.value(),
        []()->std::shared_ptr<const render::RenderResult>{return {};},
        []()->std::shared_ptr<const render::RenderResult>{return {};},
        []()->std::optional<core::RealizationId>{return {};},
        [&session]{return session.masteringChainState->chain();}};
    app::TerminalAudioSessionGate device{
        candidates,*session.observed,
        [](audio::AudioBufferView,std::shared_ptr<const void>,
           core::RealizationId)->core::Status {
            return core::Status::failure(core::Error{
                core::ErrorCode::InvalidState,
                "M18_FIRST_SOURCE_NO_VERIFIED_DEVICE"});
        }};
    app::TerminalPrivatePublicationCoordinator publisher{
        candidates,device,session.transport,
        [](auto,auto,auto)->core::Result<core::RealizationId> {
            return core::Result<core::RealizationId>::failure(
                core::Error{core::ErrorCode::InvalidState,
                            "M18_FIRST_SOURCE_NO_PUBLISHED_MASTER"});
        }};
    app::TerminalPrivateProductSession m17{
        renderer,publisher,candidates,session.transport,
        []()->std::shared_ptr<const render::RenderResult>{return {};},
        []()->std::shared_ptr<const render::RenderResult>{return {};},
        []()->std::optional<core::RealizationId>{return {};},
        []()->std::optional<core::FrameRange>{return {};},
        []{return false;}};
    const M18ProductExportIdentity initial{
        1U,1U,1U,session.masteringChainState->chain().revision(),
        48000U,rate.rate_revision()};
    auto owner=std::make_shared<M18ProductEpochTicketAuthority>(1U,initial);
    M18OwnerMutationFanout fanout{owner,1U,initial};
    app::internal::M18ProductUpstreamBinding::Controllers upstream{
        session.project,session.source,rate,
        *session.masteringChainState,session.selector,session.region,
        session.gold,*terminal.value()};
    M18ProductCompleteBinding::Controllers controllers{
        upstream,m17,candidates};
    QVERIFY(M18ProductCompleteBinding::bind(controllers,fanout));
    QVERIFY(M18ProductCompleteBinding::installed(controllers));
    QVERIFY(!M18ProductCompleteBinding::can_offer_verified_master(
        controllers,fanout));
    const auto initialSnapshot=fanout.current_owner_snapshot();
    QVERIFY(initialSnapshot);

    // Mimic the real M17 coordinator's synchronous Selector::changed
    // callback on the first committed SOURCE. It retires its old session
    // inside the already-held M18 physical SOURCE batch, rather than
    // being incorrectly rejected as a second unrelated Product write.
    bool retirementObserved=false;
    bool retirementAccepted=false;
    QObject::connect(&session.selector,
        &app::AuditionSourceSelector::changed,
        &session.source,[&] {
            if(retirementObserved)return;
            retirementObserved=true;
            retirementAccepted=static_cast<bool>(m17.cancel());
        });
    session.source.selectSource(QUrl::fromLocalFile(first));
    QVERIFY(retirementObserved);
    QVERIFY(retirementAccepted);
    QVERIFY(session.source.has_source());
    QCOMPARE(session.source.display_name(),
             QStringLiteral("m18-first-source.wav"));
    QCOMPARE(rate.master_rate_hz(),qint64{48000});
    QVERIFY(rate.rate_revision()>0);
    const auto afterSource=fanout.current_owner_snapshot();
    QVERIFY(afterSource);
    QVERIFY(afterSource->identity.source_generation>
            initialSnapshot->identity.source_generation);
    QVERIFY(afterSource->epoch>initialSnapshot->epoch);
    QVERIFY(M18ProductCompleteBinding::reconcile_after_product_mutation(
        controllers,fanout));
    const auto reconciled=fanout.current_owner_snapshot();
    QVERIFY(reconciled);
    QCOMPARE(reconciled->identity.master_rate_revision,rate.rate_revision());
    QCOMPARE(reconciled->identity.chain_revision,
             session.masteringChainState->chain().revision());
    QVERIFY(!M18ProductCompleteBinding::can_offer_verified_master(
        controllers,fanout));
    QVERIFY(!M18ProductCompleteBinding::authorize_verified_master_for_user(
        controllers,fanout,true));

    // M19/20/21 first SOURCE analysis borrows the REAL prepared owner;
    // it must not fabricate an absent processed or GOLD resource.
    using M21Owners=app::internal::M21ProductOwnerAnalysis;
    const auto firstAnalysisOwner=M21Owners::capture(
        controllers,fanout,session.selector);
    QVERIFY2(firstAnalysisOwner,
        firstAnalysisOwner?"":firstAnalysisOwner.error()->message().c_str());
    QVERIFY(firstAnalysisOwner.value()->prepared);
    QVERIFY(!firstAnalysisOwner.value()->processed);
    QVERIFY(M21Owners::still_current(
        controllers,fanout,session.selector,*firstAnalysisOwner.value()));
    const auto firstAnalysis=M21Owners::measure_current(
        controllers,fanout,session.selector,*firstAnalysisOwner.value(),
        app::m21_private::Column::prepared);
    QVERIFY2(firstAnalysis,
        firstAnalysis?"":firstAnalysis.error()->message().c_str());
    QVERIFY(!M21Owners::measure_current(
        controllers,fanout,session.selector,*firstAnalysisOwner.value(),
        app::m21_private::Column::processed));

    // Set real nondefault MANUAL state first. The next SOURCE must
    // atomically restore Gain defaults under its ONE physical SOURCE
    // lease, not silently skip the nested setter through M18 admission.
    const auto modifiedGain=dsp::GainParameters::create(3.0);
    QVERIFY(modifiedGain);
    QVERIFY(session.masteringChainState->set_gain_parameters(
        *modifiedGain.value()));
    QVERIFY(session.masteringChainState->set_user_bypass(
        session.masteringChainState->gain_instance_id(),true));
    QCOMPARE(session.masteringChainState->gain_parameters().gain_db(),3.0);
    const auto gainBypassed=session.masteringChainState->is_bypassed(
        session.masteringChainState->gain_instance_id());
    QVERIFY(gainBypassed);
    QVERIFY(*gainBypassed.value());

    // Same-rate replacement still changes SOURCE provenance. No stale
    // epoch may be reused just because both source WAVs are 48 kHz.
    session.source.selectSource(QUrl::fromLocalFile(second));
    QVERIFY(session.source.has_source());
    QCOMPARE(session.source.display_name(),
             QStringLiteral("m18-second-source.wav"));
    QCOMPARE(session.masteringChainState->gain_parameters().gain_db(),0.0);
    const auto resetBypassed=session.masteringChainState->is_bypassed(
        session.masteringChainState->gain_instance_id());
    QVERIFY(resetBypassed);
    QVERIFY(!*resetBypassed.value());
    const auto replacement=fanout.current_owner_snapshot();
    QVERIFY(replacement);
    QVERIFY(replacement->epoch>reconciled->epoch);
    QVERIFY(replacement->identity.source_generation>
            reconciled->identity.source_generation);
    // Same-rate SOURCE replacement retires both the old resource
    // identity and all of its M19/20/M21 derived metric snapshots.
    QVERIFY(!M21Owners::still_current(
        controllers,fanout,session.selector,*firstAnalysisOwner.value()));
    QVERIFY(!M21Owners::measure_current(
        controllers,fanout,session.selector,*firstAnalysisOwner.value(),
        app::m21_private::Column::prepared));
    QVERIFY(M18ProductCompleteBinding::reconcile_after_product_mutation(
        controllers,fanout));
    QVERIFY(!M18ProductCompleteBinding::can_offer_verified_master(
        controllers,fanout));

    // A normal Project SaveAs/Open exercises the OTHER physical batch
    // admission. The synchronous M17 retirement callback is still allowed
    // as the selected SOURCE is republished from the saved Project.
    const auto projectPath=dir.filePath(
        QStringLiteral("m18-startup-project.rgsml"));
    session.project.saveProjectAs(QUrl::fromLocalFile(projectPath));
    QVERIFY2(QFileInfo::exists(projectPath),
             session.project.error_message().toUtf8().constData());
    const auto beforeOpen=fanout.current_owner_snapshot();
    QVERIFY(beforeOpen);
    retirementObserved=false;
    retirementAccepted=false;
    session.project.openProject(QUrl::fromLocalFile(projectPath));
    QVERIFY2(session.source.has_source(),
             session.project.error_message().toUtf8().constData());
    QVERIFY(retirementObserved);
    QVERIFY(retirementAccepted);
    QVERIFY(!session.project.degraded());
    const auto afterOpen=fanout.current_owner_snapshot();
    QVERIFY(afterOpen);
    QVERIFY(afterOpen->identity.project_generation>
            beforeOpen->identity.project_generation);
    QVERIFY(M18ProductCompleteBinding::reconcile_after_product_mutation(
        controllers,fanout));
    QVERIFY(!M18ProductCompleteBinding::can_offer_verified_master(
        controllers,fanout));

    // Real GOLD has an independent file owner, even if it happens to
    // have the same sample rate as SOURCE. Do not substitute PREPARED
    // PCM, create a Processed identity or assume timeline alignment.
    QVERIFY(!M21Owners::capture_gold(
        controllers,fanout,session.selector,session.gold));
    session.gold.selectGold(QUrl::fromLocalFile(first));
    QVERIFY2(session.gold.has_gold(),
             session.gold.error_message().toUtf8().constData());
    const auto selectedGold=M21Owners::capture_gold(
        controllers,fanout,session.selector,session.gold);
    QVERIFY2(selectedGold,
             selectedGold?"":selectedGold.error()->message().c_str());
    QCOMPARE(selectedGold.value()->sample_rate_hz,48000U);
    QCOMPARE(selectedGold.value()->full_frames,std::int64_t{256});
    QCOMPARE(selectedGold.value()->channels,std::size_t{1});
    QVERIFY(M21Owners::gold_still_current(
        controllers,fanout,session.selector,session.gold,
        *selectedGold.value()));
    // Real GOLD worker uses the exact selected independent WAV file,
    // never the currently selected SOURCE (which is `second`).
    // Decoder, M19/20 and M21 typed import must run on its real PCM.
    const auto goldMeasured=M21Owners::measure_gold_worker(
        *selectedGold.value());
    QVERIFY2(goldMeasured,
             goldMeasured?"":goldMeasured.error()->message().c_str());
    QCOMPARE(goldMeasured.value()->column,app::m21_private::Column::gold);
    QCOMPARE(goldMeasured.value()->scope_frames,std::uint64_t{256});
    QCOMPARE(goldMeasured.value()->sample_rate_hz,48000U);
    QCOMPARE(goldMeasured.value()->generation_token,
             selectedGold.value()->owner.epoch);
    QVERIFY(!goldMeasured.value()->resource_identity.empty());
    QCOMPARE(goldMeasured.value()->metrics[3].quality,
             app::m21_private::Quality::low_confidence);
    QVERIFY(goldMeasured.value()->metrics[3].unrounded.has_value());
    // Authentic M16 True Peak is exposed for development; no Gate G.
    QVERIFY(goldMeasured.value()->metrics[2].unrounded.has_value());
    app::internal::M21ProductPublicationInbox goldInbox;
    QVERIFY(goldInbox.accept_gold(
        controllers,fanout,session.selector,session.gold,
        *selectedGold.value(),*goldMeasured.value()));
    const auto goldView=goldInbox.view_current(
        controllers,fanout,session.selector,session.gold);
    QVERIFY(goldView.columns[1].has_value());
    QCOMPARE(goldView.columns[1]->lifecycle,
             app::m21_private::Lifecycle::current);
    QVERIFY(!goldView.columns[0]);
    QVERIFY(!goldView.columns[2]);

    // Real three-stage Product handoff: Qt owner captures an independent
    // selected REFERENCE, the worker decodes and measures its actual WAV,
    // and the Qt owner alone decides whether M21 may publish the result.
    using Handoff=app::internal::M21ProductAnalysisHandoff;
    const auto goldJob=Handoff::capture_on_owner(
        controllers,fanout,session.selector,session.gold,
        app::m21_private::Column::gold);
    QVERIFY(goldJob);
    QVERIFY(goldJob.value()->structurally_valid());
    auto mismatchedEpochJob=*goldJob.value();
    ++mismatchedEpochJob.captured_epoch;
    QVERIFY(!mismatchedEpochJob.structurally_valid());
    QVERIFY(!Handoff::measure_on_worker(mismatchedEpochJob));
    auto wrongColumnJob=*goldJob.value();
    wrongColumnJob.column=app::m21_private::Column::prepared;
    QVERIFY(!wrongColumnJob.structurally_valid());
    QVERIFY(!Handoff::measure_on_worker(wrongColumnJob));
    std::optional<core::Result<app::m21_private::Snapshot>> goldFromThread;
    std::thread realReferenceWorker([&] {
        goldFromThread.emplace(Handoff::measure_on_worker(*goldJob.value()));
    });
    realReferenceWorker.join();
    QVERIFY(goldFromThread.has_value());
    QVERIFY(*goldFromThread);
    QCOMPARE(goldFromThread->value()->resource_identity,
             goldMeasured.value()->resource_identity);
    QCOMPARE(goldFromThread->value()->scope_frames,
             goldMeasured.value()->scope_frames);
    app::internal::M21ProductPublicationInbox handoffGoldInbox;
    QVERIFY(Handoff::publish_on_owner(
        controllers,fanout,session.selector,session.gold,
        handoffGoldInbox,*goldJob.value(),*goldFromThread->value()));
    QVERIFY(!Handoff::publish_on_owner(
        controllers,fanout,session.selector,session.gold,
        handoffGoldInbox,*goldJob.value(),*goldFromThread->value()));
    bool workerCannotCapture=false;
    std::thread illegalCapture([&] {
        workerCannotCapture=!Handoff::capture_on_owner(
            controllers,fanout,session.selector,session.gold,
            app::m21_private::Column::gold);
    });
    illegalCapture.join();
    QVERIFY(workerCannotCapture);

    // Native search captures the actual Product before any candidate,
    // and never mutates the existing manual or reference owners.
    namespace native_search=app::l3_automatch;
    const auto nativeBlock=core::FrameCount::create(4096);
    QVERIFY(nativeBlock);
    const auto nativeCapture=native_search::capture_native_qt_search_on_owner(
        controllers,fanout,session.selector,session.gold,"qt-fixed-fixture",1U,
        *nativeBlock.value(),true);
    QVERIFY2(nativeCapture,nativeCapture?"":nativeCapture.error()->message().c_str());
    QVERIFY(nativeCapture.value()->current.job.fixed_only());
    QVERIFY(native_search::native_qt_search_still_current_on_owner(
        controllers,fanout,session.selector,session.gold,*nativeCapture.value()));
    QVERIFY(!native_search::capture_native_qt_search_on_owner(
        controllers,fanout,session.selector,session.gold,"qt-unattested",1U,
        *nativeBlock.value(),false));
    bool nativeWorkerCannotCapture=false;
    std::thread illegalNativeCapture([&]{
        nativeWorkerCannotCapture=!native_search::capture_native_qt_search_on_owner(
            controllers,fanout,session.selector,session.gold,"qt-illegal-worker",1U,
            *nativeBlock.value(),true);
    });
    illegalNativeCapture.join();
    QVERIFY(nativeWorkerCannotCapture);
    native_search::NativeQtSearchPolicy nativePolicy;
    std::atomic<bool> nativeCancelled{true};
    const auto cancelledNative=native_search::run_native_qt_search_worker(
        *nativeCapture.value(),nativePolicy,{}, {},&nativeCancelled);
    QVERIFY(cancelledNative.result.phase==native_search::NativeAutoMatchWorkerPhase::cancelled);
    QVERIFY(!cancelledNative.originals);
    QVERIFY(!cancelledNative.authorizes_product_publication());
    nativeCancelled.store(false,std::memory_order_release);
    const auto missingPolicy=native_search::run_native_qt_search_worker(
        *nativeCapture.value(),nativePolicy,{}, {},&nativeCancelled);
    QVERIFY(missingPolicy.result.phase==native_search::NativeAutoMatchWorkerPhase::invalid_owner);
    QVERIFY(!missingPolicy.originals);
    QVERIFY(native_search::native_qt_search_still_current_on_owner(
        controllers,fanout,session.selector,session.gold,*nativeCapture.value()));
    static_assert(std::is_pointer_v<decltype(&native_search::apply_native_qt_search_on_owner)>);
    static_assert(std::is_pointer_v<decltype(&native_search::capture_native_qt_fresh_verification_on_owner)>);

    // A truly independent REFERENCE is visible to the private UI readiness
    // bridge only after its own canonical GoldSelection file owner accepted
    // the measured WAV. The same object never invents PREPARED/PROCESSED.
    using GoldQtReadiness=app::internal::M21ProductQtReadinessBridge;
    GoldQtReadiness::Routing goldRouting;
    QVERIFY(goldRouting.select(GoldQtReadiness::AnalysisPanel::tonal_m20,
        app::m21_private::Column::gold));
    QVERIFY(goldRouting.select(GoldQtReadiness::AnalysisPanel::delta_m21,
        app::m21_private::Column::gold));
    const auto independentGoldPanels=GoldQtReadiness::capture(
        controllers,fanout,session.selector,session.gold,goldInbox,goldRouting);
    QVERIFY(independentGoldPanels.current_product_owner);
    QVERIFY(!independentGoldPanels.product_ui_authorized);
    app::M21ProductStatusViewModel goldNativeStatus{
        controllers,fanout,session.selector,session.gold,goldInbox};
    QVERIFY(!goldNativeStatus.production_authorized());
    QVERIFY(goldNativeStatus.phase6_release_readouts().isEmpty());
    QVERIFY(goldNativeStatus.property("phase6ReleaseReadouts").toMap().isEmpty());
    QVERIFY(goldNativeStatus.selectPanelSource(
        1,QStringLiteral("REFERENCE")));
    QCOMPARE(goldNativeStatus.m20().value("sourceRole").toString(),
             QStringLiteral("REFERENCE"));
    // Development display is explicitly permitted by PO; only the
    // official Phase-6 release channel remains closed. This is genuine
    // current REFERENCE PCM captured/decoded through the real inbox.
    const auto goldObserved=goldNativeStatus.analysis_readouts();
    QCOMPARE(goldObserved.value("m21Rows").toList().size(),qsizetype{9});
    QCOMPARE(goldNativeStatus.property("analysisReadouts").toMap()
                 .value("m21Rows").toList().size(),qsizetype{9});
    QVERIFY(goldObserved.value("m21Rows").toList().at(2).toMap()
                .value("reference").isValid());
    QCOMPARE(goldNativeStatus.m20().value(
        "privateEvidenceStatus").toString(),QStringLiteral("CURRENT"));
    QVERIFY(!goldNativeStatus.m20().value("ready").toBool());
    QVERIFY(goldNativeStatus.m20().value("spectrum").toList().isEmpty());
    QVERIFY(!goldNativeStatus.selectPanelSource(
        1,QStringLiteral("GOLD"))); // internal token never public UI
    QVERIFY(!goldNativeStatus.selectPanelSource(
        7,QStringLiteral("REFERENCE")));
    QCOMPARE(independentGoldPanels.panels[0].value(
        "privateEvidenceStatus").toString(),QStringLiteral("MISSING"));
    QCOMPARE(independentGoldPanels.panels[1].value(
        "privateEvidenceStatus").toString(),QStringLiteral("CURRENT"));
    QCOMPARE(independentGoldPanels.panels[2].value(
        "privateEvidenceStatus").toString(),QStringLiteral("CURRENT"));
    QVERIFY(!independentGoldPanels.panels[1].value("ready").toBool());
    // True selected REFERENCE M20 carries only quality classifications:
    // no invented loudness, zero-valued TP or spectral bins.
    const auto referenceQuality=independentGoldPanels.panels[1]
        .value("privateQualityOnly").toMap();
    QVERIFY(referenceQuality.contains("width"));
    QVERIFY(referenceQuality.contains("P50"));
    QVERIFY(!referenceQuality.contains("lufs"));
    QCOMPARE(referenceQuality.size(),4);
    QVERIFY(independentGoldPanels.panels[0]
        .value("privateQualityOnly").toMap().isEmpty());
    QVERIFY(independentGoldPanels.panels[1].value("stereo").toMap().isEmpty());
    QVERIFY(GoldQtReadiness::still_current(independentGoldPanels,
        controllers,fanout,session.selector,session.gold,
        goldInbox,goldRouting));

    const auto referenceSpectrum=app::internal::M21ProductSpectrumEvidence::
        capture(controllers,fanout,session.selector,session.gold,
                goldInbox,goldRouting);
    QVERIFY(referenceSpectrum.current_owner);
    QCOMPARE(referenceSpectrum.selected,app::m21_private::Column::gold);
    QCOMPARE(referenceSpectrum.actual_spectrum,
             !goldMeasured.value()->average_spectrum.empty());
    QCOMPARE(referenceSpectrum.bins.size(),
             goldMeasured.value()->average_spectrum.size());
    QVERIFY(!referenceSpectrum.product_ui_authorized);
    // Switching the selected Reference must never silently render a
    // guessed spectrum from the unrelated SOURCE or PROCESSED PCM.


    QVERIFY(M21Owners::gold_still_current(
        controllers,fanout,session.selector,session.gold,
        *selectedGold.value()));
    // A forged capture claiming more frames than the actual WAV is
    // rejected on reopened WavReader metadata, without accepting a
    // fabricated producer scope or allocating the claimed PCM. The
    // separate long-REFERENCE test below proves the valid large path.
    auto oversize=*selectedGold.value();
    oversize.full_frames=16'777'217LL;
    QVERIFY(!M21Owners::measure_gold_worker(oversize));
    // The read-only worker must reject a physically replaced WAV whose
    // new metadata does not match the authenticated capture. The UI
    // still owns the old selection, but cannot publish a new false GOLD.
    QVERIFY(QFile::remove(first));
    const auto replacedGold=wav(dir,QStringLiteral("m18-first-source.wav"),
                                13,44100U,300U);
    QVERIFY(!replacedGold.isEmpty());
    QVERIFY(!M21Owners::measure_gold_worker(*selectedGold.value()));
    session.gold.clearGold();
    QVERIFY(!session.gold.has_gold());
    QVERIFY(!native_search::native_qt_search_still_current_on_owner(
        controllers,fanout,session.selector,session.gold,*nativeCapture.value()));
    QVERIFY(!native_search::capture_native_qt_search_on_owner(
        controllers,fanout,session.selector,session.gold,"qt-reference-cleared",1U,
        *nativeBlock.value(),true));
    const auto retiredGold=goldInbox.view_current(
        controllers,fanout,session.selector,session.gold);
    QCOMPARE(retiredGold.columns[1]->lifecycle,
             app::m21_private::Lifecycle::stale);

    // Clearing a selected REFERENCE invalidates the exact same private
    // Qt panels without affecting Product DSP state or fabricating zeros.
    QVERIFY(!GoldQtReadiness::still_current(independentGoldPanels,
        controllers,fanout,session.selector,session.gold,
        goldInbox,goldRouting));
    goldNativeStatus.refresh();
    QVERIFY(!goldNativeStatus.production_authorized());
    QVERIFY(goldNativeStatus.phase6_release_readouts().isEmpty());
    QVERIFY(goldNativeStatus.property("phase6ReleaseReadouts").toMap().isEmpty());
    QVERIFY(!goldNativeStatus.m20().value("ready").toBool());
    QCOMPARE(goldNativeStatus.m20().value(
        "privateEvidenceStatus").toString(),QStringLiteral("STALE"));
    QVERIFY(!goldNativeStatus.analysis_readouts().value("m21Rows")
                .toList().at(2).toMap().value("reference").isValid());
    QVERIFY(goldNativeStatus.m20().value(
        "privateQualityOnly").toMap().isEmpty());
    QVERIFY(!Handoff::publish_on_owner(
        controllers,fanout,session.selector,session.gold,
        handoffGoldInbox,*goldJob.value(),*goldFromThread->value()));
    QVERIFY(!app::internal::M21ProductSpectrumEvidence::still_current(
        referenceSpectrum,controllers,fanout,session.selector,session.gold,
        goldInbox,goldRouting));
    const auto retiredGoldPanel=GoldQtReadiness::capture(
        controllers,fanout,session.selector,session.gold,goldInbox,goldRouting);
    QVERIFY(!retiredGoldPanel.panels[1].value("ready").toBool());
    QVERIFY(retiredGoldPanel.panels[1]
        .value("privateQualityOnly").toMap().isEmpty());
    QVERIFY(retiredGoldPanel.panels[1].value("stereo").toMap().isEmpty());
    if(retiredGoldPanel.current_product_owner)
        QCOMPARE(retiredGoldPanel.panels[1].value(
            "privateEvidenceStatus").toString(),QStringLiteral("STALE"));

    QVERIFY(!M21Owners::gold_still_current(
        controllers,fanout,session.selector,session.gold,
        *selectedGold.value()));

    // M21 B4 Product acceptance, not merely an analyzer unit test:
    // select an independent real disk-backed REFERENCE >128MiB of decoded
    // binary64 PCM, capture on its Qt owner, measure via the exact worker,
    // and admit the result into the existing owner-validated inbox.
    // Sparse RIFF/PCM16 data limits test disk traffic; WavReader decodes
    // every actual frame on the worker, without an application PCM alias.
    constexpr std::uint64_t kLongStereoFrames=
        128ULL*1024ULL*1024ULL/(sizeof(double)*2ULL)+257ULL;
    constexpr std::uint64_t kLongDataBytes=kLongStereoFrames*4ULL;
    constexpr std::uint64_t kBurstStart=192000ULL*2ULL;
    constexpr std::size_t kBurstFrames=192000U/2U;
    static_assert(kBurstStart+kBurstFrames<kLongStereoFrames);
    const auto longReferencePath=dir.filePath(
        QStringLiteral("m21-independent-long-REFERENCE-stereo-192k.wav"));
    wav_support::Bytes riffHeader;
    wav_support::append_fourcc(riffHeader,wav_support::fourcc("RIFF"));
    wav_support::append_u32(riffHeader,
        static_cast<std::uint32_t>(kLongDataBytes+36ULL));
    wav_support::append_fourcc(riffHeader,wav_support::fourcc("WAVE"));
    const auto longFmt=wav_support::make_fmt_payload(1U,2U,192000U,16U);
    wav_support::append_chunk(
        riffHeader,wav_support::fourcc("fmt "),longFmt);
    wav_support::append_fourcc(riffHeader,wav_support::fourcc("data"));
    wav_support::append_u32(riffHeader,
        static_cast<std::uint32_t>(kLongDataBytes));
    QCOMPARE(riffHeader.size(),std::size_t{44});
    {
        QFile disk{longReferencePath};
        QVERIFY(disk.open(QIODevice::WriteOnly|QIODevice::NewOnly));
        QCOMPARE(disk.write(
            reinterpret_cast<const char*>(riffHeader.data()),
            static_cast<qint64>(riffHeader.size())),
            static_cast<qint64>(riffHeader.size()));
        QVERIFY(disk.resize(static_cast<qint64>(44ULL+kLongDataBytes)));
        QVERIFY(disk.seek(static_cast<qint64>(
            44ULL+kBurstStart*4ULL)));
        QByteArray burst(static_cast<qsizetype>(kBurstFrames*4U),'\0');
        for(std::size_t i=0;i<kBurstFrames;++i){
            const auto j=static_cast<qsizetype>(4U*i);
            burst[j+0]=char(0x00);
            burst[j+1]=char(0x40); // L=+0.5, real PCM16
            burst[j+2]=char(0x00);
            burst[j+3]=std::bit_cast<char>(std::uint8_t{0xE0}); // R=-0.25: width P06 = 3
        }
        QCOMPARE(disk.write(burst),static_cast<qint64>(burst.size()));
        disk.close();
    }
    session.gold.selectGold(QUrl::fromLocalFile(longReferencePath));
    QVERIFY2(session.gold.has_gold(),
             session.gold.error_message().toUtf8().constData());
    const auto longGold=M21Owners::capture_gold(
        controllers,fanout,session.selector,session.gold);
    QVERIFY2(longGold,longGold?"":longGold.error()->message().c_str());
    QCOMPARE(longGold.value()->full_frames,
             static_cast<std::int64_t>(kLongStereoFrames));
    QCOMPARE(longGold.value()->sample_rate_hz,192000U);
    QCOMPARE(longGold.value()->channels,std::size_t{2});
    QVERIFY(longGold.value()->owner.epoch!=selectedGold.value()->owner.epoch);
    QVERIFY(M21Owners::gold_still_current(
        controllers,fanout,session.selector,session.gold,*longGold.value()));

    std::optional<core::Result<app::m21_private::Snapshot>> longMeasured;
    std::thread longWorker([&] {
        longMeasured.emplace(M21Owners::measure_gold_worker(
            *longGold.value()));
    });
    longWorker.join();
    QVERIFY(longMeasured.has_value());
    QVERIFY2(*longMeasured,
             *longMeasured?"":longMeasured->error()->message().c_str());
    QCOMPARE(longMeasured->value()->column,app::m21_private::Column::gold);
    QCOMPARE(longMeasured->value()->sample_rate_hz,192000U);
    QCOMPARE(longMeasured->value()->scope_frames,kLongStereoFrames);
    QVERIFY(longMeasured->value()->metrics[0].unrounded.has_value());
    QCOMPARE(longMeasured->value()->metrics[3].quality,
             app::m21_private::Quality::low_confidence);
    QVERIFY(longMeasured->value()->metrics[3].unrounded.has_value());
    // Streamed independent 192-kHz REFERENCE uses original M16 TP,
    // development observation, not qualified release evidence.
    QCOMPARE(longMeasured->value()->metrics[5].quality,
             app::m21_private::Quality::present);
    QVERIFY(longMeasured->value()->metrics[5].unrounded.has_value());
    QVERIFY(std::abs(
        *longMeasured->value()->metrics[5].unrounded-3.0)<1e-12);
    QVERIFY(longMeasured->value()->metrics[7].unrounded.has_value());
    QVERIFY(std::abs(
        *longMeasured->value()->metrics[7].unrounded+1.0)<1e-12);
    app::internal::M21ProductPublicationInbox longInbox;
    QVERIFY(longInbox.accept_gold(
        controllers,fanout,session.selector,session.gold,
        *longGold.value(),*longMeasured->value()));
    const auto longCurrent=longInbox.view_current(
        controllers,fanout,session.selector,session.gold);
    QVERIFY(longCurrent.columns[1].has_value());
    QCOMPARE(longCurrent.columns[1]->lifecycle,
             app::m21_private::Lifecycle::current);
    QVERIFY(!longCurrent.columns[0]);
    QVERIFY(!longCurrent.columns[2]);
    // Product may hold private numerical results, never publish them to QML
    // while official canonical Phase-6 authority is absent.
    app::M21ProductStatusViewModel longStatus{
        controllers,fanout,session.selector,session.gold,longInbox};
    QVERIFY(!longStatus.production_authorized());
    QVERIFY(longStatus.phase6_release_readouts().isEmpty());
    QVERIFY(longStatus.property("phase6ReleaseReadouts").toMap().isEmpty());
    // Long (>128 MiB decoded PCM) independent stereo REFERENCE is
    // numerically visible to the PO during development. It remains
    // strictly unavailable on the certified release property.
    const auto longObserved=longStatus.analysis_readouts();
    const auto longRows=longObserved.value("m21Rows").toList();
    QCOMPARE(longRows.size(),qsizetype{9});
    const auto observedWidth=longRows.at(5).toMap().value("reference");
    QVERIFY(observedWidth.isValid());
    QVERIFY(std::abs(observedWidth.toDouble()-3.0)<1e-12);
    const auto observedRho=longRows.at(7).toMap().value("reference");
    QVERIFY(observedRho.isValid());
    QVERIFY(std::abs(observedRho.toDouble()+1.0)<1e-12);
    // Genuine M16 True Peak is now available in DEVELOPMENT, including
    // independent 192-kHz streamed REFERENCE. Assert the exact original
    // analyser value, not absence or a fabricated numerical fallback.
    const auto referenceTruePeak=longRows.at(3).toMap().value("reference");
    QVERIFY(referenceTruePeak.isValid());
    QVERIFY(longMeasured->value()->metrics[3].unrounded.has_value());
    QVERIFY(std::abs(referenceTruePeak.toDouble()-
        *longMeasured->value()->metrics[3].unrounded)<1e-12);
    QVERIFY(longStatus.selectPanelSource(1,QStringLiteral("REFERENCE")));
    const auto actualM20=longStatus.analysis_readouts();
    QVERIFY(std::abs(actualM20.value("m20").toMap()
                     .value("width").toDouble()-3.0)<1e-12);
    QCOMPARE(longStatus.property("analysisReadouts").toMap()
                 .value("m21Rows").toList().size(),qsizetype{9});
    QVERIFY(longStatus.m21().value("metrics").toList().isEmpty());
    session.gold.clearGold();
    QVERIFY(!longStatus.analysis_readouts().value("m21Rows")
                .toList().at(5).toMap().value("reference").isValid());
    // After the independent REFERENCE disappears, no selected M20 stereo
    // number or old M21 delta may survive the real owner invalidation.
    const auto clearedObserved=longStatus.analysis_readouts();
    QVERIFY(!clearedObserved.value("m20").toMap()
                 .value("width").isValid());
    QVERIFY(clearedObserved.value("m20StaticPsd").toList().isEmpty());
    const auto clearedRows=clearedObserved.value("m21Rows").toList();
    QCOMPARE(clearedRows.size(),qsizetype{9});
    for(const auto& entry:clearedRows) {
        const auto row=entry.toMap();
        QVERIFY(!row.value("reference").isValid());
        QVERIFY(!row.value("deltaPrepared").isValid());
        QVERIFY(!row.value("deltaProcessed").isValid());
    }
    QVERIFY(longStatus.phase6_release_readouts().isEmpty());
    QVERIFY(!M21Owners::gold_still_current(
        controllers,fanout,session.selector,session.gold,*longGold.value()));
    const auto longRetired=longInbox.view_current(
        controllers,fanout,session.selector,session.gold);
    QVERIFY(longRetired.columns[1].has_value());
    QCOMPARE(longRetired.columns[1]->lifecycle,
             app::m21_private::Lifecycle::stale);
}

void ProjectSessionTest::
m18VerifiedEpochSurvivesOnlyAlreadyVerifiedManualReturn()
{
    // Epoch-policy regression based on Windows physical M18 B01.
    // This does not simulate a completed real render or Product export:
    // the complete binder must independently validate all real owners.
    using platform::windows::internal::M18ProductEpochTicketAuthority;
    using platform::windows::internal::M18ProductExportIdentity;
    using platform::windows::internal::M18OwnerMutationFanout;
    const M18ProductExportIdentity id{11U,12U,13U,14U,48000U,5U};
    auto owner=std::make_shared<M18ProductEpochTicketAuthority>(101U,id);
    M18OwnerMutationFanout fanout{owner,101U,id};
    const auto admit=fanout.status_admission();
    QVERIFY(!fanout.m17_verified_epoch_current());
    QVERIFY(admit("restore_manual"));
    QVERIFY(!fanout.m17_verified_epoch_current());
    QVERIFY(admit("renderer_changed"));
    QVERIFY(fanout.m17_verified_epoch_current());
    QVERIFY(admit("return_monitor_to_manual"));
    QVERIFY(fanout.m17_verified_epoch_current());
    QVERIFY(admit("restore_manual"));
    QVERIFY(fanout.m17_verified_epoch_current());
    // Physical Windows B01: Preview Prepared / Return to Source:
    // suspend, restore the exact manual, then explicitly re-arm.
    QVERIFY(admit("comparison_suspend"));
    QVERIFY(fanout.m17_verified_epoch_current());
    QVERIFY(admit("restore_manual"));
    QVERIFY(fanout.m17_verified_epoch_current());
    QVERIFY(admit("comparison_resume"));
    QVERIFY(fanout.m17_verified_epoch_current());
    // A/B audition of immutable, independently selected REFERENCE does
    // not change M17's previously verified source-bound PCM. NONE of
    // these operations may mint an M17 verification from an absent one.
    QVERIFY(admit("switch_target"));
    QVERIFY(fanout.m17_verified_epoch_current());
    QVERIFY(admit("set_gold"));
    QVERIFY(fanout.m17_verified_epoch_current());
    QVERIFY(admit("switch_target"));
    QVERIFY(fanout.m17_verified_epoch_current());
    QVERIFY(admit("clear_gold"));
    QVERIFY(fanout.m17_verified_epoch_current());
    // Parameter-only DSP edits ALWAYS revoke, even after transport.
    QVERIFY(admit("gain_parameters"));
    QVERIFY(!fanout.m17_verified_epoch_current());
    QVERIFY(admit("restore_manual"));
    QVERIFY(!fanout.m17_verified_epoch_current());
    QVERIFY(admit("comparison_resume"));
    QVERIFY(!fanout.m17_verified_epoch_current());
    QVERIFY(admit("switch_target"));
    QVERIFY(!fanout.m17_verified_epoch_current());
    QVERIFY(admit("set_gold"));
    QVERIFY(!fanout.m17_verified_epoch_current());
    // A retired source cannot be resurrected by the same transport call.
    QVERIFY(admit("renderer_changed"));
    QVERIFY(fanout.m17_verified_epoch_current());
    QVERIFY(admit("source_selection"));
    QVERIFY(!fanout.m17_verified_epoch_current());
    QVERIFY(admit("restore_manual"));
    QVERIFY(!fanout.m17_verified_epoch_current());
    QVERIFY(admit("comparison_resume"));
    QVERIFY(!fanout.m17_verified_epoch_current());
}

void ProjectSessionTest::
m18RealProductVerifiedMasterToPcm24AndFloat32WavAck()
{
    // M18 EXIT GATE A: one real Project/SOURCE/Qt M17 Product and ONE
    // complete guard authority, followed by two actual transactional
    // Windows WAV deliveries with separate explicit user consent tickets.
    using app::internal::M18ProductCompleteBinding;
    using app::internal::M18PrivateProductExportAction;
    using app::internal::M18PrivateAsyncExportSession;
    using platform::windows::internal::M18ProductEpochTicketAuthority;
    using platform::windows::internal::M18ProductExportIdentity;
    using platform::windows::internal::M18OwnerMutationFanout;
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    constexpr int seed=27;
    constexpr std::size_t n=4096;
    const auto sourcePath=wav(directory,
        QStringLiteral("m18-positive-real-source.wav"),seed,48000U,n);
    QVERIFY(!sourcePath.isEmpty());

    Session session;
    session.source.selectSource(QUrl::fromLocalFile(sourcePath));
    QVERIFY(session.source.has_source());
    QCOMPARE(session.source.frame_count(),qint64{4096});
    QCOMPARE(session.source.sample_rate_hz(),qint64{48000});
    // The synthetic Device remains a REAL Qt PlaybackTransport
    // predecessor. It must hold the exact published MANUAL identity;
    // no terminal Master or WAV result is ever installed on the device.
    session.transport.set_pcm_prepare_handler(
        [&session](audio::AudioBufferView view,
            std::shared_ptr<const void> lease,
            std::optional<core::RealizationId> id)->core::Status {
            if(!lease||!id||view.frame_count().value()<=0)
                return core::Status::failure(core::Error{
                    core::ErrorCode::InvalidState,
                    "M18_REAL_PRODUCT_DEVICE_REQUIRES_MANUAL_OWNER"});
            session.observed->state=core::PlaybackState::STOPPED;
            session.observed->position=view.absolute_start_frame();
            session.observed->duration=view.frame_count();
            session.observed->loop.reset();
            session.observed->audibleRealization={
                core::AudibleHandoffPhase::NEW,id};
            return core::Status::success();
        });
    // The real app wires BOTH PCM seams. The original M18 fixture wired
    // only initial prepare; later M21 reconciliation now correctly replaces
    // PROCESSED while the target is already selected, which requires
    // handoff_pcm rather than a second prepare. Model the genuine atomic
    // device handoff, keeping playback position and rejecting alien state.
    session.transport.set_pcm_handoff_handler(
        [&session](audio::AudioBufferView view,
            std::shared_ptr<const void> lease,
            std::optional<core::RealizationId> id)->core::Status {
            const auto current=session.observed->snapshot();
            if(!lease||!id||id->value==0
               ||view.frame_count().value()<=0
               ||!current ||!current.value()->duration
               ||current.value()->state==core::PlaybackState::NO_SOURCE
               ||current.value()->audibleRealization.phase
                    !=core::AudibleHandoffPhase::NEW
               ||!current.value()->audibleRealization.realizationId
               ||current.value()->audibleRealization.realizationId==id
               ||current.value()->position<view.absolute_start_frame()
               ||current.value()->position>view.absolute_end_frame())
                return core::Status::failure(core::Error{
                    core::ErrorCode::InvalidState,
                    "M18_TEST_PROCESSED_HANDOFF_REQUIRES_CURRENT_MANUAL_SINK"});
            // Do not reset position or clear a live device merely to
            // publish another immutable, exact MANUAL realization.
            session.observed->duration=view.frame_count();
            session.observed->audibleRealization={
                core::AudibleHandoffPhase::NEW,id};
            return core::Status::success();
        });
    auto registry=dsp::ModuleRegistry::create_dsp_package_v1();
    auto rate48=core::SampleRate::create(48000);
    auto frames=core::FrameCount::create(static_cast<std::int64_t>(n));
    auto block=core::FrameCount::create(128);
    QVERIFY(registry&&rate48&&frames&&block);
    auto fmt=audio::AudioFormat::create(
        *rate48.value(),audio::ChannelLayout::MONO_C);
    QVERIFY(fmt);
    auto samples=audio::AudioBuffer::create(
        *fmt.value(),audio::FrameDomainId::SOURCE_PROCESSING_RATE,
        core::FrameIndex{0},*frames.value());
    QVERIFY(samples);
    // The MANUAL RenderResult must consume the ACTUAL decoded selected
    // SOURCE bytes, not a numerical approximation recreated by the test.
    auto sourceRef=platform::windows::WindowsResourceReader::
        make_read_reference(sourcePath.toUtf8().toStdString(),
                             "m18-positive-real-source.wav");
    QVERIFY(sourceRef);
    auto sourceHandle=platform::windows::WindowsResourceReader::
        open_read_only(*sourceRef.value());
    QVERIFY(sourceHandle);
    auto sourceDecoder=audio::WavReader::open(
        std::move(*sourceHandle.value()));
    QVERIFY(sourceDecoder);
    QCOMPARE((*sourceDecoder.value())->info().frame_count(),*frames.value());
    QCOMPARE((*sourceDecoder.value())->info().audio_format(),*fmt.value());
    auto decoded=(*sourceDecoder.value())->read_frames(
        core::FrameIndex{0},samples.value()->mutable_view());
    QVERIFY(decoded);
    QCOMPARE(*decoded.value(),*frames.value());
    QVERIFY((*sourceDecoder.value())->close());
    auto emptyManual=dsp::ProcessingChain::create(
        *registry.value(),{dsp::ProcessingStage::MASTER,
                           dsp::ChainSegment::MANUAL});
    QVERIFY(emptyManual);
    auto renderManual=[&](const dsp::ProcessingChain& chain,
        std::vector<dsp::ModuleExecutionBinding> bindings)
        ->core::Result<render::RenderResult> {
        auto request=render::RenderRequest::create(
            samples.value()->view(),
            samples.value()->view().absolute_range(),
            chain,std::move(bindings),*block.value());
        if(!request)return core::Result<render::RenderResult>::failure(
            *request.error());
        return render::render_preview(*request.value(),*registry.value());
    };
    auto prepared=renderManual(*emptyManual.value(),{});
    QVERIFY2(prepared,prepared?"":prepared.error()->message().c_str());
    auto processed=renderManual(
        session.masteringChainState->chain(),
        session.masteringChainState->execution_bindings());
    QVERIFY2(processed,processed?"":processed.error()->message().c_str());
    QVERIFY(session.selector.set_prepared_realization(
        std::move(*prepared.value())));
    QVERIFY(session.selector.set_processed_realization(
        std::move(*processed.value())));
    QVERIFY(session.selector.switch_to(app::AuditionTarget::PROCESSED));
    const auto manualId=session.selector.processed_realization_id();
    QVERIFY(manualId);
    const auto acceptedManual=session.selector.processed_realization_snapshot();
    QVERIFY(acceptedManual);
    QCOMPARE(acceptedManual->view().frame_count(),*frames.value());
    QCOMPARE(session.observed->audibleRealization.realizationId,manualId);

    app::MasterOutputRateState rate;
    rate.source_committed(48000);
    session.project.set_master_output_rate_state(&rate);
    install_m18_checked_source_dispatch(session,rate);
    auto limiterId=dsp::ModuleInstanceId::from_uuid(
        *core::Uuid::parse(
            "c3000000-0000-4000-8000-000000000018").value());
    QVERIFY(limiterId);
    auto terminal=app::TerminalLimiterState::create_default(
        *registry.value(),*limiterId.value());
    QVERIFY(terminal);
    QVERIFY(terminal.value()->set_user_bypass(false));
    app::TerminalCandidateGate candidates;
    app::TerminalAudioSessionGate device{
        candidates,*session.observed,
        [](audio::AudioBufferView,std::shared_ptr<const void>,
           core::RealizationId)->core::Status {
            return core::Status::failure(core::Error{
                core::ErrorCode::InvalidState,
                "M18_VERIFIED_MASTER_MAY_NOT_INSTALL_DEVICE"});
        }};
    app::TerminalPrivatePublicationCoordinator publisher{
        candidates,device,session.transport,
        [&session](auto p,auto m,auto id) {
            return session.selector.reserve_private_terminal_realization_id(
                std::move(p),std::move(m),id);
        }};
    app::TerminalPrivateRenderController renderer{
        candidates,*terminal.value(),
        [&session]{return session.selector.prepared_realization_snapshot();},
        [&session]{return session.selector.processed_realization_snapshot();},
        [&session]{return session.selector.processed_realization_id();},
        [&session]{return session.masteringChainState->chain();}};
    app::TerminalPrivateProductSession product{
        renderer,publisher,candidates,session.transport,
        [&session]{return session.selector.prepared_realization_snapshot();},
        [&session]{return session.selector.processed_realization_snapshot();},
        [&session]{return session.selector.processed_realization_id();},
        [&session]{return session.region.region();},
        [&session] {
            return session.selector.active_target()
                ==app::AuditionTarget::PROCESSED;
        }};
    const M18ProductExportIdentity identity{
        901U,902U,903U,session.masteringChainState->chain().revision(),
        48000U,rate.rate_revision()};
    auto owner=std::make_shared<M18ProductEpochTicketAuthority>(
        17U,identity);
    M18OwnerMutationFanout fanout{owner,17U,identity};
    app::internal::M18ProductUpstreamBinding::Controllers upstream{
        session.project,session.source,rate,
        *session.masteringChainState,session.selector,session.region,
        session.gold,*terminal.value()};
    M18ProductCompleteBinding::Controllers controllers{
        upstream,product,candidates};
    QVERIFY(M18ProductCompleteBinding::preflight(controllers,fanout));
    QVERIFY(M18ProductCompleteBinding::bind(controllers,fanout));
    QVERIFY(M18ProductCompleteBinding::installed(controllers));
    QVERIFY(!owner->capture(identity));
    M18PrivateProductExportAction action{controllers,fanout};
    // The very same QObject adapter intended for the GUI must observe
    // Product readiness, and it must NOT offer Export before M17 has
    // completed its M16 checked terminal render.
    app::M18ProductExportViewModel ui{action,controllers};
    QVERIFY(!ui.can_export());
    QVERIFY(!ui.can_cancel());
    QVERIFY(!ui.can_acknowledge());

    const auto preparedOk=product.request_private(*rate48.value(),true);
    QVERIFY2(preparedOk,preparedOk?"":preparedOk.error()->message().c_str());
    QTRY_COMPARE_WITH_TIMEOUT(product.status(),
        QStringLiteral("READY_TO_INSTALL"),30000);
    const auto verified=product.capture_m18_verified_stage_for_worker(
        *rate48.value());
    QVERIFY(verified);
    QCOMPARE(verified,candidates.staged());
    // Actual PREPARED and PROCESSED Product analysis, not fixture-provided
    // DTOs. The captured immutable RenderResult owners and accepted
    // RealizationId MUST match the real Qt AuditionSourceSelector.
    using M21Owners=app::internal::M21ProductOwnerAnalysis;
    using Handoff=app::internal::M21ProductAnalysisHandoff;
    auto analysisOwners=M21Owners::capture(
        controllers,fanout,session.selector);
    QVERIFY2(analysisOwners,
        analysisOwners?"":analysisOwners.error()->message().c_str());
    QCOMPARE(analysisOwners.value()->prepared,
             session.selector.prepared_realization_snapshot());
    QCOMPARE(analysisOwners.value()->processed,
             session.selector.processed_realization_snapshot());
    QCOMPARE(analysisOwners.value()->processed_realization_id,
             session.selector.processed_realization_id());
    QVERIFY(M21Owners::still_current(
        controllers,fanout,session.selector,*analysisOwners.value()));
    const auto preparedMetrics=M21Owners::measure_current(
        controllers,fanout,session.selector,*analysisOwners.value(),
        app::m21_private::Column::prepared);
    const auto processedMetrics=M21Owners::measure_current(
        controllers,fanout,session.selector,*analysisOwners.value(),
        app::m21_private::Column::processed);
    QVERIFY2(preparedMetrics,
        preparedMetrics?"":preparedMetrics.error()->message().c_str());
    QVERIFY2(processedMetrics,
        processedMetrics?"":processedMetrics.error()->message().c_str());
    // This worker-side computation uses ONLY retained immutable PCM.
    // Its numeric results agree with the guarded synchronous Product
    // reference; neither operation copies QObject state to a worker.
    const auto workerPrepared=M21Owners::measure_render_worker(
        *analysisOwners.value(),app::m21_private::Column::prepared);
    const auto workerProcessed=M21Owners::measure_render_worker(
        *analysisOwners.value(),app::m21_private::Column::processed);
    QVERIFY(workerPrepared&&workerProcessed);
    QCOMPARE(workerPrepared.value()->resource_identity,
             preparedMetrics.value()->resource_identity);
    QCOMPARE(workerProcessed.value()->resource_identity,
             processedMetrics.value()->resource_identity);
    app::internal::M21ProductPublicationInbox productInbox;
    QVERIFY(productInbox.accept_render(
        controllers,fanout,session.selector,*analysisOwners.value(),
        *workerPrepared.value()));
    QVERIFY(productInbox.accept_render(
        controllers,fanout,session.selector,*analysisOwners.value(),
        *workerProcessed.value()));
    const auto visible=productInbox.view_current(
        controllers,fanout,session.selector,session.gold);
    QCOMPARE(visible.columns[0]->lifecycle,
             app::m21_private::Lifecycle::current);
    QCOMPARE(visible.columns[2]->lifecycle,
             app::m21_private::Lifecycle::current);
    QVERIFY(!visible.columns[1]); // Never invent GOLD.

    // PREPARED and PROCESSED are two independent REAL RenderResult
    // owners. Exercise the same capture/worker/publish protocol as the
    // selected REFERENCE WAV, never changing a QObject on the worker.
    app::internal::M21ProductPublicationInbox handoffRenderInbox;
    for(const auto target:{app::m21_private::Column::prepared,
                           app::m21_private::Column::processed}) {
        const auto job=Handoff::capture_on_owner(
            controllers,fanout,session.selector,session.gold,target);
        QVERIFY(job);
        QVERIFY(job.value()->structurally_valid());
        auto wrongGeneration=*job.value();
        ++wrongGeneration.captured_epoch;
        QVERIFY(!wrongGeneration.structurally_valid());
        QVERIFY(!Handoff::measure_on_worker(wrongGeneration));
        QVERIFY(job.value()->render.has_value());
        QVERIFY(!job.value()->reference.has_value());
        std::optional<core::Result<app::m21_private::Snapshot>> computed;
        std::thread numericalWorker([&] {
            computed.emplace(Handoff::measure_on_worker(*job.value()));
        });
        numericalWorker.join();
        QVERIFY(computed&&*computed);
        const auto& direct=target==app::m21_private::Column::prepared
            ?*workerPrepared.value():*workerProcessed.value();
        QCOMPARE(computed->value()->resource_identity,
                 direct.resource_identity);
        QCOMPARE(computed->value()->generation_token,
                 direct.generation_token);
        QCOMPARE(computed->value()->scope_frames,direct.scope_frames);
        QVERIFY(Handoff::publish_on_owner(
            controllers,fanout,session.selector,session.gold,
            handoffRenderInbox,*job.value(),*computed->value()));
        QVERIFY(!Handoff::publish_on_owner(
            controllers,fanout,session.selector,session.gold,
            handoffRenderInbox,*job.value(),*computed->value()));
    }
    const auto handoffVisible=handoffRenderInbox.view_current(
        controllers,fanout,session.selector,session.gold);
    QCOMPARE(handoffVisible.columns[0]->lifecycle,
             app::m21_private::Lifecycle::current);
    QCOMPARE(handoffVisible.columns[2]->lifecycle,
             app::m21_private::Lifecycle::current);
    QVERIFY(!handoffVisible.columns[1]);


    // Actual M18 Product epoch and M21 publication inbox feed three
    // independent PRIVATE Qt readiness surfaces. Values must remain
    // masked until later real Phase-6 QML authorization; none can use
    // test fixtureMode or pretend the independent REFERENCE is present.
    using QtReadiness=app::internal::M21ProductQtReadinessBridge;
    QtReadiness::Routing analysisRouting;
    QVERIFY(analysisRouting.select(QtReadiness::AnalysisPanel::tonal_m20,
        app::m21_private::Column::processed));
    QVERIFY(analysisRouting.select(QtReadiness::AnalysisPanel::delta_m21,
        app::m21_private::Column::gold));
    const auto privatePanels=QtReadiness::capture(controllers,fanout,
        session.selector,session.gold,productInbox,analysisRouting);
    QVERIFY(privatePanels.current_product_owner);
    QVERIFY(!privatePanels.product_ui_authorized);
    QVERIFY(privatePanels.owner_epoch>0);
    // Concrete Qt QObject installed by app/main.cpp observes only
    // authenticated Product-derived statuses, no fake numeric rows.
    app::M21ProductStatusViewModel liveNativeStatus{
        controllers,fanout,session.selector,session.gold,productInbox};
    QVERIFY(!liveNativeStatus.production_authorized());
    QCOMPARE(liveNativeStatus.m19().value(
        "privateEvidenceStatus").toString(),QStringLiteral("CURRENT"));
    QVERIFY(liveNativeStatus.selectPanelSource(
        1,QStringLiteral("PROCESSED")));
    QCOMPARE(liveNativeStatus.m20().value(
        "privateEvidenceStatus").toString(),QStringLiteral("CURRENT"));
    QCOMPARE(liveNativeStatus.m20().value("sourceRole").toString(),
             QStringLiteral("PROCESSED"));
    QVERIFY(liveNativeStatus.m20().value("stereo").toMap().isEmpty());
    QVERIFY(liveNativeStatus.m21().value("metrics").toList().isEmpty());
    QVERIFY(!liveNativeStatus.selectPanelSource(
        -1,QStringLiteral("PREPARED")));
    QVERIFY(!liveNativeStatus.selectPanelSource(
        0,QStringLiteral("INVALID")));
    bool workerUiRejected=false;
    std::thread foreignStatus([&] {
        workerUiRejected=!liveNativeStatus.selectPanelSource(
            0,QStringLiteral("REFERENCE"));
        liveNativeStatus.refresh(); // no-op off owner Qt thread
    });
    foreignStatus.join();
    QVERIFY(workerUiRejected);
    const auto qtProductOwner=fanout.current_owner_snapshot();
    QVERIFY(qtProductOwner);
    QCOMPARE(privatePanels.owner_epoch,qtProductOwner->epoch);
    QVERIFY(privatePanels.owner_identity==qtProductOwner->identity);
    // Even an otherwise valid captured frame is not re-authorized by
    // its epoch alone: all M18 Product identity fields are mandatory.
    auto tamperedQtOwner=privatePanels;
    ++tamperedQtOwner.owner_identity.source_generation;
    QVERIFY(!QtReadiness::still_current(tamperedQtOwner,controllers,fanout,
        session.selector,session.gold,productInbox,analysisRouting));
    tamperedQtOwner=privatePanels;
    ++tamperedQtOwner.owner_identity.project_generation;
    QVERIFY(!QtReadiness::still_current(tamperedQtOwner,controllers,fanout,
        session.selector,session.gold,productInbox,analysisRouting));
    tamperedQtOwner=privatePanels;
    ++tamperedQtOwner.owner_identity.master_rate_revision;
    QVERIFY(!QtReadiness::still_current(tamperedQtOwner,controllers,fanout,
        session.selector,session.gold,productInbox,analysisRouting));

    // Proof also includes the selected real M21 result identity, not just
    // the Product-wide Source/Project epoch. No recomputation is triggered
    // by merely testing a queued Qt frame.
    tamperedQtOwner=privatePanels;
    ++tamperedQtOwner.identities[0].generation;
    QVERIFY(!QtReadiness::still_current(tamperedQtOwner,controllers,fanout,
        session.selector,session.gold,productInbox,analysisRouting));
    tamperedQtOwner=privatePanels;
    tamperedQtOwner.identities[1].resource+=":synthetic";
    QVERIFY(!QtReadiness::still_current(tamperedQtOwner,controllers,fanout,
        session.selector,session.gold,productInbox,analysisRouting));
    tamperedQtOwner=privatePanels;
    ++tamperedQtOwner.identities[0].frames;
    QVERIFY(!QtReadiness::still_current(tamperedQtOwner,controllers,fanout,
        session.selector,session.gold,productInbox,analysisRouting));
    QCOMPARE(privatePanels.panels[0].value("sourceRole").toString(),
             QStringLiteral("PREPARED"));
    QCOMPARE(privatePanels.panels[1].value("sourceRole").toString(),
             QStringLiteral("PROCESSED"));
    QCOMPARE(privatePanels.panels[2].value("sourceRole").toString(),
             QStringLiteral("REFERENCE"));
    QCOMPARE(privatePanels.panels[0].value("privateEvidenceStatus").toString(),
             QStringLiteral("CURRENT"));
    QCOMPARE(privatePanels.panels[1].value("privateEvidenceStatus").toString(),
             QStringLiteral("CURRENT"));
    QCOMPARE(privatePanels.panels[2].value("privateEvidenceStatus").toString(),
             QStringLiteral("MISSING"));
    const auto levelsQuality=privatePanels.panels[0]
        .value("privateQualityOnly").toMap();
    QCOMPARE(levelsQuality.size(),5);
    QVERIFY(levelsQuality.contains("lufs"));
    QVERIFY(levelsQuality.contains("rms"));
    QCOMPARE(levelsQuality.value("truePeak").toString(),
        QStringLiteral("M16 UNQUALIFIED"));
    const auto stereoQuality=privatePanels.panels[1]
        .value("privateQualityOnly").toMap();
    QCOMPARE(stereoQuality.size(),4);
    QVERIFY(stereoQuality.contains("width"));
    QVERIFY(!stereoQuality.contains("lufs"));
    QVERIFY(privatePanels.panels[2]
        .value("privateQualityOnly").toMap().isEmpty());
    for(const auto& map:{levelsQuality,stereoQuality}) {
        for(auto it=map.cbegin();it!=map.cend();++it) {
            QVERIFY(!it.value().toString().isEmpty());
            bool isNumeric=false;
            static_cast<void>(it.value().toString().toDouble(&isNumeric));
            QVERIFY(!isNumeric);
        }
    }
    for(const auto& panel:privatePanels.panels) {
        QVERIFY(!panel.value("ready").toBool());
        QVERIFY(!panel.value("fixtureMode").toBool());
        QVERIFY(!panel.value("productionAuthorized").toBool());
        QVERIFY(panel.value("levels").toMap().isEmpty());
        QVERIFY(panel.value("stereo").toMap().isEmpty());
        QVERIFY(panel.value("metrics").toList().isEmpty());
        QVERIFY(panel.value("spectrum").toList().isEmpty());
        QVERIFY(panel.value("bands").toList().isEmpty());
    }
    QVERIFY(QtReadiness::still_current(privatePanels,controllers,fanout,
        session.selector,session.gold,productInbox,analysisRouting));

    // This M20 proof is backed by the REAL privately published
    // PROCESSED M19/M20 result; it never synthesizes PSD from LUFS,
    // exports bins to QML or upgrades unavailable Phase-6 status.
    using SpectrumProof=app::internal::M21ProductSpectrumEvidence;
    const auto provenSpectrum=SpectrumProof::capture(
        controllers,fanout,session.selector,session.gold,
        productInbox,analysisRouting);
    QVERIFY(provenSpectrum.current_owner);
    QVERIFY(!provenSpectrum.product_ui_authorized);
    QCOMPARE(provenSpectrum.selected,app::m21_private::Column::processed);
    QCOMPARE(provenSpectrum.actual_spectrum,
             !workerProcessed.value()->average_spectrum.empty());
    QCOMPARE(provenSpectrum.bins.size(),
             workerProcessed.value()->average_spectrum.size());
    for(std::size_t b=0;b<provenSpectrum.bins.size();++b) {
        QCOMPARE(provenSpectrum.bins[b].hz,
                 workerProcessed.value()->average_spectrum[b].hz);
        QCOMPARE(provenSpectrum.bins[b].linear_power,
                 *workerProcessed.value()->average_spectrum[b]
                    .power_density.unrounded);
    }
    QCOMPARE(SpectrumProof::still_current(provenSpectrum,
        controllers,fanout,session.selector,session.gold,
        productInbox,analysisRouting),provenSpectrum.actual_spectrum);
    for(const auto& panel:privatePanels.panels) {
        QVERIFY(panel.value("spectrum").toList().isEmpty());
        QVERIFY(panel.value("bands").toList().isEmpty());
    }


    // A numerical worker cannot inspect Qt-owned routing, owner state or
    // private Product metrics. Its entire return is a static masked map.
    bool rejectedWorker=false;
    std::thread privateQtWorker([&] {
        const auto refused=QtReadiness::capture(
            controllers,fanout,session.selector,session.gold,
            productInbox,analysisRouting);
        rejectedWorker=!refused.current_product_owner
            &&!refused.product_ui_authorized
            &&!refused.panels[0].value("ready").toBool()
            &&refused.panels[0].value("levels").toMap().isEmpty()
            &&refused.panels[0].value("sourceRole").toString()
                ==QStringLiteral("UNAVAILABLE")
            &&!QtReadiness::still_current(privatePanels,controllers,fanout,
                session.selector,session.gold,productInbox,analysisRouting);
    });
    privateQtWorker.join();
    QVERIFY(rejectedWorker);

    QVERIFY(analysisRouting.select(QtReadiness::AnalysisPanel::tonal_m20,
        app::m21_private::Column::prepared));
    QVERIFY(!QtReadiness::still_current(privatePanels,controllers,fanout,
        session.selector,session.gold,productInbox,analysisRouting));
    QVERIFY(!SpectrumProof::still_current(provenSpectrum,
        controllers,fanout,session.selector,session.gold,
        productInbox,analysisRouting));
    const auto reroutedPanels=QtReadiness::capture(controllers,fanout,
        session.selector,session.gold,productInbox,analysisRouting);
    QVERIFY(QtReadiness::still_current(reroutedPanels,controllers,fanout,
        session.selector,session.gold,productInbox,analysisRouting));

    QVERIFY(!productInbox.accept_render(
        controllers,fanout,session.selector,*analysisOwners.value(),
        *workerPrepared.value())); // Duplicate epoch rejected.
    for(std::size_t k=0;k<9U;++k) {
        QCOMPARE(workerPrepared.value()->metrics[k].quality,
                 preparedMetrics.value()->metrics[k].quality);
        QCOMPARE(workerPrepared.value()->metrics[k].unrounded,
                 preparedMetrics.value()->metrics[k].unrounded);
        QCOMPARE(workerProcessed.value()->metrics[k].unrounded,
                 processedMetrics.value()->metrics[k].unrounded);
    }
    QCOMPARE(preparedMetrics.value()->scope_frames,
             static_cast<std::uint64_t>(n));
    QCOMPARE(processedMetrics.value()->scope_frames,
             static_cast<std::uint64_t>(n));
    QCOMPARE(preparedMetrics.value()->sample_rate_hz,48000U);
    QCOMPARE(processedMetrics.value()->sample_rate_hz,48000U);
    QCOMPARE(preparedMetrics.value()->column,
             app::m21_private::Column::prepared);
    QCOMPARE(processedMetrics.value()->column,
             app::m21_private::Column::processed);
    QVERIFY(preparedMetrics.value()->resource_identity
            !=processedMetrics.value()->resource_identity);
    // GOLD is a separately selected immutable file and must never be
    // invented by re-tagging PREPARED or PROCESSED PCM.
    QVERIFY(!M21Owners::measure_current(
        controllers,fanout,session.selector,*analysisOwners.value(),
        app::m21_private::Column::gold));
    QVERIFY(ui.can_export());
    QVERIFY(!ui.can_cancel());
    QVERIFY(!ui.can_acknowledge());
    QCOMPARE(ui.status_text(),QStringLiteral("IDLE"));
    QVERIFY(verified->rendered.terminal.checked.final_check);
    QCOMPARE(verified->rendered.manual_chain_revision,
             session.masteringChainState->chain().revision());
    // M22 Product parity: PREVIEW must borrow the EXACT already checked
    // immutable FULL M17 MASTER. Its binary64 selected samples equal the
    // absolute full-programme crop bit-for-bit, without resetting M11–17
    // DSP state or re-running a region-local limiter/M16 measurement.
    const auto selectedWindow=core::FrameRange::create(
        core::FrameIndex{731},core::FrameIndex{2831});
    QVERIFY(selectedWindow);
    const auto fullMaster=verified->rendered.terminal.checked.terminal
        .compensated_pcm.view();
    const auto preview=app::internal::m22_verified_master_preview_crop(
        controllers,fanout,verified,*selectedWindow.value());
    QVERIFY2(preview,preview?"":preview.error()->message().c_str());
    QCOMPARE(preview.value()->frame_count().value(),qint64{2100});
    QCOMPARE(preview.value()->absolute_start_frame().value(),qint64{731});
    QCOMPARE(preview.value()->timebase().frame_domain_id(),
             audio::FrameDomainId::OUTPUT_RATE);
    using FullChainEpoch=app::internal::M22ProductChainEpochCaptureCandidate;
    // Capture a REAL installed Qt Product owner, not the compile-only
    // contract probe. It must bind one actual SOURCE resource identity,
    // one immutable manual/Q0/M17/M16 full chain and current M18 epoch.
    const auto completeChain=FullChainEpoch::capture(
        controllers,fanout,verified);
    QVERIFY2(completeChain,
        completeChain ? "" : completeChain.error()->message().c_str());
    QVERIFY(!completeChain.value()->authorizes_release());
    QVERIFY(FullChainEpoch::still_current(
        controllers,fanout,*completeChain.value()));
    QCOMPARE(completeChain.value()->exact_m17_owner,verified);
    QCOMPARE(completeChain.value()->immutable_chain_witness.manual_source_hz,
             std::int64_t{48000});
    QCOMPARE(completeChain.value()->immutable_chain_witness.final_master_hz,
             std::int64_t{48000});
    QCOMPARE(completeChain.value()->immutable_chain_witness.complete_source_frames,
             std::int64_t{4096});
    QCOMPARE(completeChain.value()->immutable_chain_witness.actual_master_frames,
             std::int64_t{4096});
    QVERIFY(!completeChain.value()->immutable_chain_witness.used_original_q0);
    QVERIFY(completeChain.value()->immutable_chain_witness
                 .frozen_original_q0_sha256.empty());
    using PreviewAdmission=app::internal::M22ProductPreviewAdmission;
    const auto admittedMasterPreview=PreviewAdmission::capture(
        controllers,fanout,verified,*selectedWindow.value());
    QVERIFY2(admittedMasterPreview,
        admittedMasterPreview ? "" :
        admittedMasterPreview.error()->message().c_str());
    QCOMPARE(admittedMasterPreview.value()->crop.absolute_start_frame(),
             preview.value()->absolute_start_frame());
    QCOMPARE(admittedMasterPreview.value()->crop.frame_count(),
             preview.value()->frame_count());
    QVERIFY(PreviewAdmission::still_current(
        controllers,fanout,*admittedMasterPreview.value()));
    // The captured interval aliases the very same checked full M17 PCM,
    // with an immutable full-owner lease. No pseudo-Preview numerical
    // result, worker render or second M16 endpoint is acceptable.
    for(std::size_t ch=0;ch<fullMaster.format().channel_count();++ch) {
        const auto whole=fullMaster.channel(ch);
        const auto crop=admittedMasterPreview.value()->crop.channel(ch);
        QVERIFY(whole&&crop);
        QCOMPARE(crop.value()->data(),whole.value()->data()+731);
        QCOMPARE(crop.value()->size(),std::size_t{2100});
    }
    // Non-owner worker may hold immutable PCM to inspect, but cannot
    // obtain or re-authorize Product Preview through any Qt source.
    bool refusedOffThread=false;
    std::thread privatePreviewWorker([&] {
        const auto forbidden=PreviewAdmission::capture(
            controllers,fanout,verified,*selectedWindow.value());
        const auto forbiddenEpoch=FullChainEpoch::capture(
            controllers,fanout,verified);
        refusedOffThread=!forbidden&&!forbiddenEpoch
            &&!FullChainEpoch::still_current(
                controllers,fanout,*completeChain.value())
            &&!PreviewAdmission::still_current(
                controllers,fanout,*admittedMasterPreview.value());
    });
    privatePreviewWorker.join();
    QVERIFY(refusedOffThread);
    auto wholeChannel=fullMaster.channel(0);
    auto segmentChannel=preview.value()->channel(0);
    QVERIFY(wholeChannel&&segmentChannel);
    for(std::size_t i=0;i<segmentChannel.value()->size();++i) {
        QCOMPARE(std::bit_cast<std::uint64_t>((*segmentChannel.value())[i]),
                 std::bit_cast<std::uint64_t>((*wholeChannel.value())[i+731U]));
    }

    // M22 absolute full-history parity boundary matrix: the preview
    // MUST be an actual zero-copy slice of the original checked M17
    // full programme at the exact OUTPUT_RATE origin, including the
    // very first and last frame. No local DSP state reset, no alternate
    // regional True Peak, and no one-frame off-by-one at EOS.
    constexpr std::array<std::pair<qint64,qint64>,5> kPreviewWindows{{
        {0,static_cast<qint64>(n)}, // entire verified programme
        {0,1},                     // first output sample
        {static_cast<qint64>(n)-1,static_cast<qint64>(n)}, // EOS
        {125,128},                 // short interior segment
        {3719,3857},               // non-aligned final region
    }};
    for(const auto& [begin,end]:kPreviewWindows) {
        const auto requested=core::FrameRange::create(
            core::FrameIndex{begin},core::FrameIndex{end});
        QVERIFY(requested);
        const auto actual=app::internal::m22_verified_master_preview_crop(
            controllers,fanout,verified,*requested.value());
        const auto admitted=PreviewAdmission::capture(
            controllers,fanout,verified,*requested.value());
        QVERIFY(admitted);
        QVERIFY(PreviewAdmission::still_current(
            controllers,fanout,*admitted.value()));
        QCOMPARE(admitted.value()->crop.absolute_start_frame().value(),begin);
        QCOMPARE(admitted.value()->crop.frame_count().value(),end-begin);
        QVERIFY2(actual,actual?"":actual.error()->message().c_str());
        QCOMPARE(actual.value()->absolute_start_frame().value(),begin);
        QCOMPARE(actual.value()->frame_count().value(),end-begin);
        QCOMPARE(actual.value()->timebase().frame_domain_id(),
                 audio::FrameDomainId::OUTPUT_RATE);
        for(std::size_t ch=0;ch<fullMaster.format().channel_count();++ch) {
            const auto allSamples=fullMaster.channel(ch);
            const auto previewSamples=actual.value()->channel(ch);
            QVERIFY(allSamples&&previewSamples);
            // Verify aliasing, not merely numerical equality: no copy,
            // resampling, re-quantization or second render is permitted.
            QCOMPARE(previewSamples.value()->data(),
                     allSamples.value()->data()+begin);
            for(std::size_t i=0;i<previewSamples.value()->size();++i) {
                QCOMPARE(std::bit_cast<std::uint64_t>(
                             (*previewSamples.value())[i]),
                         std::bit_cast<std::uint64_t>(
                             (*allSamples.value())[i+begin]));
            }
        }
    }
    const auto illegalWindow=core::FrameRange::create(
        core::FrameIndex{731},core::FrameIndex{4097});
    QVERIFY(illegalWindow);
    QVERIFY(!app::internal::m22_verified_master_preview_crop(
        controllers,fanout,verified,*illegalWindow.value()));
    QVERIFY(!PreviewAdmission::capture(
        controllers,fanout,verified,*illegalWindow.value()));

    QCOMPARE(verified->rendered.terminal.checked.terminal
                 .compensated_pcm.view().frame_count(),*frames.value());
    QVERIFY(!owner->capture(fanout.current_owner_snapshot()->identity));
    QCOMPARE(session.observed->audibleRealization.realizationId,manualId);
    // The accepted M17 stage must not be enough to republish onto the
    // original SOURCE path, even with a matching physical file identity.
    const auto originalSourceRef=session.source.source_resource()->reference();
    QVERIFY(!action.begin(originalSourceRef,
        audio::WavSampleFormat::IEEE_F32,std::nullopt,
        terminal.value()->parameters().ceiling_db_tp(),true));
    QVERIFY(!action.has_unacknowledged_export());
    QVERIFY(owner->can_install_full_product_guards(
        fanout.current_owner_snapshot()->epoch,
        fanout.current_owner_snapshot()->identity));
    // The Product dialog cannot create a new "export only" dBTP Ceiling
    // unrelated to the actually accepted M17 limiter parameters.
    const auto wrongCeilingPath=directory.filePath(
        QStringLiteral("m18-unverified-ceiling.wav"));
    auto wrongCeilingRef=platform::windows::WindowsResourceWriter::
        make_write_reference(wrongCeilingPath.toUtf8().toStdString(),
                             "m18-unverified-ceiling.wav");
    QVERIFY(wrongCeilingRef);
    QVERIFY(!action.begin(*wrongCeilingRef.value(),
        audio::WavSampleFormat::IEEE_F32,std::nullopt,-2.0,true));
    QVERIFY(!QFileInfo::exists(wrongCeilingPath));
    QVERIFY(!action.has_unacknowledged_export());

    const auto initialProductEpoch=fanout.current_owner_snapshot();
    QVERIFY(initialProductEpoch);
    std::uint64_t expectedConsentEpoch=initialProductEpoch->epoch;
    for(const auto encoding:{
            audio::WavSampleFormat::PCM_S24,
            audio::WavSampleFormat::IEEE_F32}) {
        const auto filename=QStringLiteral("m18-product-authorized-%1.wav")
            .arg(static_cast<int>(encoding));
        const auto output=directory.filePath(filename);
        auto destination=platform::windows::WindowsResourceWriter::
            make_write_reference(output.toUtf8().toStdString(),
                                 filename.toUtf8().toStdString());
        QVERIFY(destination);
        const auto seedForPcm=encoding==audio::WavSampleFormat::PCM_S24
            ?std::optional<std::uint64_t>{UINT64_C(1234567)}
            :std::nullopt;
        QVERIFY(!action.has_unacknowledged_export());
        // Invalid PCM24 seed or a dithered Float32 dialog choice cannot
        // consume consent, create partial output or start the M18 worker.
        const auto malformedSeed=encoding==audio::WavSampleFormat::PCM_S24
            ?std::optional<std::uint64_t>{}
            :std::optional<std::uint64_t>{UINT64_C(17)};
        QVERIFY(!action.begin(
            *destination.value(),encoding,malformedSeed,
            terminal.value()->parameters().ceiling_db_tp(),true));
        QVERIFY(!QFileInfo::exists(output));
        QVERIFY(!action.has_unacknowledged_export());
        // The same Product, verified stage and valid output format are
        // insufficient without a NEW explicit user confirmation.
        QVERIFY(!action.begin(
            *destination.value(),encoding,seedForPcm,
            terminal.value()->parameters().ceiling_db_tp(),false));
        QVERIFY(!QFileInfo::exists(output));
        QVERIFY(!owner->capture(fanout.current_owner_snapshot()->identity));
        const bool accepted=ui.beginExport(QUrl::fromLocalFile(output),
            encoding==audio::WavSampleFormat::PCM_S24?0:1);
        QVERIFY2(accepted,ui.error_text().toUtf8().constData());
        QVERIFY(action.has_unacknowledged_export());
        // M22 Preview cannot retain a prior authorisation while an
        // M18 export ticket is live. A queued GUI preview must drop
        // the old verified owner even though its PCM remains in memory.
        QVERIFY(!PreviewAdmission::still_current(
            controllers,fanout,*admittedMasterPreview.value()));
        QVERIFY(!FullChainEpoch::still_current(
            controllers,fanout,*completeChain.value()));
        QVERIFY(!FullChainEpoch::capture(
            controllers,fanout,verified));
        QVERIFY(!PreviewAdmission::capture(
            controllers,fanout,verified,*selectedWindow.value()));
        QVERIFY(!ui.can_export()); // one unacknowledged Product job
        // The first worker might finish before the next Qt instruction.
        // Do not make a timing-dependent false "still encoding" claim.
        // Irrespective of timing, an unacknowledged result must prohibit
        // any second Product worker or replacement of the output path.
        QVERIFY(!action.begin(
            *destination.value(),encoding,seedForPcm,
            terminal.value()->parameters().ceiling_db_tp(),true));
        QTRY_VERIFY_WITH_TIMEOUT(
            action.snapshot().phase==
                M18PrivateAsyncExportSession::Phase::VERIFIED_DELIVERED,
            30000);
        const auto report=action.snapshot();
        QCOMPARE(report.encoded_frames,report.total_frames);
        QCOMPARE(report.total_frames,static_cast<std::uint64_t>(n));
        QVERIFY(!report.failure_code);
        QVERIFY(report.verified_file_size_bytes);
        QVERIFY(*report.verified_file_size_bytes>0);
        QCOMPARE(report.verified_encoded_sha256.size(),std::size_t{64});
        QVERIFY(QFileInfo::exists(output));
        QCOMPARE(static_cast<std::uint64_t>(QFileInfo{output}.size()),
                 *report.verified_file_size_bytes);
        // Verify the actual user-visible WAV with a second independent
        // decoder path; an encoded checksum alone is not PCM format proof.
        auto outputRef=platform::windows::WindowsResourceReader::
            make_read_reference(output.toUtf8().toStdString(),
                                filename.toUtf8().toStdString());
        QVERIFY(outputRef);
        auto readerResource=platform::windows::WindowsResourceReader::
            open_read_only(*outputRef.value());
        QVERIFY(readerResource);
        auto inspected=audio::WavReader::open(
            std::move(*readerResource.value()));
        QVERIFY2(inspected,inspected?"":inspected.error()->message().c_str());
        QCOMPARE((*inspected.value())->info().encoded_sample_format(),encoding);
        QCOMPARE((*inspected.value())->info().frame_count(),*frames.value());
        QCOMPARE((*inspected.value())->info().audio_format().sample_rate(),
                 *rate48.value());
        QCOMPARE((*inspected.value())->info().audio_format().channel_layout(),
                 audio::ChannelLayout::MONO_C);
        // M22 true Product end-to-end path:
        // SOURCE decoded -> genuine MANUAL -> checked full M17 MASTER
        // -> REAL user-consented M18 IEEE_F32 WAV -> independently
        // decoded samples. Quantization must be exactly one f64->f32
        // cast; no second compressor/limiter or region-only rerender.
        if(encoding==audio::WavSampleFormat::IEEE_F32
            ||encoding==audio::WavSampleFormat::PCM_S24) {
            auto decodedExport=audio::AudioBuffer::create(
                *fmt.value(),audio::FrameDomainId::SOURCE_PROCESSING_RATE,
                core::FrameIndex{0},*frames.value());
            QVERIFY(decodedExport);
            const auto readBack=(*inspected.value())->read_frames(
                core::FrameIndex{0},decodedExport.value()->mutable_view());
            QVERIFY(readBack);
            QCOMPARE(*readBack.value(),*frames.value());
            const auto exported=decodedExport.value()->view();
            const auto master=verified->rendered.terminal.checked.terminal
                .compensated_pcm.view();
            QCOMPARE(master.frame_count(),exported.frame_count());
            QCOMPARE(master.format().sample_rate(),
                     exported.format().sample_rate());
            for(std::size_t channel=0;
                channel<master.format().channel_count();++channel) {
                const auto finalM17=master.channel(channel);
                const auto finalWav=exported.channel(channel);
                QVERIFY(finalM17&&finalWav);
                QCOMPARE(finalM17.value()->size(),finalWav.value()->size());
                for(std::size_t sample=0;
                    sample<finalWav.value()->size();++sample) {
                    const auto checkedMaster=(*finalM17.value())[sample];
                    const auto actualWav=(*finalWav.value())[sample];
                    QVERIFY(std::isfinite(checkedMaster));
                    QVERIFY(std::isfinite(actualWav));
                    if(encoding==audio::WavSampleFormat::IEEE_F32) {
                        const auto expected=static_cast<double>(
                            static_cast<float>(checkedMaster));
                        QCOMPARE(std::bit_cast<std::uint64_t>(actualWav),
                                 std::bit_cast<std::uint64_t>(expected));
                    }else {
                        // Genuine M18 Philox/TPDF PCM24 quantization may
                        // vary individual bits but cannot create a second
                        // sound stage. Eight PCM24 LSB is a deliberately
                        // loose dither+quantizer upper bound, NOT a
                        // substitute for the frozen statistical QTP.
                        constexpr double kMaxDitherQuantizerError=
                            8.0/8388608.0;
                        QVERIFY(std::abs(actualWav-checkedMaster)
                                <=kMaxDitherQuantizerError);
                    }
                }
            }
        }
        QVERIFY((*inspected.value())->close());
        QVERIFY(action.can_acknowledge());
        QVERIFY(ui.can_acknowledge());
        QVERIFY(!action.can_cancel());
        QCOMPARE(ui.status_text(),QStringLiteral("VERIFIED DELIVERED"));
        QCOMPARE(ui.verified_sha256().size(),qsizetype{64});
        QCOMPARE(ui.verified_bytes(),
                 static_cast<qulonglong>(*report.verified_file_size_bytes));
        QVERIFY(ui.acknowledgeExport());
        QVERIFY(!ui.can_acknowledge());
        QVERIFY(ui.can_export());
        // ACK is a NEW Product epoch; the old Preview receipt must
        // stay retired, even though the exact checked full Master
        // remains eligible for a fresh explicitly requested Preview.
        QVERIFY(!PreviewAdmission::still_current(
            controllers,fanout,*admittedMasterPreview.value()));
        const auto newPreviewEpoch=PreviewAdmission::capture(
            controllers,fanout,verified,*selectedWindow.value());
        QVERIFY(newPreviewEpoch);
        QVERIFY(!FullChainEpoch::still_current(
            controllers,fanout,*completeChain.value()));
        const auto refreshedFullChain=FullChainEpoch::capture(
            controllers,fanout,verified);
        QVERIFY(refreshedFullChain);
        QVERIFY(FullChainEpoch::still_current(
            controllers,fanout,*refreshedFullChain.value()));
        QVERIFY(PreviewAdmission::still_current(
            controllers,fanout,*newPreviewEpoch.value()));
        expectedConsentEpoch+=2; // one user consent, one terminal ACK
        const auto afterAck=fanout.current_owner_snapshot();
        QVERIFY(afterAck);
        QCOMPARE(afterAck->epoch,expectedConsentEpoch);
        QVERIFY(afterAck->identity==initialProductEpoch->identity);
        QVERIFY(!action.has_unacknowledged_export());
        QCOMPARE(action.snapshot().phase,
                 M18PrivateAsyncExportSession::Phase::IDLE);
        QVERIFY(!owner->capture(fanout.current_owner_snapshot()->identity));
        QCOMPARE(product.status(),QStringLiteral("READY_TO_INSTALL"));
        QCOMPARE(product.capture_m18_verified_stage_for_worker(
                     *rate48.value()),verified);
        QCOMPARE(session.observed->audibleRealization.realizationId,manualId);
        QCOMPARE(session.source.frame_count(),qint64{4096});
        QCOMPARE(session.source.display_name(),
                 QStringLiteral("m18-positive-real-source.wav"));
    }
    // M22 FULL is NOT a duplicate DSP renderer: it must take the exact
    // same verified M17 Master from the canonical M18 Product context
    // and dispatch through the existing user-consented M18 WAV action.
    using M22Dispatch=app::internal::M22ProductVerifiedDispatch;
    const auto dispatchOutput=directory.filePath(
        QStringLiteral("m22-current-verified-full-dispatch.wav"));
    auto dispatchResource=platform::windows::WindowsResourceWriter::
        make_write_reference(dispatchOutput.toUtf8().toStdString(),
            "m22-current-verified-full-dispatch.wav");
    QVERIFY(dispatchResource);
    const auto currentDispatchedPreview=M22Dispatch::begin_preview(
        controllers,fanout,verified,*selectedWindow.value());
    QVERIFY(currentDispatchedPreview);
    QVERIFY(!M22Dispatch::begin_full(
        controllers,fanout,action,{},*dispatchResource.value(),
        audio::WavSampleFormat::IEEE_F32,std::nullopt,
        terminal.value()->parameters().ceiling_db_tp(),true));
    QVERIFY(!M22Dispatch::begin_full(
        controllers,fanout,action,verified,*dispatchResource.value(),
        audio::WavSampleFormat::IEEE_F32,std::nullopt,
        terminal.value()->parameters().ceiling_db_tp(),false));
    QVERIFY(!QFileInfo::exists(dispatchOutput));
    const auto dispatched=M22Dispatch::begin_full(
        controllers,fanout,action,verified,*dispatchResource.value(),
        audio::WavSampleFormat::IEEE_F32,std::nullopt,
        terminal.value()->parameters().ceiling_db_tp(),true);
    QVERIFY2(dispatched,dispatched?"":dispatched.error()->message().c_str());
    QVERIFY(action.has_unacknowledged_export());
    QVERIFY(!M22Dispatch::begin_preview(
        controllers,fanout,verified,*selectedWindow.value()));
    QTRY_VERIFY_WITH_TIMEOUT(
        action.snapshot().phase==
            M18PrivateAsyncExportSession::Phase::VERIFIED_DELIVERED,
        30000);
    QCOMPARE(action.snapshot().total_frames,
             static_cast<std::uint64_t>(n));
    QCOMPARE(action.snapshot().encoded_frames,
             static_cast<std::uint64_t>(n));
    QVERIFY(QFileInfo::exists(dispatchOutput));
    QCOMPARE(action.snapshot().verified_encoded_sha256.size(),
             std::size_t{64});
    QVERIFY(action.acknowledge());
    expectedConsentEpoch+=2;
    const auto afterDispatch=fanout.current_owner_snapshot();
    QVERIFY(afterDispatch);
    QCOMPARE(afterDispatch->epoch,expectedConsentEpoch);
    QVERIFY(afterDispatch->identity==initialProductEpoch->identity);
    QVERIFY(!PreviewAdmission::still_current(
        controllers,fanout,*currentDispatchedPreview.value()));
    QVERIFY(ui.can_export());

    // A fresh confirmed Export into an already-published WAV must fail
    // without overwriting the first verified output or losing the M17
    // Master. A failed job still requires explicit ACK to release consent.
    const auto collisionPath=directory.filePath(
        QStringLiteral("m18-product-authorized-%1.wav")
            .arg(static_cast<int>(audio::WavSampleFormat::IEEE_F32)));
    const auto originalBytes=QFileInfo{collisionPath}.size();
    QVERIFY(originalBytes>0);
    auto collisionRef=platform::windows::WindowsResourceWriter::
        make_write_reference(collisionPath.toUtf8().toStdString(),
                             "m18-f32-verified-existing.wav");
    QVERIFY(collisionRef);
    QVERIFY(ui.beginExport(QUrl::fromLocalFile(collisionPath),1));
    QVERIFY(!ui.can_export());
    QTRY_VERIFY_WITH_TIMEOUT(
        action.snapshot().phase==M18PrivateAsyncExportSession::Phase::FAILED,
        30000);
    QVERIFY(action.snapshot().failure_code);
    QVERIFY(!action.snapshot().verified_file_size_bytes);
    QVERIFY(action.snapshot().verified_encoded_sha256.empty());
    QCOMPARE(QFileInfo{collisionPath}.size(),originalBytes);
    QVERIFY(!action.can_cancel());
    QVERIFY(action.can_acknowledge());
    QVERIFY(ui.can_acknowledge());
    QCOMPARE(ui.status_text(),QStringLiteral("FAILED"));
    QVERIFY(!ui.error_text().isEmpty());
    QVERIFY(ui.acknowledgeExport());
    QVERIFY(ui.can_export());
    expectedConsentEpoch+=2;
    const auto afterCollision=fanout.current_owner_snapshot();
    QVERIFY(afterCollision);
    QCOMPARE(afterCollision->epoch,expectedConsentEpoch);
    QVERIFY(afterCollision->identity==initialProductEpoch->identity);
    QVERIFY(!action.has_unacknowledged_export());
    QCOMPARE(product.capture_m18_verified_stage_for_worker(
                 *rate48.value()),verified);
    QCOMPARE(session.observed->audibleRealization.realizationId,manualId);

    // A previously verified and ACKed M17 Master is NOT permission to
    // export after a direct MANUAL DSP edit. A parameter-only Gain change
    // deliberately leaves the chain's structural revision unchanged:
    // the exact verified M17 Product generation must still be retired.
    QVERIFY(ui.can_export());
    const auto revisionBeforeParam=
        session.masteringChainState->chain().revision();
    const auto differentGain=dsp::GainParameters::create(2.25);
    QVERIFY(differentGain);
    QVERIFY(session.masteringChainState->set_gain_parameters(
        *differentGain.value()));
    QCOMPARE(session.masteringChainState->chain().revision(),
             revisionBeforeParam);
    QVERIFY(!fanout.m17_verified_epoch_current());
    QVERIFY(!ui.can_export());
    // M21 must reject an earlier real-PCM result after this very same
    // accepted DSP change, even when chain().revision() did not move.
    QVERIFY(!M21Owners::still_current(
        controllers,fanout,session.selector,*analysisOwners.value()));
    QVERIFY(!M21Owners::measure_current(
        controllers,fanout,session.selector,*analysisOwners.value(),
        app::m21_private::Column::prepared));
    // A completed worker may still hold its old valid-looking numbers;
    // the owning Qt context MUST refuse publication of this capture.
    QVERIFY(workerPrepared.value()->metrics[2].unrounded);
    const auto stalePresentation=productInbox.view_current(
        controllers,fanout,session.selector,session.gold);
    QCOMPARE(stalePresentation.columns[0]->lifecycle,
             app::m21_private::Lifecycle::stale);
    QCOMPARE(stalePresentation.columns[2]->lifecycle,
             app::m21_private::Lifecycle::stale);

    // Same checked Product readout must be revoked after parameter-only
    // DSP revision even though the structural chain revision is unchanged.
    QVERIFY(!QtReadiness::still_current(reroutedPanels,controllers,fanout,
        session.selector,session.gold,productInbox,analysisRouting));
    // Old M20 proof remains stale even if the original double samples
    // are retained in private memory.
    QVERIFY(!SpectrumProof::still_current(provenSpectrum,
        controllers,fanout,session.selector,session.gold,
        productInbox,analysisRouting));
    const auto stalePrivatePanels=QtReadiness::capture(controllers,fanout,
        session.selector,session.gold,productInbox,analysisRouting);
    QVERIFY(!stalePrivatePanels.product_ui_authorized);
    liveNativeStatus.refresh();
    QVERIFY(!liveNativeStatus.production_authorized());
    QVERIFY(!liveNativeStatus.m19().value("ready").toBool());
    QVERIFY(liveNativeStatus.m19().value(
        "privateQualityOnly").toMap().isEmpty());
    QVERIFY(!stalePrivatePanels.panels[0].value("ready").toBool());
    QVERIFY(stalePrivatePanels.panels[0]
        .value("privateQualityOnly").toMap().isEmpty());
    QVERIFY(stalePrivatePanels.panels[0].value("levels").toMap().isEmpty());
    if(stalePrivatePanels.current_product_owner)
        QCOMPARE(stalePrivatePanels.panels[0].value(
            "privateEvidenceStatus").toString(),QStringLiteral("STALE"));

    QVERIFY(!productInbox.accept_render(
        controllers,fanout,session.selector,*analysisOwners.value(),
        *workerPrepared.value())); // Late worker refused.
    QVERIFY(!M21Owners::still_current(
        controllers,fanout,session.selector,*analysisOwners.value()));
    // The stale M17 shared_ptr is still in memory, but M22 Preview may
    // not expose it after even a parameter-only accepted Gain edit.
    QVERIFY(!app::internal::m22_verified_master_preview_crop(
        controllers,fanout,verified,*selectedWindow.value()));
    QVERIFY(!PreviewAdmission::still_current(
        controllers,fanout,*admittedMasterPreview.value()));
    QVERIFY(!FullChainEpoch::still_current(
        controllers,fanout,*completeChain.value()));
    QVERIFY(!FullChainEpoch::capture(
        controllers,fanout,verified));
    QVERIFY(!PreviewAdmission::capture(
        controllers,fanout,verified,*selectedWindow.value()));
    const auto parameterOnlyStalePath=directory.filePath(
        QStringLiteral("m18-stale-parameter-only-master.wav"));
    QVERIFY(!ui.beginExport(
        QUrl::fromLocalFile(parameterOnlyStalePath),1));
    QVERIFY(!QFileInfo::exists(parameterOnlyStalePath));
    QVERIFY(!action.has_unacknowledged_export());
    const auto gain=session.masteringChainState->gain_instance_id();
    const auto oldBypass=session.masteringChainState->is_bypassed(gain);
    QVERIFY(oldBypass);
    QVERIFY(session.masteringChainState->set_user_bypass(
        gain,!(*oldBypass.value())));
    QVERIFY(!ui.can_export());
    const auto stalePath=directory.filePath(
        QStringLiteral("m18-stale-manual-revision.wav"));
    QVERIFY(!ui.beginExport(QUrl::fromLocalFile(stalePath),1));
    QVERIFY(!action.has_unacknowledged_export());
    QVERIFY(!QFileInfo::exists(stalePath));
    QVERIFY(M18ProductCompleteBinding::reconcile_after_product_mutation(
        controllers,fanout));
    QVERIFY(!ui.can_export());
    QVERIFY(!ui.beginExport(QUrl::fromLocalFile(stalePath),0));
    QVERIFY(!action.has_unacknowledged_export());
    QVERIFY(!QFileInfo::exists(stalePath));

    // The preceding M18 negative test deliberately changed MANUAL
    // bypass and retired its old PCM. Before beginning the independent
    // M21 cache test, construct a NEW authentic full PROCESSED using the
    // current chain and typed bindings, then publish it via the real
    // selector/M18 authority. Never use an old render from a stale
    // structural revision as a "current" M21 fixture.
    auto refreshedManual=renderManual(
        session.masteringChainState->chain(),
        session.masteringChainState->execution_bindings());
    QVERIFY2(refreshedManual,refreshedManual?"":refreshedManual.error()->message().c_str());
    const auto refreshedPublication=session.selector.set_processed_realization(
        std::move(*refreshedManual.value()));
    QVERIFY2(refreshedPublication,refreshedPublication?""
        :refreshedPublication.error()->message().c_str());
    const auto acceptedCurrentManual=
        session.selector.processed_realization_snapshot();
    QVERIFY(acceptedCurrentManual);
    QCOMPARE(acceptedCurrentManual->chain_revision(),
             session.masteringChainState->chain().revision());
    const auto currentManualId=session.selector.processed_realization_id();
    QVERIFY(currentManualId);
    QVERIFY(currentManualId->value>manualId->value);
    const auto currentDevice=session.observed->snapshot();
    QVERIFY(currentDevice);
    QCOMPARE(currentDevice.value()->audibleRealization.realizationId,
             currentManualId);
    QCOMPARE(currentDevice.value()->duration,
             std::optional{*frames.value()});

    // Real selected-REFERENCE-only replacement: reuse the genuine
    // independently computed PREPARED/PROCESSED PCM M19+M20 evidence,
    // while keeping the new Gold metrics MISSING until its own worker
    // measures the actual newly selected WAV. A change to DSP even with
    // the same chain structural revision must NEVER use this shortcut.
    const auto refA=wav(directory,
        QStringLiteral("m21-ref-cache-a.wav"),31,48000U,1024U);
    const auto refB=wav(directory,
        QStringLiteral("m21-ref-cache-b.wav"),47,48000U,1024U);
    QVERIFY(!refA.isEmpty()&&!refB.isEmpty());
    session.gold.selectGold(QUrl::fromLocalFile(refA));
    QVERIFY2(session.gold.has_gold(),
             session.gold.error_message().toUtf8().constData());
    auto firstReference=M21Owners::capture_gold(
        controllers,fanout,session.selector,session.gold);
    auto samePcm=M21Owners::capture(
        controllers,fanout,session.selector);
    QVERIFY(firstReference&&samePcm);
    // Same-epoch independence: a PROCESSED handoff cannot invalidate
    // PREPARED solely because its sibling pointer/RealizationId changed.
    // No fabricated FFT/level values are involved in these identity checks.
    using M21Column=app::m21_private::Column;
    auto siblingChanged=*samePcm.value();
    siblingChanged.processed.reset();
    siblingChanged.processed_realization_id.reset();
    QVERIFY(M21Owners::same_render_observation(
        *samePcm.value(),siblingChanged,M21Column::prepared));
    QVERIFY(!M21Owners::same_render_observation(
        *samePcm.value(),siblingChanged,M21Column::processed));
    // A parameter-only mutation is not a ProcessingChain structural
    // revision. It must be irrelevant to PREPARED, not PROCESSED.
    QVERIFY(!samePcm.value()->manual_bindings.empty());
    auto paramsChanged=*samePcm.value();
    paramsChanged.manual_bindings.clear();
    QVERIFY(M21Owners::same_render_observation(
        *samePcm.value(),paramsChanged,M21Column::prepared));
    QVERIFY(!M21Owners::same_render_observation(
        *samePcm.value(),paramsChanged,M21Column::processed));
    // REFERENCE is independent of a different SOURCE/chain epoch; only
    // a new Gold selection or resource/format can invalidate its numbers.
    auto unrelatedEpoch=*firstReference.value();
    ++unrelatedEpoch.owner.epoch;
    QVERIFY(M21Owners::same_gold_observation(
        *firstReference.value(),unrelatedEpoch));
    auto newSelection=unrelatedEpoch;
    ++newSelection.selection_revision;
    QVERIFY(!M21Owners::same_gold_observation(
        *firstReference.value(),newSelection));
    auto saturatedSelection=*firstReference.value();
    saturatedSelection.selection_revision=
        (std::numeric_limits<std::uint64_t>::max)();
    QVERIFY(!M21Owners::same_gold_observation(
        saturatedSelection,saturatedSelection));
    const auto firstReferenceNumbers=M21Owners::measure_gold_worker(
        *firstReference.value());
    const auto preparedNumbers=M21Owners::measure_render_worker(
        *samePcm.value(),app::m21_private::Column::prepared);
    const auto processedNumbers=M21Owners::measure_render_worker(
        *samePcm.value(),app::m21_private::Column::processed);
    QVERIFY2(firstReferenceNumbers,
             firstReferenceNumbers?"":firstReferenceNumbers.error()->message().c_str());
    QVERIFY2(preparedNumbers,
             preparedNumbers?"":preparedNumbers.error()->message().c_str());
    QVERIFY2(processedNumbers,
             processedNumbers?"":processedNumbers.error()->message().c_str());
    app::internal::M21ProductPublicationInbox referenceCache;
    QVERIFY(referenceCache.accept_render(
        controllers,fanout,session.selector,*samePcm.value(),
        *preparedNumbers.value()));
    QVERIFY(referenceCache.accept_render(
        controllers,fanout,session.selector,*samePcm.value(),
        *processedNumbers.value()));
    QVERIFY(referenceCache.accept_gold(
        controllers,fanout,session.selector,session.gold,
        *firstReference.value(),*firstReferenceNumbers.value()));
    const auto originalCacheEpoch=fanout.current_owner_snapshot();
    QVERIFY(originalCacheEpoch);
    // Same user workflow as physical Windows M19-M21: load REFERENCE B,
    // without any SOURCE or DSP mutation between file selections.
    session.gold.selectGold(QUrl::fromLocalFile(refB));
    QVERIFY2(session.gold.has_gold(),
             session.gold.error_message().toUtf8().constData());
    const auto secondReference=M21Owners::capture_gold(
        controllers,fanout,session.selector,session.gold);
    QVERIFY(secondReference);
    const auto afterReference=fanout.current_owner_snapshot();
    QVERIFY(afterReference);
    QCOMPARE(afterReference->epoch,originalCacheEpoch->epoch+1);
    QCOMPARE(afterReference->identity.master_generation,
             originalCacheEpoch->identity.master_generation+1);
    // Old Product snapshots are STALE until rechecked and republished.
    const auto staleBeforeReuse=referenceCache.view_current(
        controllers,fanout,session.selector,session.gold);
    QCOMPARE(staleBeforeReuse.columns[0]->lifecycle,
             app::m21_private::Lifecycle::stale);
    QCOMPARE(staleBeforeReuse.columns[2]->lifecycle,
             app::m21_private::Lifecycle::stale);
    const auto recycled=referenceCache.rebind_unchanged_independent_scopes(
        controllers,fanout,session.selector,session.gold);
    QVERIFY(recycled[0]&&!recycled[1]&&recycled[2]);
    // Separate live Product inbox models an analysis that finished WHILE
    // REFERENCE was changed. Reuse genuine completed observations through
    // the new epoch without re-running their M16/M19/M20 calculations.
    app::internal::M21ProductPublicationInbox inflightCache;
    QVERIFY(inflightCache.accept_completed_unchanged_render(
        controllers,fanout,session.selector,
        *samePcm.value(),*preparedNumbers.value()));
    QVERIFY(inflightCache.accept_completed_unchanged_render(
        controllers,fanout,session.selector,
        *samePcm.value(),*processedNumbers.value()));
    QVERIFY(!inflightCache.accept_completed_unchanged_gold(
        controllers,fanout,session.selector,session.gold,
        *firstReference.value(),*firstReferenceNumbers.value()));
    const auto savedInFlight=inflightCache.view_current(
        controllers,fanout,session.selector,session.gold);
    QCOMPARE(savedInFlight.columns[0]->lifecycle,
             app::m21_private::Lifecycle::current);
    QCOMPARE(savedInFlight.columns[2]->lifecycle,
             app::m21_private::Lifecycle::current);
    QCOMPARE(savedInFlight.columns[0]->metrics[0].unrounded,
             preparedNumbers.value()->metrics[0].unrounded);
    const auto afterReuse=referenceCache.view_current(
        controllers,fanout,session.selector,session.gold);
    QCOMPARE(afterReuse.columns[0]->lifecycle,
             app::m21_private::Lifecycle::current);
    QCOMPARE(afterReuse.columns[2]->lifecycle,
             app::m21_private::Lifecycle::current);
    QCOMPARE(afterReuse.columns[1]->lifecycle,
             app::m21_private::Lifecycle::stale); // New Gold not measured
    QCOMPARE(afterReuse.columns[0]->generation_token,
             afterReference->epoch);
    QCOMPARE(afterReuse.columns[2]->generation_token,
             afterReference->epoch);
    QCOMPARE(afterReuse.columns[0]->metrics[0].unrounded,
             preparedNumbers.value()->metrics[0].unrounded);
    QCOMPARE(afterReuse.columns[2]->metrics[5].unrounded,
             processedNumbers.value()->metrics[5].unrounded);
    // Physical Qt readout: a new REFERENCE invalidates only its own
    // cells; PREPARED and PROCESSED Sample Peak must stay visible.
    app::M21ProductStatusViewModel actualNumericUi{
        controllers,fanout,session.selector,session.gold,referenceCache};
    const auto afterReferenceUi=actualNumericUi.analysis_readouts()
        .value("m21Rows").toList();
    QCOMPARE(afterReferenceUi.size(),qsizetype{9});
    const auto samplePeakAfterRef=afterReferenceUi.at(2).toMap();
    QVERIFY(samplePeakAfterRef.value("prepared").isValid());
    QVERIFY(samplePeakAfterRef.value("processed").isValid());
    QVERIFY(!samplePeakAfterRef.value("reference").isValid());
    QVERIFY(!samplePeakAfterRef.value("deltaPrepared").isValid());
    QVERIFY(!samplePeakAfterRef.value("deltaProcessed").isValid());
    const auto noDuplicate=referenceCache.rebind_unchanged_independent_scopes(
        controllers,fanout,session.selector,session.gold);
    QVERIFY(!noDuplicate[0]&&!noDuplicate[1]&&!noDuplicate[2]);
    // A real parameter-only DSP mutation must retire PROCESSED, but its
    // exact original PREPARED PCM and independently selected Gold WAV
    // still have the same measurements. First measure the NEW Gold B;
    // its old A measurement is never reused.
    const auto measuredRefB=M21Owners::measure_gold_worker(
        *secondReference.value());
    QVERIFY(measuredRefB);
    QVERIFY(referenceCache.accept_gold(
        controllers,fanout,session.selector,session.gold,
        *secondReference.value(),*measuredRefB.value()));
    const auto refRevision=session.gold.selection_revision();
    QVERIFY(refRevision>0);
    const auto gainAgain=dsp::GainParameters::create(-1.75);
    const auto gainTwice=dsp::GainParameters::create(-1.50);
    QVERIFY(gainAgain&&gainTwice);
    const auto priorParamEpoch=fanout.current_owner_snapshot();
    QVERIFY(priorParamEpoch);
    const auto structuralRevision=
        session.masteringChainState->chain().revision();
    QVERIFY(session.masteringChainState->set_gain_parameters(
        *gainAgain.value()));
    QVERIFY(session.masteringChainState->set_gain_parameters(
        *gainTwice.value()));
    const auto afterTwoDspMutations=fanout.current_owner_snapshot();
    QVERIFY(afterTwoDspMutations);
    QVERIFY(afterTwoDspMutations->epoch>=priorParamEpoch->epoch+2);
    QCOMPARE(session.masteringChainState->chain().revision(),
             structuralRevision);
    // The prior PROCESSED cannot be re-published with stale audio even
    // if a worker happened to complete after these two parameter edits.
    QVERIFY(!inflightCache.accept_completed_unchanged_render(
        controllers,fanout,session.selector,
        *samePcm.value(),*processedNumbers.value()));
    // Forged/incorrect old worker resource identity MUST NOT be
    // rewritten into a legitimate current REFERENCE identity. Reject
    // before consuming the current publisher generation.
    auto wrongGoldWorker=*measuredRefB.value();
    wrongGoldWorker.resource_identity="gold-file-generation:alien";
    QVERIFY(!inflightCache.accept_completed_unchanged_gold(
        controllers,fanout,session.selector,session.gold,
        *secondReference.value(),wrongGoldWorker));
    // Unchanged independent Gold B remains valid across the DSP edit.
    QVERIFY(inflightCache.accept_completed_unchanged_gold(
        controllers,fanout,session.selector,session.gold,
        *secondReference.value(),*measuredRefB.value()));
    // A parameter-only edit intentionally does NOT increment the
    // ProcessingChain structural revision. Compare the actual typed
    // DSP bindings, otherwise the old PROCESSED is incorrectly recycled.
    const auto afterDSPChange=referenceCache.view_current(
        controllers,fanout,session.selector,session.gold);
    QCOMPARE(afterDSPChange.columns[0]->lifecycle,
             app::m21_private::Lifecycle::stale);
    QCOMPARE(afterDSPChange.columns[1]->lifecycle,
             app::m21_private::Lifecycle::stale);
    QCOMPARE(afterDSPChange.columns[2]->lifecycle,
             app::m21_private::Lifecycle::stale);
    const auto selective=referenceCache.rebind_unchanged_independent_scopes(
        controllers,fanout,session.selector,session.gold);
    QVERIFY(selective[0] &&selective[1] &&!selective[2]);
    const auto stillMeasured=referenceCache.view_current(
        controllers,fanout,session.selector,session.gold);
    QCOMPARE(stillMeasured.columns[0]->lifecycle,
             app::m21_private::Lifecycle::current);
    QCOMPARE(stillMeasured.columns[1]->lifecycle,
             app::m21_private::Lifecycle::current);
    QCOMPARE(stillMeasured.columns[2]->lifecycle,
             app::m21_private::Lifecycle::stale);
    const auto afterDspUi=actualNumericUi.analysis_readouts()
        .value("m21Rows").toList();
    QCOMPARE(afterDspUi.size(),qsizetype{9});
    const auto samplePeakAfterDsp=afterDspUi.at(2).toMap();
    QVERIFY(samplePeakAfterDsp.value("prepared").isValid());
    QVERIFY(samplePeakAfterDsp.value("reference").isValid());
    QVERIFY(!samplePeakAfterDsp.value("processed").isValid());
    QVERIFY(samplePeakAfterDsp.value("deltaPrepared").isValid());
    QVERIFY(!samplePeakAfterDsp.value("deltaProcessed").isValid());
    QCOMPARE(stillMeasured.columns[0]->metrics[0].unrounded,
             preparedNumbers.value()->metrics[0].unrounded);
    QCOMPARE(stillMeasured.columns[1]->metrics[0].unrounded,
             measuredRefB.value()->metrics[0].unrounded);
    const auto avoidDuplicate=referenceCache.rebind_unchanged_independent_scopes(
        controllers,fanout,session.selector,session.gold);
    QVERIFY(!avoidDuplicate[0]&&!avoidDuplicate[1]&&!avoidDuplicate[2]);

    // Reselecting even the SAME reference path must have a different
    // selection revision, so it is never recycled as unchanged content.
    session.gold.selectGold(QUrl::fromLocalFile(refB));
    QVERIFY(session.gold.has_gold());
    QVERIFY(session.gold.selection_revision()>refRevision);
    const auto rejectSamePath=referenceCache.rebind_unchanged_independent_scopes(
        controllers,fanout,session.selector,session.gold);
    // SOURCE PCM still has the same immutable owner; the SAME-PATH
    // REFERENCE is deliberately a new selection and must be measured.
    QVERIFY(rejectSamePath[0]&&!rejectSamePath[1]&&!rejectSamePath[2]);
    const auto afterSamePath=referenceCache.view_current(
        controllers,fanout,session.selector,session.gold);
    QCOMPARE(afterSamePath.columns[0]->lifecycle,
             app::m21_private::Lifecycle::current);
    QCOMPARE(afterSamePath.columns[1]->lifecycle,
             app::m21_private::Lifecycle::stale);
    QCOMPARE(afterSamePath.columns[2]->lifecycle,
             app::m21_private::Lifecycle::stale);
}

void ProjectSessionTest::
m22LiveProductCrossRateQ0M17PreviewFullExportAndRevocation()
{
    // A physical SOURCE WAV and real installed Qt M18 Product, rather
    // than the compile-only M22 Product capture or a synthetic owner.
    // This test requires the frozen original Q0 bank installed in the
    // test tree. It NEVER releases private FIR coefficient bytes.
    using app::internal::M18ProductCompleteBinding;
    using app::internal::M18PrivateProductExportAction;
    using app::internal::M22ProductChainEpochCaptureCandidate;
    using app::internal::M22ProductPreviewAdmission;
    using app::internal::M22ProductVerifiedDispatch;
    using platform::windows::internal::M18ProductExportIdentity;
    using platform::windows::internal::M18ProductEpochTicketAuthority;
    using platform::windows::internal::M18OwnerMutationFanout;

    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    constexpr std::size_t kSourceFrames=4096;
    constexpr std::int64_t kOutFrames=
        (static_cast<std::int64_t>(kSourceFrames)*44100+48000-1)/48000;
    const auto sourcePath=stereo_wav_for_m22(
        directory,QStringLiteral("m22-real-stereo-source-48000.wav"),
        48000U,kSourceFrames);
    QVERIFY(!sourcePath.isEmpty());
    QFile inputBefore{sourcePath};
    QVERIFY(inputBefore.open(QIODevice::ReadOnly));
    const auto originalBytes=inputBefore.readAll();
    inputBefore.close();
    QVERIFY(!originalBytes.isEmpty());
    // Independent on-disk REFERENCE/GOLD: byte-identical contents, distinct
    // Windows file identity. Both direct and hard-link output aliases must
    // be rejected by the actual Product's exported WAV transaction.
    const auto m23GoldPath=directory.filePath(
        QStringLiteral("m23-product-REFERENCE.wav"));
    QVERIFY(QFile::copy(sourcePath,m23GoldPath));

    Session session;
    // SOURCE commits in the actual application reset defaults for the
    // incoming file. Configure the four active DSPs only AFTER that reset.
    session.source.selectSource(QUrl::fromLocalFile(sourcePath));
    QVERIFY(session.source.has_source());
    session.gold.selectGold(QUrl::fromLocalFile(m23GoldPath));
    QVERIFY(session.gold.has_gold());
    // The actual product session's installed four-module chain must be
    // exercised, not four manually synthesized test-only DSP instances.
    // Fixed Input Gain stays first; the remaining user-editable modules
    // keep their actual stored order (EQ -> Compressor -> Stereo/M-S).
    auto chainRegistry=dsp::ModuleRegistry::create_dsp_package_v1();
    QVERIFY(chainRegistry);
    const auto msUuid=core::Uuid::parse(
        "95000000-0000-4000-8000-000000000099");
    QVERIFY(msUuid);
    const auto msId=dsp::ModuleInstanceId::from_uuid(*msUuid.value());
    QVERIFY(msId);
    const auto msParameters=dsp::StereoMsParameters::create(
        -2.0,4.0,false,dsp::MonoBassMode::LR12,145.0,40.0);
    QVERIFY(msParameters);
    const auto fourModule=app::MasteringChainState::create_with_stereo_ms(
        *chainRegistry.value(),session.chainId,
        session.gainId,session.eqId,session.compId,
        *msId.value(),*msParameters.value(),false);
    QVERIFY(fourModule);
    *session.masteringChainState=std::move(*fourModule.value());
    const auto gain=dsp::GainParameters::create(-4.5);
    QVERIFY(gain);
    QVERIFY(session.masteringChainState->set_gain_parameters(*gain.value()));
    const auto eqBandUuid=core::Uuid::parse(
        "95000000-0000-4000-8000-000000000098");
    QVERIFY(eqBandUuid);
    const auto eqBand=dsp::EqBandParameters::create(
        *eqBandUuid.value(),true,dsp::EqFilterType::BELL,
        dsp::EqRouting::STEREO,dsp::BellPayload{830.0,2.75,0.8});
    QVERIFY(eqBand);
    const auto eqParameters=dsp::ParametricEqParameters::create(
        {*eqBand.value()});
    QVERIFY(eqParameters);
    QVERIFY(session.masteringChainState->set_parametric_eq_parameters(
        *eqParameters.value()));
    const auto compParameters=dsp::CompressorParameters::create(
        dsp::CompressorDetectorMode::RMS,
        dsp::CompressorChannelLink::LINKED_MAX,
        -22.0,2.0,6.0,15.0,160.0,40.0,5.0,100.0,0.0);
    QVERIFY(compParameters);
    QVERIFY(session.masteringChainState->set_compressor_parameters(
        *compParameters.value()));
    QVERIFY(session.masteringChainState->set_user_bypass(
        session.compId,false));
    QVERIFY(session.masteringChainState->set_user_bypass(
        *msId.value(),false));
    QCOMPARE(session.masteringChainState->module_count(),std::size_t{4});
    QCOMPARE(session.masteringChainState->execution_bindings().size(),
             std::size_t{4});
    QCOMPARE(session.source.sample_rate_hz(),qint64{48000});
    QCOMPARE(session.source.frame_count(),qint64{kSourceFrames});
    QCOMPARE(session.source.channel_count(),2);
    QCOMPARE(session.masteringChainState->chain().instances().size(),
             std::size_t{4});
    session.transport.set_pcm_prepare_handler(
        [&session](audio::AudioBufferView view,
            std::shared_ptr<const void> lease,
            std::optional<core::RealizationId> id)->core::Status {
            if(!lease||!id)
                return core::Status::failure(core::Error{
                    core::ErrorCode::InvalidState,
                    "M22_TEST_REQUIRES_ACTUAL_MANUAL_OWNER"});
            session.observed->state=core::PlaybackState::STOPPED;
            session.observed->position=view.absolute_start_frame();
            session.observed->duration=view.frame_count();
            session.observed->loop.reset();
            session.observed->audibleRealization={
                core::AudibleHandoffPhase::NEW,id};
            return core::Status::success();
        });

    auto registry=dsp::ModuleRegistry::create_dsp_package_v1();
    auto rate48=core::SampleRate::create(48000);
    auto rate44=core::SampleRate::create(44100);
    auto sourceFrames=core::FrameCount::create(
        static_cast<std::int64_t>(kSourceFrames));
    auto block=core::FrameCount::create(128);
    QVERIFY(registry&&rate48&&rate44&&sourceFrames&&block);
    auto ref=platform::windows::WindowsResourceReader::make_read_reference(
        sourcePath.toUtf8().toStdString(),"m22-real-stereo-source-48000.wav");
    QVERIFY(ref);
    auto file=platform::windows::WindowsResourceReader::open_read_only(
        *ref.value());
    QVERIFY(file);
    auto decoder=audio::WavReader::open(std::move(*file.value()));
    QVERIFY(decoder);
    auto format=decoder.value()->get()->info().audio_format();
    auto sourcePcm=audio::AudioBuffer::create(
        format,audio::FrameDomainId::SOURCE_PROCESSING_RATE,
        core::FrameIndex{0},*sourceFrames.value());
    QVERIFY(sourcePcm);
    auto read=decoder.value()->get()->read_frames(
        core::FrameIndex{0},sourcePcm.value()->mutable_view());
    QVERIFY(read);
    QCOMPARE(*read.value(),*sourceFrames.value());
    QVERIFY(decoder.value()->get()->close());

    auto neutral=dsp::ProcessingChain::create(
        *registry.value(),{dsp::ProcessingStage::MASTER,
                           dsp::ChainSegment::MANUAL});
    QVERIFY(neutral);
    const auto renderManual=[&](const dsp::ProcessingChain& chain,
        std::vector<dsp::ModuleExecutionBinding> bindings)
        ->core::Result<render::RenderResult> {
        auto request=render::RenderRequest::create(
            sourcePcm.value()->view(),
            sourcePcm.value()->view().absolute_range(),
            chain,std::move(bindings),*block.value());
        if(!request)return core::Result<render::RenderResult>::failure(
            *request.error());
        return render::render_preview(*request.value(),*registry.value());
    };
    // M23: inject nonfinite samples through the ACTUAL four-DSP Product
    // manual chain before any verified M17 Product stage can be minted.
    // These input failures must remain failed statuses, never a PREVIEW
    // or a stale successful FULL output, and may not mutate physical Source.
    auto mutableSource=sourcePcm.value()->mutable_view().channel(0);
    QVERIFY(mutableSource);
    const double originalFirst=(*mutableSource.value())[0];
    for(const double bad:{
        std::numeric_limits<double>::quiet_NaN(),
        std::numeric_limits<double>::infinity(),
        -std::numeric_limits<double>::infinity()}) {
        (*mutableSource.value())[0]=bad;
        const auto rejected=renderManual(
            session.masteringChainState->chain(),
            session.masteringChainState->execution_bindings());
        QVERIFY(!rejected);
        QVERIFY(rejected.error()!=nullptr);
        QCOMPARE(rejected.error()->code(),
                 core::ErrorCode::InvalidAudioSample);
        // No Selector::set_processed_realization on the error path:
        // real Product verification only accepts an actual published result.
        QVERIFY(!session.selector.processed_realization_snapshot());
    }
    (*mutableSource.value())[0]=originalFirst;
    auto prepared=renderManual(*neutral.value(),{});
    auto processed=renderManual(
        session.masteringChainState->chain(),
        session.masteringChainState->execution_bindings());
    QVERIFY(prepared&&processed);
    // Real registry execution proved all FOUR product manual modules active
    // and in the actual preserved chain order. M17 runs only after them.
    QCOMPARE(processed.value()->signatures().size(),std::size_t{4});
    const auto& signatures=processed.value()->signatures();
    QCOMPARE(signatures[0].instance_id,session.gainId);
    QCOMPARE(signatures[1].instance_id,session.eqId);
    QCOMPARE(signatures[2].instance_id,session.compId);
    QCOMPARE(signatures[3].instance_id,*msId.value());
    for(const auto& signature:signatures)
        QCOMPARE(signature.disposition,
                 render::ModuleExecutionDisposition::PROCESSED);
    QVERIFY(processed.value()->compressor_telemetry_sidecar().has_value());
    QCOMPARE(processed.value()->stereo_ms_stage_output_sidecars().size(),
             std::size_t{1});
    QVERIFY(session.selector.set_prepared_realization(
        std::move(*prepared.value())));
    QVERIFY(session.selector.set_processed_realization(
        std::move(*processed.value())));
    QVERIFY(session.selector.switch_to(app::AuditionTarget::PROCESSED));
    QVERIFY(session.selector.processed_realization_snapshot());

    app::MasterOutputRateState outputRate;
    outputRate.source_committed(48000);
    outputRate.set_original_q0_family_ready(true);
    QVERIFY(outputRate.choose_master_rate(44100));
    QCOMPARE(outputRate.master_rate_hz(),qint64{44100});
    session.project.set_master_output_rate_state(&outputRate);
    install_m18_checked_source_dispatch(session,outputRate);

    const auto limiterId=dsp::ModuleInstanceId::from_uuid(
        *core::Uuid::parse(
            "c4000000-0000-4000-8000-000000000018").value());
    QVERIFY(limiterId);
    auto terminal=app::TerminalLimiterState::create_default(
        *registry.value(),*limiterId.value());
    QVERIFY(terminal);
    QVERIFY(terminal.value()->set_user_bypass(false));
    app::TerminalCandidateGate candidates;
    app::TerminalAudioSessionGate device{
        candidates,*session.observed,
        [](audio::AudioBufferView,std::shared_ptr<const void>,
           core::RealizationId)->core::Status {
            return core::Status::failure(core::Error{
                core::ErrorCode::InvalidState,
                "M22_CROSS_RATE_MASTER_MAY_NOT_INSTALL_DEVICE"});
        }};
    app::TerminalPrivatePublicationCoordinator publisher{
        candidates,device,session.transport,
        [&session](auto p,auto m,auto id){
            return session.selector.reserve_private_terminal_realization_id(
                std::move(p),std::move(m),id);
        }};
    app::TerminalPrivateRenderController renderer{
        candidates,*terminal.value(),
        [&session]{return session.selector.prepared_realization_snapshot();},
        [&session]{return session.selector.processed_realization_snapshot();},
        [&session]{return session.selector.processed_realization_id();},
        [&session]{return session.masteringChainState->chain();}};
    const auto originalQ0Root=std::filesystem::path{RGSML_M22_SOURCE_DIR}
        /"resources"/"fir";
    renderer.set_original_q0_fir_root(originalQ0Root);
    QVERIFY2(renderer.full_original_q0_family_ready(),
        "Missing genuine complete SHA-authenticated original Q0 FIR bank");
    app::TerminalPrivateProductSession product{
        renderer,publisher,candidates,session.transport,
        [&session]{return session.selector.prepared_realization_snapshot();},
        [&session]{return session.selector.processed_realization_snapshot();},
        [&session]{return session.selector.processed_realization_id();},
        [&session]{return session.region.region();},
        [&session]{return session.selector.active_target()
                         ==app::AuditionTarget::PROCESSED;}};
    const M18ProductExportIdentity identity{
        991U,992U,993U,session.masteringChainState->chain().revision(),
        44100U,outputRate.rate_revision()};
    auto owner=std::make_shared<M18ProductEpochTicketAuthority>(
        71U,identity);
    M18OwnerMutationFanout fanout{owner,71U,identity};
    app::internal::M18ProductUpstreamBinding::Controllers upstream{
        session.project,session.source,outputRate,
        *session.masteringChainState,session.selector,session.region,
        session.gold,*terminal.value()};
    M18ProductCompleteBinding::Controllers bound{
        upstream,product,candidates};
    QVERIFY(M18ProductCompleteBinding::preflight(bound,fanout));
    QVERIFY(M18ProductCompleteBinding::bind(bound,fanout));
    QVERIFY(!M18ProductCompleteBinding::can_offer_verified_master(
        bound,fanout));

    // Actual app M17 worker executes source-rate manual -> original Q0
    // 48000 to 44100 -> active M17 -> M16 global check. No test factory
    // may fabricate a verified M17 stage or a Product permission.
    const auto begin=product.request_private(*rate44.value(),true);
    QVERIFY2(begin,begin?"":begin.error()->message().c_str());
    QTRY_COMPARE_WITH_TIMEOUT(product.status(),
        QStringLiteral("READY_TO_INSTALL"),30000);
    const auto verified=product.capture_m18_verified_stage_for_worker(
        *rate44.value());
    QVERIFY(verified);
    QVERIFY(M18ProductCompleteBinding::can_offer_verified_master(
        bound,fanout));
    QVERIFY(!verified->rendered.terminal.checked.terminal.bypassed);
    QVERIFY(verified->rendered.terminal.checked.final_check.has_value());
    QCOMPARE(verified->rendered.output_rate.value(),std::int64_t{44100});
    QCOMPARE(verified->rendered.programme_frames.value(),
             std::int64_t{kSourceFrames});
    const auto full=verified->rendered.terminal.checked.terminal
        .compensated_pcm.view();
    QCOMPARE(full.frame_count().value(),kOutFrames);
    QCOMPARE(full.format().sample_rate().value(),std::int64_t{44100});
    QCOMPARE(full.format().channel_count(),std::size_t{2});
    QCOMPARE(full.timebase().frame_domain_id(),
             audio::FrameDomainId::OUTPUT_RATE);

    const auto provenance=M22ProductChainEpochCaptureCandidate::capture(
        bound,fanout,verified);
    QVERIFY2(provenance,provenance?"":provenance.error()->message().c_str());
    QVERIFY(!provenance.value()->authorizes_release());
    QVERIFY(provenance.value()->immutable_chain_witness.used_original_q0);
    QCOMPARE(provenance.value()->immutable_chain_witness.manual_source_hz,
             std::int64_t{48000});
    QCOMPARE(provenance.value()->immutable_chain_witness.final_master_hz,
             std::int64_t{44100});
    QCOMPARE(provenance.value()->immutable_chain_witness.complete_source_frames,
             std::int64_t{kSourceFrames});
    QCOMPARE(provenance.value()->immutable_chain_witness.actual_master_frames,
             kOutFrames);
    QVERIFY(!provenance.value()->immutable_chain_witness
                 .frozen_original_q0_sha256.empty());
    QVERIFY(M22ProductChainEpochCaptureCandidate::still_current(
        bound,fanout,*provenance.value()));
    // The M22 window planner is now derived from the SAME real native
    // checked 44.1-kHz Master, with exact source/output EOS and original
    // authenticated Q0 SHA, never an inferred clock or fixture label.
    m22_private::RealFullOutputPlanFailure nativeFailure{};
    const auto nativePlan=m22_private::observe_real_full_output_plan_candidate(
        verified->rendered,m22_private::Mode::PREVIEW,
        m22_private::Window{97,913},nativeFailure);
    QVERIFY(nativePlan);
    QCOMPARE(nativeFailure,m22_private::RealFullOutputPlanFailure::NONE);
    QVERIFY(!nativePlan->authorizes_release());
    QVERIFY(nativePlan->clock.uses_final_src());
    QCOMPARE(nativePlan->clock.declaration().source_processing_hz,
             std::uint32_t{48000});
    QCOMPARE(nativePlan->clock.declaration().output_hz,
             std::uint32_t{44100});
    QCOMPARE(nativePlan->clock.declaration().source_processing_frames,
             std::uint64_t{kSourceFrames});
    QCOMPARE(nativePlan->clock.declaration().declared_full_output_frames,
             static_cast<std::uint64_t>(kOutFrames));
    QCOMPARE(nativePlan->original_q0.pinned_sha256,
             provenance.value()->immutable_chain_witness
                 .frozen_original_q0_sha256);
    QCOMPARE(nativePlan->output.required_source_true_eos,
             std::uint64_t{kSourceFrames});
    QCOMPARE(nativePlan->output.required_output_true_eos,
             static_cast<std::uint64_t>(kOutFrames));
    QCOMPARE(nativePlan->output.absolute_dither_first,std::uint64_t{97});
    const auto window=core::FrameRange::create(
        core::FrameIndex{97},core::FrameIndex{913});
    QVERIFY(window);
    const auto preview=M22ProductVerifiedDispatch::begin_preview(
        bound,fanout,verified,*window.value());
    QVERIFY2(preview,preview?"":preview.error()->message().c_str());
    QVERIFY(M22ProductPreviewAdmission::still_current(
        bound,fanout,*preview.value()));
    QCOMPARE(preview.value()->crop.frame_count().value(),std::int64_t{816});
    QCOMPARE(preview.value()->crop.absolute_start_frame().value(),
             std::int64_t{97});
    for(std::size_t channel=0;channel<full.format().channel_count();++channel) {
        const auto whole=full.channel(channel);
        const auto part=preview.value()->crop.channel(channel);
        QVERIFY(whole&&part);
        QCOMPARE(part.value()->data(),whole.value()->data()+97);
        for(std::size_t i=0;i<part.value()->size();++i)
            QCOMPARE(std::bit_cast<std::uint64_t>((*part.value())[i]),
                     std::bit_cast<std::uint64_t>((*whole.value())[i+97]));
    }
    // Output-rate windows are checked against the REAL verified length,
    // including the native Final SRC EOS rather than SOURCE's 4096 frames.
    const auto finalSample=core::FrameRange::create(
        core::FrameIndex{kOutFrames-1},core::FrameIndex{kOutFrames});
    QVERIFY(finalSample);
    const auto tail=M22ProductVerifiedDispatch::begin_preview(
        bound,fanout,verified,*finalSample.value());
    QVERIFY(tail);
    QCOMPARE(tail.value()->crop.frame_count().value(),std::int64_t{1});
    const auto beyond=core::FrameRange::create(
        core::FrameIndex{kOutFrames-1},core::FrameIndex{kOutFrames+1});
    QVERIFY(beyond);
    QVERIFY(!M22ProductVerifiedDispatch::begin_preview(
        bound,fanout,verified,*beyond.value()));
    const auto negative=core::FrameRange::create(
        core::FrameIndex{-1},core::FrameIndex{10});
    QVERIFY(negative);
    QVERIFY(!M22ProductVerifiedDispatch::begin_preview(
        bound,fanout,verified,*negative.value()));
    bool rejectedWorker=false;
    std::thread background([&]{
        rejectedWorker=
            !M22ProductChainEpochCaptureCandidate::capture(
                bound,fanout,verified)
            &&!M22ProductPreviewAdmission::capture(
                bound,fanout,verified,*window.value())
            &&!M22ProductChainEpochCaptureCandidate::still_current(
                bound,fanout,*provenance.value());
    });
    background.join();
    QVERIFY(rejectedWorker);

    M18PrivateProductExportAction exporter{bound,fanout};
    app::M18ProductExportViewModel exportUi{exporter,bound};
    QCOMPARE(exportUi.diagnostic_summary(),QString{});
    // M23 real Product FULL rejection against selected REFERENCE/GOLD,
    // including a second pathname to its same Windows file identity.
    const auto m23AliasPath=directory.filePath(
        QStringLiteral("m23-product-REFERENCE-hardlink.wav"));
    const auto goldNative=QDir::toNativeSeparators(m23GoldPath);
    const auto aliasNative=QDir::toNativeSeparators(m23AliasPath);
    QVERIFY(::CreateHardLinkW(
        reinterpret_cast<LPCWSTR>(aliasNative.utf16()),
        reinterpret_cast<LPCWSTR>(goldNative.utf16()),nullptr)!=FALSE);
    const auto readBytes=[](const QString& path) {
        QFile file{path};
        if(!file.open(QIODevice::ReadOnly))return QByteArray{};
        return file.readAll();
    };
    for(const auto& rejectedPath:{m23GoldPath,m23AliasPath}) {
        const auto deniedRef=platform::windows::WindowsResourceWriter::
            make_write_reference(rejectedPath.toUtf8().toStdString(),
                QFileInfo{rejectedPath}.fileName().toUtf8().toStdString());
        QVERIFY(deniedRef);
        QVERIFY(M22ProductVerifiedDispatch::begin_full(
            bound,fanout,exporter,verified,*deniedRef.value(),
            audio::WavSampleFormat::IEEE_F32,std::nullopt,
            terminal.value()->parameters().ceiling_db_tp(),true));
        QTRY_VERIFY_WITH_TIMEOUT(exporter.snapshot().phase==
            app::internal::M18PrivateAsyncExportSession::Phase::FAILED,
            30000);
        QCOMPARE(exporter.snapshot().failure_code,
                 std::optional{core::ErrorCode::InvalidState});
        // Product read-only M23 report is derived ONLY from the observed
        // worker code, with unknown stage and no raw pathname.
        const auto visibleDiagnostic=exportUi.diagnostic_summary();
        QVERIFY(visibleDiagnostic.contains(QStringLiteral("invalid_state")));
        QVERIFY(!visibleDiagnostic.contains(m23GoldPath));
        QVERIFY(!visibleDiagnostic.contains(m23AliasPath));
        // Read-only M23 diagnostic projection from the ACTUAL Product
        // worker's terminal failure code. The worker intentionally does
        // not expose untrusted raw paths or private Error.message().
        const auto failedSnapshot=exporter.snapshot();
        const auto observedFailure=core::Status::failure(
            core::Error{*failedSnapshot.failure_code});
        const std::array failures{
            app::internal::M23FailedStatus{
                app::internal::M23Operation::EXPORT,
                app::internal::M23Stage::PREFLIGHT,&observedFailure}};
        app::internal::M23SafetyEvidence diagnosticEvidence{};
        // All safety flags stay UNKNOWN until independent byte evidence
        // is checked below; worker failure alone is not a safety proof.
        // The Project and cleanup are NOT asserted without direct proof;
        // a FAILED worker is never a positive release receipt.
        const auto diagnostic=app::internal::AlphaDiagnosticReport::
            from_failed_statuses(failures,diagnosticEvidence);
        QVERIFY(diagnostic);
        QCOMPARE(diagnostic.value()->findings().size(),std::size_t{1});
        QCOMPARE(diagnostic.value()->findings()[0].canonical_code,
                 core::ErrorCode::InvalidState);
        QVERIFY(!diagnostic.value()->safe_failure_evidence_complete());
        QVERIFY(!diagnostic.value()->authorizes_release());
        QVERIFY(!exporter.snapshot().verified_file_size_bytes);
        QCOMPARE(exporter.snapshot().verified_encoded_sha256,std::string{});
        QCOMPARE(readBytes(sourcePath),originalBytes);
        QCOMPARE(readBytes(m23GoldPath),originalBytes);
        QCOMPARE(readBytes(m23AliasPath),originalBytes);
        QVERIFY(exporter.acknowledge());
        QCOMPARE(exportUi.diagnostic_summary(),QString{});
        QVERIFY(M18ProductCompleteBinding::can_offer_verified_master(
            bound,fanout));
    }
    const auto filePath=directory.filePath(
        QStringLiteral("m22-real-output-44100-f32.wav"));
    auto destination=platform::windows::WindowsResourceWriter::
        make_write_reference(filePath.toUtf8().toStdString(),
            "m22-real-output-44100-f32.wav");
    QVERIFY(destination);
    // A current full M17 stage is not implicit consent, and its ceiling
    // cannot be rebound to an arbitrary export-time parameter.
    QVERIFY(!M22ProductVerifiedDispatch::begin_full(
        bound,fanout,exporter,verified,*destination.value(),
        audio::WavSampleFormat::IEEE_F32,std::nullopt,
        terminal.value()->parameters().ceiling_db_tp(),false));
    QVERIFY(!QFileInfo::exists(filePath));
    QVERIFY(!M22ProductVerifiedDispatch::begin_full(
        bound,fanout,exporter,verified,*destination.value(),
        audio::WavSampleFormat::IEEE_F32,std::nullopt,-2.0,true));
    QVERIFY(!QFileInfo::exists(filePath));
    QVERIFY(M22ProductVerifiedDispatch::begin_full(
        bound,fanout,exporter,verified,*destination.value(),
        audio::WavSampleFormat::IEEE_F32,std::nullopt,
        terminal.value()->parameters().ceiling_db_tp(),true));
    QVERIFY(!M22ProductChainEpochCaptureCandidate::still_current(
        bound,fanout,*provenance.value()));
    QVERIFY(!M22ProductPreviewAdmission::still_current(
        bound,fanout,*preview.value()));
    QTRY_VERIFY_WITH_TIMEOUT(exporter.snapshot().phase==
        app::internal::M18PrivateAsyncExportSession::Phase::VERIFIED_DELIVERED,
        30000);
    QCOMPARE(exporter.snapshot().encoded_frames,
             static_cast<std::uint64_t>(kOutFrames));
    QCOMPARE(exporter.snapshot().total_frames,
             static_cast<std::uint64_t>(kOutFrames));
    QVERIFY(QFileInfo::exists(filePath));

    // Independent on-disk readback: rate/format/frame count must come from
    // the WAV container, never the requested UI rate or a guessed ratio.
    auto outRef=platform::windows::WindowsResourceReader::make_read_reference(
        filePath.toUtf8().toStdString(),"m22-real-output-44100-f32.wav");
    QVERIFY(outRef);
    auto outHandle=platform::windows::WindowsResourceReader::open_read_only(
        *outRef.value());
    QVERIFY(outHandle);
    auto reader=audio::WavReader::open(std::move(*outHandle.value()));
    QVERIFY(reader);
    QCOMPARE(reader.value()->get()->info().frame_count().value(),kOutFrames);
    QCOMPARE(reader.value()->get()->info().audio_format()
                 .sample_rate().value(),std::int64_t{44100});
    QCOMPARE(reader.value()->get()->info().encoded_sample_format(),
             audio::WavSampleFormat::IEEE_F32);
    QCOMPARE(reader.value()->get()->info().audio_format().channel_count(),
             std::size_t{2});
    const auto outputFormat=reader.value()->get()->info().audio_format();
    auto outputFrameCount=core::FrameCount::create(kOutFrames);
    QVERIFY(outputFrameCount);
    auto decodedFloat=audio::AudioBuffer::create(
        outputFormat,audio::FrameDomainId::SOURCE_PROCESSING_RATE,
        core::FrameIndex{0},*outputFrameCount.value());
    QVERIFY(decodedFloat);
    const auto readFloat=reader.value()->get()->read_frames(
        core::FrameIndex{0},decodedFloat.value()->mutable_view());
    QVERIFY(readFloat);
    QCOMPARE(*readFloat.value(),*outputFrameCount.value());
    for(std::size_t channel=0;channel<full.format().channel_count();++channel) {
        const auto original=full.channel(channel);
        const auto decoded=decodedFloat.value()->view().channel(channel);
        QVERIFY(original&&decoded);
        for(std::size_t frame=0;frame<original.value()->size();++frame) {
            const auto expected=static_cast<double>(
                static_cast<float>((*original.value())[frame]));
            QCOMPARE(std::bit_cast<std::uint64_t>((*decoded.value())[frame]),
                     std::bit_cast<std::uint64_t>(expected));
        }
    }
    QVERIFY(reader.value()->get()->close());
    QFile inputAfter{sourcePath};
    QVERIFY(inputAfter.open(QIODevice::ReadOnly));
    QCOMPARE(inputAfter.readAll(),originalBytes);
    inputAfter.close();

    QVERIFY(exporter.acknowledge());
    QVERIFY(!M22ProductPreviewAdmission::still_current(
        bound,fanout,*preview.value()));
    QVERIFY(!M22ProductChainEpochCaptureCandidate::still_current(
        bound,fanout,*provenance.value()));
    const auto recaptured=M22ProductChainEpochCaptureCandidate::capture(
        bound,fanout,verified);
    QVERIFY(recaptured);
    QVERIFY(M22ProductChainEpochCaptureCandidate::still_current(
        bound,fanout,*recaptured.value()));
    // A second *independently consented* PCM24 output from this SAME
    // checked 44.1-kHz full M17 owner must use actual absolute-output
    // Philox (no preview-local reseed and no hidden second render).
    constexpr std::uint64_t pcmSeed=UINT64_C(0x1122334455667788);
    const auto pcmPath=directory.filePath(
        QStringLiteral("m22-real-output-44100-pcm24.wav"));
    auto pcmDest=platform::windows::WindowsResourceWriter::
        make_write_reference(pcmPath.toUtf8().toStdString(),
            "m22-real-output-44100-pcm24.wav");
    QVERIFY(pcmDest);
    QVERIFY(M22ProductVerifiedDispatch::begin_full(
        bound,fanout,exporter,verified,*pcmDest.value(),
        audio::WavSampleFormat::PCM_S24,pcmSeed,
        terminal.value()->parameters().ceiling_db_tp(),true));
    QVERIFY(!M22ProductChainEpochCaptureCandidate::still_current(
        bound,fanout,*recaptured.value()));
    QTRY_VERIFY_WITH_TIMEOUT(exporter.snapshot().phase==
        app::internal::M18PrivateAsyncExportSession::Phase::VERIFIED_DELIVERED,
        30000);
    QCOMPARE(exporter.snapshot().total_frames,
             static_cast<std::uint64_t>(kOutFrames));
    QCOMPARE(exporter.snapshot().encoded_frames,
             static_cast<std::uint64_t>(kOutFrames));
    auto pcmReadRef=platform::windows::WindowsResourceReader::
        make_read_reference(pcmPath.toUtf8().toStdString(),
            "m22-real-output-44100-pcm24.wav");
    QVERIFY(pcmReadRef);
    auto pcmHandle=platform::windows::WindowsResourceReader::
        open_read_only(*pcmReadRef.value());
    QVERIFY(pcmHandle);
    auto pcmReader=audio::WavReader::open(std::move(*pcmHandle.value()));
    QVERIFY(pcmReader);
    QCOMPARE(pcmReader.value()->get()->info().frame_count().value(),
             kOutFrames);
    QCOMPARE(pcmReader.value()->get()->info().encoded_sample_format(),
             audio::WavSampleFormat::PCM_S24);
    QCOMPARE(pcmReader.value()->get()->info().audio_format().channel_count(),
             std::size_t{2});
    QCOMPARE(pcmReader.value()->get()->info().audio_format()
                 .sample_rate().value(),std::int64_t{44100});
    auto decodedPcm=audio::AudioBuffer::create(
        pcmReader.value()->get()->info().audio_format(),
        audio::FrameDomainId::SOURCE_PROCESSING_RATE,
        core::FrameIndex{0},*outputFrameCount.value());
    QVERIFY(decodedPcm);
    const auto readPcm=pcmReader.value()->get()->read_frames(
        core::FrameIndex{0},decodedPcm.value()->mutable_view());
    QVERIFY(readPcm);
    QCOMPARE(*readPcm.value(),*outputFrameCount.value());
    for(std::size_t channel=0;channel<full.format().channel_count();++channel) {
        const auto original=full.channel(channel);
        const auto decoded=decodedPcm.value()->view().channel(channel);
        QVERIFY(original&&decoded);
        for(std::size_t frame=0;frame<original.value()->size();++frame) {
            const auto checkedQuantized=audio::internal::m18_quantize_pcm24(
                (*original.value())[frame],pcmSeed,
                static_cast<std::uint64_t>(frame),
                static_cast<std::uint32_t>(channel));
            QVERIFY(checkedQuantized.status==
                    audio::internal::M18CodecStatus::OK);
            const auto expected=static_cast<double>(
                checkedQuantized.code)/8388608.0;
            QCOMPARE(std::bit_cast<std::uint64_t>((*decoded.value())[frame]),
                     std::bit_cast<std::uint64_t>(expected));
        }
    }
    QVERIFY(pcmReader.value()->get()->close());
    QVERIFY(exporter.acknowledge());
    const auto afterPcm24=M22ProductChainEpochCaptureCandidate::capture(
        bound,fanout,verified);
    QVERIFY(afterPcm24);
    QVERIFY(M22ProductChainEpochCaptureCandidate::still_current(
        bound,fanout,*afterPcm24.value()));
    // No-overwrite is protected by the EXISTING M09/M18 transactional
    // writer even for genuine Final SRC Q0 PCM24, not by a new M22 writer.
    QFile pcmBefore{pcmPath};
    QVERIFY(pcmBefore.open(QIODevice::ReadOnly));
    const auto originalPcmBytes=pcmBefore.readAll();
    pcmBefore.close();
    QVERIFY(!originalPcmBytes.isEmpty());
    auto sameDest=platform::windows::WindowsResourceWriter::
        make_write_reference(pcmPath.toUtf8().toStdString(),
            "m22-real-output-44100-pcm24.wav");
    QVERIFY(sameDest);
    QVERIFY(M22ProductVerifiedDispatch::begin_full(
        bound,fanout,exporter,verified,*sameDest.value(),
        audio::WavSampleFormat::PCM_S24,pcmSeed,
        terminal.value()->parameters().ceiling_db_tp(),true));
    QTRY_VERIFY_WITH_TIMEOUT(exporter.snapshot().phase==
        app::internal::M18PrivateAsyncExportSession::Phase::FAILED,
        30000);
    QCOMPARE(exporter.snapshot().verified_encoded_sha256.size(),
             std::size_t{0});
    QFile pcmAfter{pcmPath};
    QVERIFY(pcmAfter.open(QIODevice::ReadOnly));
    QCOMPARE(pcmAfter.readAll(),originalPcmBytes);
    pcmAfter.close();
    QVERIFY(exporter.acknowledge());
    QVERIFY(!M22ProductChainEpochCaptureCandidate::still_current(
        bound,fanout,*afterPcm24.value()));
    const auto afterCollision=M22ProductChainEpochCaptureCandidate::capture(
        bound,fanout,verified);
    QVERIFY(afterCollision);
    QVERIFY(M22ProductChainEpochCaptureCandidate::still_current(
        bound,fanout,*afterCollision.value()));
    QFile sourceUnchanged{sourcePath};
    QVERIFY(sourceUnchanged.open(QIODevice::ReadOnly));
    QCOMPARE(sourceUnchanged.readAll(),originalBytes);
    sourceUnchanged.close();
    // Changing MASTER output rate is a REAL Product mutation, and MUST
    // retire previously accepted cross-rate M17 even when SOURCE persists.
    QVERIFY(outputRate.choose_master_rate(48000));
    QVERIFY(M18ProductCompleteBinding::reconcile_after_product_mutation(
        bound,fanout));
    QVERIFY(!M22ProductChainEpochCaptureCandidate::still_current(
        bound,fanout,*recaptured.value()));
    QVERIFY(!M22ProductChainEpochCaptureCandidate::still_current(
        bound,fanout,*afterPcm24.value()));
    QVERIFY(!M22ProductChainEpochCaptureCandidate::still_current(
        bound,fanout,*afterCollision.value()));
    QVERIFY(!M22ProductVerifiedDispatch::begin_preview(
        bound,fanout,verified,*window.value()));
    QVERIFY(!M18ProductCompleteBinding::can_offer_verified_master(
        bound,fanout));
    // FULL must be revoked by the *same* native/owner plan as PREVIEW.
    // No stale Final SRC can be sent to the M18 exporter after a
    // real Product MASTER-rate mutation, even with explicit consent.
    const auto staleFullPath=directory.filePath(
        QStringLiteral("m22-stale-full-after-rate-change.wav"));
    auto staleFullDestination=platform::windows::WindowsResourceWriter::
        make_write_reference(staleFullPath.toUtf8().toStdString(),
            "m22-stale-full-after-rate-change.wav");
    QVERIFY(staleFullDestination);
    QVERIFY(!M22ProductVerifiedDispatch::begin_full(
        bound,fanout,exporter,verified,*staleFullDestination.value(),
        audio::WavSampleFormat::IEEE_F32,std::nullopt,
        terminal.value()->parameters().ceiling_db_tp(),true));
    QVERIFY(!QFileInfo::exists(staleFullPath));
    QFile afterRevocation{sourcePath};
    QVERIFY(afterRevocation.open(QIODevice::ReadOnly));
    QCOMPARE(afterRevocation.readAll(),originalBytes);
    afterRevocation.close();
}

void ProjectSessionTest::
m18CompleteRealProductBinderRequiresVerifiedM17BeforeUserConsent()
{
    using app::internal::M18ProductCompleteBinding;
    using platform::windows::internal::M18ProductExportIdentity;
    using platform::windows::internal::M18ProductEpochTicketAuthority;
    using platform::windows::internal::M18OwnerMutationFanout;
    QTemporaryDir dir;QVERIFY(dir.isValid());
    const auto src=wav(dir,QStringLiteral("m18-complete-source.wav"),37);
    QVERIFY(!src.isEmpty());
    Session session;
    session.source.selectSource(QUrl::fromLocalFile(src));
    QVERIFY(session.source.has_source());
    app::MasterOutputRateState rate;
    rate.source_committed(session.source.sample_rate_hz());
    session.project.set_master_output_rate_state(&rate);
    install_m18_checked_source_dispatch(session,rate);
    auto registry=dsp::ModuleRegistry::create_dsp_package_v1();
    QVERIFY(registry);
    auto terminalId=dsp::ModuleInstanceId::from_uuid(
        *core::Uuid::parse(
            "be000000-0000-4000-8000-000000000018").value());
    QVERIFY(terminalId);
    auto terminal=app::TerminalLimiterState::create_default(
        *registry.value(),*terminalId.value());
    QVERIFY(terminal);

    // These are the REAL M17 production classes from the existing
    // mastering-chain test target: neither fake authority nor standalone
    // stub may be substituted for a verified terminal Product owner.
    app::TerminalCandidateGate candidates;
    app::TerminalPrivateRenderController renderer{
        candidates,*terminal.value(),
        []()->std::shared_ptr<const render::RenderResult>{return {};},
        []()->std::shared_ptr<const render::RenderResult>{return {};},
        []()->std::optional<core::RealizationId>{return {};},
        [&] {return session.masteringChainState->chain();}};
    app::TerminalAudioSessionGate device{
        candidates,*session.observed,
        [](audio::AudioBufferView,std::shared_ptr<const void>,
           core::RealizationId)->core::Status {
            return core::Status::success();
        }};
    app::TerminalPrivatePublicationCoordinator publisher{
        candidates,device,session.transport,
        [](auto,auto,auto)->core::Result<core::RealizationId> {
            return core::Result<core::RealizationId>::failure(
                core::Error{core::ErrorCode::InvalidState,
                            "M18_TEST_NO_PRIVATE_REALIZATION_TO_PUBLISH"});
        }};
    app::TerminalPrivateProductSession m17{
        renderer,publisher,candidates,session.transport,
        []()->std::shared_ptr<const render::RenderResult>{return {};},
        []()->std::shared_ptr<const render::RenderResult>{return {};},
        []()->std::optional<core::RealizationId>{return {};},
        []()->std::optional<core::FrameRange>{return {};},
        []{return false;}};

    const M18ProductExportIdentity initial{
        201U,202U,203U,session.masteringChainState->chain().revision(),
        48000U,rate.rate_revision()};
    auto owner=std::make_shared<M18ProductEpochTicketAuthority>(
        30U,initial);
    M18OwnerMutationFanout fanout{owner,30U,initial};
    app::internal::M18ProductUpstreamBinding::Controllers upstream{
        session.project,session.source,rate,*session.masteringChainState,
        session.selector,session.region,session.gold,*terminal.value()};
    M18ProductCompleteBinding::Controllers entire{
        upstream,m17,candidates};
    QVERIFY(M18ProductCompleteBinding::preflight(entire,fanout));
    bool workerRejected=false;
    std::thread foreign([&] {
        workerRejected=
            !M18ProductCompleteBinding::bind(entire,fanout);
    });
    foreign.join();
    QVERIFY(workerRejected);
    QVERIFY(M18ProductCompleteBinding::preflight(entire,fanout));
    QVERIFY(M18ProductCompleteBinding::bind(entire,fanout));
    QVERIFY(M18ProductCompleteBinding::installed(entire));
    QVERIFY(!M18ProductCompleteBinding::preflight(entire,fanout));
    QVERIFY(!M18ProductCompleteBinding::bind(entire,fanout));

    // Even a genuine Qt SOURCE and a fully wired Product do NOT
    // authorize WAV export in the absence of a real verified M17 Master.
    QVERIFY(!M18ProductCompleteBinding::authorize_verified_master_for_user(
        entire,fanout,false));
    QVERIFY(!M18ProductCompleteBinding::authorize_verified_master_for_user(
        entire,fanout,true));
    // Exercise the actual private Product Export action, not merely its
    // ticket issuer. An unverified M17 stage must fail BEFORE worker
    // launch and may not publish a WAV file or leave user consent.
    const auto deniedWav=dir.filePath(
        QStringLiteral("m18-no-verified-stage-export.wav"));
    const auto exportDestination=
        platform::windows::WindowsResourceWriter::
            make_write_reference(
                deniedWav.toUtf8().toStdString(),
                "m18-no-verified-stage-export.wav");
    QVERIFY(exportDestination);
    app::internal::M18PrivateProductExportAction exportAction{
        entire,fanout};
    QVERIFY(!exportAction.begin(
        *exportDestination.value(),audio::WavSampleFormat::IEEE_F32,
        std::nullopt,-1.0,true));
    QVERIFY(!exportAction.has_unacknowledged_export());
    QVERIFY(!exportAction.can_cancel());
    QVERIFY(!exportAction.can_acknowledge());
    QVERIFY(!QFileInfo::exists(deniedWav));
    QCOMPARE(exportAction.snapshot().phase,
             app::internal::M18PrivateAsyncExportSession::Phase::IDLE);
    // Invalid output requests are pure preflight: no ticket or worker
    // may be minted before a valid format and a real user decision.
    QVERIFY(!exportAction.begin(
        *exportDestination.value(),audio::WavSampleFormat::PCM_S24,
        std::nullopt,-1.0,true));
    QVERIFY(!exportAction.begin(
        *exportDestination.value(),audio::WavSampleFormat::IEEE_F32,
        std::optional<std::uint64_t>{42U},-1.0,true));
    QVERIFY(!exportAction.begin(
        *exportDestination.value(),audio::WavSampleFormat::IEEE_F32,
        std::nullopt,-1.0,false));
    // A dialog cannot invent a different M17 ceiling and then report
    // that its new WAV passed the wrong True Peak threshold.
    const auto mismatchedCeiling=exportAction.begin(
        *exportDestination.value(),audio::WavSampleFormat::IEEE_F32,
        std::nullopt,-2.0,true);
    QVERIFY(!mismatchedCeiling);
    QVERIFY(mismatchedCeiling.error()->message()
        =="M18_PRODUCT_EXPORT_CEILING_NOT_CURRENT_M17");
    QVERIFY(!exportAction.has_unacknowledged_export());
    QVERIFY(!QFileInfo::exists(deniedWav));
    // A selected SOURCE cannot simultaneously be the new output WAV.
    // Reject the direct identity alias before any consent transition.
    QVERIFY(session.source.source_resource());
    QVERIFY(!exportAction.begin(
        session.source.source_resource()->reference(),
        audio::WavSampleFormat::IEEE_F32,std::nullopt,-1.0,true));
    QVERIFY(!exportAction.has_unacknowledged_export());
    exportAction.cancel();
    QVERIFY(!exportAction.acknowledge());
    bool foreignStartDenied=false;
    bool foreignStateUnreadable=false;
    std::thread rogueExport([&] {
        foreignStartDenied=!exportAction.begin(
            *exportDestination.value(),audio::WavSampleFormat::IEEE_F32,
            std::nullopt,-1.0,true);
        exportAction.cancel();
        foreignStateUnreadable=!exportAction.can_cancel()
            &&!exportAction.can_acknowledge()
            &&!exportAction.has_unacknowledged_export()
            &&exportAction.snapshot().phase==
                app::internal::M18PrivateAsyncExportSession::Phase::FAILED;
    });
    rogueExport.join();
    QVERIFY(foreignStartDenied);
    QVERIFY(foreignStateUnreadable);
    QCOMPARE(exportAction.snapshot().phase,
             app::internal::M18PrivateAsyncExportSession::Phase::IDLE);
    QVERIFY(!owner->capture(initial));
    QVERIFY(owner->can_install_full_product_guards(30U,initial));
    // A legitimate Region edit consumes a single shared Product
    // generation but still cannot invent a freshly verified M17 stage.
    const auto region=core::FrameRange::create(
        core::FrameIndex{5},core::FrameIndex{23});
    QVERIFY(region);
    QVERIFY(session.region.set_region(*region.value()));
    QCOMPARE(fanout.current_owner_snapshot()->epoch,UINT64_C(31));
    QVERIFY(!owner->capture(initial));
    QVERIFY(!M18ProductCompleteBinding::authorize_verified_master_for_user(
        entire,fanout,true));

    // An accepted manual edit invalidates M17 but changes the real
    // M11–15 revision. Reconcile that accepted model revision before
    // any future verified Master is eligible for a fresh consent.
    const auto gainId=session.masteringChainState->gain_instance_id();
    const auto bypass=session.masteringChainState->is_bypassed(gainId);
    QVERIFY(bypass);
    QVERIFY(session.masteringChainState->set_user_bypass(
        gainId,!(*bypass.value())));
    const auto afterEdit=fanout.current_owner_snapshot();
    QVERIFY(afterEdit);
    QCOMPARE(afterEdit->epoch,UINT64_C(32));
    QVERIFY(afterEdit->identity.chain_revision!=
            session.masteringChainState->chain().revision());

    bool workerReconcileDenied=false;
    std::thread worker([&] {
        workerReconcileDenied=
            !M18ProductCompleteBinding::reconcile_after_product_mutation(
                entire,fanout);
    });
    worker.join();
    QVERIFY(workerReconcileDenied);
    QVERIFY(M18ProductCompleteBinding::reconcile_after_product_mutation(
        entire,fanout));
    const auto reconciled=fanout.current_owner_snapshot();
    QVERIFY(reconciled);
    QCOMPARE(reconciled->epoch,UINT64_C(33));
    QCOMPARE(reconciled->identity.source_generation,UINT64_C(201));
    QCOMPARE(reconciled->identity.project_generation,UINT64_C(202));
    QCOMPARE(reconciled->identity.master_generation,UINT64_C(205));
    QCOMPARE(reconciled->identity.chain_revision,
             session.masteringChainState->chain().revision());
    QCOMPARE(reconciled->identity.master_rate_revision,rate.rate_revision());
    // Reconciliation never grants an export ticket or silently revives
    // the now-obsolete M17 Master.
    QVERIFY(!owner->capture(reconciled->identity));
    QVERIFY(!M18ProductCompleteBinding::authorize_verified_master_for_user(
        entire,fanout,true));
    QVERIFY(M18ProductCompleteBinding::installed(entire));
}

void ProjectSessionTest::
m18SingleUpstreamBundleRejectsBusyWorkerAndDuplicateBinding()
{
    using app::internal::M18ProductUpstreamBinding;
    using platform::windows::internal::M18ProductEpochTicketAuthority;
    using platform::windows::internal::M18ProductExportIdentity;
    using platform::windows::internal::M18OwnerMutationFanout;
    QTemporaryDir dir;QVERIFY(dir.isValid());
    const auto src=wav(dir,QStringLiteral("m18-bound-src.wav"),17);
    const auto other=wav(dir,QStringLiteral("m18-bound-next-src.wav"),23);
    QVERIFY(!src.isEmpty()&&!other.isEmpty());
    Session session;
    session.source.selectSource(QUrl::fromLocalFile(src));
    QVERIFY(session.source.has_source());
    const auto original=session.source.display_name();
    app::MasterOutputRateState rate;
    rate.source_committed(session.source.sample_rate_hz());
    auto registry=dsp::ModuleRegistry::create_dsp_package_v1();
    QVERIFY(registry);
    auto id=dsp::ModuleInstanceId::from_uuid(
        *core::Uuid::parse(
            "ac000000-0000-4000-8000-000000000018").value());
    QVERIFY(id);
    auto terminal=app::TerminalLimiterState::create_default(
        *registry.value(),*id.value());
    QVERIFY(terminal);
    const M18ProductExportIdentity identity{
        51U,61U,71U,session.masteringChainState->chain().revision(),
        48000U,rate.rate_revision()};
    auto owner=std::make_shared<M18ProductEpochTicketAuthority>(
        90U,identity);
    QVERIFY(owner->try_transition(90U,91U,identity,true));
    auto ticket=owner->capture(identity);
    QVERIFY(ticket);
    M18OwnerMutationFanout fanout{owner,91U,identity};
    M18ProductUpstreamBinding::Controllers controllers{
        session.project,session.source,rate,*session.masteringChainState,
        session.selector,session.region,session.gold,*terminal.value()};
    QVERIFY(M18ProductUpstreamBinding::unbound(controllers));
    // A source picker's old void callback must not be accepted as an
    // epoch-safe commit: require the checked Product dispatcher first.
    QVERIFY(!M18ProductUpstreamBinding::bind(controllers,fanout));
    QVERIFY(M18ProductUpstreamBinding::unbound(controllers));
    install_m18_checked_source_dispatch(session,rate);
    QVERIFY(session.source.m18_checked_source_committed_installed());
    bool workerBindingDenied=false;
    std::thread forbiddenWorker([&] {
        workerBindingDenied=
            !M18ProductUpstreamBinding::bind(controllers,fanout);
    });
    forbiddenWorker.join();
    QVERIFY(workerBindingDenied);
    QVERIFY(M18ProductUpstreamBinding::unbound(controllers));
    // An independently installed GOLD ViewModel admission would double
    // charge the shared epoch: refuse the bundle until GOLD delegates
    // solely to the Audition selector.
    session.gold.set_private_m18_gold_mutation_admission(
        fanout.status_admission());
    QVERIFY(!M18ProductUpstreamBinding::bind(controllers,fanout));
    QVERIFY(!session.project.m18_open_batch_installed());
    QVERIFY(!session.source.m18_source_batch_installed());
    session.gold.set_private_m18_gold_mutation_admission({});
    QVERIFY(M18ProductUpstreamBinding::unbound(controllers));
    // Mixing an older one-shot Project policy with the new Project-open
    // physical batch would allow partial, separately admitted writes.
    session.project.set_private_m18_project_mutation_admission(
        fanout.status_admission());
    QVERIFY(!M18ProductUpstreamBinding::bind(controllers,fanout));
    QVERIFY(!session.source.m18_source_batch_installed());
    session.project.set_private_m18_project_mutation_admission({});
    QVERIFY(M18ProductUpstreamBinding::unbound(controllers));
    QVERIFY(M18ProductUpstreamBinding::bind(controllers,fanout));
    QVERIFY(M18ProductUpstreamBinding::installed(controllers));
    QVERIFY(!M18ProductUpstreamBinding::bind(controllers,fanout));
    auto beforeCommit=fanout.current_owner_snapshot();
    QVERIFY(beforeCommit);
    QCOMPARE(beforeCommit->epoch,UINT64_C(91));
    QCOMPARE(beforeCommit->identity.source_generation,UINT64_C(51));
    QCOMPARE(beforeCommit->identity.project_generation,UINT64_C(61));
    QCOMPARE(beforeCommit->identity.master_generation,UINT64_C(71));

    auto lease=ticket.value()->commit_lease_factory()();
    QVERIFY(lease);
    session.source.selectSource(QUrl::fromLocalFile(other));
    QCOMPARE(session.source.display_name(),original);
    QCOMPARE(session.source.sample_rate_hz(),qint64{48000});
    const auto blockedProject=dir.filePath(
        QStringLiteral("m18-blocked-project.rgsml"));
    session.project.saveProjectAs(QUrl::fromLocalFile(blockedProject));
    QVERIFY(!QFileInfo::exists(blockedProject));
    QVERIFY(!terminal.value()->set_ceiling_db_tp(-2.0));
    const auto originalChainRevision=
        session.masteringChainState->chain().revision();
    const auto gainId=session.masteringChainState->gain_instance_id();
    const auto gainState=session.masteringChainState->is_bypassed(gainId);
    QVERIFY(gainState);
    QVERIFY(!session.masteringChainState->set_user_bypass(
        gainId,!(*gainState.value())));
    QCOMPARE(session.masteringChainState->chain().revision(),
             originalChainRevision);
    const auto oldRateRevision=rate.rate_revision();
    // A same-Fs SOURCE reselection is a fresh Product identity too.
    // Neither the selected rate nor its revision may change under BUSY.
    QVERIFY(!rate.try_source_committed_for_m18(48000));
    QCOMPARE(rate.rate_revision(),oldRateRevision);
    const auto candidate=core::FrameRange::create(
        core::FrameIndex{7},core::FrameIndex{19});
    QVERIFY(candidate);
    QVERIFY(!session.region.set_region(*candidate.value()));
    QVERIFY(!session.region.region());
    QVERIFY((*lease.value())->revalidate_current());

    // After release, one genuine region change consumes exactly the
    // shared generation and revokes the old asynchronous export consent.
    lease.value()->reset();
    QVERIFY(session.region.set_region(*candidate.value()));
    QVERIFY(session.region.region());
    auto afterRegion=fanout.current_owner_snapshot();
    QVERIFY(afterRegion);
    QCOMPARE(afterRegion->epoch,UINT64_C(92));
    QCOMPARE(afterRegion->identity.source_generation,UINT64_C(51));
    QCOMPARE(afterRegion->identity.project_generation,UINT64_C(61));
    QCOMPARE(afterRegion->identity.master_generation,UINT64_C(72));
    QVERIFY(!owner->capture(identity));
    QVERIFY(!ticket.value()->commit_lease_factory()());
    QVERIFY(M18ProductUpstreamBinding::installed(controllers));
    // After worker release, the real .rgsml SaveAs must own ONE physical
    // writer batch through serialization, file commit and readback.
    const auto deliveredProject=dir.filePath(
        QStringLiteral("m18-bound-delivered-project.rgsml"));
    session.project.saveProjectAs(QUrl::fromLocalFile(deliveredProject));
    QVERIFY(QFileInfo::exists(deliveredProject));
    QVERIFY(session.project.error_message().isEmpty());
    auto afterSave=fanout.current_owner_snapshot();
    QVERIFY(afterSave);
    QCOMPARE(afterSave->epoch,UINT64_C(93));
    QCOMPARE(afterSave->identity.source_generation,UINT64_C(51));
    QCOMPARE(afterSave->identity.project_generation,UINT64_C(62));
    QCOMPARE(afterSave->identity.master_generation,UINT64_C(73));
    // Full Project OPEN must re-use one exclusive epoch for its nested
    // SOURCE, rate, audition and chain restoration callbacks. Neither
    // child may consume an independently authorized export generation.
    session.project.openProject(QUrl::fromLocalFile(deliveredProject));
    QVERIFY(session.project.error_message().isEmpty());
    QVERIFY(session.source.has_source());
    QCOMPARE(session.source.display_name(),original);
    auto afterOpen=fanout.current_owner_snapshot();
    QVERIFY(afterOpen);
    QCOMPARE(afterOpen->epoch,UINT64_C(94));
    QCOMPARE(afterOpen->identity.source_generation,UINT64_C(52));
    QCOMPARE(afterOpen->identity.project_generation,UINT64_C(63));
    QCOMPARE(afterOpen->identity.master_generation,UINT64_C(74));
    QVERIFY(M18ProductUpstreamBinding::installed(controllers));
}

void ProjectSessionTest::
m18ActualProjectOpenCheckedSourceFailureCannotPublishReady()
{
    using platform::windows::internal::M18ProductEpochTicketAuthority;
    using platform::windows::internal::M18ProductExportIdentity;
    using platform::windows::internal::M18OwnerMutationFanout;
    QTemporaryDir dir;QVERIFY(dir.isValid());
    const auto source=wav(
        dir,QStringLiteral("m18-project-downstream-fault.wav"),21,48000U);
    QVERIFY(!source.isEmpty());
    Session author;
    author.source.selectSource(QUrl::fromLocalFile(source));
    QVERIFY(author.source.has_source());
    const auto projectFile=dir.filePath(
        QStringLiteral("m18-project-downstream-fault.rgsml"));
    author.project.saveProjectAs(QUrl::fromLocalFile(projectFile));
    QVERIFY(QFileInfo::exists(projectFile));

    Session target;
    app::MasterOutputRateState rate;
    target.project.set_master_output_rate_state(&rate);
    const M18ProductExportIdentity id{711U,712U,713U,0U,48000U,7U};
    auto owner=std::make_shared<M18ProductEpochTicketAuthority>(
        401U,id);
    QVERIFY(owner->try_transition(401U,402U,id,true));
    auto ticket=owner->capture(id);QVERIFY(ticket);
    M18OwnerMutationFanout fanout{owner,402U,id};
    app::internal::M18ProductControllerBinding::bind_source_chain_rate(
        target.source,*target.masteringChainState,rate,fanout);
    app::internal::M18ProductControllerBinding::bind_audition_region_gold(
        target.selector,target.region,target.gold,fanout);
    app::internal::M18ProductProjectSaveBinding::bind_project_open_and_save(
        target.project,fanout);
    target.source.set_private_m18_checked_source_committed_handler(
        [](const core::ResourceReference&)->core::Status {
            return core::Status::failure(core::Error{
                core::ErrorCode::InvalidState,
                "M18_VERIFIED_SOURCE_PREPARED_HANDOFF_REFUSED"});
        });
    target.project.openProject(QUrl::fromLocalFile(projectFile));
    QVERIFY(!target.project.error_message().isEmpty());
    QVERIFY(!target.source.has_source());
    QCOMPARE(target.source.sample_rate_hz(),qint64{0});
    QCOMPARE(rate.rate_revision(),std::uint64_t{0});
    QVERIFY(!ticket.value()->commit_lease_factory()());
    QVERIFY(!owner->capture(id));

    // The physical failed batch released its writer lease. A fresh
    // explicitly checked SOURCE dispatch may successfully open the
    // same Project without reviving old verified-M17 consent.
    install_m18_checked_source_dispatch(target,rate);
    target.project.openProject(QUrl::fromLocalFile(projectFile));
    QCOMPARE(target.project.error_message(),QString());
    QVERIFY(target.source.has_source());
    QVERIFY(target.selector.prepared_available());
    QCOMPARE(target.source.sample_rate_hz(),qint64{48000});
    QCOMPARE(rate.source_rate_hz(),qint64{48000});
    QVERIFY(!ticket.value()->commit_lease_factory()());
}

void ProjectSessionTest::
m18AuditionGateSetterCannotSelfUninstallOrCrossThread()
{
    QTemporaryDir dir;QVERIFY(dir.isValid());
    const auto path=wav(dir,QStringLiteral("m18-audition-owner.wav"),13);
    QVERIFY(!path.isEmpty());
    Session session;
    session.source.selectSource(QUrl::fromLocalFile(path));
    QVERIFY(session.source.has_source());
    QVERIFY(session.selector.prepared_available());
    // The initial SOURCE callback already selected PREPARED. Repeating
    // that selection is correctly a no-op, so prepare a distinct GOLD
    // target to exercise a REAL Product-authorized owner mutation.
    const auto goldPath=wav(dir,QStringLiteral("m18-audition-gold.wav"),15);
    QVERIFY(!goldPath.isEmpty());
    session.gold.selectGold(QUrl::fromLocalFile(goldPath));
    QVERIFY(session.gold.has_gold());
    QVERIFY(session.selector.gold_available());
    QCOMPARE(session.selector.active_target(),
             std::optional{app::AuditionTarget::PREPARED});
    std::size_t denied=0;
    session.selector.set_private_m18_mutation_admission(
        [&](const char*)->core::Status {
            ++denied;
            // The running callback must not destroy its own closure.
            session.selector.set_private_m18_mutation_admission({});
            return core::Status::failure(core::Error{
                core::ErrorCode::InvalidState,
                "M18_AUDITION_WORKER_COMMIT_BUSY"});
        });
    std::thread foreignGateRemoval([&] {
        session.selector.set_private_m18_mutation_admission({});
    });
    foreignGateRemoval.join();
    const auto first=session.selector.switch_to(app::AuditionTarget::GOLD);
    QVERIFY(!first);
    QCOMPARE(denied,std::size_t{1});
    const auto second=session.selector.switch_to(app::AuditionTarget::GOLD);
    QVERIFY(!second);
    QCOMPARE(denied,std::size_t{2});
    session.selector.set_private_m18_mutation_admission({});
    const auto admitted=session.selector.switch_to(app::AuditionTarget::GOLD);
    QVERIFY(admitted);
}

void ProjectSessionTest::
m18ActualSourcePickerAndAuditionUseOnePhysicalProductBatch()
{
    using platform::windows::internal::M18ProductEpochTicketAuthority;
    using platform::windows::internal::M18ProductExportIdentity;
    using platform::windows::internal::M18OwnerMutationFanout;
    QTemporaryDir dir;QVERIFY(dir.isValid());
    const auto sourcePath=wav(
        dir,QStringLiteral("m18-physical-batch-source.wav"),15,48000U);
    QVERIFY(!sourcePath.isEmpty());
    Session target;
    app::MasterOutputRateState targetRate;
    const M18ProductExportIdentity id{411U,412U,413U,0U,48000U,3U};
    auto owner=std::make_shared<M18ProductEpochTicketAuthority>(
        2000U,id);
    QVERIFY(owner->try_transition(2000U,2001U,id,true));
    auto ticket=owner->capture(id);
    QVERIFY(ticket);
    M18OwnerMutationFanout fanout{owner,2001U,id};
    install_m18_checked_source_dispatch(target,targetRate);
    app::internal::M18ProductControllerBinding::bind_source_chain_rate(
        target.source,*target.masteringChainState,targetRate,fanout);
    app::internal::M18ProductControllerBinding::bind_audition_region_gold(
        target.selector,target.region,target.gold,fanout);
    auto commit=ticket.value()->commit_lease_factory()();
    QVERIFY(commit);

    // The real picker must fail BEFORE updating SOURCE or entering the
    // synchronous AuditionSourceSelector's source_committed cascade.
    target.source.selectSource(QUrl::fromLocalFile(sourcePath));
    QVERIFY(!target.source.has_source());
    QVERIFY(!target.selector.prepared_available());
    QVERIFY((*commit.value())->revalidate_current());
    commit.value()->reset();

    // Exactly one Product SOURCE lease includes Prepared construction,
    // playback stop/handoff, selector Qt listeners and GOLD retirement.
    target.source.selectSource(QUrl::fromLocalFile(sourcePath));
    QVERIFY(target.source.has_source());
    QVERIFY(target.selector.prepared_available());
    QCOMPARE(target.source.sample_rate_hz(),qint64{48000});
    QVERIFY(!ticket.value()->commit_lease_factory()());
    QVERIFY(!owner->capture(id));
    // Subsequent manual DSP edits are a different Product action.
    const auto gain=dsp::GainParameters::create(2.0);
    QVERIFY(gain);
    QVERIFY(target.masteringChainState->set_gain_parameters(*gain.value()));
}

void ProjectSessionTest::
m18ActualProjectOpenAndSaveUseOneSharedProductEpoch()
{
    using platform::windows::internal::M18ProductEpochTicketAuthority;
    using platform::windows::internal::M18ProductExportIdentity;
    using platform::windows::internal::M18OwnerMutationFanout;
    QTemporaryDir dir;QVERIFY(dir.isValid());
    const auto src=wav(dir,QStringLiteral("m18-actual-source.wav"),13,48000U);
    const auto goldFile=wav(dir,QStringLiteral("m18-actual-gold.wav"),21,48000U);
    QVERIFY(!src.isEmpty()&&!goldFile.isEmpty());
    Session author;
    author.source.selectSource(QUrl::fromLocalFile(src));
    QVERIFY(author.source.has_source());
    author.gold.selectGold(QUrl::fromLocalFile(goldFile));
    QVERIFY(author.gold.has_gold());
    app::MasterOutputRateState authorRate;
    authorRate.source_committed(48000);
    QVERIFY(authorRate.choose_master_rate(192000));
    author.project.set_master_output_rate_state(&authorRate);
    const auto path=dir.filePath(QStringLiteral("m18-actual-open.rgsml"));
    author.project.saveProjectAs(QUrl::fromLocalFile(path));
    QVERIFY(QFileInfo::exists(path));
    QCOMPARE(author.project.error_message(),QString());

    Session target;
    app::MasterOutputRateState targetRate;
    target.project.set_master_output_rate_state(&targetRate);
    const M18ProductExportIdentity id{191U,192U,193U,0U,48000U,11U};
    auto owner=std::make_shared<M18ProductEpochTicketAuthority>(
        500U,id);
    QVERIFY(owner->try_transition(500U,501U,id,true));
    auto ticket=owner->capture(id);
    QVERIFY(ticket);
    M18OwnerMutationFanout fanout{owner,501U,id};
    install_m18_checked_source_dispatch(target,targetRate);
    app::internal::M18ProductControllerBinding::bind_source_chain_rate(
        target.source,*target.masteringChainState,targetRate,fanout);
    app::internal::M18ProductControllerBinding::bind_audition_region_gold(
        target.selector,target.region,target.gold,fanout);
    app::internal::M18ProductProjectSaveBinding::bind_project_open_and_save(
        target.project,fanout);

    // Real worker lease prevents even the first transport/SOURCE change.
    auto committing=ticket.value()->commit_lease_factory()();
    QVERIFY(committing);
    target.project.openProject(QUrl::fromLocalFile(path));
    QVERIFY(!target.project.error_message().isEmpty());
    QVERIFY(!target.source.has_source());
    QVERIFY(!target.gold.has_gold());
    QCOMPARE(targetRate.rate_revision(),quint64{0});
    QVERIFY((*committing.value())->revalidate_current());
    committing.value()->reset();

    // Exactly one Project batch owns all nested real controller writes.
    target.project.openProject(QUrl::fromLocalFile(path));
    QCOMPARE(target.project.error_message(),QString());
    QVERIFY(target.source.has_source());
    QCOMPARE(target.source.sample_rate_hz(),qint64{48000});
    QVERIFY(target.gold.has_gold());
    QCOMPARE(targetRate.source_rate_hz(),qint64{48000});
    QCOMPARE(targetRate.master_rate_hz(),qint64{192000});
    QCOMPARE(targetRate.rate_revision(),quint64{2});
    QVERIFY(!ticket.value()->commit_lease_factory()());
    QVERIFY(!owner->capture(id));

    const auto saved=dir.filePath(QStringLiteral("m18-actual-save.rgsml"));
    target.project.saveProjectAs(QUrl::fromLocalFile(saved));
    QVERIFY(QFileInfo::exists(saved));
    QCOMPARE(target.project.error_message(),QString());
    const auto loaded=load_project(saved);
    QVERIFY(loaded);
}

void ProjectSessionTest::
m18ProductSharedEpochSaveAsHoldsActualFilePublicationLease()
{
    using platform::windows::internal::M18ProductEpochTicketAuthority;
    using platform::windows::internal::M18ProductExportIdentity;
    using platform::windows::internal::M18OwnerMutationFanout;
    QTemporaryDir dir;QVERIFY(dir.isValid());
    const auto source=wav(
        dir,QStringLiteral("m18-shared-save-source.wav"),36);
    QVERIFY(!source.isEmpty());
    Session session;
    session.source.selectSource(QUrl::fromLocalFile(source));
    QVERIFY(session.source.has_source());
    const auto original=dir.filePath(
        QStringLiteral("m18-shared-before.rgsml"));
    session.project.saveProjectAs(QUrl::fromLocalFile(original));
    QVERIFY(QFileInfo::exists(original));
    QCOMPARE(session.project.error_message(),QString());
    const auto target=dir.filePath(
        QStringLiteral("m18-shared-after.rgsml"));
    const M18ProductExportIdentity id{41U,42U,43U,0U,48000U,5U};
    auto owner=std::make_shared<M18ProductEpochTicketAuthority>(
        600U,id);
    QVERIFY(owner->try_transition(600U,601U,id,true));
    auto ticket=owner->capture(id);QVERIFY(ticket);
    M18OwnerMutationFanout fanout{owner,601U,id};
    app::internal::M18ProductProjectSaveBinding::bind_project_save_only(
        session.project,fanout);
    auto worker=ticket.value()->commit_lease_factory()();
    QVERIFY(worker);
    session.project.saveProjectAs(QUrl::fromLocalFile(target));
    QVERIFY(!QFileInfo::exists(target));
    QVERIFY(!session.project.error_message().isEmpty());
    QVERIFY((*worker.value())->revalidate_current());
    worker.value()->reset();
    session.project.saveProjectAs(QUrl::fromLocalFile(target));
    QVERIFY(QFileInfo::exists(target));
    QCOMPARE(session.project.error_message(),QString());
    QVERIFY(!ticket.value()->commit_lease_factory()());
    QVERIFY(fanout.status_admission()("source_edit_after_save"));
    // Open Project remains fail-closed until its full, distinct nested
    // SOURCE/MASTER/GOLD exclusive transaction is also bound.
    session.project.openProject(QUrl::fromLocalFile(original));
    QVERIFY(!session.project.error_message().isEmpty());
    session.project.set_private_m18_project_save_batch_begin({});
}

void ProjectSessionTest::
m18RegionGateCannotSelfUninstallOrCrossThread()
{
    QTemporaryDir dir;QVERIFY(dir.isValid());
    const auto source=wav(dir,QStringLiteral("m18-region-owner.wav"),0);
    QVERIFY(!source.isEmpty());
    Session session;
    session.source.selectSource(QUrl::fromLocalFile(source));
    QVERIFY(session.source.has_source());
    const auto first=core::FrameRange::create(
        core::FrameIndex{7},core::FrameIndex{19});
    QVERIFY(first);
    const auto nested=core::FrameRange::create(
        core::FrameIndex{8},core::FrameIndex{18});
    QVERIFY(nested);
    std::size_t denied=0,nestedDenied=0;
    session.region.set_private_m18_region_mutation_admission(
        [&](const char*)->core::Status {
            ++denied;
            session.region.set_private_m18_region_mutation_admission({});
            const auto inner=session.region.set_region(*nested.value());
            if(!inner)++nestedDenied;
            return core::Status::failure(core::Error{
                core::ErrorCode::InvalidState,"M18_REGION_WORKER_BUSY"});
        });
    std::thread foreign([&] {
        session.region.set_private_m18_region_mutation_admission({});
    });
    foreign.join();
    QVERIFY(!session.region.set_region(*first.value()));
    QVERIFY(!session.region.set_region(*first.value()));
    QCOMPARE(denied,std::size_t{2});
    QCOMPARE(nestedDenied,std::size_t{2});
    QVERIFY(!session.region.region());
    session.region.set_private_m18_region_mutation_admission({});
    QVERIFY(session.region.set_region(*first.value()));
    QVERIFY(session.region.region());
    QCOMPARE(session.region.region()->begin().value(),std::int64_t{7});
}

void ProjectSessionTest::
m18GoldReplacementAndClearDeniedBeforeSelectorMutation()
{
    // Optional M18 gate must refuse both GOLD paths before modifying the
    // actual AuditionSourceSelector owner. The existing M17 Product flow
    // remains unchanged when this gate is absent.
    QTemporaryDir dir;QVERIFY(dir.isValid());
    const auto source=wav(dir,QStringLiteral("m18-gold-source.wav"),7);
    const auto goldA=wav(dir,QStringLiteral("m18-gold-a.wav"),8);
    const auto goldB=wav(dir,QStringLiteral("m18-gold-b.wav"),9);
    QVERIFY(!source.isEmpty()&&!goldA.isEmpty()&&!goldB.isEmpty());
    Session session;
    session.source.selectSource(QUrl::fromLocalFile(source));
    QVERIFY(session.source.has_source());
    // With a real M18 Product guard installed, clicking Clear on an
    // already-empty GOLD cannot revoke the current verified MASTER.
    std::size_t emptyClearAdmissions=0;
    session.gold.set_private_m18_gold_mutation_admission(
        [&](const char*)->core::Status {
            ++emptyClearAdmissions;
            return core::Status::failure(core::Error{
                core::ErrorCode::InvalidState,
                "M18_EMPTY_GOLD_IS_NOT_AN_EPOCH_MUTATION"});
        });
    session.gold.clearGold();
    QCOMPARE(emptyClearAdmissions,std::size_t{0});
    QVERIFY(!session.gold.has_gold());
    QVERIFY(session.gold.error_message().isEmpty());
    session.gold.set_private_m18_gold_mutation_admission({});
    // Selecting the SOURCE itself as GOLD (or its alias) must fail
    // before the selector consumes a Product/MASTER export epoch.
    std::size_t forbiddenAliasAdmissions=0;
    session.selector.set_private_m18_mutation_admission(
        [&](const char*)->core::Status {
            ++forbiddenAliasAdmissions;
            return core::Status::failure(core::Error{
                core::ErrorCode::InvalidState,
                "M18_GOLD_ALIAS_MUST_NOT_BURN_EPOCH"});
        });
    session.gold.selectGold(QUrl::fromLocalFile(source));
    QCOMPARE(forbiddenAliasAdmissions,std::size_t{0});
    QVERIFY(!session.gold.has_gold());
    QVERIFY(!session.gold.error_message().isEmpty());
    session.selector.set_private_m18_mutation_admission({});
    session.gold.selectGold(QUrl::fromLocalFile(goldA));
    QVERIFY(session.gold.has_gold());
    QVERIFY(session.gold.gold_resource());
    const std::string original{session.gold.gold_resource()->reference().locator()};
    std::size_t denied=0;
    session.gold.set_private_m18_gold_mutation_admission(
        [&](const char* operation)->core::Status {
            ++denied;
            // A synchronous callback cannot destroy its own Product gate.
            session.gold.set_private_m18_gold_mutation_admission({});
            if(operation==nullptr)
                return core::Status::failure(core::Error{
                    core::ErrorCode::InvalidState,"M18_GOLD_OPERATION_MISSING"});
            return core::Status::failure(core::Error{
                core::ErrorCode::InvalidState,"M18_GOLD_COMMIT_BUSY"});
        });
    std::thread foreignGateRemoval([&session] {
        session.gold.set_private_m18_gold_mutation_admission({});
    });
    foreignGateRemoval.join();
    session.gold.selectGold(QUrl::fromLocalFile(goldB));
    QVERIFY(session.gold.has_gold());
    QVERIFY(session.gold.gold_resource());
    QVERIFY(std::string{session.gold.gold_resource()->reference().locator()}==original);
    QCOMPARE(denied,std::size_t{1});
    QVERIFY(!session.gold.error_message().isEmpty());
    session.gold.clearGold();
    QVERIFY(session.gold.has_gold());
    QVERIFY(std::string{session.gold.gold_resource()->reference().locator()}==original);
    QCOMPARE(denied,std::size_t{2});
    // The foreign worker is NEVER permitted to mutate or even publish a
    // Qt-owned GOLD error; the Product owner remains the only writer.
    std::thread foreignClear([&session]{session.gold.clearGold();});
    foreignClear.join();
    QCOMPARE(denied,std::size_t{2});
    QVERIFY(session.gold.has_gold());
    QVERIFY(std::string{session.gold.gold_resource()->reference().display_name()}
            ==std::string{"m18-gold-a.wav"});
    session.gold.set_private_m18_gold_mutation_admission({});
    session.gold.selectGold(QUrl::fromLocalFile(goldB));
    QVERIFY(session.gold.has_gold());
    QVERIFY(session.gold.gold_resource());
    QVERIFY(std::string{session.gold.gold_resource()->reference().locator()}!=original);
    session.gold.clearGold();
    QVERIFY(!session.gold.has_gold());
}


void ProjectSessionTest::m18ProjectOpenBatchMustNotLeaveSaveAsUnguarded()
{
    QTemporaryDir dir;QVERIFY(dir.isValid());
    const auto src=wav(dir,QStringLiteral("batch-save-source.wav"),27,48000U);
    QVERIFY(!src.isEmpty());
    Session session;
    session.source.selectSource(QUrl::fromLocalFile(src));
    QVERIFY(session.source.has_source());
    const auto initial=dir.filePath(QStringLiteral("batch-save-initial.rgsml"));
    session.project.saveProjectAs(QUrl::fromLocalFile(initial));
    QVERIFY(QFileInfo::exists(initial));
    // Installing only an Open Project batch cannot grant an unrelated
    // SaveAs permission: the new output must not be created.
    session.project.set_private_m18_project_open_batch_begin(
        []()->core::Result<std::shared_ptr<const void>> {
            return core::Result<std::shared_ptr<const void>>::success(
                std::make_shared<int>(1));
        });
    const auto proposed=dir.filePath(QStringLiteral("batch-save-denied.rgsml"));
    // No Project API may be entered from a foreign worker once a Product
    // M18 gate is installed, including premature error QObjects/signals.
    QSignalSpy foreignSignals{&session.project,&app::ProjectSessionViewModel::changed};
    std::thread foreign([&session,&proposed,&initial] {
        session.project.saveProjectAs(QUrl::fromLocalFile(proposed));
        session.project.openProject(QUrl::fromLocalFile(initial));
    });
    foreign.join();
    QCOMPARE(foreignSignals.count(),0);
    QVERIFY(!QFileInfo::exists(proposed));
    session.project.saveProjectAs(QUrl::fromLocalFile(proposed));
    QVERIFY(!session.project.error_message().isEmpty());
    QVERIFY(!QFileInfo::exists(proposed));

    std::size_t saveCalls=0;
    session.project.set_private_m18_project_save_admission(
        [&](const char* op)->core::Status {
            if(op==nullptr)return core::Status::failure(core::Error{
                core::ErrorCode::InvalidState,"M18_PROJECT_SAVE_MISSING_OP"});
            ++saveCalls;
            return core::Status::failure(core::Error{
                core::ErrorCode::InvalidState,"M18_PROJECT_SAVE_WORKER_BUSY"});
        });
    // A status-only callback cannot protect an Open-batch Project SaveAs
    // over a long synchronous write. Refuse without invoking the callback.
    session.project.saveProjectAs(QUrl::fromLocalFile(proposed));
    QCOMPARE(saveCalls,std::size_t{0});
    QVERIFY(!QFileInfo::exists(proposed));
    // The legacy one-shot admission is still a supported isolated policy
    // when no Project-wide M18 batch is enabled (no background Product).
    session.project.set_private_m18_project_open_batch_begin({});
    session.project.saveProjectAs(QUrl::fromLocalFile(proposed));
    QCOMPARE(saveCalls,std::size_t{1});
    QVERIFY(!QFileInfo::exists(proposed));

    // A throw from an installed save gate fails closed before any file
    // allocation; it cannot be mistaken for an empty successful policy.
    session.project.set_private_m18_project_save_admission(
        [&](const char*)->core::Status {
            ++saveCalls;
            throw std::runtime_error("M18_PROJECT_SAVE_ADMISSION_THROWN");
        });
    session.project.saveProjectAs(QUrl::fromLocalFile(proposed));
    QCOMPARE(saveCalls,std::size_t{2});
    QVERIFY(!QFileInfo::exists(proposed));

    // Installing two competing SaveAs admission modes must be rejected:
    // the Project cannot choose the more permissive callback.
    session.project.set_private_m18_project_save_admission(
        [&](const char*)->core::Status {
            ++saveCalls;return core::Status::success();
        });
    session.project.set_private_m18_project_mutation_admission(
        [](const char*)->core::Status {return core::Status::success();});
    session.project.saveProjectAs(QUrl::fromLocalFile(proposed));
    QCOMPARE(saveCalls,std::size_t{2});
    QVERIFY(!QFileInfo::exists(proposed));

    // A genuine M18 Product must furnish one real exclusive RAII batch
    // for both Open and SaveAs; a mere status callback is insufficient.
    session.project.set_private_m18_project_mutation_admission({});
    session.project.set_private_m18_project_save_admission({});
    session.project.set_private_m18_project_open_batch_begin(
        []()->core::Result<std::shared_ptr<const void>> {
            return core::Result<std::shared_ptr<const void>>::success(
                std::make_shared<int>(1));
        });
    bool batchHeld=false;
    std::size_t batchesStarted=0,batchesReleased=0;
    struct SaveScope final {
        SaveScope(bool* a,std::size_t* r):active(a),released(r){}
        SaveScope(const SaveScope&)=delete;
        SaveScope& operator=(const SaveScope&)=delete;
        bool* active;std::size_t* released;
        ~SaveScope(){*active=false;++*released;}
    };
    session.project.set_private_m18_project_save_batch_begin(
        [&]()->core::Result<std::shared_ptr<const void>> {
            if(batchHeld)
                return core::Result<std::shared_ptr<const void>>::failure(
                    core::Error{core::ErrorCode::InvalidState,
                                "M18_PROJECT_SAVE_ALREADY_BUSY"});
            batchHeld=true;++batchesStarted;
            std::shared_ptr<const void> lease=
                std::make_shared<SaveScope>(
                    &batchHeld,&batchesReleased);
            return core::Result<std::shared_ptr<const void>>::success(
                std::move(lease));
        });
    bool observedFinalPublicationInsideLease=false;
    QObject::connect(&session.project,&app::ProjectSessionViewModel::changed,
        &session.project,[&] {
            if(session.project.status_text()==
               QStringLiteral("Project saved and verified."))
                observedFinalPublicationInsideLease=batchHeld;
        });
    session.project.saveProjectAs(QUrl::fromLocalFile(proposed));
    QVERIFY(observedFinalPublicationInsideLease);
    QCOMPARE(batchesStarted,std::size_t{1});
    QCOMPARE(batchesReleased,std::size_t{1});
    QVERIFY(!batchHeld);
    QVERIFY(QFileInfo::exists(proposed));
    QCOMPARE(session.project.error_message(),QString());
    // A collision after admission is a failed transaction, not a
    // permanently held Single-Writer epoch or permission to overwrite.
    QFile published{proposed};
    QVERIFY(published.open(QIODevice::ReadOnly));
    const auto originalBytes=published.readAll();
    published.close();
    session.project.saveProjectAs(QUrl::fromLocalFile(proposed));
    QCOMPARE(batchesStarted,std::size_t{2});
    QCOMPARE(batchesReleased,std::size_t{2});
    QVERIFY(!batchHeld);
    QVERIFY(!session.project.error_message().isEmpty());
    QVERIFY(published.open(QIODevice::ReadOnly));
    QCOMPARE(published.readAll(),originalBytes);
    published.close();
    session.project.set_private_m18_project_save_batch_begin({});
    session.project.set_private_m18_project_open_batch_begin({});
}

void ProjectSessionTest::m18SaveOnlyPolicyCannotOpenProjectWithoutEpoch()
{
    QTemporaryDir dir;QVERIFY(dir.isValid());
    const auto oldSource=wav(dir,QStringLiteral("old-open-source.wav"),19);
    const auto newSource=wav(dir,QStringLiteral("new-open-source.wav"),31);
    QVERIFY(!oldSource.isEmpty()&&!newSource.isEmpty());
    Session author;
    author.source.selectSource(QUrl::fromLocalFile(newSource));
    QVERIFY(author.source.has_source());
    const auto projectPath=dir.filePath(QStringLiteral("new-project.rgsml"));
    author.project.saveProjectAs(QUrl::fromLocalFile(projectPath));
    QCOMPARE(author.project.error_message(),QString());

    Session reopened;
    reopened.source.selectSource(QUrl::fromLocalFile(oldSource));
    QVERIFY(reopened.source.has_source());
    const std::string originalLocator{
        reopened.source.source_resource()->reference().locator()};
    std::size_t saveBatches=0,openBatches=0;
    reopened.project.set_private_m18_project_save_batch_begin(
        [&]()->core::Result<std::shared_ptr<const void>> {
            ++saveBatches;
            return core::Result<std::shared_ptr<const void>>::success(
                std::make_shared<int>(1));
        });
    reopened.project.openProject(QUrl::fromLocalFile(projectPath));
    QVERIFY(!reopened.project.error_message().isEmpty());
    QCOMPARE(openBatches,std::size_t{0});
    QCOMPARE(saveBatches,std::size_t{0});
    QVERIFY(reopened.source.has_source());
    QVERIFY(std::string{reopened.source.source_resource()->reference().locator()}
        ==originalLocator);

    // A separately installed SaveAs status callback still cannot protect
    // destructive Open Project without its own exclusive admission.
    reopened.project.set_private_m18_project_save_batch_begin({});
    reopened.project.set_private_m18_project_save_admission(
        [](const char*)->core::Status {return core::Status::success();});
    reopened.project.openProject(QUrl::fromLocalFile(projectPath));
    QVERIFY(!reopened.project.error_message().isEmpty());
    QVERIFY(std::string{reopened.source.source_resource()->reference().locator()}
        ==originalLocator);

    reopened.project.set_private_m18_project_open_batch_begin(
        [&]()->core::Result<std::shared_ptr<const void>> {
            ++openBatches;
            return core::Result<std::shared_ptr<const void>>::success(
                std::make_shared<int>(2));
        });
    reopened.project.openProject(QUrl::fromLocalFile(projectPath));
    QCOMPARE(reopened.project.error_message(),QString());
    QCOMPARE(openBatches,std::size_t{1});
    QVERIFY(reopened.source.has_source());
    QVERIFY(std::string{reopened.source.source_resource()->reference().locator()}
        !=originalLocator);
    reopened.project.set_private_m18_project_open_batch_begin({});
    reopened.project.set_private_m18_project_save_admission({});
}

void ProjectSessionTest::m18NestedProjectCommandsRefusedDuringOpenBatch()
{
    QTemporaryDir dir;QVERIFY(dir.isValid());
    const auto oldSource=wav(dir,QStringLiteral("nested-old.wav"),14);
    const auto newSource=wav(dir,QStringLiteral("nested-new.wav"),17);
    QVERIFY(!oldSource.isEmpty()&&!newSource.isEmpty());
    Session author;
    author.source.selectSource(QUrl::fromLocalFile(newSource));
    const auto toOpen=dir.filePath(QStringLiteral("nested-project.rgsml"));
    author.project.saveProjectAs(QUrl::fromLocalFile(toOpen));
    QVERIFY(QFileInfo::exists(toOpen));

    Session session;
    session.source.selectSource(QUrl::fromLocalFile(oldSource));
    QVERIFY(session.source.has_source());
    const auto deniedSave=dir.filePath(QStringLiteral("nested-open-save.rgsml"));
    std::size_t openBatches=0,saveBatches=0;
    session.project.set_private_m18_project_save_batch_begin(
        [&]()->core::Result<std::shared_ptr<const void>> {
            ++saveBatches;
            return core::Result<std::shared_ptr<const void>>::success(
                std::make_shared<int>(1));
        });
    session.project.set_private_m18_project_open_batch_begin(
        [&]()->core::Result<std::shared_ptr<const void>> {
            ++openBatches;
            // Bounded fault injection: absent single-writer protection
            // would recurse only once, then the assertions fail.
            if(openBatches==1) {
                // A callback must never destroy its own std::function
                // while the Product's Project-open lease is being issued.
                session.project.set_private_m18_project_open_batch_begin({});
                session.project.set_private_m18_project_save_batch_begin({});
                session.project.openProject(QUrl::fromLocalFile(toOpen));
                session.project.saveProjectAs(QUrl::fromLocalFile(deniedSave));
            }
            return core::Result<std::shared_ptr<const void>>::success(
                std::make_shared<int>(2));
        });
    std::thread foreignOpenDisarm([&] {
        session.project.set_private_m18_project_open_batch_begin({});
        session.project.set_private_m18_project_save_batch_begin({});
    });
    foreignOpenDisarm.join();
    session.project.openProject(QUrl::fromLocalFile(toOpen));
    QCOMPARE(openBatches,std::size_t{1});
    QCOMPARE(saveBatches,std::size_t{0});
    QVERIFY(!QFileInfo::exists(deniedSave));
    QCOMPARE(session.project.error_message(),QString());
    QVERIFY(session.source.has_source());
    QVERIFY(std::string{session.source.source_resource()->reference().display_name()}
        ==std::string{"nested-new.wav"});

    // The same initial Project may be opened again after the scope is
    // released: outer epoch ownership must not become permanently BUSY.
    session.project.openProject(QUrl::fromLocalFile(toOpen));
    QCOMPARE(openBatches,std::size_t{2});
    QCOMPARE(saveBatches,std::size_t{0});
    QCOMPARE(session.project.error_message(),QString());
}

void ProjectSessionTest::m18NestedProjectCommandsRefusedDuringSaveBatch()
{
    QTemporaryDir dir;QVERIFY(dir.isValid());
    const auto source=wav(dir,QStringLiteral("nested-save-source.wav"),21);
    QVERIFY(!source.isEmpty());
    Session session;
    session.source.selectSource(QUrl::fromLocalFile(source));
    QVERIFY(session.source.has_source());
    const auto first=dir.filePath(QStringLiteral("nested-first.rgsml"));
    session.project.saveProjectAs(QUrl::fromLocalFile(first));
    QVERIFY(QFileInfo::exists(first));

    const auto outer=dir.filePath(QStringLiteral("nested-outer.rgsml"));
    const auto inner=dir.filePath(QStringLiteral("nested-must-not-create.rgsml"));
    const auto second=dir.filePath(QStringLiteral("nested-after-return.rgsml"));
    std::size_t saveBatches=0,openBatches=0;
    session.project.set_private_m18_project_open_batch_begin(
        [&]()->core::Result<std::shared_ptr<const void>> {
            ++openBatches;
            return core::Result<std::shared_ptr<const void>>::success(
                std::make_shared<int>(1));
        });
    session.project.set_private_m18_project_save_batch_begin(
        [&]()->core::Result<std::shared_ptr<const void>> {
            ++saveBatches;
            // A nested Product callback may not uninstall the SaveAs
            // lease provider or escape the active Project epoch.
            session.project.set_private_m18_project_save_batch_begin({});
            session.project.set_private_m18_project_open_batch_begin({});
            // Simulate a synchronous Qt callback trying to start another
            // Project mutation while the first SaveAs lease is being issued.
            session.project.saveProjectAs(QUrl::fromLocalFile(inner));
            session.project.openProject(QUrl::fromLocalFile(first));
            return core::Result<std::shared_ptr<const void>>::success(
                std::make_shared<int>(2));
        });
    std::thread foreignSaveDisarm([&] {
        session.project.set_private_m18_project_save_batch_begin({});
        session.project.set_private_m18_project_open_batch_begin({});
    });
    foreignSaveDisarm.join();
    session.project.saveProjectAs(QUrl::fromLocalFile(outer));
    QCOMPARE(saveBatches,std::size_t{1});
    QCOMPARE(openBatches,std::size_t{0});
    QVERIFY(QFileInfo::exists(outer));
    QVERIFY(!QFileInfo::exists(inner));
    QCOMPARE(session.project.error_message(),QString());

    // The owner sentinel is RAII: no stale BUSY remains after returning.
    session.project.saveProjectAs(QUrl::fromLocalFile(second));
    QCOMPARE(saveBatches,std::size_t{2});
    QCOMPARE(openBatches,std::size_t{0});
    QVERIFY(QFileInfo::exists(second));
    QVERIFY(!QFileInfo::exists(inner));
}

void ProjectSessionTest::m18SaveBatchMissingOrThrowingFailsClosed()
{
    QTemporaryDir dir;QVERIFY(dir.isValid());
    const auto source=wav(dir,QStringLiteral("m18-save-fail-source.wav"),11);
    QVERIFY(!source.isEmpty());
    Session session;
    session.source.selectSource(QUrl::fromLocalFile(source));
    QVERIFY(session.source.has_source());
    const auto initial=dir.filePath(QStringLiteral("m18-save-initial.rgsml"));
    session.project.saveProjectAs(QUrl::fromLocalFile(initial));
    QCOMPARE(session.project.error_message(),QString());
    const auto priorName=session.project.project_display_name();

    session.project.set_private_m18_project_open_batch_begin(
        []()->core::Result<std::shared_ptr<const void>> {
            return core::Result<std::shared_ptr<const void>>::success(
                std::make_shared<int>(1));
        });
    const auto destination=dir.filePath(QStringLiteral("m18-save-attempt.rgsml"));
    std::size_t calls=0;
    session.project.set_private_m18_project_save_batch_begin(
        [&]()->core::Result<std::shared_ptr<const void>> {
            ++calls;
            return core::Result<std::shared_ptr<const void>>::success(
                std::shared_ptr<const void>{});
        });
    session.project.saveProjectAs(QUrl::fromLocalFile(destination));
    QCOMPARE(calls,std::size_t{1});
    QVERIFY(!QFileInfo::exists(destination));
    QCOMPARE(session.project.project_display_name(),priorName);

    session.project.set_private_m18_project_save_batch_begin(
        [&]()->core::Result<std::shared_ptr<const void>> {
            ++calls;
            throw std::runtime_error("M18_SAVE_BATCH_FAULT");
        });
    session.project.saveProjectAs(QUrl::fromLocalFile(destination));
    QCOMPARE(calls,std::size_t{2});
    QVERIFY(!QFileInfo::exists(destination));
    QCOMPARE(session.project.project_display_name(),priorName);

    // Two independently granting callbacks are not one coherent epoch.
    session.project.set_private_m18_project_save_batch_begin(
        [&]()->core::Result<std::shared_ptr<const void>> {
            ++calls;
            return core::Result<std::shared_ptr<const void>>::success(
                std::make_shared<int>(2));
        });
    session.project.set_private_m18_project_save_admission(
        [](const char*)->core::Status {return core::Status::success();});
    session.project.saveProjectAs(QUrl::fromLocalFile(destination));
    QCOMPARE(calls,std::size_t{2});
    QVERIFY(!QFileInfo::exists(destination));
    QCOMPARE(session.project.project_display_name(),priorName);

    session.project.set_private_m18_project_save_admission({});
    session.project.saveProjectAs(QUrl::fromLocalFile(destination));
    QCOMPARE(calls,std::size_t{3});
    QCOMPARE(session.project.error_message(),QString());
    QVERIFY(QFileInfo::exists(destination));
    session.project.set_private_m18_project_save_batch_begin({});
    session.project.set_private_m18_project_open_batch_begin({});
}

void ProjectSessionTest::
m18ProjectMutationDeniedBeforeOpenOrSavePublication()
{
    // Opt-in PREPRODUCTION Product epoch BUSY: denied Project open/save
    // must not replace a SOURCE, rate, chain, or publish a new project.
    QTemporaryDir dir;QVERIFY(dir.isValid());
    const auto src=wav(dir,QStringLiteral("current.wav"),4,48000U);
    QVERIFY(!src.isEmpty());
    Session author;
    author.source.selectSource(QUrl::fromLocalFile(src));
    QVERIFY(author.source.has_source());
    const auto initial=dir.filePath(QStringLiteral("good.rgsml"));
    author.project.saveProjectAs(QUrl::fromLocalFile(initial));
    QCOMPARE(author.project.error_message(),QString());
    QVERIFY(QFileInfo::exists(initial));
    std::size_t blockedWrites=0;
    author.project.set_private_m18_project_mutation_admission(
        [&](const char*)->core::Status {
            ++blockedWrites;
            return core::Status::failure(core::Error{
                core::ErrorCode::InvalidState,"M18_PROJECT_COMMIT_BUSY"});
        });
    const auto deniedOutput=dir.filePath(QStringLiteral("blocked.rgsml"));
    author.project.saveProjectAs(QUrl::fromLocalFile(deniedOutput));
    QVERIFY(!author.project.error_message().isEmpty());
    QVERIFY(!QFileInfo::exists(deniedOutput));
    QCOMPARE(blockedWrites,std::size_t{1});
    author.project.set_private_m18_project_mutation_admission({});

    Session reopened;
    std::size_t blockedOpens=0;
    std::size_t attemptedSourceAdoptions=0;
    // Shared busy policy: project must stop BEFORE entering any Source
    // adoption callback. No Qt event-loop pumping or half-open session.
    reopened.source.set_private_m18_source_mutation_admission(
        [&](const char*)->core::Status {
            ++attemptedSourceAdoptions;
            return core::Status::failure(core::Error{
                core::ErrorCode::InvalidState,"M18_SOURCE_COMMIT_BUSY"});
        });
    reopened.project.set_private_m18_project_mutation_admission(
        [&](const char*)->core::Status {
            ++blockedOpens;
            return core::Status::failure(core::Error{
                core::ErrorCode::InvalidState,"M18_PROJECT_COMMIT_BUSY"});
        });
    reopened.project.openProject(QUrl::fromLocalFile(initial));
    QCOMPARE(blockedOpens,std::size_t{1});
    QCOMPARE(attemptedSourceAdoptions,std::size_t{0});
    QVERIFY(!reopened.project.error_message().isEmpty());
    QVERIFY(!reopened.source.has_source());
    reopened.project.set_private_m18_project_mutation_admission({});
    reopened.source.set_private_m18_source_mutation_admission({});
    reopened.project.openProject(QUrl::fromLocalFile(initial));
    QCOMPARE(reopened.project.error_message(),QString());
    QVERIFY(reopened.source.has_source());
    QCOMPARE(reopened.source.sample_rate_hz(),qint64{48000});
}

void ProjectSessionTest::
m18ProjectOpenBatchKeepsWorkerLockAcrossNestedSourceCommit()
{
    QTemporaryDir dir;QVERIFY(dir.isValid());
    const auto src=wav(dir,QStringLiteral("batch-source.wav"),4,48000U);
    const auto goldPath=wav(dir,QStringLiteral("batch-gold.wav"),7,48000U);
    QVERIFY(!src.isEmpty()&&!goldPath.isEmpty());
    Session author;
    author.source.selectSource(QUrl::fromLocalFile(src));
    QVERIFY(author.source.has_source());
    author.gold.selectGold(QUrl::fromLocalFile(goldPath));
    QVERIFY(author.gold.has_gold());
    app::MasterOutputRateState selectedMaster;
    selectedMaster.source_committed(author.source.sample_rate_hz());
    QVERIFY(selectedMaster.choose_master_rate(192000));
    author.project.set_master_output_rate_state(&selectedMaster);
    const auto projectPath=dir.filePath(QStringLiteral("batch.rgsml"));
    author.project.saveProjectAs(QUrl::fromLocalFile(projectPath));
    QVERIFY(QFileInfo::exists(projectPath));

    // One exclusive Product mutation batch surrounds every synchronous
    // Qt controller update in Project open, including Source adoption.
    struct Scope final {
        Scope(bool* active,std::size_t* released)
            :active_(active),released_(released) {}
        ~Scope(){*active_=false;++*released_;}
        bool* active_;
        std::size_t* released_;
    };
    Session reopened;
    app::MasterOutputRateState reopenedMaster;
    reopened.project.set_master_output_rate_state(&reopenedMaster);
    bool mutationActive=false;
    std::size_t batchesStarted=0,batchesReleased=0,sourceAdoptions=0;
    std::size_t goldAdoptions=0,rateAdoptions=0;
    reopened.project.set_private_m18_project_open_batch_begin(
        [&]()->core::Result<std::shared_ptr<const void>> {
            ++batchesStarted;
            mutationActive=true;
            std::shared_ptr<const void> token=
                std::make_shared<Scope>(&mutationActive,&batchesReleased);
            return core::Result<std::shared_ptr<const void>>::success(
                std::move(token));
        });
    reopened.source.set_private_m18_source_mutation_admission(
        [&](const char*)->core::Status {
            ++sourceAdoptions;
            if(mutationActive)return core::Status::success();
            return core::Status::failure(core::Error{
                core::ErrorCode::InvalidState,
                "M18_SOURCE_MUTATION_WITHOUT_PROJECT_BATCH"});
        });
    reopened.gold.set_private_m18_gold_mutation_admission(
        [&](const char*)->core::Status {
            ++goldAdoptions;
            return mutationActive?core::Status::success()
                :core::Status::failure(core::Error{
                    core::ErrorCode::InvalidState,
                    "M18_GOLD_MUTATION_OUTSIDE_PROJECT_BATCH"});
        });
    reopenedMaster.set_private_m18_rate_mutation_admission([&] {
        ++rateAdoptions;
        return mutationActive;
    });
    reopened.project.openProject(QUrl::fromLocalFile(projectPath));
    QCOMPARE(reopened.project.error_message(),QString());
    QVERIFY(reopened.source.has_source());
    QVERIFY(reopened.gold.has_gold());
    QCOMPARE(reopenedMaster.master_rate_hz(),qint64{192000});
    QCOMPARE(goldAdoptions,std::size_t{1});
    // M18 now explicitly admits BOTH nested SOURCE-rate adoption and
    // persisted MASTER target selection through the same held Project
    // lease. Previously the void SOURCE-rate reset bypassed the epoch
    // and this test counted only the final target edit.
    QCOMPARE(rateAdoptions,std::size_t{2});
    QCOMPARE(batchesStarted,std::size_t{1});
    QCOMPARE(sourceAdoptions,std::size_t{1});
    QCOMPARE(batchesReleased,std::size_t{1});
    QVERIFY(!mutationActive); // Product batch closed at function exit.

    // A denied batch must fail BEFORE transport stop and Source adoption.
    Session denied;
    std::size_t deniedSourceAdoptions=0;
    denied.project.set_private_m18_project_open_batch_begin(
        []()->core::Result<std::shared_ptr<const void>> {
            return core::Result<std::shared_ptr<const void>>::failure(
                core::Error{core::ErrorCode::InvalidState,
                            "M18_PRODUCT_PROJECT_COMMIT_ALREADY_BUSY"});
        });
    denied.source.set_private_m18_source_mutation_admission(
        [&](const char*)->core::Status {
            ++deniedSourceAdoptions;
            return core::Status::success();
        });
    denied.project.openProject(QUrl::fromLocalFile(projectPath));
    QVERIFY(!denied.project.error_message().isEmpty());
    QVERIFY(!denied.source.has_source());
    QCOMPARE(deniedSourceAdoptions,std::size_t{0});

    // An inner Source admission can fail *after* the outer Product batch
    // was acquired. Its RAII ownership must still be released on this
    // early return, so a subsequent legal Project open cannot inherit a
    // permanently busy Product epoch.
    Session failedInner;
    bool innerBatchActive=false;
    std::size_t innerBatches=0,innerReleases=0,innerAttempts=0;
    failedInner.project.set_private_m18_project_open_batch_begin(
        [&]()->core::Result<std::shared_ptr<const void>> {
            if(innerBatchActive)
                return core::Result<std::shared_ptr<const void>>::failure(
                    core::Error{core::ErrorCode::InvalidState,
                                "M18_BATCH_ALREADY_ACTIVE_AFTER_ERROR"});
            ++innerBatches;
            innerBatchActive=true;
            std::shared_ptr<const void> owner=
                std::make_shared<Scope>(&innerBatchActive,&innerReleases);
            return core::Result<std::shared_ptr<const void>>::success(
                std::move(owner));
        });
    failedInner.source.set_private_m18_source_mutation_admission(
        [&](const char*)->core::Status {
            ++innerAttempts;
            return core::Status::failure(core::Error{
                core::ErrorCode::InvalidState,
                "M18_NESTED_SOURCE_ADMISSION_REJECTED"});
        });
    failedInner.project.openProject(QUrl::fromLocalFile(projectPath));
    QVERIFY(!failedInner.project.error_message().isEmpty());
    QVERIFY(!failedInner.source.has_source());
    QCOMPARE(innerBatches,std::size_t{1});
    QCOMPARE(innerReleases,std::size_t{1});
    QCOMPARE(innerAttempts,std::size_t{1});
    QVERIFY(!innerBatchActive);
    failedInner.source.set_private_m18_source_mutation_admission({});
    failedInner.project.openProject(QUrl::fromLocalFile(projectPath));
    QVERIFY(failedInner.source.has_source());
    QCOMPARE(innerBatches,std::size_t{2});
    QCOMPARE(innerReleases,std::size_t{2});
    QVERIFY(!innerBatchActive);
}

void ProjectSessionTest::master_rate_save_open_and_invalid_atomic()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const auto sourcePath=wav(dir,QStringLiteral("rate-source.wav"),0,44'100U);
    QVERIFY(!sourcePath.isEmpty());
    Session author;
    author.source.selectSource(QUrl::fromLocalFile(sourcePath));
    app::MasterOutputRateState selected;
    // This case specifically verifies SOURCE 44.1 -> MASTER 192, not
    // the default 48 kHz WAV fixture used by the other Project tests.
    QCOMPARE(author.source.sample_rate_hz(),qint64{44100});
    selected.source_committed(author.source.sample_rate_hz());
    author.project.set_master_output_rate_state(&selected);
    QCOMPARE(selected.master_rate_hz(),qint64{44100});
    QVERIFY(selected.choose_master_rate(192000));
    const auto path=dir.filePath(QStringLiteral("master192.rgsml"));
    author.project.saveProjectAs(QUrl::fromLocalFile(path));
    QCOMPARE(author.project.error_message(),QString());

    auto saved=load_project(path);
    QVERIFY(saved);
    auto decoded=project::MasterOutputRatePreference::read(
        saved.value()->document().output);
    QVERIFY(decoded);
    QVERIFY(decoded.value()->has_value());
    QCOMPARE(decoded.value()->value(),std::int64_t{192000});

    Session reopened;
    app::MasterOutputRateState restored;
    reopened.project.set_master_output_rate_state(&restored);
    reopened.project.openProject(QUrl::fromLocalFile(path));
    QCOMPARE(reopened.project.error_message(),QString());
    QVERIFY(!reopened.project.degraded()); // recognized known output schema
    QCOMPARE(restored.source_rate_hz(),qint64{44100});
    QCOMPARE(restored.master_rate_hz(),qint64{192000});

    // M18 preproduction: Project open must fail closed if an outer worker
    // commit denies its nested MASTER mutation. Never Q_ASSERT/crash in
    // debug or continue saving metadata with the wrong 44.1k target.
    Session deniedRate;
    app::MasterOutputRateState deniedMaster;
    deniedRate.project.set_master_output_rate_state(&deniedMaster);
    std::size_t deniedRateEdits=0;
    deniedMaster.set_private_m18_rate_mutation_admission([&] {
        ++deniedRateEdits;
        return false;
    });
    deniedRate.project.openProject(QUrl::fromLocalFile(path));
    QVERIFY(!deniedRate.project.error_message().isEmpty());
    QCOMPARE(deniedRateEdits,std::size_t{1});
    // The first denied M18 gate now applies to SOURCE-rate restoration
    // itself, before any MASTER rate is published. The former expectation
    // (44.1k/44.1k) relied on an unsafe legacy void-rate bypass.
    QCOMPARE(deniedMaster.source_rate_hz(),qint64{0});
    QCOMPARE(deniedMaster.master_rate_hz(),qint64{0});
    QCOMPARE(deniedMaster.rate_revision(),std::uint64_t{0});
    // SOURCE adoption may already have occurred under this deliberately
    // incomplete per-controller test setup; the real Product requires a
    // Project-wide exclusive mutation batch and revoked export consent.
    QVERIFY(deniedRate.source.has_source());
    deniedMaster.set_private_m18_rate_mutation_admission({});
    deniedRate.project.openProject(QUrl::fromLocalFile(path));
    QCOMPARE(deniedRate.project.error_message(),QString());
    QCOMPARE(deniedMaster.master_rate_hz(),qint64{192000});

    const auto second=dir.filePath(QStringLiteral("master192-again.rgsml"));
    reopened.project.saveProjectAs(QUrl::fromLocalFile(second));
    QCOMPARE(reopened.project.error_message(),QString());
    auto again=load_project(second);
    QVERIFY(again);
    auto recovered=project::MasterOutputRatePreference::read(
        again.value()->document().output);
    QVERIFY(recovered);
    QCOMPARE(recovered.value()->value(),std::int64_t{192000});

    // Known but malformed output: fail before replacing live SOURCE or
    // even touching the rate authority revision.
    auto malformedDoc=saved.value()->document();
    auto badValue=project::OpaqueJsonValue::parse(
        R"({"targetMasterOutputRateHz":"192000"})");
    QVERIFY(badValue);
    malformedDoc.output=*badValue.value();
    auto malformed=project::ProjectSnapshot::create(malformedDoc);
    QVERIFY(malformed);
    const auto invalidPath=dir.filePath(QStringLiteral("invalid-rate.rgsml"));
    QVERIFY(write_project(invalidPath,*malformed.value()));
    const auto oldSource=reopened.source.source_resource()->reference().locator();
    const auto oldRevision=restored.rate_revision();
    reopened.project.openProject(QUrl::fromLocalFile(invalidPath));
    QVERIFY(!reopened.project.error_message().isEmpty());
    QCOMPARE(restored.rate_revision(),oldRevision);
    QCOMPARE(restored.master_rate_hz(),qint64{192000});
    QCOMPARE(reopened.source.source_resource()->reference().locator(),oldSource);
}

void ProjectSessionTest::
m13FreshProtectedPopulationUsesActualNotPredictedCandidate()
{
    namespace a=app::l3_automatch;
    namespace m13=a::m13_frozen;
    std::vector<a::m08_frozen::AuthenticatedPairSlot> accepted;
    std::vector<a::m11_frozen::ProtectedComponent> acceptedK;
    for(const auto& binding:a::m07_frozen::kBindings) {
        a::m08_frozen::AuthenticatedPairSlot slot;
        slot.binding_id=std::string(binding.binding_id);
        slot.source_feature_id=std::string(binding.source_feature_id);
        slot.exact_feature_dependency="test-only-immutable-definition";
        slot.feature_authority_attested=true;
        const std::size_t count=binding.component_share==
            a::m07_frozen::ComponentShare::thirds?3U:1U;
        for(std::size_t i=0;i<count;++i) {
            slot.configured.push_back({true,1.0,{0.0},{1.0},0.8,true});
            acceptedK.push_back({true,true,true,0.0,1.0,0.5,0.8,0.01});
        }
        accepted.push_back(std::move(slot));
    }
    m13::M13FreshNativePopulation fresh{{},accepted};
    QVERIFY(m13::m13_same_accepted_native_population(accepted,fresh));
    QVERIFY(m13::verify_m13_fresh_protected_population(
        accepted,fresh,acceptedK,true,true).is_admissible());
    // A fresh regression must fail even when the original M10
    // prediction was safe. Never use the stale candidate in K.
    fresh.native_population->front().configured.front().current_candidate_z=0.1;
    QCOMPARE(m13::verify_m13_fresh_protected_population(
        accepted,fresh,acceptedK,true,true).reason,
        a::m11_frozen::NoRegressionReason::protected_component_regressed);
    fresh.native_population->front().configured.front().current_candidate_z.reset();
    QVERIFY(!m13::verify_m13_fresh_protected_population(
        accepted,fresh,acceptedK,true,true).is_admissible());
    fresh.native_population=accepted;
    fresh.native_population->back().configured.front().paired_native_support=0.5;
    QVERIFY(!m13::m13_same_accepted_native_population(accepted,fresh));
    fresh.native_population=accepted;
    fresh.native_population->back().exact_feature_dependency="different-definition";
    QVERIFY(!m13::m13_same_accepted_native_population(accepted,fresh));
    fresh.native_population=accepted;
    QVERIFY(!m13::verify_m13_fresh_protected_population(
        accepted,fresh,acceptedK,false,true).is_admissible());
    {
        auto wrong=accepted;
        wrong[1].source_feature_id="foreign-source";
        m13::M13FreshNativePopulation twin{{},wrong};
        QVERIFY(!m13::m13_same_accepted_native_population(wrong,twin));
        wrong=accepted;
        wrong[0].source_feature_id=std::string(
            a::m07_frozen::kBindings[0].exclusive_fallback_feature_id);
        twin.native_population=wrong;
        QVERIFY(m13::m13_same_accepted_native_population(wrong,twin));
    }
    {
        auto wrong=accepted;
        wrong[1].configured.push_back(wrong[1].configured.front());
        m13::M13FreshNativePopulation twin{{},wrong};
        QVERIFY(!m13::m13_same_accepted_native_population(wrong,twin));
        wrong=accepted;
        wrong[6].configured.pop_back();
        twin.native_population=wrong;
        QVERIFY(!m13::m13_same_accepted_native_population(wrong,twin));
    }
    {
        auto wrong=accepted;
        wrong.front().configured.front().paired_native_support=1.01;
        m13::M13FreshNativePopulation twin{{},wrong};
        QVERIFY(!m13::m13_same_accepted_native_population(wrong,twin));
        wrong.front().configured.front().paired_native_support=-0.01;
        twin.native_population=wrong;
        QVERIFY(!m13::m13_same_accepted_native_population(wrong,twin));
    }
    {
        auto wrong=accepted;
        wrong.front().configured.front().prepared.z=
            std::numeric_limits<double>::infinity();
        m13::M13FreshNativePopulation twin{{},wrong};
        QVERIFY(!m13::m13_same_accepted_native_population(wrong,twin));
        wrong=accepted;
        wrong.front().configured.front().reference.z=
            -std::numeric_limits<double>::infinity();
        twin.native_population=wrong;
        QVERIFY(!m13::m13_same_accepted_native_population(wrong,twin));
    }
    {
        auto wrong=accepted;
        auto& item=wrong.front().configured.front();
        item.prepared.z.reset();
        m13::M13FreshNativePopulation twin{{},wrong};
        QVERIFY(!m13::m13_same_accepted_native_population(wrong,twin));
        item.paired_native_support=0.0;
        item.current_valid=false;
        twin.native_population=wrong;
        QVERIFY(m13::m13_same_accepted_native_population(wrong,twin));
    }
    {
        auto definition=a::m07_frozen::kBindings[1];
        auto component=accepted[1].configured.front();
        component.candidate_native.value=0.0;
        component.current_candidate_z=0.0;
        QVERIFY(m13::m13_native_coordinate_consistent(definition,component));
        definition.transform=static_cast<a::m07_frozen::Transform>(255);
        QVERIFY(!m13::m13_native_coordinate_consistent(definition,component));
    }
    {
        auto item=accepted[1].configured.front();
        const auto& definition=a::m07_frozen::kBindings[1];
        item.candidate_native.value=0.8;
        QVERIFY(m13::m13_native_coordinate_consistent(definition,item));
        item.current_candidate_z.reset();
        QVERIFY(!m13::m13_native_coordinate_consistent(definition,item));
        item.current_candidate_z=0.8;
        item.candidate_native.value.reset();
        QVERIFY(!m13::m13_native_coordinate_consistent(definition,item));
    }
    {
        auto item=accepted[2].configured.front();
        const auto& definition=a::m07_frozen::kBindings[2];
        item.candidate_native.value=1024.0;
        item.current_candidate_z=10.0;
        QVERIFY(m13::m13_native_coordinate_consistent(definition,item));
        item.current_candidate_z=9.0;
        QVERIFY(!m13::m13_native_coordinate_consistent(definition,item));
        item.candidate_native.value=0.0;
        QVERIFY(!m13::m13_native_coordinate_consistent(definition,item));
    }
    {
        auto item=accepted[18].configured.front();
        const auto& definition=a::m07_frozen::kBindings[18];
        item.candidate_native.endpoint=a::m08_frozen::Endpoint::mono_side_muted;
        item.candidate_native.value=0.0;
        item.current_candidate_z=-24.0;
        QVERIFY(m13::m13_native_coordinate_consistent(definition,item));
        item.candidate_native.value=0.5;
        QVERIFY(!m13::m13_native_coordinate_consistent(definition,item));
        item.candidate_native.endpoint=a::m08_frozen::Endpoint::ordinary;
        item.candidate_native.value=0.0;
        QVERIFY(!m13::m13_native_coordinate_consistent(definition,item));
    }
    {
        auto item=accepted[18].configured.front();
        const auto& definition=a::m07_frozen::kBindings[18];
        item.candidate_native.endpoint=a::m08_frozen::Endpoint::positive_width_floor;
        item.candidate_native.value=std::exp2(-24.0);
        item.current_candidate_z=-24.0;
        QVERIFY(m13::m13_native_coordinate_consistent(definition,item));
        item.candidate_native.value=std::exp2(-25.0);
        item.current_candidate_z=-25.0;
        QVERIFY(!m13::m13_native_coordinate_consistent(definition,item));
    }
    {
        auto item=accepted[21].configured.front();
        const auto& definition=a::m07_frozen::kBindings[21];
        item.candidate_native.value=0.0;
        item.current_candidate_z=0.0;
        QVERIFY(m13::m13_native_coordinate_consistent(definition,item));
        item.candidate_native.value=1.01;
        QVERIFY(!m13::m13_native_coordinate_consistent(definition,item));
        item.candidate_native.value=0.5;
        QVERIFY(!m13::m13_native_coordinate_consistent(definition,item));
    }
    {
        a::m08_frozen::AuthenticatedPairComponent predicted;
        auto observed=predicted;
        QVERIFY(!m13::m13_requires_native_numeric_comparison(predicted,observed));
        predicted.current_valid=true;
        predicted.paired_native_support=1.0;
        QVERIFY(m13::m13_requires_native_numeric_comparison(predicted,observed));
        predicted.current_valid=false;
        predicted.paired_native_support=0.0;
        observed.candidate_native.selector="different-selector";
        QVERIFY(m13::m13_requires_native_numeric_comparison(predicted,observed));
        observed=predicted;
        observed.current_candidate_z=0.0;
        QVERIFY(m13::m13_requires_native_numeric_comparison(predicted,observed));
    }
    {
        auto truncated=acceptedK;
        truncated.pop_back();
        QVERIFY(!m13::verify_m13_fresh_protected_population(
            accepted,fresh,truncated,true,true).is_admissible());
        truncated=acceptedK;
        truncated.push_back(truncated.front());
        QVERIFY(!m13::verify_m13_fresh_protected_population(
            accepted,fresh,truncated,true,true).is_admissible());
        QVERIFY(!m13::verify_m13_fresh_protected_population(
            accepted,fresh,acceptedK,true,false).is_admissible());
    }
    // The L02 raw scalar must satisfy the native QTP tolerance and
    // identical structural membership, independently of solver ranking.
    auto& native=accepted[25].configured.front().candidate_native;
    native.value=0.8;
    native.selector="P50";
    native.population_identity="test-only-membership";
    native.valid_count=10U;
    native.configured_count=10U;
    fresh.native_population=accepted;
    auto& actual=fresh.native_population->at(25).configured.front();
    actual.current_candidate_z=0.805;
    actual.candidate_native.value=0.805;
    QCOMPARE(m13::compare_m13_accepted_and_fresh_native_bindings(
        accepted,fresh,true).rows[25].outcome,m13::BindingConformance::passed);
    actual.current_candidate_z=0.83;
    actual.candidate_native.value=0.83;
    QCOMPARE(m13::compare_m13_accepted_and_fresh_native_bindings(
        accepted,fresh,true).rows[25].outcome,m13::BindingConformance::failed);
    actual.candidate_native.population_identity.clear();
    QCOMPARE(m13::compare_m13_accepted_and_fresh_native_bindings(
        accepted,fresh,true).rows[25].outcome,m13::BindingConformance::unavailable);
    actual.candidate_native.population_identity="different-membership";
    QCOMPARE(m13::compare_m13_accepted_and_fresh_native_bindings(
        accepted,fresh,true).rows[25].outcome,m13::BindingConformance::failed);
    QVERIFY(!fresh.authorizes_m13_verified());
}

void ProjectSessionTest::
m12RealProductAtomicMaterializationUndoRedoAndSaveAs_data()
{
    QTest::addColumn<std::uint32_t>("sampleRateHz");
    QTest::addColumn<bool>("fullNative");
    QTest::newRow("44k1")<<std::uint32_t{44100}<<false;
    QTest::newRow("48k")<<std::uint32_t{48000}<<false;
    QTest::newRow("88k2")<<std::uint32_t{88200}<<false;
    QTest::newRow("96k")<<std::uint32_t{96000}<<false;
    QTest::newRow("176k4")<<std::uint32_t{176400}<<false;
    QTest::newRow("192k")<<std::uint32_t{192000}<<false;
    QTest::newRow("48k-full-native")<<std::uint32_t{48000}<<true;
}

void ProjectSessionTest::
m12RealProductAtomicMaterializationUndoRedoAndSaveAs()
{
    QFETCH(std::uint32_t,sampleRateHz);
    QFETCH(bool,fullNative);
    const std::int64_t fixtureFrames=fullNative?144000:512;
    namespace m=app::l3_automatch::m12_frozen;
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const auto source=wav(dir,QStringLiteral("m12-physical-source.wav"),23,
                          sampleRateHz);
    const auto reference=wav(dir,QStringLiteral("m12-physical-reference.wav"),51,
                             sampleRateHz);
    QVERIFY(!source.isEmpty()&&!reference.isEmpty());
    Session session;
    session.source.selectSource(QUrl::fromLocalFile(source));
    session.gold.selectGold(QUrl::fromLocalFile(reference));
    QVERIFY(session.source.has_source());
    QVERIFY(session.gold.has_gold());
    const auto baseline=dir.filePath(QStringLiteral("m12-physical-before.rgsml"));
    session.project.saveProjectAs(QUrl::fromLocalFile(baseline));
    QVERIFY2(QFileInfo::exists(baseline),
             session.project.error_message().toUtf8().constData());
    auto before=load_project(baseline);
    QVERIFY(before);
    const auto& beforeDoc=before.value()->document();
    QVERIFY(beforeDoc.references.activeReferenceId);
    QVERIFY(beforeDoc.pipeline.masteringChainId);
    QCOMPARE(beforeDoc.chains.size(),std::size_t{1});

    const auto id=[](const char* s) {
        return *core::Uuid::parse(s).value();
    };
    const auto mid=[&](const char* s) {
        return *dsp::ModuleInstanceId::from_uuid(id(s)).value();
    };
    auto baseRegistry=session.masteringChainState->registry_snapshot();
    auto expanded=dsp::ModuleRegistry::with_dynamic_eq_offline(
        *baseRegistry);
    QVERIFY(expanded);
    auto extended=dsp::ModuleRegistry::with_transient_shaper_offline(
        std::move(*expanded.value()));
    QVERIFY(extended);
    auto registry=std::make_shared<const dsp::ModuleRegistry>(
        std::move(*extended.value()));
    const auto plan=m::AcceptedPlanAndOwner{
        id("e5000000-0000-4000-8000-000000000001"),
        id("e5000000-0000-4000-8000-000000000002"),
        "accepted-product-plan","frozen-m10-winner",
        "frozen-m11-fixed","exact-source-reference-dependencies",
        1U,true,true,true,false};
    const auto transient=dsp::TransientShaperParameters::create(2.0,-1.0);
    const auto dynamic=dsp::DynamicEqParameters::create_default(
        id("e5000000-0000-4000-8000-000000000008"));
    QVERIFY(transient&&dynamic);
    const std::vector<m::ExactLinkedNode> winningNodes{
        {mid("e5000000-0000-4000-8000-000000000003"),
         id("e5000000-0000-4000-8000-000000000004"),
         "rgsml.dsp.transient-shaper",*transient.value()},
        {mid("e5000000-0000-4000-8000-000000000006"),
         id("e5000000-0000-4000-8000-000000000007"),
         "rgsml.dsp.dynamic-eq",*dynamic.value()}};
    const auto bindings=session.masteringChainState->execution_bindings();
    auto stage=m::stage_exact_m12_native_ref_linked(
        plan,session.masteringChainState->chain(),bindings,
        registry,winningNodes);
    QVERIFY(stage);
    const auto linkedId=id("e5000000-0000-4000-8000-000000000005");
    auto carrier=m::encode_exact_ref_linked_project_carrier(
        *stage.value(),linkedId);
    QVERIFY(carrier);
    const m::M12ProjectTransactionExpected expected{
        beforeDoc.sourceResourceId,*beforeDoc.references.activeReferenceId,
        *beforeDoc.pipeline.masteringChainId,beforeDoc.chains.front(),
        std::nullopt,true,true};
    auto draft=m::prepare_exact_m12_project_transaction(
        *before.value(),*carrier.value(),*stage.value(),expected);
    QVERIFY(draft);

    // Genuine immutable PCM owner fed through the existing Product
    // Preview Controller. Never fabricate a Product M12 receipt from it.
    auto rate=core::SampleRate::create(sampleRateHz);
    auto frames=core::FrameCount::create(fixtureFrames);
    auto fmt=audio::AudioFormat::create(
        *rate.value(),audio::ChannelLayout::STEREO_LR);
    QVERIFY(rate&&frames&&fmt);
    auto pcm=audio::AudioBuffer::create(
        *fmt.value(),audio::FrameDomainId::SOURCE_PROCESSING_RATE,
        core::FrameIndex{0},*frames.value());
    QVERIFY(pcm);
    for(std::size_t channel=0;channel<2U;++channel) {
        const auto values=pcm.value()->mutable_view().channel(channel);
        QVERIFY(values);
        for(std::size_t i=0;i<values.value()->size();++i)
            (*values.value())[i]=0.45*std::sin(
                (static_cast<double>(i)+static_cast<double>(channel))
                *0.033);
    }
    auto empty=dsp::ProcessingChain::create(
        *registry,{dsp::ProcessingStage::MASTER,
                   dsp::ChainSegment::MANUAL});
    QVERIFY(empty);
    auto renderRequest=render::RenderRequest::create(
        pcm.value()->view(),pcm.value()->view().absolute_range(),
        *empty.value(),{},*core::FrameCount::create(4096).value());
    QVERIFY(renderRequest);
    auto rendered=render::render_preview(
        *renderRequest.value(),*registry);
    QVERIFY(rendered);
    auto prepared=std::make_shared<const render::RenderResult>(
        std::move(*rendered.value()));
    session.previewController->set_snapshot_provider(
        [prepared]{return prepared;});

    // A scoped, single-writer lease (shared by Project Open and Save) is
    // required. No M18 batch means no Project publication or receipt.
    QVERIFY(!session.project.apply_private_m12_materialization(
        *draft.value(),registry,prepared));
    QVERIFY(!session.project.
        capture_private_m13_fresh_postmaterialization_probe(0.0));
    QVERIFY(!session.previewController->
        has_private_m12_product_preview_ticket());
    bool leased=false;
    const auto begin=[&leased]()
        ->core::Result<std::shared_ptr<const void>> {
        using R=core::Result<std::shared_ptr<const void>>;
        if(leased)return R::failure(core::Error{
            core::ErrorCode::InvalidState,"already leased"});
        leased=true;
        return R::success(std::shared_ptr<const void>{
            new int{1},[&leased](const void* owner) {
                delete static_cast<const int*>(owner);
                leased=false;
            }});
    };
    session.project.set_private_m18_project_open_batch_begin(begin);
    session.project.set_private_m18_project_save_batch_begin(begin);
    // Even a real exclusive epoch cannot make a doctored candidate
    // legitimate. A foreign output preference must not be smuggled
    // through an otherwise exact REF_LINKED draft.
    auto falsified=*draft.value();
    auto altered=falsified.candidate_not_yet_committed.document();
    auto outputInjection=project::OpaqueJsonValue::parse(
        "{\"unauthorizedM12OutputRewrite\":true}");
    QVERIFY(outputInjection);
    altered.output=*outputInjection.value();
    auto alteredSnapshot=project::ProjectSnapshot::create(
        std::move(altered));
    QVERIFY(alteredSnapshot);
    falsified.candidate_not_yet_committed=
        std::move(*alteredSnapshot.value());
    QVERIFY(!session.project.apply_private_m12_materialization(
        falsified,registry,prepared));
    QVERIFY(!session.previewController->
        has_private_m12_product_preview_ticket());
    QVERIFY(!leased);
    QVERIFY(session.project.can_save_project());
    // A foreign in-flight writer owns the physical batch: neither
    // a syntactically accepted plan nor a fresh PREPARED grants permission
    // to mutate this Product while its shared epoch is unavailable.
    leased=true;
    QVERIFY(!session.project.apply_private_m12_materialization(
        *draft.value(),registry,prepared));
    QVERIFY(!session.previewController->
        has_private_m12_product_preview_ticket());
    leased=false;
    // The search handoff must not convert a cancelled worker into
    // a receipt even if a separately constructed valid draft exists.
    app::l3_automatch::NativeAutoMatchWorkerResult cancelledSearch;
    cancelledSearch.phase=app::l3_automatch::NativeAutoMatchWorkerPhase::cancelled;
    cancelledSearch.search.status=app::l3_automatch::m09_frozen::NativeProductSearchStatus::cancelled;
    const app::l3_automatch::OfflineProductOwnerStamp unadmittedStamp{};
    const app::l3_automatch::m10_frozen::P2NativeProductWorkerScope rejectedOwners{
        unadmittedStamp,prepared,registry,session.masteringChainState->chain(),
        bindings,*core::FrameCount::create(4096).value(),false};
    QVERIFY(!m::prepare_current_native_search_transaction(cancelledSearch,plan,rejectedOwners,
        "cancelled-generation",*before.value(),linkedId,expected));
    QVERIFY(!session.project.apply_private_m12_current_native_search(cancelledSearch,plan,
        rejectedOwners,"cancelled-generation",*before.value(),linkedId,expected));
    QVERIFY(!leased);
    QVERIFY(!session.previewController->has_private_m12_product_preview_ticket());
    auto committed=session.project.apply_private_m12_materialization(
        *draft.value(),registry,prepared);
    QVERIFY2(committed,
        committed.error()?committed.error()->message().c_str():"");
    QVERIFY(committed.value()->materialized_not_verified());
    QVERIFY(!committed.value()->authorizes_m13_verified());
    QCOMPARE(committed.value()->plan_id(),plan.plan_id);
    const auto linkedEditors=app::l3_automatch::inspect_current_linked_editors(
        *session.previewController,prepared,session.masteringChainState->chain(),bindings);
    QVERIFY(linkedEditors);
    const auto liveEditors=app::l3_automatch::inspect_current_linked_editors(
        *session.previewController,*session.masteringChainState);
    QVERIFY(liveEditors);
    QCOMPARE(liveEditors->size(),linkedEditors->size());
    for(std::size_t i=0;i<liveEditors->size();++i) {
        QVERIFY((*liveEditors)[i].instance==(*linkedEditors)[i].instance);
        QVERIFY((*liveEditors)[i].parameters==(*linkedEditors)[i].parameters);
        QVERIFY((*liveEditors)[i].exact_owner==(*linkedEditors)[i].exact_owner);
    }
    QCOMPARE(linkedEditors->size(),std::size_t{2});
    QVERIFY((*linkedEditors)[0].instance.instance_id()==winningNodes[0].allocated_instance_id);
    QVERIFY((*linkedEditors)[1].instance.instance_id()==winningNodes[1].allocated_instance_id);
    QVERIFY((*linkedEditors)[0].exact_owner==(*linkedEditors)[1].exact_owner);
    QVERIFY(!app::l3_automatch::inspect_current_linked_editors(
        *session.previewController,{},session.masteringChainState->chain(),bindings));
    const auto transientEditor=app::l3_automatch::inspect_current_linked_editor(
        *session.previewController,prepared,session.masteringChainState->chain(),
        bindings,winningNodes[0].allocated_instance_id);
    QVERIFY(transientEditor);
    QVERIFY(std::get<dsp::TransientShaperParameters>(transientEditor->parameters)==*transient.value());
    QVERIFY(!transientEditor->manual_editable());
    QVERIFY(!transientEditor->activity_authorized());
    const auto dynamicEditor=app::l3_automatch::inspect_current_linked_editor(
        *session.previewController,prepared,session.masteringChainState->chain(),
        bindings,winningNodes[1].allocated_instance_id);
    QVERIFY(dynamicEditor);
    QVERIFY(std::get<dsp::DynamicEqParameters>(dynamicEditor->parameters)==*dynamic.value());
    QVERIFY(dynamicEditor->exact_owner==transientEditor->exact_owner);
    QVERIFY(!dynamicEditor->manual_editable());
    QVERIFY(!dynamicEditor->activity_authorized());
    app::l3_automatch::LinkedDspModuleAdapter transientAdapter(
        *transientEditor,*session.previewController,*session.masteringChainState,
        QStringLiteral("Mastering"));
    app::l3_automatch::LinkedDspModuleAdapter dynamicAdapter(
        *dynamicEditor,*session.previewController,*session.masteringChainState,
        QStringLiteral("Mastering"));
    QCOMPARE(transientAdapter.editor_content_key(),QStringLiteral("TRANSIENT_SHAPER"));
    QCOMPARE(dynamicAdapter.editor_content_key(),QStringLiteral("DYNAMIC_EQ"));
    QVERIFY(transientAdapter.linked_read_only());
    QVERIFY(dynamicAdapter.linked_read_only());
    QVERIFY(!transientAdapter.bypass_supported());
    QVERIFY(!dynamicAdapter.reset_supported());
    QVERIFY(!dynamicAdapter.history_supported());
    const auto beforeLinkedModelCount=session.adapterModel->modules().size();
    session.adapterModel->bindLinkedEditorPreviewController(session.previewController.get());
    const auto linkedRows=session.adapterModel->modules();
    QCOMPARE(linkedRows.size(),beforeLinkedModelCount+qsizetype{2});
    auto* firstLinked=linkedRows.at(beforeLinkedModelCount).value<app::DspModuleAdapter*>();
    auto* secondLinked=linkedRows.at(beforeLinkedModelCount+1).value<app::DspModuleAdapter*>();
    QVERIFY(firstLinked&&secondLinked);
    QCOMPARE(firstLinked->instance_id(),transientAdapter.instance_id());
    QCOMPARE(secondLinked->instance_id(),dynamicAdapter.instance_id());
    QVERIFY(firstLinked->linked_read_only());
    QVERIFY(secondLinked->linked_read_only());
    session.adapterModel->selectModuleByInstanceId(secondLinked->instance_id());
    QCOMPARE(session.adapterModel->selected_instance_id(),dynamicAdapter.instance_id());
    const auto beforeLockedCommands=transientAdapter.linked_parameters();
    QVERIFY(!beforeLockedCommands.isEmpty());
    const auto oldPreviewGeneration=session.previewController->preview_generation();
    transientAdapter.setBypass(true);
    transientAdapter.resetToDefault();
    transientAdapter.undo();
    transientAdapter.redo();
    QCOMPARE(transientAdapter.linked_parameters(),beforeLockedCommands);
    QCOMPARE(session.previewController->preview_generation(),oldPreviewGeneration);
    const auto c00=app::l3_automatch::project_linked_editor_parameters(*transientEditor);
    QCOMPARE(c00.value("attackAmountDb").toDouble(),2.0);
    QCOMPARE(c00.value("sustainAmountDb").toDouble(),-1.0);
    QVERIFY(!c00.value("manualEditable").toBool());
    QVERIFY(!c00.value("activityAuthorized").toBool());
    const auto c01=app::l3_automatch::project_linked_editor_parameters(*dynamicEditor);
    QVERIFY(!c01.value("manualEditable").toBool());
    QVERIFY(!c01.value("activityAuthorized").toBool());
    const auto presentedBands=c01.value("bands").toList();
    QCOMPARE(presentedBands.size(),static_cast<qsizetype>(dynamic.value()->bands().size()));
    const auto& nativeBand=dynamic.value()->bands().front().spec();
    const auto presentedBand=presentedBands.front().toMap();
    QCOMPARE(presentedBand.value("bandId").toString(),
        QString::fromStdString(nativeBand.band_id.to_string()));
    const auto dynamics=presentedBand.value("dynamics").toMap();
    QCOMPARE(dynamics.size(),qsizetype{6});
    QCOMPARE(dynamics.value("range").toDouble(),nativeBand.control.range_db);
    QCOMPARE(dynamics.value("threshold").toDouble(),nativeBand.control.threshold_dbfs);
    QCOMPARE(dynamics.value("ratio").toDouble(),nativeBand.control.ratio);
    QCOMPARE(dynamics.value("rmsTime").toDouble(),nativeBand.control.rms_time_constant_ms);
    QCOMPARE(dynamics.value("attack").toDouble(),nativeBand.control.attack_ms);
    QCOMPARE(dynamics.value("release").toDouble(),nativeBand.control.release_ms);
    QVERIFY(presentedBand.value("qApplicable").toBool());
    QVERIFY(!presentedBand.contains("shelfSlope"));
    const auto response=dynamicAdapter.linkedBandResponse(0);
    QVERIFY(nativeBand.enabled);
    QCOMPARE(response.size(),qsizetype{257});
    QCOMPARE(response.front().toMap().value("frequency").toDouble(),20.0);
    const double upper=std::min(20000.0,0.45*static_cast<double>(sampleRateHz));
    QVERIFY(std::abs(response.back().toMap().value("frequency").toDouble()-upper)<1e-8);
    for(const auto& point:response) {
        const auto map=point.toMap();
        QVERIFY(std::isfinite(map.value("phaseRad").toDouble()));
        QVERIFY(std::abs(map.value("magnitudeDb").toDouble())<1e-8);
    }
    QVERIFY(dynamicAdapter.linkedBandResponse(-1).isEmpty());
    QVERIFY(dynamicAdapter.linkedBandResponse(99).isEmpty());
    QVERIFY(transientAdapter.linkedBandResponse(0).isEmpty());
    QVERIFY(!app::l3_automatch::inspect_current_linked_editor(
        *session.previewController,{},session.masteringChainState->chain(),
        bindings,winningNodes[1].allocated_instance_id));
    QVERIFY(!app::l3_automatch::inspect_current_linked_editor(
        *session.previewController,prepared,session.masteringChainState->chain(),
        bindings,session.gainId));
    // M13 may capture a fresh numerical job ONLY from the actual
    // Product receipt, never an uncommitted native REF staging ticket.
    const auto m13Owner=session.project.
        capture_private_m13_fresh_postmaterialization_probe(0.0);
    QVERIFY2(m13Owner,
             m13Owner.error()?m13Owner.error()->message().c_str():"");
    QVERIFY(!m13Owner.value()->authorizes_m13_verified());
    QVERIFY(!m13Owner.value()->authorizes_wav_export());
    // Even a real M12 owner and a valid native grid cannot manufacture
    // an accepted M10 prediction or substitute its independent P/G pair.
    app::l3_automatch::ProductNativeOnePassSpec workerSpec;
    workerSpec.current_full_phase6_source_and_grid=true;
    workerSpec.exact_m20_fft_size=4096;
    workerSpec.spectral_bands={{0,20,80}};
    auto ownedWorkerSpec=app::l3_automatch::m13_frozen::
        M13OwnedNativeSpec::capture(std::move(workerSpec));
    QVERIFY(ownedWorkerSpec);
    QVERIFY(!app::l3_automatch::m13_frozen::capture_current_search_verification_inputs(
        cancelledSearch,plan,*m13Owner.value(),*ownedWorkerSpec,{},unadmittedStamp,
        "cancelled-generation",true,true,true,
        app::l3_automatch::m13_frozen::MandatoryHardPredicate::unavailable));
    app::l3_automatch::m13_frozen::M13ActualNativeWorkerInputs rejectedWorker{
        *m13Owner.value(),std::move(*ownedWorkerSpec),{}, {}, {},
        "", "", {}, "", "", false,false,false,false,
        app::l3_automatch::m13_frozen::MandatoryHardPredicate::unavailable};
    const std::atomic<bool> cancelledBeforeWorker{true};
    const auto cancelledWorker=app::l3_automatch::m13_frozen::
        M13ActualNativeWorkerCompletion::execute(
            rejectedWorker,*core::FrameCount::create(4096).value(),&cancelledBeforeWorker);
    QVERIFY(!cancelledWorker);
    QCOMPARE(cancelledWorker.error()->message(),
             std::string("L3_M13_ACTUAL_WORKER_CANCELLED_BEFORE_PREFLIGHT"));
    const auto noPrediction=app::l3_automatch::m13_frozen::
        M13ActualNativeWorkerCompletion::execute(
            std::move(rejectedWorker),*core::FrameCount::create(4096).value());
    QVERIFY(!noPrediction);
    QCOMPARE(noPrediction.error()->message(),
             std::string("L3_M13_ACTUAL_WORKER_MISSING_ACCEPTED_NATIVE_EVIDENCE"));
    // Native observation requests cannot fall back to the partial path
    // if the original Phase6 configuration was not authenticated.
    auto missingNativeSpec=app::l3_automatch::ProductNativeOnePassSpec{};
    const auto rejectedNative=app::l3_automatch::m13_frozen::
        run_fresh_m13_product_postmaterialization_probe(
            *m13Owner.value(),*core::FrameCount::create(4096).value(),
            std::move(missingNativeSpec));
    QVERIFY(!rejectedNative);
    QCOMPARE(rejectedNative.error()->message(),
             std::string("L3_M13_PRODUCT_FRESH_NATIVE_GRID_UNAVAILABLE"));
    const std::atomic<bool> cancelledBeforeFresh{true};
    const auto cancelledFresh=app::l3_automatch::m13_frozen::
        run_fresh_m13_product_postmaterialization_probe(
            *m13Owner.value(),*core::FrameCount::create(4096).value(),
            std::nullopt,&cancelledBeforeFresh);
    QVERIFY(!cancelledFresh);
    QCOMPARE(cancelledFresh.error()->message(),
             std::string("L3_M13_PRODUCT_FRESH_CANCELLED_BEFORE_RENDER"));
    // Mutable only for the negative analyzer-Fs test below; restore it
    // before evaluating or sealing any genuine fresh evidence.
    auto m13Result=
        app::l3_automatch::m13_frozen::
        run_fresh_m13_product_postmaterialization_probe(
            *m13Owner.value(),*core::FrameCount::create(4096).value());
    QVERIFY2(m13Result,
             m13Result.error()?m13Result.error()->message().c_str():"");
    QVERIFY(!m13Result.value()->additional_native);
    if(fullNative) {
        // Test fixture's original native grid. The real fresh Master
        // is analyzed by the same producers as the independent solver.
        // No artificial production feature approval is inferred.
        app::l3_automatch::ProductNativeOnePassSpec spec;
        spec.current_full_phase6_source_and_grid=true;
        spec.exact_m20_fft_size=4096;
        spec.phase6_active_pcm_frames=
            static_cast<std::uint64_t>(fixtureFrames);
        spec.exact_stereo_reference_grade=true;
        spec.exact_m19_low_end_gate_same_as_m20_stft=true;
        spec.spectral_bands={{0,20,80},{1,80,200},{2,200,1000}};
        spec.stereo_bands=spec.spectral_bands;
        const auto full=app::l3_automatch::m13_frozen::
            run_fresh_m13_product_postmaterialization_probe(
                *m13Owner.value(),*core::FrameCount::create(4096).value(),
                std::move(spec));
        QVERIFY2(full,full.error()?full.error()->message().c_str():"");
        QVERIFY(full.value()->additional_native);
        QVERIFY(full.value()->matches_executed_request(*m13Owner.value()));
        QCOMPARE(full.value()->logical_verification_evaluations,1U);
        QCOMPARE(full.value()->additional_native->exact_phase6_active_frames,
                 static_cast<std::uint64_t>(fixtureFrames));
        QVERIFY(full.value()->fresh_m20.selected_spectral_windows>0U);
        QCOMPARE(full.value()->additional_native->
                    selected_original_m20_ordinals.size(),
                 full.value()->fresh_m20.selected_spectral_windows);
        QCOMPARE(full.value()->fresh_m16.global_linear_peak(),
                 m13Result.value()->fresh_m16.global_linear_peak());
        const auto nativeView=full.value()->fresh_full_master_pcm.view();
        const auto partialView=m13Result.value()->fresh_full_master_pcm.view();
        for(std::size_t channel=0;channel<nativeView.format().channel_count();
            ++channel) {
            const auto x=nativeView.channel(channel);
            const auto y=partialView.channel(channel);
            QVERIFY(x&&y);
            QCOMPARE(x.value()->size(),y.value()->size());
            for(std::size_t i=0;i<x.value()->size();++i)
                QCOMPARE((*x.value())[i],(*y.value())[i]);
        }
        QVERIFY(!full.value()->is_m13_verified());
    }
    // A *new* owning PCM allocation is mandatory: neither a previous
    // PREPARED buffer nor the accepted M10 candidate is a verifier render.
    QVERIFY(&m13Result.value()->fresh_full_master_pcm.buffer()!=
            &prepared->buffer());
    QCOMPARE(m13Result.value()->fresh_full_master_pcm.view().format(),
             prepared->view().format());
    QCOMPARE(m13Result.value()->fresh_full_master_pcm.view().
                 absolute_range(),prepared->view().absolute_range());
    QCOMPARE(m13Result.value()->fresh_m16.sample_rate_hz(),
             static_cast<std::int64_t>(sampleRateHz));
    QCOMPARE(m13Result.value()->fresh_m19.sample_rate_hz,
             static_cast<std::int64_t>(sampleRateHz));
    QCOMPARE(m13Result.value()->fresh_m20.sample_rate_hz,
             static_cast<std::int64_t>(sampleRateHz));
    // Real original M05/M06 source importer, not an M21 GUI-proxy:
    // the intentionally short fixture has no qualified Phase6 series.
    const auto actualNative=app::l3_automatch::m13_frozen::
        import_m13_product_fresh_original_native_source(
            *m13Owner.value(),*m13Result.value(),
            {20.0,16000.0},1e-12,0,false,false);
    QVERIFY2(actualNative,
        actualNative.error()?actualNative.error()->message().c_str():"");
    QCOMPARE(actualNative.value()->fresh_full_m19_m20.sample_rate_hz,
             static_cast<std::int64_t>(sampleRateHz));
    QCOMPARE(actualNative.value()->fresh_full_m19_m20.scope_frame_count,
             fixtureFrames);
    QVERIFY(actualNative.value()->fresh_full_m19_m20.owner.
        full_track_owner_confirmed);
    QCOMPARE(actualNative.value()->fresh_full_m19_m20.owner.generation,
             m13Owner.value()->exact_product_ownership_epoch());
    QVERIFY(!actualNative.value()->original_native_additional_facts);
    QVERIFY(!actualNative.value()->authorizes_m13_verified());
    // The original source parser rejects an analyzer that secretly
    // reports a different Fs, even if the PCM still renders correctly.
    const auto realM19Fs=m13Result.value()->fresh_m19.sample_rate_hz;
    m13Result.value()->fresh_m19.sample_rate_hz=24000;
    QVERIFY(!app::l3_automatch::m13_frozen::
        import_m13_product_fresh_original_native_source(
            *m13Owner.value(),*m13Result.value(),
            {20.0,16000.0},1e-12,0,false,false));
    m13Result.value()->fresh_m19.sample_rate_hz=realM19Fs;
    const auto genuineCeiling=m13Result.value()->independent_m16_ceiling_db_tp;
    m13Result.value()->independent_m16_ceiling_db_tp=genuineCeiling-1.0;
    QVERIFY(!app::l3_automatch::m13_frozen::
        import_m13_product_fresh_original_native_source(
            *m13Owner.value(),*m13Result.value(),
            {20.0,16000.0},1e-12,0,false,false));
    m13Result.value()->independent_m16_ceiling_db_tp=genuineCeiling;
    const auto genuineEvaluations=m13Result.value()->logical_verification_evaluations;
    m13Result.value()->logical_verification_evaluations=2U;
    QVERIFY(!app::l3_automatch::m13_frozen::
        import_m13_product_fresh_original_native_source(
            *m13Owner.value(),*m13Result.value(),
            {20.0,16000.0},1e-12,0,false,false));
    m13Result.value()->logical_verification_evaluations=genuineEvaluations;
    QVERIFY(!app::l3_automatch::m13_frozen::
        import_m13_product_fresh_original_native_source(
            *m13Owner.value(),*m13Result.value(),
            {16000.0,20.0},1e-12,0,false,true));
    QVERIFY(!app::l3_automatch::m13_frozen::
        import_m13_product_fresh_original_native_source(
            *m13Owner.value(),*m13Result.value(),
            {20.0,20.0},1e-12,0,false,true));
    QVERIFY(!app::l3_automatch::m13_frozen::
        import_m13_product_fresh_original_native_source(
            *m13Owner.value(),*m13Result.value(),
            {-20.0,16000.0},1e-12,0,false,true));
    // Never infer an upstream Phase-6 density/grid attestation from
    // M19/M20's mere successful completion.
    QVERIFY(!app::l3_automatch::m13_frozen::
        import_m13_product_fresh_original_native_source(
            *m13Owner.value(),*m13Result.value(),
            {20.0,16000.0},0.0,0,false,true));
    QCOMPARE(m13Result.value()->logical_verification_evaluations,
             std::uint32_t{1});
    QCOMPARE(m13Result.value()->stage_witness.protected_manual.size(),
             session.masteringChainState->chain().instances().size());
    QCOMPARE(m13Result.value()->stage_witness.reference_linked.size(),
             winningNodes.size());
    QVERIFY(m13Result.value()->stage_witness.user_terminal_p2.empty());
    QVERIFY(m::m12_native_stage_witness_matches_replay_plan(
        *m13Owner.value()->exact_materialized_preview_owner().replay,
        m13Result.value()->stage_witness));
    // Native graph safety must reject missing execution evidence even
    // when the freshly measured PCM and immutable request are unchanged.
    auto savedWitness=m13Result.value()->stage_witness;
    QVERIFY(!savedWitness.protected_manual.empty());
    m13Result.value()->stage_witness.protected_manual.pop_back();
    QVERIFY(app::l3_automatch::m13_frozen::audit_m13_native_graph_safety(
        *m13Owner.value(),*m13Result.value())==
        app::l3_automatch::m13_frozen::NativeGraphSafety::failed);
    m13Result.value()->stage_witness=std::move(savedWitness);
    QVERIFY(!m13Result.value()->is_m13_verified());
    QVERIFY(!m13Result.value()->is_qualification_receipt());
    QVERIFY(!m13Result.value()->authorizes_wav_export());
    // Exercise frozen comparison semantics without another expensive
    // native render. The inputs here are deliberately malformed evidence.
    using M13Proximity=app::l3_automatch::m13_frozen::ProximityComparisonStatus;
    using M08ProximityReason=app::l3_automatch::m08_frozen::ProximityReason;
    using M08DomainProximity=app::l3_automatch::m08_frozen::DomainProximity;
    const auto compareRaw=[](M08DomainProximity a,M08DomainProximity b){
        return app::l3_automatch::m13_frozen::compare_exact_m08_raw_proximity(a,b,true);
    };
    QVERIFY(compareRaw({-0.5,M08ProximityReason::comparable},
                       {-0.5,M08ProximityReason::comparable}).status==M13Proximity::passed);
    QVERIFY(compareRaw({1.1,M08ProximityReason::comparable},
                       {1.1,M08ProximityReason::comparable}).status==M13Proximity::failed);
    QVERIFY(compareRaw({0.9,M08ProximityReason::proximity_already_matched},
                       {0.9,M08ProximityReason::proximity_already_matched}).status==M13Proximity::failed);
    QVERIFY(compareRaw({1.0,M08ProximityReason::proximity_already_matched},
                       {1.0,M08ProximityReason::proximity_already_matched}).status==M13Proximity::passed);
    std::array<app::l3_automatch::m08_frozen::RequestedDomainReport,4> invalidCoverage{};
    invalidCoverage[0]={true,{0.5,M08ProximityReason::comparable},1.1};
    const auto compareCoverage=[](const auto& a,const auto& b){
        return app::l3_automatch::m13_frozen::
            compare_frozen_m08_prediction_with_fresh_verified(a,b);
    };
    const auto rejectedCoverage=compareCoverage(invalidCoverage,invalidCoverage);
    QVERIFY(rejectedCoverage.domains[0].status==M13Proximity::failed);
    QVERIFY(rejectedCoverage.global.status==M13Proximity::failed);
    invalidCoverage[0].effective_coverage=0.5;
    const auto belowCoverage=compareCoverage(invalidCoverage,invalidCoverage);
    QVERIFY(belowCoverage.global.status==M13Proximity::failed);
    invalidCoverage[0].effective_coverage=0.8;
    const auto validCoverage=compareCoverage(invalidCoverage,invalidCoverage);
    QVERIFY(validCoverage.all_required_pass());
    const auto invalidCategory=app::l3_automatch::m13_frozen::
        compare_qtp_native_scalar(static_cast<app::l3_automatch::m13_frozen::QtpCategory>(255),1.0,1.0);
    QVERIFY(invalidCategory.outcome==app::l3_automatch::m13_frozen::QtpOutcome::unavailable);
    using M13Binding=app::l3_automatch::m13_frozen::BindingConformance;
    app::l3_automatch::m13_frozen::M13BindingNativeEvidence tonalEvidence;
    const auto& frozenT1=app::l3_automatch::m07_frozen::kBindings[0];
    tonalEvidence.binding_id=std::string(frozenT1.binding_id);
    tonalEvidence.selected_source_feature_id=std::string(frozenT1.source_feature_id);
    tonalEvidence.exact_phase6_feature_dependency="test-frozen-t1";
    tonalEvidence.current_authoritative_source_and_config=true;
    app::l3_automatch::m13_frozen::ExpectedFreshNativeComponent band;
    band.expected_selector=band.fresh_selector="band-a";
    band.expected_population_id=band.fresh_population_id="test-population";
    band.predicted_native=band.actual_fresh_native=-10.0;
    band.expected_support_numerator=band.actual_support_numerator=1U;
    band.expected_support_denominator=band.actual_support_denominator=1U;
    band.exact_fresh_native_transform_attested=true;
    tonalEvidence.configured.push_back(band);
    band.expected_selector=band.fresh_selector="band-b";
    tonalEvidence.configured.push_back(band);
    const auto compareT1=[&](){
        return app::l3_automatch::m13_frozen::
            compare_m13_frozen_twenty_seven_native_bindings({tonalEvidence});
    };
    QVERIFY(compareT1().rows[0].outcome==M13Binding::passed);
    tonalEvidence.configured[0].actual_fresh_native=-9.9;
    tonalEvidence.configured[1].actual_fresh_native.reset();
    QVERIFY(compareT1().rows[0].outcome==M13Binding::failed);
    tonalEvidence.configured[0].actual_fresh_native=-10.0;
    QVERIFY(compareT1().rows[0].outcome==M13Binding::unavailable);
    tonalEvidence.configured[1].actual_fresh_native=-10.0;
    tonalEvidence.configured[0].expected_support_numerator=2U;
    tonalEvidence.configured[0].actual_support_numerator=2U;
    QVERIFY(compareT1().rows[0].outcome==M13Binding::failed);
    tonalEvidence.configured[0].expected_support_numerator=1U;
    tonalEvidence.configured[0].actual_support_numerator=1U;
    tonalEvidence.configured[1].expected_selector="band-a";
    tonalEvidence.configured[1].fresh_selector="band-a";
    const auto duplicateT1=compareT1();
    QVERIFY(duplicateT1.rows[0].outcome==M13Binding::failed);
    QVERIFY(!duplicateT1.every_required_binding_passed);
    QVERIFY(!duplicateT1.every_required_binding_complete);
    tonalEvidence.configured[1].expected_selector="band-b";
    tonalEvidence.configured[1].fresh_selector="band-b";
    QVERIFY(compareT1().rows[0].outcome==M13Binding::passed);
    tonalEvidence.configured[0].actual_fresh_native=-9.996;
    tonalEvidence.configured[1].actual_fresh_native=-9.996;
    const auto profileRms=compareT1();
    QVERIFY(profileRms.rows[0].t1_profile.has_value());
    QVERIFY(profileRms.rows[0].outcome==M13Binding::failed);
    tonalEvidence.configured[0].actual_fresh_native=-10.0;
    tonalEvidence.configured[1].actual_fresh_native=-10.0;
    tonalEvidence.configured[1].fresh_selector="wrong-band";
    QVERIFY(compareT1().rows[0].outcome==M13Binding::failed);
    tonalEvidence.configured[1].fresh_selector="band-b";
    tonalEvidence.configured[1].fresh_population_id="other-population";
    QVERIFY(compareT1().rows[0].outcome==M13Binding::failed);
    tonalEvidence.configured[1].fresh_population_id="test-population";
    tonalEvidence.configured[1].actual_support_numerator=0U;
    QVERIFY(compareT1().rows[0].outcome==M13Binding::failed);
    tonalEvidence.configured[1].actual_support_numerator=1U;
    tonalEvidence.configured[1].exact_fresh_native_transform_attested=false;
    QVERIFY(compareT1().rows[0].outcome==M13Binding::unavailable);
    tonalEvidence.configured[1].exact_fresh_native_transform_attested=true;
    tonalEvidence.configured[1].fresh_population_id.clear();
    QVERIFY(compareT1().rows[0].outcome==M13Binding::unavailable);
    tonalEvidence.configured[1].fresh_population_id="test-population";
    tonalEvidence.configured[1].actual_support_denominator=0U;
    QVERIFY(compareT1().rows[0].outcome==M13Binding::unavailable);
    tonalEvidence.configured[1].actual_support_denominator=1U;
    tonalEvidence.selected_source_feature_id=
        std::string(frozenT1.exclusive_fallback_feature_id);
    QVERIFY(compareT1().rows[0].outcome==M13Binding::passed);
    tonalEvidence.selected_source_feature_id="foreign-source";
    QVERIFY(compareT1().rows[0].outcome==M13Binding::unavailable);
    tonalEvidence.selected_source_feature_id=std::string(frozenT1.source_feature_id);
    tonalEvidence.exact_phase6_feature_dependency.clear();
    QVERIFY(compareT1().rows[0].outcome==M13Binding::unavailable);
    tonalEvidence.exact_phase6_feature_dependency="test-frozen-t1";
    namespace m13contract=app::l3_automatch::m13_frozen;
    namespace m07contract=app::l3_automatch::m07_frozen;
    // Synthetic carrier-only contract test: not actual native evidence.
    std::vector<m13contract::M13BindingNativeEvidence> canonicalBindings;
    for(const auto& binding:m07contract::kBindings) {
        m13contract::M13BindingNativeEvidence slot;
        slot.binding_id=std::string(binding.binding_id);
        slot.selected_source_feature_id=std::string(binding.source_feature_id);
        slot.exact_phase6_feature_dependency="synthetic-contract-only";
        slot.current_authoritative_source_and_config=true;
        const std::size_t count=binding.component_share==
            m07contract::ComponentShare::thirds?3U:
            binding.component_share==m07contract::ComponentShare::configured_n?2U:1U;
        for(std::size_t i=0;i<count;++i) {
            auto component=band;
            component.expected_selector=component.fresh_selector=
                "selector-"+std::to_string(i);
            component.predicted_native=component.actual_fresh_native=0.5;
            slot.configured.push_back(std::move(component));
        }
        canonicalBindings.push_back(std::move(slot));
    }
    const auto compareBindings=[](const auto& input) {
        return m13contract::compare_m13_frozen_twenty_seven_native_bindings(input);
    };
    const auto allBindings=compareBindings(canonicalBindings);
    QVERIFY(allBindings.every_required_binding_complete);
    QVERIFY(allBindings.every_required_binding_passed);
    QVERIFY(!allBindings.authorizes_release_verified());
    QCOMPARE(allBindings.configured_components,allBindings.required_components);
    for(const auto& row:allBindings.rows)
        QVERIFY(row.outcome==M13Binding::passed);
    {
        auto broken=canonicalBindings;
        broken.pop_back();
        QVERIFY(!compareBindings(broken).every_required_binding_complete);
        broken=canonicalBindings;
        broken.push_back(broken.front());
        QVERIFY(!compareBindings(broken).every_required_binding_passed);
        broken=canonicalBindings;
        std::swap(broken[0],broken[1]);
        QVERIFY(!compareBindings(broken).every_required_binding_complete);
    }
    {
        auto partial=canonicalBindings;
        partial[0].configured[1].required=false;
        partial[0].configured[1].actual_fresh_native.reset();
        const auto report=compareBindings(partial);
        QVERIFY(report.every_required_binding_passed);
        QVERIFY(report.every_required_binding_complete);
        QCOMPARE(report.configured_components,allBindings.configured_components);
        QCOMPARE(report.required_components+1U,allBindings.required_components);
        QCOMPARE(report.rows[0].component_comparisons.size(),std::size_t{2});
    }
    {
        auto noRequiredBindings=canonicalBindings;
        for(auto& slot:noRequiredBindings)
            for(auto& component:slot.configured)component.required=false;
        const auto report=compareBindings(noRequiredBindings);
        QVERIFY(!report.every_required_binding_complete);
        QVERIFY(!report.every_required_binding_passed);
        QCOMPARE(report.required_components,std::size_t{0});
    }
    {
        auto broken=canonicalBindings;
        broken[1].configured.push_back(broken[1].configured.front());
        QVERIFY(!compareBindings(broken).every_required_binding_complete);
        broken=canonicalBindings;
        broken[6].configured.pop_back();
        QVERIFY(!compareBindings(broken).every_required_binding_passed);
        broken=canonicalBindings;
        broken[0].configured.clear();
        QVERIFY(!compareBindings(broken).every_required_binding_complete);
    }
    {
        auto broken=canonicalBindings;
        broken[1].configured[0].actual_fresh_native=10.0;
        const auto mismatch=compareBindings(broken);
        QVERIFY(mismatch.every_required_binding_complete);
        QVERIFY(!mismatch.every_required_binding_passed);
        broken[2].configured[0].actual_fresh_native.reset();
        const auto missing=compareBindings(broken);
        QVERIFY(!missing.every_required_binding_complete);
        QVERIFY(!missing.every_required_binding_passed);
    }
    QVERIFY(compareRaw({0.5,M08ProximityReason::source_evidence_unavailable},
                       {0.5,M08ProximityReason::source_evidence_unavailable}).status==
            M13Proximity::failed);
    QVERIFY(compareRaw({{},M08ProximityReason::source_evidence_unavailable},
                       {{},M08ProximityReason::source_evidence_unavailable}).status==
            M13Proximity::unavailable);
    QVERIFY(compareRaw({{},M08ProximityReason::comparable},
                       {0.5,M08ProximityReason::comparable}).status==
            M13Proximity::unavailable);
    {
        const M08DomainProximity proximityExpected{0.5,M08ProximityReason::comparable};
        const M08DomainProximity proximityFresh{0.5003,M08ProximityReason::comparable};
        QVERIFY(compareRaw(proximityExpected,proximityFresh).status==M13Proximity::passed);
        QVERIFY(m13contract::compare_exact_m08_raw_proximity(
            proximityExpected,proximityFresh,false).status==M13Proximity::failed);
        QVERIFY(compareRaw(proximityExpected,{0.5006,M08ProximityReason::comparable}).status==
                M13Proximity::failed);
    }
    {
        auto changed=invalidCoverage;
        changed[0].effective_coverage=0.9;
        QVERIFY(!compareCoverage(invalidCoverage,changed).all_required_pass());
        changed=invalidCoverage;
        changed[0].requested=false;
        QVERIFY(!compareCoverage(invalidCoverage,changed).all_required_pass());
        changed=invalidCoverage;
        changed[0].effective_coverage.reset();
        QVERIFY(!compareCoverage(invalidCoverage,changed).all_required_pass());
    }
    {
        using C=m13contract::QtpCategory;
        using O=m13contract::QtpOutcome;
        QVERIFY(m13contract::compare_qtp_native_scalar(
            C::correlation_raw_rho,1.0,0.999999).outcome==O::mismatch);
        QVERIFY(m13contract::compare_qtp_native_scalar(
            C::correlation_raw_rho,-1.0,-0.999999).outcome==O::mismatch);
        QVERIFY(m13contract::compare_qtp_native_scalar(
            C::correlation_raw_rho,0.5,0.50001).outcome==O::pass);
        QVERIFY(m13contract::compare_qtp_native_scalar(
            C::correlation_raw_rho,1.01,1.01).outcome==O::mismatch);
    }
    {
        using C=m13contract::QtpCategory;
        using O=m13contract::QtpOutcome;
        QVERIFY(m13contract::compare_qtp_native_scalar(
            C::positive_width_ratio,0.0,0.0).outcome==O::pass);
        QVERIFY(m13contract::compare_qtp_native_scalar(
            C::positive_width_ratio,0.0,1e-9).outcome==O::mismatch);
        QVERIFY(m13contract::compare_qtp_native_scalar(
            C::positive_hz,0.0,0.0).outcome==O::mismatch);
        QVERIFY(m13contract::compare_qtp_native_scalar(
            C::positive_ms,-1.0,-1.0).outcome==O::mismatch);
    }
    {
        using C=m13contract::QtpCategory;
        using O=m13contract::QtpOutcome;
        QVERIFY(m13contract::compare_qtp_native_scalar(
            C::lra_lu,5.0,5.015).outcome==O::pass);
        QVERIFY(m13contract::compare_qtp_native_scalar(
            C::loudness_lu,-14.0,-13.985).outcome==O::mismatch);
        QVERIFY(m13contract::compare_qtp_native_scalar(
            C::true_peak_db_tp,-1.0,-0.995).outcome==O::pass);
        QVERIFY(m13contract::compare_qtp_native_scalar(
            C::true_peak_db_tp,-1.0,-0.98).outcome==O::mismatch);
    }
    {
        using O=m13contract::QtpOutcome;
        const std::array<double,2> profile{{-10.0,-20.0}};
        const std::array<double,1> truncated{{-10.0}};
        QVERIFY(m13contract::compare_qtp_t1_profile(profile,truncated).outcome==
                O::unavailable);
        QVERIFY(m13contract::compare_qtp_t1_profile(profile,profile).outcome==
                O::pass);
        QVERIFY(m13contract::compare_qtp_native_scalar(
            m13contract::QtpCategory::band_profile_db,-10.0,-10.0).outcome==
                O::unavailable);
    }
    // Even with a genuine independent fresh Product rendering, no
    // fabricated M05/M06 27-feature or QTP-qualified result may escape.
    const auto provisional=app::l3_automatch::m13_frozen::
        assess_provisional_m13_product_fresh_evidence(
            *m13Owner.value(),*m13Result.value(),
            app::l3_automatch::m13_frozen::
                M13TwentySevenConformance{},
            app::l3_automatch::m13_frozen::FullM08Comparison{},
            true,true,
            app::l3_automatch::m13_frozen::
                MandatoryHardPredicate::unavailable,
            app::l3_automatch::m13_frozen::
                MandatoryHardPredicate::unavailable);
    QCOMPARE(provisional.state,app::l3_automatch::m13_frozen::
        VerificationState::verification_unavailable);
    QVERIFY(provisional.fresh_master_execution_attested);
    QVERIFY(!provisional.actual_27_binding_population_attested);
    QVERIFY(!provisional.verified_profile_approval_exists);
    QVERIFY(!provisional.authorizes_product_verified());
    QVERIFY(!provisional.authorizes_master_wav_export());
    const auto currentProductDiagnosis=session.project.
        assess_private_m13_completed_fresh_worker(
            *m13Owner.value(),*m13Result.value(),
            app::l3_automatch::m13_frozen::
                M13TwentySevenConformance{},
            app::l3_automatch::m13_frozen::FullM08Comparison{},
            true,
            app::l3_automatch::m13_frozen::
                MandatoryHardPredicate::unavailable,
            app::l3_automatch::m13_frozen::
                MandatoryHardPredicate::unavailable);
    QCOMPARE(currentProductDiagnosis.state,
             app::l3_automatch::m13_frozen::
                 VerificationState::verification_unavailable);
    QVERIFY(!currentProductDiagnosis.canonical_reasons.empty());
    const auto diagnosticId=core::Uuid::parse(
        "ee001100-1122-4455-8899-001122334455");
    QVERIFY(diagnosticId);
    const auto sealedM13=app::l3_automatch::m13_frozen::
        encode_m13_provisional_diagnostic(
            *m13Owner.value(),*m13Result.value(),
            currentProductDiagnosis,*diagnosticId.value());
    QVERIFY2(sealedM13,
        sealedM13.error()?sealedM13.error()->message().c_str():"");
    QVERIFY(app::l3_automatch::m13_frozen::
        verify_m13_provisional_diagnostic_integrity(
            sealedM13.value()->canonical_report));
    QVERIFY(!sealedM13.value()->is_m13_verified());
    QVERIFY(!sealedM13.value()->authorizes_wav_export());
    QVERIFY(!sealedM13.value()->is_final_p01_report());
    const auto productOwnedReport=session.project.
        seal_private_m13_provisional_diagnostic(
            *m13Owner.value(),*m13Result.value(),
            app::l3_automatch::m13_frozen::M13TwentySevenConformance{},
            app::l3_automatch::m13_frozen::FullM08Comparison{},true,
            app::l3_automatch::m13_frozen::
                MandatoryHardPredicate::unavailable,
            app::l3_automatch::m13_frozen::
                MandatoryHardPredicate::unavailable);
    QVERIFY2(productOwnedReport,
        productOwnedReport.error()?
            productOwnedReport.error()->message().c_str():"");
    QVERIFY(app::l3_automatch::m13_frozen::
        verify_m13_provisional_diagnostic_integrity(
            productOwnedReport.value()->canonical_report));
    auto roundtripDiagnostic=project::OpaqueJsonValue::parse(
        sealedM13.value()->canonical_report.canonical_utf8());
    QVERIFY(roundtripDiagnostic);
    QCOMPARE(roundtripDiagnostic.value()->canonical_utf8(),
             sealedM13.value()->canonical_report.canonical_utf8());
    QVERIFY(app::l3_automatch::m13_frozen::
        verify_m13_provisional_diagnostic_integrity(
            *roundtripDiagnostic.value()));
    // Recompute independent SHA over the exact canonical payload, not
    // over a cached report digest or any decoded Qt double quantity.
    auto tamperedBytes=roundtripDiagnostic.value()->canonical_utf8();
    const auto diagnosticFieldToTamper=
        std::string{R"("verificationEvaluations":"1")"};
    const auto at=tamperedBytes.find(diagnosticFieldToTamper);
    QVERIFY(at!=std::string::npos);
    tamperedBytes.replace(at,diagnosticFieldToTamper.size(),
        R"("verificationEvaluations":"2")");
    auto tampered=project::OpaqueJsonValue::parse(tamperedBytes);
    QVERIFY(tampered);
    QVERIFY(!app::l3_automatch::m13_frozen::
        verify_m13_provisional_diagnostic_integrity(*tampered.value()));
    // Even a newly computed unkeyed checksum cannot turn a
    // provisional diagnostic into a qualified VERIFIED assertion.
    const auto validJson=QJsonDocument::fromJson(
        QByteArray::fromStdString(
            sealedM13.value()->canonical_report.canonical_utf8()));
    QVERIFY(validJson.isObject());
    // Rehash altered payloads so these cases exercise semantic schema
    // admission rather than merely detecting an outdated SHA-256.
    const auto verifyRehashedDiagnostic=[](QJsonObject root) {
        root.remove("VerificationContentChecksum");
        const auto payload=project::OpaqueJsonValue::parse(
            QJsonDocument(root).toJson(QJsonDocument::Compact).toStdString());
        if(!payload)return false;
        root.insert("VerificationContentChecksum",
            QString::fromStdString(app::l3_automatch::m13_frozen::
                m13_digest_canonical_json(*payload.value())));
        const auto sealed=project::OpaqueJsonValue::parse(
            QJsonDocument(root).toJson(QJsonDocument::Compact).toStdString());
        return sealed&&app::l3_automatch::m13_frozen::
            verify_m13_provisional_diagnostic_integrity(*sealed.value());
    };
    QVERIFY(verifyRehashedDiagnostic(validJson.object()));
    const auto alteredEvidence=[&](const char* field,QJsonValue replacement) {
        auto root=validJson.object();
        auto evidence=root.value("freshEvidence").toObject();
        evidence.insert(QString::fromLatin1(field),replacement);
        root.insert("freshEvidence",evidence);
        return root;
    };
    QVERIFY(!verifyRehashedDiagnostic(alteredEvidence("independentM16CeilingDbTp",
        QJsonValue(QStringLiteral("0.0")))));
    QVERIFY(!verifyRehashedDiagnostic(alteredEvidence("fullResourceM16LinearPeak",
        QJsonValue(QStringLiteral("-0.25")))));
    QVERIFY(!verifyRehashedDiagnostic(alteredEvidence("frameCount",
        QJsonValue(QStringLiteral("9223372036854775808")))));
    QVERIFY(!verifyRehashedDiagnostic(alteredEvidence("frameCount",
        QJsonValue(QStringLiteral("0")))));
    QVERIFY(!verifyRehashedDiagnostic(alteredEvidence("verificationEvaluations",
        QJsonValue(QStringLiteral("2")))));
    QVERIFY(!verifyRehashedDiagnostic(alteredEvidence("freshNativeRender",
        QJsonValue(QStringLiteral("true")))));
    QVERIFY(!verifyRehashedDiagnostic(alteredEvidence("freshBindingPopulationComplete",
        QJsonValue(true))));
    QVERIFY(!verifyRehashedDiagnostic(alteredEvidence("requiredNativeComponents",
        QJsonValue(QStringLiteral("1")))));
    QVERIFY(!verifyRehashedDiagnostic(alteredEvidence("configuredNativeComponents",
        QJsonValue(QStringLiteral("00")))));
    QVERIFY(!verifyRehashedDiagnostic(alteredEvidence("fullResourceM16LinearPeak",
        QJsonValue(QStringLiteral("nan")))));
    {
        auto invalid=currentProductDiagnosis;
        invalid.configured_native_components=0U;
        invalid.required_native_components=1U;
        QVERIFY(!m13contract::encode_m13_provisional_diagnostic(
            *m13Owner.value(),*m13Result.value(),invalid,*diagnosticId.value()));
        invalid.required_native_components=0U;
        invalid.actual_27_binding_population_attested=true;
        QVERIFY(!m13contract::encode_m13_provisional_diagnostic(
            *m13Owner.value(),*m13Result.value(),invalid,*diagnosticId.value()));
    }
    {
        auto invalid=currentProductDiagnosis;
        invalid.state=static_cast<m13contract::VerificationState>(255);
        QVERIFY(!m13contract::encode_m13_provisional_diagnostic(
            *m13Owner.value(),*m13Result.value(),invalid,*diagnosticId.value()));
    }
    {
        auto invalid=currentProductDiagnosis;
        QVERIFY(!invalid.canonical_reasons.empty());
        invalid.canonical_reasons.front().predicate=
            static_cast<m13contract::PredicateState>(255);
        QVERIFY(!m13contract::normalize_verification_reasons(invalid.canonical_reasons));
        QVERIFY(!m13contract::encode_m13_provisional_diagnostic(
            *m13Owner.value(),*m13Result.value(),invalid,*diagnosticId.value()));
    }
    {
        auto invalid=currentProductDiagnosis;
        auto& reasons=invalid.canonical_reasons;
        reasons.erase(std::remove_if(reasons.begin(),reasons.end(),[](const auto& reason){
            return reason.code=="VERIFICATION_PROFILE_UNAVAILABLE";
        }),reasons.end());
        QVERIFY(!m13contract::encode_m13_provisional_diagnostic(
            *m13Owner.value(),*m13Result.value(),invalid,*diagnosticId.value()));
    }
    {
        auto root=validJson.object();
        QJsonArray retained;
        for(const auto& value:root.value("canonicalReasons").toArray())
            if(value.toObject().value("code").toString()!="VERIFICATION_PROFILE_UNAVAILABLE")
                retained.append(value);
        root.insert("canonicalReasons",retained);
        root.insert("primaryReason",retained.isEmpty()
            ?QJsonValue(QJsonValue::Null):QJsonValue(retained.first().toObject()));
        QVERIFY(!verifyRehashedDiagnostic(root));
    }
    {
        for(const auto* token:{"VERIFICATION_FAILED","STALE","NOT_VERIFIED"}) {
            auto root=validJson.object();
            root.insert("reportRunOutcome",QString::fromLatin1(token));
            QVERIFY(!verifyRehashedDiagnostic(root));
        }
    }
    {
        auto root=validJson.object();
        auto reasons=root.value("canonicalReasons").toArray();
        for(qsizetype i=0;i<reasons.size();++i) {
            auto item=reasons.at(i).toObject();
            if(item.value("code").toString()=="VERIFICATION_PROFILE_UNAVAILABLE") {
                item.insert("fieldPath",QStringLiteral("/unrelated"));
                reasons[i]=item;
            }
        }
        root.insert("canonicalReasons",reasons);
        root.insert("primaryReason",reasons.first().toObject());
        QVERIFY(!verifyRehashedDiagnostic(root));
    }
    {
        auto invalid=currentProductDiagnosis;
        invalid.state=m13contract::VerificationState::verification_failed;
        QVERIFY(!m13contract::encode_m13_provisional_diagnostic(
            *m13Owner.value(),*m13Result.value(),invalid,*diagnosticId.value()));
        invalid.state=m13contract::VerificationState::stale;
        QVERIFY(!m13contract::encode_m13_provisional_diagnostic(
            *m13Owner.value(),*m13Result.value(),invalid,*diagnosticId.value()));
    }
    {
        auto failed=currentProductDiagnosis;
        failed.state=m13contract::VerificationState::verification_failed;
        m13contract::VerificationReason reason;
        reason.stage=m13contract::VerificationStage::safety;
        reason.code="HARD_SAFETY_VIOLATION";
        reason.field_path="/safetyResults/test";
        reason.predicate=m13contract::PredicateState::failed;
        failed.canonical_reasons.push_back(reason);
        auto normalized=m13contract::normalize_verification_reasons(failed.canonical_reasons);
        QVERIFY(normalized);
        failed.canonical_reasons=*normalized;
        auto encoded=m13contract::encode_m13_provisional_diagnostic(
            *m13Owner.value(),*m13Result.value(),failed,*diagnosticId.value());
        QVERIFY(encoded);
        QVERIFY(m13contract::verify_m13_provisional_diagnostic_integrity(
            encoded.value()->canonical_report));
        QVERIFY(!encoded.value()->authorizes_wav_export());
    }
    {
        auto stale=currentProductDiagnosis;
        stale.state=m13contract::VerificationState::stale;
        m13contract::VerificationReason reason;
        reason.stage=m13contract::VerificationStage::safety;
        reason.code="HARD_SAFETY_VIOLATION";
        reason.field_path="/safetyResults/test";
        reason.predicate=m13contract::PredicateState::failed;
        stale.canonical_reasons.push_back(reason);
        reason.stage=m13contract::VerificationStage::dependency_currentness;
        reason.code="STALE_DEPENDENCY";
        reason.field_path="/currentM12ProductOwner";
        reason.predicate=m13contract::PredicateState::stale;
        stale.canonical_reasons.push_back(reason);
        auto normalized=m13contract::normalize_verification_reasons(stale.canonical_reasons);
        QVERIFY(normalized);
        stale.canonical_reasons=*normalized;
        QVERIFY(m13contract::encode_m13_provisional_diagnostic(
            *m13Owner.value(),*m13Result.value(),stale,*diagnosticId.value()));
        stale.state=m13contract::VerificationState::verification_failed;
        QVERIFY(!m13contract::encode_m13_provisional_diagnostic(
            *m13Owner.value(),*m13Result.value(),stale,*diagnosticId.value()));
    }
    {
        auto reasons=currentProductDiagnosis.canonical_reasons;
        QVERIFY(!reasons.empty());
        const auto original=reasons;
        reasons.push_back(reasons.front());
        std::reverse(reasons.begin(),reasons.end());
        const auto normalized=m13contract::normalize_verification_reasons(reasons);
        QVERIFY(normalized.has_value());
        QVERIFY(*normalized==original);
    }
    {
        auto reasons=currentProductDiagnosis.canonical_reasons;
        QVERIFY(!reasons.empty());
        reasons.front().allowed_bound=-0.1;
        QVERIFY(!m13contract::normalize_verification_reasons(reasons));
        reasons.front().allowed_bound=0.01;
        reasons.front().measured_delta=std::numeric_limits<double>::infinity();
        QVERIFY(!m13contract::normalize_verification_reasons(reasons));
    }
    {
        auto invalid=currentProductDiagnosis;
        invalid.verified_profile_approval_exists=true;
        QVERIFY(!m13contract::encode_m13_provisional_diagnostic(
            *m13Owner.value(),*m13Result.value(),invalid,*diagnosticId.value()));
        invalid.verified_profile_approval_exists=false;
        invalid.state=m13contract::VerificationState::verified;
        QVERIFY(!m13contract::encode_m13_provisional_diagnostic(
            *m13Owner.value(),*m13Result.value(),invalid,*diagnosticId.value()));
    }
    auto wrongPrimary=validJson.object();
    wrongPrimary.insert("primaryReason",QJsonValue(QJsonValue::Null));
    QVERIFY(!verifyRehashedDiagnostic(wrongPrimary));
    auto forged=validJson.object();
    forged.insert("reportRunOutcome",QStringLiteral("VERIFIED"));
    forged.remove("VerificationContentChecksum");
    const auto forgedBase=project::OpaqueJsonValue::parse(
        QJsonDocument(forged).toJson(QJsonDocument::Compact).toStdString());
    QVERIFY(forgedBase);
    forged.insert("VerificationContentChecksum",
        QString::fromStdString(app::l3_automatch::m13_frozen::
            m13_digest_canonical_json(*forgedBase.value())));
    auto forgedValidHash=project::OpaqueJsonValue::parse(
        QJsonDocument(forged).toJson(QJsonDocument::Compact).toStdString());
    QVERIFY(forgedValidHash);
    QVERIFY(!app::l3_automatch::m13_frozen::
        verify_m13_provisional_diagnostic_integrity(
            *forgedValidHash.value()));
    // A dishonest reordered reason list with its *own valid new hash*
    // still violates the frozen P02 deterministic report schema.
    auto reordered=validJson.object();
    auto causeList=reordered.value("canonicalReasons").toArray();
    QVERIFY(causeList.size()>1);
    const QJsonValue firstCause=causeList.at(0);
    causeList[0]=causeList[causeList.size()-1];
    causeList[causeList.size()-1]=firstCause;
    reordered.insert("canonicalReasons",causeList);
    reordered.insert("primaryReason",causeList[0]);
    reordered.remove("VerificationContentChecksum");
    const auto reorderedBase=project::OpaqueJsonValue::parse(
        QJsonDocument(reordered).toJson(
            QJsonDocument::Compact).toStdString());
    QVERIFY(reorderedBase);
    reordered.insert("VerificationContentChecksum",
        QString::fromStdString(app::l3_automatch::m13_frozen::
            m13_digest_canonical_json(*reorderedBase.value())));
    const auto reorderedSealed=project::OpaqueJsonValue::parse(
        QJsonDocument(reordered).toJson(
            QJsonDocument::Compact).toStdString());
    QVERIFY(reorderedSealed);
    QVERIFY(!app::l3_automatch::m13_frozen::
        verify_m13_provisional_diagnostic_integrity(
            *reorderedSealed.value()));
    // Rehashed but physically unsupported rate cannot impersonate
    // an independent six-Fs full-Master observation.
    auto inventedRate=validJson.object();
    auto inventedEvidence=inventedRate.value("freshEvidence").toObject();
    inventedEvidence.insert("sampleRateHz",QStringLiteral("12345"));
    inventedRate.insert("freshEvidence",inventedEvidence);
    inventedRate.remove("VerificationContentChecksum");
    const auto inventedBase=project::OpaqueJsonValue::parse(
        QJsonDocument(inventedRate).toJson(
            QJsonDocument::Compact).toStdString());
    QVERIFY(inventedBase);
    inventedRate.insert("VerificationContentChecksum",
        QString::fromStdString(app::l3_automatch::m13_frozen::
            m13_digest_canonical_json(*inventedBase.value())));
    const auto inventedSealed=project::OpaqueJsonValue::parse(
        QJsonDocument(inventedRate).toJson(
            QJsonDocument::Compact).toStdString());
    QVERIFY(inventedSealed);
    QVERIFY(!app::l3_automatch::m13_frozen::
        verify_m13_provisional_diagnostic_integrity(
            *inventedSealed.value()));
    QVERIFY(session.project.private_m13_fresh_probe_still_current(
        *m13Owner.value()));
    // The existing shared M18 epoch must exclude BOTH M13 capture
    // and postworker acceptance while an independent writer is active.
    leased=true;
    QVERIFY(!session.project.
        capture_private_m13_fresh_postmaterialization_probe(0.0));
    QVERIFY(!session.project.private_m13_fresh_probe_still_current(
        *m13Owner.value()));
    leased=false;
    QVERIFY(session.project.private_m13_fresh_probe_still_current(
        *m13Owner.value()));
    // The same frozen audio under an impossible *independent* M16
    // ceiling is a failed probe, not a silent request to adjust M17.
    const auto tooStrict=session.project.
        capture_private_m13_fresh_postmaterialization_probe(-60.0);
    QVERIFY(tooStrict);
    QVERIFY(!app::l3_automatch::m13_frozen::
        run_fresh_m13_product_postmaterialization_probe(
            *tooStrict.value(),*core::FrameCount::create(4096).value()));
    QVERIFY(session.previewController->
        has_private_m12_product_preview_ticket());
    QCOMPARE(session.project.status_text(),
             QStringLiteral("MATERIALIZED / NOT_VERIFIED"));
    QVERIFY(session.project.can_save_project());
    QVERIFY(!leased);

    const auto accepted=dir.filePath(QStringLiteral("m12-linked-accepted.rgsml"));
    session.project.saveProjectAs(QUrl::fromLocalFile(accepted));
    QVERIFY2(QFileInfo::exists(accepted),
             session.project.error_message().toUtf8().constData());
    auto saved=load_project(accepted);
    QVERIFY(saved);
    auto reopened=m::decode_exact_m12_ref_linked_product_state(
        saved.value()->document(),registry);
    QVERIFY(reopened);
    QCOMPARE(reopened.value()->plan_id,plan.plan_id);
    QCOMPARE(reopened.value()->persisted_linked_chain_id,linkedId);

    // A second real Product instance must reopen the saved native REF
    // graph, not silently fall back to an ordinary MANUAL-only preview.
    // Reopening is NOT a fresh M12 materialization and creates no Undo
    // entry / new receipt.
    Session imported;
    std::shared_ptr<const render::RenderResult> importedProcessed;
    imported.previewController->set_snapshot_provider([&imported] {
        return imported.selector.prepared_realization_snapshot();
    });
    imported.previewController->set_publisher(
        [&importedProcessed](render::RenderResult result) {
            importedProcessed=std::make_shared<const render::RenderResult>(
                std::move(result));
            return core::Status::success();
        });
    imported.previewController->set_accepted_processed_provider(
        [&importedProcessed]{return importedProcessed;});
    bool importedLease=false;
    const auto importedBegin=[&importedLease]()
        ->core::Result<std::shared_ptr<const void>> {
        using R=core::Result<std::shared_ptr<const void>>;
        if(importedLease)return R::failure(core::Error{
            core::ErrorCode::InvalidState,"FOREIGN_M12_OPEN_LEASE_BUSY"});
        importedLease=true;
        return R::success(std::shared_ptr<const void>{
            new int{1},[&importedLease](const void* owner) {
                delete static_cast<const int*>(owner);
                importedLease=false;
            }});
    };
    imported.project.set_private_m18_project_open_batch_begin(
        importedBegin);
    imported.project.set_private_m18_project_save_batch_begin(
        importedBegin);
    imported.project.openProject(QUrl::fromLocalFile(accepted));
    QVERIFY2(imported.project.error_message().isEmpty(),
             imported.project.error_message().toUtf8().constData());
    QVERIFY(!importedLease);
    QVERIFY(imported.previewController->
        has_private_m12_product_preview_ticket());
    QVERIFY(imported.project.status_text().contains(
        QStringLiteral("MATERIALIZED / NOT_VERIFIED")));
    QVERIFY(imported.project.can_save_project());
    QVERIFY(!imported.project.undo_private_m12_materialization());
    QVERIFY(!imported.project.redo_private_m12_materialization());
    // A reopened historic M12 materialization has a real current native
    // PCM owner, but is NEVER a newly issued materialization receipt.
    const auto importedM13=imported.project.
        capture_private_m13_fresh_postmaterialization_probe(0.0);
    QVERIFY2(importedM13,
             importedM13.error()?importedM13.error()->message().c_str():"");
    QVERIFY(!importedM13.value()->authorizes_m13_verified());
    QVERIFY(imported.project.private_m13_fresh_probe_still_current(
        *importedM13.value()));
    QVERIFY(!imported.project.
        capture_private_m13_fresh_postmaterialization_probe(
            std::numeric_limits<double>::quiet_NaN()));
    QTRY_COMPARE_WITH_TIMEOUT(imported.previewController->preview_status(),
                              QStringLiteral("READY"),10000);
    QVERIFY(importedProcessed);
    const auto importedTicket=
        imported.previewController->private_m12_product_preview_ticket();
    QVERIFY(importedTicket&&importedTicket->replay);
    QVERIFY(m::m12_reopened_persisted_replay_matches_exact_ticket(
        saved.value()->document(),*importedTicket->replay));
    // A foreign controller cannot borrow another controller's exact
    // replay ticket even if the DSP audio and plan checksum are unchanged.
    auto forgedOwnership=saved.value()->document();
    auto rawRecord=forgedOwnership.referenceMatch.canonical_utf8();
    const auto oldController=plan.reference_match_controller_id.to_string();
    const auto newController=id(
        "e5000000-0000-4000-8000-0000000000ff").to_string();
    const auto controllerPos=rawRecord.find(oldController);
    QVERIFY(controllerPos!=std::string::npos);
    rawRecord.replace(controllerPos,oldController.size(),newController);
    auto forgedRecord=project::OpaqueJsonValue::parse(rawRecord);
    QVERIFY(forgedRecord);
    forgedOwnership.referenceMatch=std::move(*forgedRecord.value());
    QVERIFY(!m::m12_reopened_persisted_replay_matches_exact_ticket(
        forgedOwnership,*importedTicket->replay));
    const auto importedPrepared=
        imported.selector.prepared_realization_snapshot();
    QVERIFY(importedPrepared);
    const auto reopenedEditors=app::l3_automatch::inspect_current_linked_editors(
        *imported.previewController,*imported.masteringChainState);
    QVERIFY(reopenedEditors);
    QCOMPARE(reopenedEditors->size(),linkedEditors->size());
    for(std::size_t i=0;i<reopenedEditors->size();++i) {
        QVERIFY((*reopenedEditors)[i].instance.instance_id()==
                (*linkedEditors)[i].instance.instance_id());
        QVERIFY((*reopenedEditors)[i].parameters==(*linkedEditors)[i].parameters);
        QVERIFY((*reopenedEditors)[i].exact_owner==importedTicket);
    }
    auto oracle=m::render_restored_m12_full_native_pcm_once(
        *importedTicket->replay,*importedPrepared,
        *core::FrameCount::create(4096).value());
    QVERIFY(oracle);
    QVERIFY(!oracle.value()->linked_activity_sidecar());
    const auto& activity=importedProcessed->linked_activity_sidecar();
    QVERIFY(activity&&activity->capture);
    QVERIFY(!activity->realization_id); // this fixture publisher is not the selector
    QCOMPARE(activity->exact_plan_checksum,importedTicket->replay->exact_plan_checksum);
    QVERIFY(activity->capture->sealed());
    QCOMPARE(activity->capture->revision(),importedTicket->replay->reference_linked.revision());
    QCOMPARE(activity->capture->sample_rate_hz(),sampleRateHz);
    QCOMPARE(activity->capture->frame_count(),
        static_cast<std::uint64_t>(importedProcessed->view().frame_count().value()));
    const auto transientHistory=activity->capture->transient_history(winningNodes[0].allocated_instance_id);
    const auto dynamicHistory=activity->capture->dynamic_history(winningNodes[1].allocated_instance_id);
    QVERIFY(!transientHistory.empty()&&!dynamicHistory.empty());
    QCOMPARE(transientHistory.front().frame_begin,std::uint64_t{0});
    QCOMPARE(dynamicHistory.front().frame_begin,std::uint64_t{0});
    QCOMPARE(transientHistory.back().frame_end_exclusive,activity->capture->frame_count());
    QCOMPARE(dynamicHistory.back().frame_end_exclusive,activity->capture->frame_count());
    for(const auto& b:dynamicHistory) {
        QCOMPARE(b.band_count,std::size_t{1});
        QVERIFY(b.bands[0].band_id==nativeBand.band_id);
        QCOMPARE(b.bands[0].gain_last_db,0.0);
    }
    QVERIFY(activity->capture->dynamic_history(winningNodes[0].allocated_instance_id).empty());
    QVERIFY(activity->capture->transient_history(winningNodes[1].allocated_instance_id).empty());
    const auto end=activity->capture->frame_count();
    const auto middle=end/2U;
    const auto span=static_cast<std::uint64_t>(sampleRateHz)*5U;
    for(const auto& bucket:activity->capture->dynamic_window(
        winningNodes[1].allocated_instance_id,middle,span))
        QVERIFY(bucket.frame_end_exclusive<=middle);
    for(const auto& bucket:activity->capture->transient_window(
        winningNodes[0].allocated_instance_id,middle,span))
        QVERIFY(bucket.frame_end_exclusive<=middle);
    QVERIFY(activity->capture->dynamic_window(winningNodes[1].allocated_instance_id,end+1U,span).empty());
    QVERIFY(activity->capture->transient_window(winningNodes[0].allocated_instance_id,0,span).empty());
    const auto actualView=importedProcessed->view();
    const auto oracleView=oracle.value()->view();
    QCOMPARE(actualView.format(),oracleView.format());
    QCOMPARE(actualView.absolute_range(),oracleView.absolute_range());
    for(std::size_t channel=0;channel<
        actualView.format().channel_count();++channel) {
        auto a=actualView.channel(channel),b=oracleView.channel(channel);
        QVERIFY(a&&b);
        QCOMPARE(a.value()->size(),b.value()->size());
        for(std::size_t i=0;i<a.value()->size();++i)
            QCOMPARE(std::bit_cast<std::uint64_t>((*a.value())[i]),
                     std::bit_cast<std::uint64_t>((*b.value())[i]));
    }
    std::unique_ptr<render::linked_activity::LinkedActivityRenderCapture> observedReplay;
    auto observedCandidate=m::render_restored_m12_full_native_pcm_once(
        *importedTicket->replay,*importedPrepared,
        *core::FrameCount::create(4096).value(),nullptr,nullptr,&observedReplay);
    QVERIFY(observedCandidate&&observedReplay);
    // A separate failed replay must clear a previous successful output
    // capture rather than leaving stale data for an eventual publication.
    std::unique_ptr<render::linked_activity::LinkedActivityRenderCapture> rejectedActivity;
    rejectedActivity=std::make_unique<render::linked_activity::LinkedActivityRenderCapture>(
        importedTicket->replay->reference_linked,sampleRateHz,
        static_cast<std::uint64_t>(importedPrepared->view().frame_count().value()));
    const std::atomic<bool> cancelledActivity{true};
    const auto cancelledObserved=m::render_restored_m12_full_native_pcm_once(
        *importedTicket->replay,*importedPrepared,
        *core::FrameCount::create(4096).value(),nullptr,&cancelledActivity,&rejectedActivity);
    QVERIFY(!cancelledObserved&&!rejectedActivity);
    using Capture=render::linked_activity::LinkedActivityRenderCapture;
    Capture budgetDenied(importedTicket->replay->reference_linked,sampleRateHz,
        static_cast<std::uint64_t>(importedPrepared->view().frame_count().value()),0);
    QVERIFY(!budgetDenied.dynamic_eq_sink(winningNodes[1].allocated_instance_id));
    QVERIFY(!budgetDenied.transient_shaper_sink(winningNodes[0].allocated_instance_id));
    budgetDenied.seal_after_success();
    QVERIFY(budgetDenied.dynamic_history(winningNodes[1].allocated_instance_id).empty());
    QVERIFY(budgetDenied.transient_history(winningNodes[0].allocated_instance_id).empty());
    Capture missingFrames(importedTicket->replay->reference_linked,sampleRateHz,
        static_cast<std::uint64_t>(importedPrepared->view().frame_count().value()));
    missingFrames.seal_after_success();
    QVERIFY(missingFrames.dynamic_history(winningNodes[1].allocated_instance_id).empty());
    QVERIFY(missingFrames.transient_history(winningNodes[0].allocated_instance_id).empty());
    QVERIFY(observedCandidate.value()->adopt_linked_activity(
        std::move(observedReplay),importedTicket->replay->exact_plan_checksum));
    // Independent selector: do not disturb the imported session's existing
    // M13 authority, which later negative tests deliberately retain.
    Session activityPublisher;
    activityPublisher.source.selectSource(QUrl::fromLocalFile(source));
    QVERIFY(activityPublisher.source.has_source());
    QVERIFY(activityPublisher.selector.set_processed_realization(std::move(*observedCandidate.value())));
    const auto selectedPcm=activityPublisher.selector.processed_realization_snapshot();
    QVERIFY(selectedPcm&&selectedPcm->linked_activity_sidecar());
    QVERIFY(selectedPcm->linked_activity_sidecar()->realization_id==
        activityPublisher.selector.processed_realization_id());
    // Pure playback projection test: the explicit snapshot below is a
    // controlled test witness, not a physical WASAPI listening claim.
    namespace la=render::linked_activity;
    const auto acceptedId=activityPublisher.selector.processed_realization_id();
    QVERIFY(acceptedId);
    const la::LinkedActivityPlaybackContext playbackContext{
        *acceptedId,importedTicket->replay->exact_plan_checksum,
        importedTicket->replay->reference_linked.revision(),
        audio::FrameDomainId::SOURCE_PROCESSING_RATE,sampleRateHz,true,true};
    core::PlaybackSnapshot audible;
    audible.state=core::PlaybackState::PLAYING;
    audible.position=core::FrameIndex{selectedPcm->view().frame_count().value()};
    audible.duration=selectedPcm->view().frame_count();
    audible.audibleRealization.phase=core::AudibleHandoffPhase::NEW;
    audible.audibleRealization.realizationId=acceptedId;
    const auto activeWindow=la::project_linked_activity(*selectedPcm,playbackContext,
        audible,winningNodes[0].allocated_instance_id);
    QVERIFY(activeWindow.available()&&!activeWindow.transient.empty());
    QVERIFY(activeWindow.dynamic.empty());
    QVERIFY(!activeWindow.paused);
    const auto transientQt=app::l3_automatch::project_linked_activity_qt(activeWindow);
    QVERIFY(transientQt.value("available").toBool());
    QCOMPARE(transientQt.value("sampleRateHz").toUInt(),sampleRateHz);
    QCOMPARE(transientQt.value("realizationId").toString(),QString::number(acceptedId->value));
    QCOMPARE(transientQt.value("stateText").toString(),QStringLiteral("PLAYBACK SYNCED"));
    const auto transientBuckets=transientQt.value("buckets").toList();
    QCOMPARE(transientBuckets.size(),static_cast<qsizetype>(activeWindow.transient.size()));
    QCOMPARE(transientBuckets.back().toMap().value("attackLastDb").toDouble(),
        activeWindow.transient.back().attack_last_db);
    auto corruptWindow=activeWindow;
    corruptWindow.transient.back().attack_last_db=std::numeric_limits<double>::quiet_NaN();
    QVERIFY(app::l3_automatch::project_linked_activity_qt(corruptWindow).isEmpty());
    audible.state=core::PlaybackState::PAUSED;
    const auto pausedWindow=la::project_linked_activity(*selectedPcm,playbackContext,
        audible,winningNodes[1].allocated_instance_id);
    QVERIFY(pausedWindow.available()&&pausedWindow.paused);
    QVERIFY(!pausedWindow.dynamic.empty()&&pausedWindow.transient.empty());
    const auto dynamicQt=app::l3_automatch::project_linked_activity_qt(pausedWindow);
    QVERIFY(dynamicQt.value("available").toBool());
    QCOMPARE(dynamicQt.value("stateText").toString(),QStringLiteral("PAUSED"));
    QCOMPARE(dynamicQt.value("bandCount").toInt(),1);
    const auto dynamicQtBands=dynamicQt.value("buckets").toList().back().toMap().value("bands").toList();
    QCOMPARE(dynamicQtBands.front().toMap().value("bandId").toString(),
        QString::fromStdString(nativeBand.band_id.to_string()));
    QCOMPARE(dynamicQtBands.front().toMap().value("gainLastDb").toDouble(),
        pausedWindow.dynamic.back().bands[0].gain_last_db);
    auto wrongBandWindow=pausedWindow;
    wrongBandWindow.dynamic.back().bands[0].band_id=core::Uuid{};
    QVERIFY(app::l3_automatch::project_linked_activity_qt(wrongBandWindow).isEmpty());
    QVERIFY(app::l3_automatch::project_linked_activity_qt({}).isEmpty());
    audible.state=core::PlaybackState::STOPPED;
    QVERIFY(!la::project_linked_activity(*selectedPcm,playbackContext,
        audible,winningNodes[1].allocated_instance_id).available());
    audible.state=core::PlaybackState::PLAYING;
    audible.audibleRealization.phase=core::AudibleHandoffPhase::TRANSITION;
    QVERIFY(!la::project_linked_activity(*selectedPcm,playbackContext,
        audible,winningNodes[0].allocated_instance_id).available());
    audible.audibleRealization.phase=core::AudibleHandoffPhase::NEW;
    auto wrongClock=playbackContext;
    wrongClock.playback_rate_hz=22050;
    QVERIFY(!la::project_linked_activity(*selectedPcm,wrongClock,
        audible,winningNodes[0].allocated_instance_id).available());
    wrongClock=playbackContext;
    wrongClock.playback_domain=audio::FrameDomainId::OUTPUT_RATE;
    QVERIFY(!la::project_linked_activity(*selectedPcm,wrongClock,
        audible,winningNodes[0].allocated_instance_id).available());
    auto wrongOwner=playbackContext;
    wrongOwner.exact_plan_checksum="foreign-plan";
    QVERIFY(!la::project_linked_activity(*selectedPcm,wrongOwner,
        audible,winningNodes[0].allocated_instance_id).available());
    wrongOwner=playbackContext;
    ++wrongOwner.linked_revision;
    QVERIFY(!la::project_linked_activity(*selectedPcm,wrongOwner,
        audible,winningNodes[1].allocated_instance_id).available());
    wrongOwner=playbackContext;
    wrongOwner.active_node=false;
    QVERIFY(!la::project_linked_activity(*selectedPcm,wrongOwner,
        audible,winningNodes[0].allocated_instance_id).available());
    wrongOwner=playbackContext;
    wrongOwner.processed_audition=false;
    QVERIFY(!la::project_linked_activity(*selectedPcm,wrongOwner,
        audible,winningNodes[1].allocated_instance_id).available());
    audible.audibleRealization.realizationId=core::RealizationId{acceptedId->value+1U};
    QVERIFY(!la::project_linked_activity(*selectedPcm,playbackContext,
        audible,winningNodes[0].allocated_instance_id).available());
    audible.audibleRealization.realizationId=acceptedId;
    audible.position=core::FrameIndex{0};
    ++audible.seekSerial;
    QVERIFY(!la::project_linked_activity(*selectedPcm,playbackContext,
        audible,winningNodes[0].allocated_instance_id).available());
    audible.position=core::FrameIndex{selectedPcm->view().frame_count().value()/2};
    ++audible.loopWrapCount;
    const auto rewound=la::project_linked_activity(*selectedPcm,playbackContext,
        audible,winningNodes[0].allocated_instance_id);
    for(const auto& bucket:rewound.transient)
        QVERIFY(bucket.frame_end_exclusive<=static_cast<std::uint64_t>(audible.position.value()));
    audible.position=core::FrameIndex{selectedPcm->view().frame_count().value()+1};
    QVERIFY(!la::project_linked_activity(*selectedPcm,playbackContext,
        audible,winningNodes[0].allocated_instance_id).available());
    const auto importedCopy=dir.filePath(QStringLiteral(
        "m12-reopened-native-identical.rgsml"));
    imported.project.saveProjectAs(QUrl::fromLocalFile(importedCopy));
    QVERIFY2(QFileInfo::exists(importedCopy),
             imported.project.error_message().toUtf8().constData());
    auto importedRoundtrip=load_project(importedCopy);
    QVERIFY(importedRoundtrip);
    QVERIFY(m::m12_exact_project_snapshot_equal(
        *importedRoundtrip.value(),*saved.value()));
    const QVariantList importedAmounts{75,0,85,90,95};
    QVERIFY(imported.project.setAutoMatchAmounts(importedAmounts));
    QVERIFY(imported.project.can_save_project());
    QVERIFY(imported.project.private_m13_fresh_probe_still_current(*importedM13.value()));
    const auto importedAmountPath=dir.filePath(QStringLiteral("m12-linked-amounts.rgsml"));
    imported.project.saveProjectAs(QUrl::fromLocalFile(importedAmountPath));
    QVERIFY2(QFileInfo::exists(importedAmountPath),qPrintable(imported.project.error_message()));
    const auto importedAmountArchive=load_project(importedAmountPath);
    QVERIFY(importedAmountArchive);
    auto importedAmountDoc=importedRoundtrip.value()->document();
    const auto importedAmountExtension=app::l3_automatch::with_project_amounts(importedAmountDoc.extensions,
        app::l3_automatch::ProjectAmounts{75,0,85,90,95});
    QVERIFY(importedAmountExtension);
    importedAmountDoc.extensions=*importedAmountExtension.value();
    const auto importedAmountExpected=project::ProjectSnapshot::create(std::move(importedAmountDoc),
        importedRoundtrip.value()->optional_entries());
    QVERIFY(importedAmountExpected&&m::m12_exact_project_snapshot_equal(*importedAmountArchive.value(),*importedAmountExpected.value()));

    // Without the physical exclusive Product lease, even an otherwise
    // valid saved REF chain is rejected BEFORE replacing SOURCE.
    Session withoutOwner;
    const auto unrelatedSource=wav(dir,QStringLiteral(
        "m12-preexisting-source.wav"),66);
    QVERIFY(!unrelatedSource.isEmpty());
    withoutOwner.source.selectSource(QUrl::fromLocalFile(
        unrelatedSource));
    QVERIFY(withoutOwner.source.has_source());
    const auto originalLocator=withoutOwner.source.source_resource()->
        reference().locator();
    withoutOwner.project.openProject(QUrl::fromLocalFile(accepted));
    QCOMPARE(withoutOwner.project.error_message(),QStringLiteral(
        "L3_M12_PROJECT_OPEN_REQUIRES_EXCLUSIVE_PRODUCT_REPLAY"));
    QCOMPARE(withoutOwner.source.source_resource()->reference().locator(),
             originalLocator);
    QVERIFY(!withoutOwner.previewController->
        has_private_m12_product_preview_ticket());

    // Missing materialization metadata and unregistered DSP factories
    // are preflight failures. They must retain the currently accepted
    // linked PCM, Source and exact replay owner of the live Product.
    const auto priorOwner=imported.previewController->
        private_m12_product_preview_ticket();
    const auto priorSource=imported.source.source_resource()->
        reference().locator();
    auto orphanDoc=saved.value()->document();
    orphanDoc.referenceMatch=project::OpaqueJsonValue::empty_object();
    auto orphanSnapshot=project::ProjectSnapshot::create(orphanDoc);
    QVERIFY(orphanSnapshot);
    const auto orphanPath=dir.filePath(QStringLiteral(
        "m12-orphan-without-metadata.rgsml"));
    QVERIFY(write_project(orphanPath,*orphanSnapshot.value()));
    imported.project.openProject(QUrl::fromLocalFile(orphanPath));
    QVERIFY(!imported.project.error_message().isEmpty());
    QCOMPARE(imported.source.source_resource()->reference().locator(),
             priorSource);
    QVERIFY(imported.previewController->
        private_m12_product_preview_ticket()==priorOwner);

    auto unknownDoc=saved.value()->document();
    auto linkedIt=std::find_if(
        unknownDoc.chains.begin(),unknownDoc.chains.end(),
        [](const project::Chain& chain){
            return chain.segment=="REF_LINKED";
        });
    QVERIFY(linkedIt!=unknownDoc.chains.end());
    QVERIFY(!linkedIt->modules.empty());
    linkedIt->modules.front().typeId="rgsml.dsp.missing-factory";
    auto unknownSnapshot=project::ProjectSnapshot::create(
        std::move(unknownDoc));
    QVERIFY(unknownSnapshot);
    const auto unknownPath=dir.filePath(QStringLiteral(
        "m12-unknown-native-dsp.rgsml"));
    QVERIFY(write_project(unknownPath,*unknownSnapshot.value()));
    imported.project.openProject(QUrl::fromLocalFile(unknownPath));
    QVERIFY(!imported.project.error_message().isEmpty());
    QCOMPARE(imported.source.source_resource()->reference().locator(),
             priorSource);
    QVERIFY(imported.previewController->
        private_m12_product_preview_ticket()==priorOwner);

    // Retiring just the genuine immutable PREPARED audio owner must
    // invalidate an imported REF plan too. No MANUAL-only SaveAs.
    imported.previewController->set_snapshot_provider(
        []{return std::shared_ptr<const render::RenderResult>{};});
    QVERIFY(!imported.project.can_save_project());
    QVERIFY(!imported.project.private_m13_fresh_probe_still_current(
        *importedM13.value()));
    const auto staleImported=dir.filePath(QStringLiteral(
        "m12-imported-stale-prepared-must-not-save.rgsml"));
    imported.project.saveProjectAs(QUrl::fromLocalFile(staleImported));
    QVERIFY(!QFileInfo::exists(staleImported));
    imported.previewController->set_snapshot_provider(
        [&imported]{return imported.selector.prepared_realization_snapshot();});
    QVERIFY(imported.project.can_save_project());
    QVERIFY(imported.project.private_m13_fresh_probe_still_current(
        *importedM13.value()));

    // Reopen the linked archive with a different future search preference;
    // the historic linked graph and its independently rendered PCM survive.
    const auto priorAmountPcm=importedProcessed;
    imported.project.openProject(QUrl::fromLocalFile(importedAmountPath));
    QVERIFY2(imported.project.error_message().isEmpty(),qPrintable(imported.project.error_message()));
    QVERIFY(!imported.project.degraded());
    QCOMPARE(imported.project.auto_match_amounts(),importedAmounts);
    QVERIFY(!imported.project.private_canonical_clean_route_available());
    const auto amountTicket=imported.previewController->private_m12_product_preview_ticket();
    QVERIFY(amountTicket&&amountTicket->replay);
    QVERIFY(m::m12_reopened_persisted_replay_matches_exact_ticket(importedAmountArchive.value()->document(),*amountTicket->replay));
    QTRY_COMPARE_WITH_TIMEOUT(imported.previewController->preview_status(),QStringLiteral("READY"),10000);
    QVERIFY(priorAmountPcm&&importedProcessed);
    const auto amountPcm=app::l3_automatch::canonical::compare_pcm(priorAmountPcm->view(),importedProcessed->view());
    QVERIFY(amountPcm&&amountPcm->bit_identical());

    // An ordinary Project Open with the SAME SOURCE is a different
    // ownership transaction. It must retire the imported REF graph and
    // any stale reopened readback before a new MANUAL preview is made.
    imported.project.openProject(QUrl::fromLocalFile(baseline));
    QVERIFY2(imported.project.error_message().isEmpty(),
             imported.project.error_message().toUtf8().constData());
    QCOMPARE(imported.project.auto_match_amounts(),(QVariantList{100,100,100,100,100}));
    QVERIFY(!imported.previewController->
        has_private_m12_product_preview_ticket());
    QVERIFY(!imported.project.private_m13_fresh_probe_still_current(
        *importedM13.value()));
    QVERIFY(imported.project.can_save_project());
    QVERIFY(!imported.project.undo_private_m12_materialization());
    QVERIFY(!importedLease);

    QVERIFY(session.project.undo_private_m12_materialization());
    QVERIFY(!app::l3_automatch::inspect_current_linked_editors(
        *session.previewController,*session.masteringChainState));
    QVERIFY(transientAdapter.linked_parameters().isEmpty());
    QVERIFY(dynamicAdapter.linked_parameters().isEmpty());
    QVERIFY(transientAdapter.has_error());
    QVERIFY(dynamicAdapter.linkedBandResponse(0).isEmpty());
    QTRY_COMPARE(session.adapterModel->modules().size(),beforeLinkedModelCount);
    QVERIFY(session.adapterModel->selected_instance_id()!=dynamicAdapter.instance_id());
    const auto retiredProductDiagnosis=session.project.
        assess_private_m13_completed_fresh_worker(
            *m13Owner.value(),*m13Result.value(),
            app::l3_automatch::m13_frozen::
                M13TwentySevenConformance{},
            app::l3_automatch::m13_frozen::FullM08Comparison{},
            true,
            app::l3_automatch::m13_frozen::
                MandatoryHardPredicate::unavailable,
            app::l3_automatch::m13_frozen::
                MandatoryHardPredicate::unavailable);
    QCOMPARE(retiredProductDiagnosis.state,
             app::l3_automatch::m13_frozen::VerificationState::stale);
    QCOMPARE(retiredProductDiagnosis.canonical_reasons.front().code,
             std::string("STALE_DEPENDENCY"));
    QVERIFY(!session.project.private_m13_fresh_probe_still_current(
        *m13Owner.value()));
    QVERIFY(!session.project.seal_private_m13_provisional_diagnostic(
        *m13Owner.value(),*m13Result.value(),
        app::l3_automatch::m13_frozen::M13TwentySevenConformance{},
        app::l3_automatch::m13_frozen::FullM08Comparison{},true,
        app::l3_automatch::m13_frozen::
            MandatoryHardPredicate::unavailable,
        app::l3_automatch::m13_frozen::
            MandatoryHardPredicate::unavailable));
    QVERIFY(!session.previewController->
        has_private_m12_product_preview_ticket());
    QVERIFY(session.project.can_save_project());
    const auto undone=dir.filePath(QStringLiteral("m12-linked-undone.rgsml"));
    session.project.saveProjectAs(QUrl::fromLocalFile(undone));
    QVERIFY(QFileInfo::exists(undone));
    auto restoredBefore=load_project(undone);
    QVERIFY(restoredBefore);
    QVERIFY(m::m12_exact_project_snapshot_equal(
        *restoredBefore.value(),*before.value()));
    QVERIFY(session.project.redo_private_m12_materialization());
    const auto redoneEditors=app::l3_automatch::inspect_current_linked_editors(
        *session.previewController,*session.masteringChainState);
    QVERIFY(redoneEditors);
    QCOMPARE(redoneEditors->size(),linkedEditors->size());
    for(std::size_t i=0;i<redoneEditors->size();++i)
        QVERIFY((*redoneEditors)[i].parameters==(*linkedEditors)[i].parameters);
    QCOMPARE(transientAdapter.linked_parameters(),beforeLockedCommands);
    QVERIFY(!dynamicAdapter.linked_parameters().isEmpty());
    QCOMPARE(dynamicAdapter.linkedBandResponse(0),response);
    QTRY_COMPARE(session.adapterModel->modules().size(),beforeLinkedModelCount+qsizetype{2});
    // Undo/Redo can restore bit-identical linked PCM and the SAME
    // original ticket pointer. Still, prior verification is NOT fresh.
    QVERIFY(!session.project.private_m13_fresh_probe_still_current(
        *m13Owner.value()));
    const auto postRedo=session.project.
        capture_private_m13_fresh_postmaterialization_probe(0.0);
    QVERIFY(postRedo);
    QVERIFY(postRedo.value()->exact_product_ownership_epoch()!=
            m13Owner.value()->exact_product_ownership_epoch());
    QVERIFY(session.project.private_m13_fresh_probe_still_current(
        *postRedo.value()));
    // A new CURRENT request cannot launder an OLD worker result,
    // even when Undo/Redo restored the exact same immutable DSP ticket.
    QVERIFY(!m13Result.value()->matches_executed_request(*postRedo.value()));
    QVERIFY(!app::l3_automatch::m13_frozen::
        import_m13_product_fresh_original_native_source(
            *postRedo.value(),*m13Result.value(),
            {20.0,16000.0},1e-12,0,false,false));
    const auto mismatchedCurrentRequest=session.project.
        assess_private_m13_completed_fresh_worker(
            *postRedo.value(),*m13Result.value(),
            app::l3_automatch::m13_frozen::M13TwentySevenConformance{},
            app::l3_automatch::m13_frozen::FullM08Comparison{},true,
            app::l3_automatch::m13_frozen::MandatoryHardPredicate::unavailable,
            app::l3_automatch::m13_frozen::MandatoryHardPredicate::unavailable);
    QCOMPARE(mismatchedCurrentRequest.state,
        app::l3_automatch::m13_frozen::VerificationState::stale);
    QVERIFY(!session.project.seal_private_m13_provisional_diagnostic(
        *postRedo.value(),*m13Result.value(),
        app::l3_automatch::m13_frozen::M13TwentySevenConformance{},
        app::l3_automatch::m13_frozen::FullM08Comparison{},true,
        app::l3_automatch::m13_frozen::MandatoryHardPredicate::unavailable,
        app::l3_automatch::m13_frozen::MandatoryHardPredicate::unavailable));
    QVERIFY(session.previewController->
        has_private_m12_product_preview_ticket());
    QVERIFY(session.project.can_save_project());
    const auto redone=dir.filePath(QStringLiteral("m12-linked-redone.rgsml"));
    session.project.saveProjectAs(QUrl::fromLocalFile(redone));
    QVERIFY(QFileInfo::exists(redone));
    auto restoredAfter=load_project(redone);
    QVERIFY(restoredAfter);
    QVERIFY(m::m12_exact_project_snapshot_equal(
        *restoredAfter.value(),*saved.value()));

    // Retiring just the immutable PREPARED PCM owner must invalidate
    // SaveAs/Undo before any disk write, even when the ProjectDocument
    // and all DSP parameter bytes are otherwise unchanged.
    session.previewController->set_snapshot_provider(
        []{return std::shared_ptr<const render::RenderResult>{};});
    QVERIFY(!session.project.can_save_project());
    QVERIFY(!app::l3_automatch::inspect_current_linked_editors(
        *session.previewController,*session.masteringChainState));
    const auto noPrepared=dir.filePath(QStringLiteral(
        "m12-removed-prepared-must-not-save.rgsml"));
    session.project.saveProjectAs(QUrl::fromLocalFile(noPrepared));
    QVERIFY(!QFileInfo::exists(noPrepared));
    QVERIFY(!session.project.undo_private_m12_materialization());
    session.previewController->set_snapshot_provider(
        [prepared]{return prepared;});
    QVERIFY(session.project.can_save_project());

    // A manual parameter-only edit leaves the structural revision
    // unchanged, but must forbid both a stale M12 Undo and an incorrect
    // REF_LINKED disk save. No partial output may be created.
    const auto previousRevision=
        session.masteringChainState->chain().revision();
    const auto editedGain=dsp::GainParameters::create(-3.0);
    QVERIFY(editedGain);
    QVERIFY(session.masteringChainState->set_gain_parameters(
        *editedGain.value()));
    QCOMPARE(session.masteringChainState->chain().revision(),
             previousRevision);
    QVERIFY(!session.project.can_save_project());
    QVERIFY(!session.project.
        capture_private_m13_fresh_postmaterialization_probe(0.0));
    QVERIFY(!session.project.private_m13_fresh_probe_still_current(
        *m13Owner.value()));
    QVERIFY(!app::l3_automatch::inspect_current_linked_editors(
        *session.previewController,*session.masteringChainState));
    QVERIFY(transientAdapter.linked_parameters().isEmpty());
    QVERIFY(dynamicAdapter.linked_parameters().isEmpty());
    const auto forbidden=dir.filePath(QStringLiteral(
        "m12-stale-manual-must-not-save.rgsml"));
    session.project.saveProjectAs(QUrl::fromLocalFile(forbidden));
    QVERIFY(!QFileInfo::exists(forbidden));
    QCOMPARE(session.project.error_message(),QStringLiteral(
        "L3_M12_PROJECT_SAVE_CURRENT_REF_LINKED_OWNER_STALE"));
    QVERIFY(!session.project.undo_private_m12_materialization());
    QVERIFY(session.previewController->
        has_private_m12_product_preview_ticket());
}

void ProjectSessionTest::
m12LinkedTicketCannotSaveManualOnlyAndOrdinaryOpenRevokes()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const auto source=wav(dir,QStringLiteral("m12-owner-source.wav"),77);
    QVERIFY(!source.isEmpty());
    const auto base=dir.filePath(QStringLiteral("m12-ordinary.rgsml"));
    const auto rejected=dir.filePath(QStringLiteral("m12-no-manual-only.rgsml"));
    const auto next=dir.filePath(QStringLiteral("m12-next-ordinary.rgsml"));
    Session session;
    session.source.selectSource(QUrl::fromLocalFile(source));
    QVERIFY(session.source.has_source());
    session.project.saveProjectAs(QUrl::fromLocalFile(base));
    QVERIFY2(QFileInfo::exists(base),
             session.project.error_message().toUtf8().constData());

    QSignalSpy notify(&session.project,
                      &app::ProjectSessionViewModel::changed);
    auto linked=std::make_shared<const
        app::l3_automatch::m12_frozen::M12ImmutableProductPreviewTicket>();
    session.previewController->set_private_m12_product_preview_ticket(
        linked);
    QVERIFY(session.previewController->
        has_private_m12_product_preview_ticket());
    QVERIFY(!session.project.can_save_project());
    QVERIFY(!notify.isEmpty()); // Q_PROPERTY canSaveProject updated

    session.project.saveProjectAs(QUrl::fromLocalFile(rejected));
    QCOMPARE(session.project.error_message(),
             QStringLiteral(
                 "L3_M12_PROJECT_SAVE_REF_LINKED_SERIALIZER_NOT_YET_INTEGRATED"));
    QVERIFY(!QFileInfo::exists(rejected));
    QVERIFY(session.previewController->
        has_private_m12_product_preview_ticket());

    // A failed Open must preserve the current linked owner intact:
    // neither the ticket nor SOURCE may be revoked on preflight error.
    const auto before=session.source.source_resource()->reference().locator();
    session.project.openProject(QUrl::fromLocalFile(
        dir.filePath(QStringLiteral("m12-not-on-disk.rgsml"))));
    QVERIFY(!session.project.error_message().isEmpty());
    QVERIFY(session.previewController->
        has_private_m12_product_preview_ticket());
    QCOMPARE(session.source.source_resource()->reference().locator(),before);

    // A valid ordinary project with the SAME source is a different
    // Project owner. SourceChanged need not detect it as a new resource:
    // the Project-Open commit itself must revoke stale REF_LINKED PCM.
    session.project.openProject(QUrl::fromLocalFile(base));
    QVERIFY2(session.project.error_message().isEmpty(),
             session.project.error_message().toUtf8().constData());
    QVERIFY(!session.previewController->
        has_private_m12_product_preview_ticket());
    QVERIFY(session.project.can_save_project());
    QCOMPARE(session.source.source_resource()->reference().locator(),before);
    session.project.saveProjectAs(QUrl::fromLocalFile(next));
    QVERIFY2(QFileInfo::exists(next),
             session.project.error_message().toUtf8().constData());
    const auto reopened=load_project(next);
    QVERIFY(reopened);
    QCOMPARE(reopened.value()->document().chains.size(),std::size_t{1});
    QCOMPARE(reopened.value()->document().chains.front().segment,
             std::string("MANUAL"));
}

void ProjectSessionTest::rpOrdinaryProjectCommitRetiresPreviewWithOneEpoch()
{
    using namespace app::internal;
    using namespace platform::windows::internal;
    using L=app::offline::ResourceLedger;
    using Selector=app::AuditionSourceSelector;
    constexpr std::uint64_t mib=1024ULL*1024;
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path=wav(directory,QStringLiteral("rp-ordinary-commit.wav"),1);
    QVERIFY(!path.isEmpty());
    const M18ProductExportIdentity identity{11U,12U,13U,0U,48000U,2U};
    auto authority=std::make_shared<M18ProductEpochTicketAuthority>(150U,identity);
    M18OwnerMutationFanout fanout{authority,150U,identity};
    RpProductRawSession resources;
    Session session;
    auto now=L::Clock::now();
    const auto sample=[&]{
        now+=std::chrono::milliseconds{1};
        return L::Sample{now,{8*1024*mib,6*1024*mib},{1024*mib,1024*mib},true};
    };
    session.selector.set_private_m18_mutation_admission(fanout.status_admission());
    session.source.set_private_m18_source_batch_begin(fanout.source_commit_batch());
    session.source.set_private_m18_checked_source_committed_handler([&](const core::ResourceReference& ref){
        const auto acquire=[&](const Selector::RawAllocationRequest& request){
            const auto observation=sample();
            return resources.acquire(request,observation,now);
        };
        return session.selector.source_committed(ref,nullptr,Selector::RawRetention::retain_immutable,{},acquire);
    });
    session.project.set_private_m18_project_open_batch_begin(fanout.project_open_batch());
    session.project.set_private_m18_project_save_batch_begin(fanout.project_save_batch());
    session.project.set_private_canonical_epoch_probe(fanout.canonical_epoch_probe());
    session.previewController->set_snapshot_provider([&]{return session.selector.prepared_realization_snapshot();});
    session.previewController->set_publisher([&](render::RenderResult result){
        return session.selector.set_processed_realization(std::move(result));
    });
    session.previewController->set_accepted_processed_provider([&]{return session.selector.processed_realization_snapshot();});
    session.source.selectSource(QUrl::fromLocalFile(path));
    QVERIFY(session.source.has_source()&&session.selector.raw_available());
    QVERIFY(!session.selector.active_target());
    session.previewController->request_preview();
    QTRY_COMPARE_WITH_TIMEOUT(session.previewController->preview_status(),QStringLiteral("READY"),10000);
    QVERIFY(session.previewController->published_preview_matches_current_bindings());
    const auto raw=session.selector.raw_source_snapshot();
    const auto before=session.selector.prepared_realization_snapshot();
    const auto previousProcessed=session.selector.processed_realization_snapshot();
    QVERIFY(raw&&before&&previousProcessed);
    const std::array<double,1> offsets{1.0/32768.0};
    const auto parameters=dsp::DcCorrectionParameters::create(audio::ChannelLayout::MONO_C,offsets);
    const auto range=core::FrameRange::create(core::FrameIndex{2},core::FrameIndex{8});
    const auto block=core::FrameCount::create(3);
    QVERIFY(parameters&&range&&block);
    bool mayListen=true;
    RpDcProductInterventionOwner intervention{session.project,session.selector,session.source,
        fanout,resources,session.transport,[&]{return mayListen;}};
    const auto& repair=intervention.repair_status();
    const auto& reviewOwner=intervention.review_status();
    QVERIFY(reviewOwner.snapshot().isEmpty());
    QVERIFY(reviewOwner.owner_key().isEmpty());
    QVERIFY(!intervention.poll());
    const auto prepare=[&](bool consent){
        const auto observation=sample();
        return intervention.prepare(*parameters.value(),*range.value(),*block.value(),consent,
            app::offline::ProcessingProfile::balanced,true,observation,now);
    };
    QVERIFY(!prepare(false));
    mayListen=false;
    QVERIFY(!prepare(true));
    mayListen=true;
    QVERIFY(prepare(true));
    QTRY_VERIFY((intervention.poll(),!intervention.worker_busy()));
    QVERIFY(intervention.busy()); // ready offer retains exclusive admission
    QVERIFY(!prepare(true));
    const auto abandoned=repair.current_offer();
    QVERIFY(abandoned);
    mayListen=false;
    QVERIFY(intervention.poll());
    QVERIFY(!intervention.busy());
    QVERIFY(!repair.current_offer());
    QVERIFY(!intervention.confirm(*abandoned,true));
    mayListen=true;
    QVERIFY(prepare(true));
    QTRY_VERIFY((intervention.poll(),!intervention.worker_busy()));
    const auto offer=repair.current_offer();
    const auto epoch=fanout.current_owner_snapshot();
    QVERIFY(offer&&epoch);
    QVERIFY(!intervention.confirm(*offer,false));
    mayListen=false;
    QVERIFY(!intervention.confirm(*offer,true));
    mayListen=true;
    QCOMPARE(fanout.current_owner_snapshot()->epoch,epoch->epoch);
    unsigned notifications=0;
    bool coherent=true;
    const auto listener=QObject::connect(&session.selector,&Selector::changed,&session.selector,[&]{
        ++notifications;
        coherent=coherent&&session.selector.prepared_realization_snapshot()!=before&&
            !session.selector.processed_available()&&
            session.previewController->preview_status()==QStringLiteral("IDLE")&&
            !session.project.can_save_project()&&repair.current_applied()!=nullptr;
    });
    std::optional<RpOrdinaryProjectCommit::AppliedDcReceipt> projectReceipt;
    QVERIFY(intervention.confirm(*offer,true,&projectReceipt));
    QVERIFY(!intervention.busy());
    QVERIFY(projectReceipt);
    QVERIFY(projectReceipt->current(session.project,session.selector,session.source,fanout));
    QObject::disconnect(listener);
    QCOMPARE(notifications,1U);
    QVERIFY(coherent&&!session.project.degraded());
    QCOMPARE(fanout.current_owner_snapshot()->epoch,epoch->epoch+1U);
    QCOMPARE(fanout.current_owner_snapshot()->identity.source_generation,epoch->identity.source_generation);
    QCOMPARE(fanout.current_owner_snapshot()->identity.project_generation,epoch->identity.project_generation);
    QVERIFY(session.selector.raw_source_snapshot()->pcm==raw->pcm);
    QVERIFY(!session.previewController->published_preview_is_exact_owner(previousProcessed));
    QVERIFY(repair.current_applied());
    QVERIFY(!intervention.confirm(*offer,true));
    QCOMPARE(fanout.current_owner_snapshot()->epoch,epoch->epoch+1U);

    // Real Project receipt seeds only the reconciled scalar-subtraction
    // mapping. No new correction admission is asserted.
    using namespace app::ah_insight;
    const auto mapping=RpDcAppliedReviewProjection::stored_dc_mapping();
    const Region region{2,8,1};
    QVERIFY(!RpDcAppliedReviewProjection::capture(*projectReceipt,session.project,
        session.selector,session.source,fanout,Mapping{}));
    for(const auto& wrong:{Mapping{"DC-01","stored-dc"},Mapping{"DC-03","stored-dc"},
        Mapping{"DC-11","stored-dc"},Mapping{"DC-02","O1"},Mapping{"DC-02","DSP"}})
        QVERIFY(!RpDcAppliedReviewProjection::capture(*projectReceipt,session.project,
            session.selector,session.source,fanout,wrong));
    auto seeded=RpDcAppliedReviewProjection::capture(*projectReceipt,session.project,
        session.selector,session.source,fanout,mapping);
    QVERIFY(seeded);
    const auto run=seeded->run;
    QCOMPARE(seeded->instance,app::ah_insight::Id{2});
    QCOMPARE(run.run,projectReceipt->committed_epoch());
    QVERIFY(seeded->scope==AuditionScope::local);
    const auto loopPlan=seeded->plan(1,2);
    QVERIFY(loopPlan&&loopPlan->first==1&&loopPlan->end==10&&loopPlan->install_loop);
    const auto marker=seeded->snapshot(true);
    QVERIFY(marker.value(QStringLiteral("canAudition")).toBool());
    QCOMPARE(marker.value(QStringLiteral("diagramId")).toString(),QStringLiteral("DC-02"));
    QCOMPARE(marker.value(QStringLiteral("interventionCode")).toString(),QStringLiteral("stored-dc"));
    QCOMPARE(marker.value(QStringLiteral("visualKey")).toString(),QStringLiteral("dc-stored-offset-v2"));
    QCOMPARE(marker.value(QStringLiteral("displayCode")).toString(),QStringLiteral("DSP"));
    QCOMPARE(marker.value(QStringLiteral("stage")).toString(),QStringLiteral("applied"));
    QVERIFY(marker.value(QStringLiteral("first")).toDouble()>0.0);
    QVERIFY(marker.value(QStringLiteral("end")).toDouble()<1.0);
    QVERIFY(seeded->matches(seeded->owner_key(),seeded->revision_key(),seeded->instance_key()));
    QVERIFY(!seeded->matches(seeded->owner_key(),QStringLiteral("1"),seeded->instance_key()));

    // Exercise the Product-facing lifetime owner against the actual
    // applied receipt; this fixture's fake sink MUST refuse Windows bind.
    QCOMPARE(reviewOwner.owner_key(),seeded->owner_key());
    QVERIFY(!intervention.cancel_listen(seeded->owner_key(),seeded->revision_key(),seeded->instance_key()));
    {
        Session unrelated;
        QVERIFY(!RpDcAuditionEntry::create(*projectReceipt,session.project,session.selector,
            session.source,fanout,resources,unrelated.transport,mapping,[&]{return mayListen;}));
        QVERIFY(!RpDcAuditionEntry::create(*projectReceipt,unrelated.project,session.selector,
            session.source,fanout,resources,unrelated.transport,mapping,[&]{return mayListen;}));
        RpDcProductReviewOwner alien{session.project,session.selector,session.source,
            fanout,resources,unrelated.transport,[&]{return mayListen;}};
        QVERIFY(!alien.adopt(*projectReceipt));
        QVERIFY(alien.owner_key().isEmpty());
        QVERIFY(!intervention.confirm(*offer,true));
        QCOMPARE(reviewOwner.owner_key(),seeded->owner_key());
        const auto* entry=&reviewOwner;
        QVERIFY(!entry->snapshot().value(QStringLiteral("canAudition")).toBool());
        session.region.source_committed(raw->pcm->view().frame_count(),raw->pcm->view().format().sample_rate());
        session.region.set_waveform_ready(true);
        QVERIFY(session.selector.switch_to(app::AuditionTarget::RAW));
        QVERIFY(session.transport.seek_source_frame(core::FrameIndex{4}));
        QVERIFY(entry->snapshot().value(QStringLiteral("canAudition")).toBool());
        const auto startEntry=[&](const QString& revision,bool consent){
            const auto measured=sample();
            return intervention.listen(seeded->owner_key(),revision,seeded->instance_key(),consent,
                1,2,*block.value(),app::offline::ProcessingProfile::balanced,measured,now);
        };
        const auto startEpoch=fanout.current_owner_snapshot()->epoch;
        const auto startPcm=session.selector.prepared_realization_snapshot();
        const auto playCalls=session.observed->playCalls;
        QVERIFY(!startEntry(QStringLiteral("1"),true));
        QVERIFY(!startEntry(seeded->revision_key(),false));
        mayListen=false;
        QVERIFY(!startEntry(seeded->revision_key(),true));
        mayListen=true;
        QCOMPARE(fanout.current_owner_snapshot()->epoch,startEpoch);
        QVERIFY(startEntry(seeded->revision_key(),true));
        QVERIFY(entry->busy());
        QVERIFY(!intervention.confirm(*offer,true));
        QCOMPARE(entry->owner_key(),seeded->owner_key());
        QVERIFY(!entry->snapshot().value(QStringLiteral("canAudition")).toBool());
        QVERIFY(entry->snapshot().value(QStringLiteral("canCancel")).toBool());
        QVERIFY(!intervention.cancel_listen(seeded->owner_key(),QStringLiteral("1"),seeded->instance_key()));
        QTRY_VERIFY((intervention.poll(),!entry->busy()));
        QVERIFY(entry->state()==RpDcAuditionEntry::State::refused);
        QVERIFY(entry->snapshot().value(QStringLiteral("startRefused")).toBool());
        QVERIFY(entry->snapshot().value(QStringLiteral("returnRestored")).toBool());
        QVERIFY(!intervention.confirm(*offer,true));
        QVERIFY(entry->snapshot().value(QStringLiteral("startRefused")).toBool());
        QVERIFY(session.selector.active_target()==app::AuditionTarget::RAW);
        QCOMPARE(session.transport.position_frames(),qint64(4));
        QCOMPARE(session.observed->playCalls,playCalls);
        QVERIFY(session.selector.prepared_realization_snapshot()==startPcm);
        QCOMPARE(fanout.current_owner_snapshot()->epoch,startEpoch+2U);
        QVERIFY(startEntry(seeded->revision_key(),true));
        QVERIFY(intervention.cancel_listen(seeded->owner_key(),seeded->revision_key(),seeded->instance_key()));
        QTRY_VERIFY((intervention.poll(),!entry->busy()));
        QVERIFY(entry->state()==RpDcAuditionEntry::State::returned);
        QVERIFY(session.selector.active_target()==app::AuditionTarget::RAW);
        QCOMPARE(session.transport.position_frames(),qint64(4));
        const auto revokeEpoch=fanout.current_owner_snapshot()->epoch;
        QVERIFY(startEntry(seeded->revision_key(),true));
        mayListen=false;
        QTRY_VERIFY((intervention.poll(),!entry->busy()));
        QVERIFY(entry->state()==RpDcAuditionEntry::State::refused);
        QVERIFY(!session.selector.active_target());
        QVERIFY(session.observed->state==core::PlaybackState::NO_SOURCE);
        QCOMPARE(fanout.current_owner_snapshot()->epoch,revokeEpoch+1U);
        mayListen=true;
        QVERIFY(!intervention.poll()); // no automatic reattachment after permission loss
        QVERIFY(!session.selector.active_target());
        QVERIFY(session.selector.prepared_realization_snapshot()==startPcm);
        QCOMPARE(session.observed->playCalls,playCalls);
        QVERIFY(!entry->snapshot().value(QStringLiteral("canAudition")).toBool());
    }
    QVERIFY(projectReceipt->current(session.project,session.selector,session.source,fanout));
    Projection projection=std::move(seeded->projection);
    ReviewHistory history(projection,run);
    const auto selection=projection.instance_review_selection(run,seeded->instance);
    QVERIFY(selection);
    const auto plan=history.veto(*selection);
    QVERIFY(plan);
    const auto* applied=repair.current_applied();
    QVERIFY(applied);
    QVERIFY(!RpDcReviewCandidate::capture(*applied,session.selector,session.source,fanout,
        projection,*plan,false));
    const auto candidate=RpDcReviewCandidate::capture(*applied,session.selector,session.source,
        fanout,projection,*plan,true);
    QVERIFY(candidate);
    const auto predecessor=session.selector.prepared_realization_snapshot();
    const auto reviewEpoch=fanout.current_owner_snapshot()->epoch;
    QVERIFY(!candidate->materialize({},*block.value()));
    const auto reviewSample=sample();
    auto lease=resources.acquire_dc_repair(candidate->allocation_request(),false,reviewSample,now);
    QVERIFY(lease);
    auto job=std::async(std::launch::async,[&]{
        return candidate->materialize(lease,*block.value());
    });
    const auto materialized=job.get();
    QVERIFY(materialized);
    lease.reset(); // the candidate carrier retains its actual lease
    QVERIFY(candidate->current(session.selector,session.source,fanout,projection,
        *materialized.value(),true));
    QVERIFY(!candidate->current(session.selector,session.source,fanout,projection,
        *materialized.value(),false));
    QCOMPARE(rp_native_pcm_sha256_v1(materialized.value()->carrier()->view()),applied->raw_digest());
    QVERIFY(materialized.value()->carrier()!=predecessor);
    QVERIFY(session.selector.prepared_realization_snapshot()==predecessor);
    QCOMPARE(fanout.current_owner_snapshot()->epoch,reviewEpoch);
    const auto pair=candidate->audition_pair(session.selector,session.source,fanout,
        projection,history,*materialized.value(),true,true);
    QVERIFY(pair);
    QVERIFY(pair->with_intervention()==predecessor);
    QVERIFY(pair->without_intervention()==materialized.value()->carrier());
    QVERIFY(pair->owner()==run);
    QCOMPARE(pair->instance(),seeded->instance);
    QVERIFY(pair->scope()==*range.value());
    QVERIFY(candidate->audition_pair_current(session.selector,session.source,fanout,
        projection,history,*materialized.value(),*pair,true));
    QVERIFY(!candidate->audition_pair(session.selector,session.source,fanout,
        projection,history,*materialized.value(),false,true));
    const auto otherCandidate=RpDcReviewCandidate::capture(*applied,session.selector,
        session.source,fanout,projection,*plan,true);
    QVERIFY(otherCandidate);
    QVERIFY(!otherCandidate->current(session.selector,session.source,fanout,projection,
        *materialized.value(),true));
    Projection equalCopy=projection;
    QVERIFY(!candidate->current(session.selector,session.source,fanout,equalCopy,
        *materialized.value(),true));
    QCOMPARE(fanout.current_owner_snapshot()->epoch,reviewEpoch);
    auto prepared=history.prepare_acknowledgement(*plan,{Event{run,3,seeded->instance,mapping,
        Stage::review_veto_committed,region}});
    QVERIFY(prepared);
    QVERIFY(projection.review_trash().empty());
    QCOMPARE(history.undo_count(),std::size_t(0));
    QVERIFY(!session.project.private_rp_prepared_replacement_available(predecessor));
    // The ordinary install gate remains closed for runtime restoration.
    // The specialized review path alone may consume this exact offer.
    Projection stale=projection;
    QVERIFY(stale.begin({run.generation,run.run+1U},{mapping}));
    QVERIFY(!candidate->current(session.selector,session.source,fanout,stale,
        *materialized.value(),true));
    QVERIFY(!RpOrdinaryProjectCommit::commit_dc_review(session.project,session.selector,
        session.source,fanout,*candidate,*materialized.value(),projection,history,false));
    ReviewHistory foreign(stale,{run.generation,run.run+1U});
    QVERIFY(!RpOrdinaryProjectCommit::commit_dc_review(session.project,session.selector,
        session.source,fanout,*candidate,*materialized.value(),projection,foreign,true));
    QCOMPARE(fanout.current_owner_snapshot()->epoch,reviewEpoch);
    QVERIFY(session.selector.prepared_realization_snapshot()==predecessor);
    unsigned reviewNotifications=0;
    bool reviewCoherent=true;
    const auto reviewListener=QObject::connect(&session.selector,&Selector::changed,&session.selector,[&]{
        ++reviewNotifications;
        reviewCoherent=reviewCoherent&&
            session.selector.prepared_realization_snapshot()==materialized.value()->carrier()&&
            !session.selector.processed_available()&&
            session.previewController->preview_status()==QStringLiteral("IDLE")&&
            projection.review_trash().size()==1&&history.undo_count()==1&&
            !session.project.can_save_project();
    });
    RpDcReviewCandidate::ContinuationPtr continuation;
    QVERIFY(RpOrdinaryProjectCommit::commit_dc_review(session.project,session.selector,
        session.source,fanout,*candidate,*materialized.value(),projection,history,true,&continuation));
    QVERIFY(continuation);
    QVERIFY(!projectReceipt->current(session.project,session.selector,session.source,fanout));
    QVERIFY(reviewOwner.snapshot().isEmpty());
    QVERIFY(reviewOwner.owner_key().isEmpty());
    QVERIFY(intervention.poll());
    QVERIFY(!reviewOwner.state());
    QVERIFY(!intervention.poll());
    QVERIFY(!intervention.confirm(*offer,true));
    QVERIFY(!RpDcAppliedReviewProjection::capture(*projectReceipt,session.project,
        session.selector,session.source,fanout,mapping));
    QVERIFY(!candidate->audition_pair_current(session.selector,session.source,fanout,
        projection,history,*materialized.value(),*pair,true));
    QObject::disconnect(reviewListener);
    QCOMPARE(reviewNotifications,1U);
    QVERIFY(reviewCoherent&&!session.project.degraded());
    QCOMPARE(fanout.current_owner_snapshot()->epoch,reviewEpoch+1U);
    QCOMPARE(fanout.current_owner_snapshot()->identity.source_generation,epoch->identity.source_generation);
    QCOMPARE(fanout.current_owner_snapshot()->identity.project_generation,epoch->identity.project_generation);
    QVERIFY(session.selector.raw_source_snapshot()->pcm==raw->pcm);
    QCOMPARE(rp_native_pcm_sha256_v1(session.selector.prepared_realization_snapshot()->view()),
        rp_native_pcm_sha256_v1(raw->pcm->view()));
    QVERIFY(!history.publish_acknowledgement(std::move(*prepared)));
    QVERIFY(!RpOrdinaryProjectCommit::commit_dc_review(session.project,session.selector,
        session.source,fanout,*candidate,*materialized.value(),projection,history,true));
    QCOMPARE(fanout.current_owner_snapshot()->epoch,reviewEpoch+1U);
    QVERIFY(!session.project.private_rp_prepared_replacement_available(
        session.selector.prepared_realization_snapshot()));

    const auto correctedDigest=rp_native_pcm_sha256_v1(predecessor->view());
    const auto rawDigest=rp_native_pcm_sha256_v1(raw->pcm->view());
    const auto perform=[&](const ReviewHistory::Plan& action,const QString& expected){
        const auto prior=continuation;
        const auto beforeEpoch=fanout.current_owner_snapshot()->epoch;
        const auto beforePrepared=session.selector.prepared_realization_snapshot();
        const auto next=RpDcReviewCandidate::capture_next(*prior,session.selector,session.source,
            fanout,projection,history,action,true);
        if(!next)return false;
        const auto currentSample=sample();
        auto reserved=resources.acquire_dc_repair(next->allocation_request(),false,currentSample,now);
        if(!reserved)return false;
        auto work=std::async(std::launch::async,[&]{
            return next->materialize(reserved,*block.value());
        });
        auto value=work.get();
        if(!value)return false;
        if(rp_native_pcm_sha256_v1(value.value()->carrier()->view())!=expected||
           session.selector.prepared_realization_snapshot()!=beforePrepared)return false;
        if(RpOrdinaryProjectCommit::commit_dc_review(session.project,session.selector,
            session.source,fanout,*next,*value.value(),projection,history,false,&continuation)||
           continuation!=prior||fanout.current_owner_snapshot()->epoch!=beforeEpoch)return false;
        if(!RpOrdinaryProjectCommit::commit_dc_review(session.project,session.selector,
            session.source,fanout,*next,*value.value(),projection,history,true,&continuation))return false;
        return continuation && continuation!=prior &&
            fanout.current_owner_snapshot()->epoch==beforeEpoch+1 &&
            session.selector.prepared_realization_snapshot()==value.value()->carrier() &&
            rp_native_pcm_sha256_v1(session.selector.prepared_realization_snapshot()->view())==expected &&
            !RpDcReviewCandidate::capture_next(*prior,session.selector,session.source,
                fanout,projection,history,action,true) &&
            session.selector.raw_source_snapshot()->pcm==raw->pcm &&
            !session.project.degraded() && !session.project.can_save_project();
    };
    const auto undo=history.undo();
    QVERIFY(undo);
    // Actual RAW/PREPARED target switches and park on the existing
    // selector. These may advance M18 but must not retire the review recipe.
    const auto beforeAudition=fanout.current_owner_snapshot()->epoch;
    const auto vetoPrepared=session.selector.prepared_realization_snapshot();
    QVERIFY(session.selector.switch_to(app::AuditionTarget::RAW));
    QVERIFY(session.selector.switch_to(app::AuditionTarget::PREPARED));
    QVERIFY(session.selector.park_stopped_restore_audition());
    QVERIFY(fanout.current_owner_snapshot()->epoch>beforeAudition);
    QVERIFY(fanout.only_audition_switches_since(beforeAudition));
    QVERIFY(session.selector.prepared_realization_snapshot()==vetoPrepared);
    QCOMPARE(history.undo_count(),std::size_t(1));

    // A worker candidate is stricter than a continuation: switching
    // after capture invalidates that candidate even when PCM is unchanged.
    const auto capturedBeforeSwitch=RpDcReviewCandidate::capture_next(*continuation,
        session.selector,session.source,fanout,projection,history,*undo,true);
    QVERIFY(capturedBeforeSwitch);
    const auto staleSample=sample();
    auto staleLease=resources.acquire_dc_repair(capturedBeforeSwitch->allocation_request(),
        false,staleSample,now);
    QVERIFY(staleLease);
    auto staleJob=std::async(std::launch::async,[&]{
        return capturedBeforeSwitch->materialize(staleLease,*block.value());
    });
    const auto staleValue=staleJob.get();
    QVERIFY(staleValue);
    QVERIFY(session.selector.switch_to(app::AuditionTarget::RAW));
    QVERIFY(session.selector.park_stopped_restore_audition());
    const auto afterSwitch=fanout.current_owner_snapshot()->epoch;
    QVERIFY(!capturedBeforeSwitch->current(session.selector,session.source,fanout,
        projection,*staleValue.value(),true));
    QVERIFY(!RpOrdinaryProjectCommit::commit_dc_review(session.project,session.selector,
        session.source,fanout,*capturedBeforeSwitch,*staleValue.value(),projection,
        history,true,&continuation));
    QCOMPARE(fanout.current_owner_snapshot()->epoch,afterSwitch);
    QVERIFY(session.selector.prepared_realization_snapshot()==vetoPrepared);
    QVERIFY(perform(*undo,correctedDigest));
    QVERIFY(projection.review_trash().empty());
    QCOMPARE(history.redo_count(),std::size_t(1));
    const auto redo=history.redo();
    QVERIFY(redo);
    QVERIFY(perform(*redo,rawDigest));
    QCOMPARE(projection.review_trash().size(),std::size_t(1));
    const auto restore=history.restore({seeded->instance});
    QVERIFY(restore);
    QVERIFY(perform(*restore,correctedDigest));
    QVERIFY(projection.review_trash().empty());
    QCOMPARE(history.undo_count(),std::size_t(2));
    const auto removeAgain=projection.instance_review_selection(run,seeded->instance);
    QVERIFY(removeAgain);
    const auto again=history.veto(*removeAgain);
    QVERIFY(again);
    QVERIFY(perform(*again,rawDigest));
    QCOMPARE(projection.review_trash().size(),std::size_t(1));
    QCOMPARE(history.undo_count(),std::size_t(3));

    // Exercise the new single native worker coordinator against the
    // actual committed continuation. No speculative UI/history mutation.
    RpDcReviewCoordinator review{session.project,session.selector,session.source,
        fanout,resources,projection,history,continuation};
    using ReviewState=RpDcReviewCoordinator::State;
    // Use the ordinary selector and existing SOURCE region, not a second
    // route/loop model. This fixture has a fake sink, no physical claim.
    session.region.source_committed(raw->pcm->view().frame_count(),
        raw->pcm->view().format().sample_rate());
    session.region.set_waveform_ready(true);
    QVERIFY(session.selector.switch_to(app::AuditionTarget::RAW));
    QVERIFY(session.region.set_region(*range.value()));
    QVERIFY(session.region.set_loop_enabled(true));
    const auto routePcm=session.selector.prepared_realization_snapshot();
    const auto playCalls=session.observed->playCalls;
    for(const auto target:{app::AuditionTarget::RAW,app::AuditionTarget::PREPARED}){
        QVERIFY(session.selector.switch_to(target));
        QVERIFY(session.transport.seek_source_frame(core::FrameIndex{4}));
        const auto routeEpoch=fanout.current_owner_snapshot()->epoch;
        QVERIFY(!review.park_previous_audition(false,true));
        QVERIFY(!review.park_previous_audition(true,false));
        QCOMPARE(fanout.current_owner_snapshot()->epoch,routeEpoch);
        QVERIFY(review.park_previous_audition(true,true));
        QVERIFY(review.has_previous_audition());
        QVERIFY(!session.selector.active_target());
        QVERIFY(session.observed->state==core::PlaybackState::NO_SOURCE);
        QVERIFY(!review.park_previous_audition(true,true));
        QVERIFY(!review.restore_previous_audition(false));
        QVERIFY(review.has_previous_audition());
        QVERIFY(review.restore_previous_audition(true));
        QVERIFY(!review.has_previous_audition());
        QVERIFY(!review.restore_previous_audition(true));
        QVERIFY(session.selector.active_target()==target);
        QVERIFY(session.observed->state==core::PlaybackState::STOPPED);
        QVERIFY(session.observed->position==core::FrameIndex{4});
        QVERIFY(session.observed->loop==*range.value());
        QVERIFY(session.region.loop_enabled()&&session.region.region()==*range.value());
        QCOMPARE(fanout.current_owner_snapshot()->epoch,routeEpoch+2U);
        QVERIFY(session.selector.prepared_realization_snapshot()==routePcm);
        QCOMPARE(history.undo_count(),std::size_t(3));
        QCOMPARE(session.observed->playCalls,playCalls);
    }
    // A real subsequent selection invalidates the receipt. Refusal must
    // leave the successor device, cue and loop untouched.
    QVERIFY(review.park_previous_audition(true,true));
    QVERIFY(session.selector.switch_to(app::AuditionTarget::RAW));
    const auto successor=session.transport.playback_snapshot();
    const auto successorEpoch=fanout.current_owner_snapshot()->epoch;
    QVERIFY(successor);
    QVERIFY(!review.restore_previous_audition(true));
    QVERIFY(!review.has_previous_audition());
    QVERIFY(session.selector.active_target()==app::AuditionTarget::RAW);
    const auto stillSuccessor=session.transport.playback_snapshot();
    QVERIFY(stillSuccessor&&*stillSuccessor.value()==*successor.value());
    QCOMPARE(fanout.current_owner_snapshot()->epoch,successorEpoch);
    QVERIFY(session.region.set_loop_enabled(false));
    const auto restoreAgain=history.undo();
    QVERIFY(restoreAgain);
    const auto startReview=[&](bool consent){
        const auto measured=sample();
        return review.start(*restoreAgain,nullptr,*block.value(),consent,true,true,
            app::offline::ProcessingProfile::balanced,measured,now);
    };
    using ReturnState=RpDcReviewCoordinator::ReturnState;
    // Cancel an admitted asynchronous render before any pair is installed.
    // The disabled loop preference is preserved, not rearmed by the return.
    QVERIFY(session.transport.seek_source_frame(core::FrameIndex{4}));
    QVERIFY(review.park_previous_audition(true,true));
    QVERIFY(startReview(true));
    QVERIFY(review.cancel_and_return(true));
    QVERIFY(review.return_state()==ReturnState::draining);
    QVERIFY(review.busy());
    QVERIFY(!session.selector.active_target());
    QTRY_VERIFY((review.poll(true,true),!review.busy()));
    QVERIFY(review.return_state()==ReturnState::restored);
    const auto restoredEpoch=fanout.current_owner_snapshot()->epoch;
    QVERIFY(review.cancel_and_return(true));
    QVERIFY(review.return_state()==ReturnState::restored);
    QCOMPARE(fanout.current_owner_snapshot()->epoch,restoredEpoch);
    QVERIFY(session.selector.active_target()==app::AuditionTarget::RAW);
    QVERIFY(session.observed->state==core::PlaybackState::STOPPED);
    QVERIFY(session.observed->position==core::FrameIndex{4});
    QVERIFY(!session.observed->loop&&!session.region.loop_enabled());
    QVERIFY(session.region.region()==*range.value());
    // Revoked admission during the drain cannot be resurrected by a
    // later healthy request; the stopped ordinary route stays parked.
    QVERIFY(review.park_previous_audition(true,true));
    QVERIFY(startReview(true));
    QVERIFY(review.cancel_and_return(true));
    QVERIFY(review.cancel_and_return(false));
    QVERIFY(review.cancel_and_return(true));
    QTRY_VERIFY((review.poll(true,true),!review.busy()));
    QVERIFY(review.return_state()==ReturnState::refused);
    const auto refusedEpoch=fanout.current_owner_snapshot()->epoch;
    QVERIFY(!review.cancel_and_return(true));
    QVERIFY(review.return_state()==ReturnState::refused);
    QCOMPARE(fanout.current_owner_snapshot()->epoch,refusedEpoch);
    QVERIFY(!review.has_previous_audition());
    QVERIFY(!session.selector.active_target());
    QVERIFY(session.observed->state==core::PlaybackState::NO_SOURCE);
    review.discard();
    // A real Windows-only admission refusal cannot consume the ready
    // candidate or authorize a commit while an ordinary return is owed.
    QVERIFY(session.selector.switch_to(app::AuditionTarget::PREPARED));
    QVERIFY(review.park_previous_audition(true,true));
    QVERIFY(startReview(true));
    QTRY_VERIFY((review.poll(true,true),!review.busy()));
    QVERIFY(review.state()==ReviewState::ready);
    QVERIFY(!review.begin_audition(*range.value(),core::AlternatingLoopClock::Arm::with_intervention,
        true,true,true));
    QVERIFY(!review.commit(true,true,true));
    QVERIFY(review.state()==ReviewState::ready);
    QVERIFY(review.cancel_and_return(true));
    QVERIFY(review.return_state()==ReturnState::restored);
    QVERIFY(session.selector.active_target()==app::AuditionTarget::PREPARED);
    QVERIFY(session.selector.prepared_realization_snapshot()==routePcm);
    QCOMPARE(history.undo_count(),std::size_t(3));
    QCOMPARE(session.observed->playCalls,playCalls);
    QVERIFY(session.selector.park_stopped_restore_audition());
    const auto beforeCoordinator=fanout.current_owner_snapshot()->epoch;
    const auto beforeCoordinatorPcm=session.selector.prepared_realization_snapshot();
    QVERIFY(!startReview(false));
    QVERIFY(startReview(true));
    QVERIFY(!startReview(true));
    review.discard();
    QTRY_VERIFY((review.poll(true,true),!review.busy()));
    QVERIFY(review.state()==ReviewState::idle);
    QCOMPARE(fanout.current_owner_snapshot()->epoch,beforeCoordinator);
    QVERIFY(session.selector.prepared_realization_snapshot()==beforeCoordinatorPcm);
    QCOMPARE(history.undo_count(),std::size_t(3));
    QVERIFY(startReview(true));
    QTRY_VERIFY((review.poll(true,true),!review.busy()));
    QVERIFY(review.state()==ReviewState::ready);
    QVERIFY(review.current(true,true));
    QVERIFY(!review.audition_pair(false,true,true));
    const auto restorePair=review.audition_pair(true,true,true);
    QVERIFY(restorePair);
    QVERIFY(restorePair->without_intervention()==beforeCoordinatorPcm);
    QCOMPARE(rp_native_pcm_sha256_v1(restorePair->with_intervention()->view()),correctedDigest);
    QVERIFY(review.audition_pair_current(*restorePair,true,true));
    QVERIFY(!review.audition_pair_current(*restorePair,false,true));
    // The real project's fake playback service cannot be mistaken for
    // the Windows worker or acquire an audition token.
    QVERIFY(!review.begin_audition(*range.value(),core::AlternatingLoopClock::Arm::with_intervention,
        true,true,true));
    QVERIFY(!review.audition_active());
    QVERIFY(!review.audition_snapshot());
    QVERIFY(review.audition_selector_snapshot(true).isEmpty());
    RpDcReviewCoordinator::AuditionRequest staleCommand;
    staleCommand.action=RpDcReviewCoordinator::AuditionAction::STOP;
    QVERIFY(!review.control_audition_for_keys(QStringLiteral("old-owner"),QStringLiteral("1"),
        staleCommand,true));
    QVERIFY(!review.request_audition_toggle(QStringLiteral("old-owner"),QStringLiteral("1"),
        QStringLiteral("with"),true));
    QVERIFY(!review.request_audition_automatic(QStringLiteral("old-owner"),QStringLiteral("1"),
        false,true));
    QVERIFY(review.state()==ReviewState::ready);
    QVERIFY(review.audition_pair_current(*restorePair,true,true));
    QVERIFY(review.end_audition());
    const auto exactEpoch=fanout.current_owner_snapshot();
    QVERIFY(exactEpoch);
    {
        auto exclusive=fanout.hold_private_audition(*exactEpoch);
        QVERIFY(exclusive);
        QVERIFY(!fanout.can_install_full_product_guards());
        QVERIFY(!fanout.hold_private_audition(*exactEpoch));
        QVERIFY(!fanout.status_admission()("gain_parameters"));
        QVERIFY(!fanout.status_admission()("switch_target"));
        QVERIFY(!fanout.project_save_batch()());
        QVERIFY(!fanout.project_open_batch()());
        QVERIFY(!review.commit(true,true,true));
        QVERIFY(review.state()==ReviewState::ready);
        QVERIFY(!review.busy());
        QVERIFY(review.audition_pair_current(*restorePair,true,true));
        QVERIFY(session.selector.prepared_realization_snapshot()==beforeCoordinatorPcm);
        QCOMPARE(history.undo_count(),std::size_t(3));
        QCOMPARE(fanout.current_owner_snapshot()->epoch,exactEpoch->epoch);
    }
    QVERIFY(fanout.can_install_full_product_guards());
    QCOMPARE(fanout.current_owner_snapshot()->epoch,exactEpoch->epoch);
    QCOMPARE(history.undo_count(),std::size_t(3));
    QVERIFY(!review.commit(false,true,true));
    QVERIFY(!review.commit(true,false,true));
    QCOMPARE(fanout.current_owner_snapshot()->epoch,beforeCoordinator);
    QVERIFY(review.commit(true,true,true));
    QVERIFY(review.state()==ReviewState::applied);
    QVERIFY(!review.audition_pair_current(*restorePair,true,true));
    QVERIFY(review.has_continuation());
    QCOMPARE(fanout.current_owner_snapshot()->epoch,beforeCoordinator+1U);
    QCOMPARE(rp_native_pcm_sha256_v1(session.selector.prepared_realization_snapshot()->view()),correctedDigest);
    QVERIFY(projection.review_trash().empty());
    QCOMPARE(history.redo_count(),std::size_t(1));

    // A non-audition epoch advance must NOT be treated as evidence
    // preservation, even if the PCM pointers happen to be unchanged.
    const auto finalUndo=history.redo();
    QVERIFY(finalUndo);
    const auto priorEpoch=fanout.current_owner_snapshot()->epoch;
    QVERIFY(fanout.status_admission()("gain_parameters"));
    QVERIFY(!fanout.only_audition_switches_since(priorEpoch));
    QVERIFY(!RpDcReviewCandidate::capture_next(*continuation,session.selector,
        session.source,fanout,projection,history,*finalUndo,true));
    const auto lastSample=sample();
    QVERIFY(!review.start(*finalUndo,nullptr,*block.value(),true,true,true,
        app::offline::ProcessingProfile::balanced,lastSample,now));
    QVERIFY(projection.review_trash().empty());
}

void ProjectSessionTest::rpPairedTransportReusesSourceControlsWithoutCanonicalRegionMutation()
{
    using Port=app::PairedAuditionTransportPort;
    using State=core::PlaybackState;
    struct TestPort final:Port{
        TestPort(FakePlaybackService& sink,app::PlaybackTransportViewModel& view)
            :sink(sink),view(view){}
        FakePlaybackService& sink;
        app::PlaybackTransportViewModel& view;
        std::shared_ptr<const int> lease=std::make_shared<const int>(0);
        bool allows{true},failStop{false};
        unsigned commands{0},seeks{0},loopEdits{0},policyCommands{0};
        bool automatic{true};
        QString arm{QStringLiteral("with")};
        [[nodiscard]] bool owns_playback(const core::IAudioPlaybackService& service)const noexcept override
            {return &service==&sink;}
        [[nodiscard]] std::weak_ptr<const void> session_liveness()const noexcept override{return lease;}
        [[nodiscard]] core::Result<core::SampleRate> source_rate()const override
            {return core::SampleRate::create(48000);}
        [[nodiscard]] core::Result<core::PlaybackSnapshot> snapshot()const override{return sink.snapshot();}
        [[nodiscard]] bool navigation_allowed()const override{return allows;}
        [[nodiscard]] QVariantMap selector_snapshot()const{
            return {{QStringLiteral("ownerKey"),QStringLiteral("owner")},
                {QStringLiteral("sessionKey"),QStringLiteral("9007199254740993")},
                {QStringLiteral("arm"),arm},{QStringLiteral("automatic"),automatic},
                {QStringLiteral("pending"),false}};
        }
        [[nodiscard]] core::Result<Presentation> presentation_snapshot()const override{
            const auto snap=sink.snapshot();
            if(!snap)return core::Result<Presentation>::failure(*snap.error());
            return core::Result<Presentation>::success(Presentation{*snap.value(),selector_snapshot(),allows});
        }
        [[nodiscard]] core::Status request_toggle(const QString& owner,const QString& session,const QString& next)override{
            if(owner!=QStringLiteral("owner")||session!=QStringLiteral("9007199254740993")||automatic)
                return core::Status::failure(core::Error{core::ErrorCode::InvalidState,"TEST_STALE_KEY"});
            ++policyCommands;arm=next;return core::Status::success();
        }
        [[nodiscard]] core::Status request_automatic(const QString& owner,const QString& session,bool next)override{
            if(owner!=QStringLiteral("owner")||session!=QStringLiteral("9007199254740993"))
                return core::Status::failure(core::Error{core::ErrorCode::InvalidState,"TEST_STALE_KEY"});
            ++policyCommands;automatic=next;return core::Status::success();
        }
        [[nodiscard]] core::Status command(Request request)override{
            ++commands;
            switch(request.action){
            case Action::play:return sink.play();
            case Action::pause:return sink.pause();
            case Action::seek:++seeks;return sink.seek(request.frame);
            case Action::set_loop:++loopEdits;return sink.set_loop(request.loop);
            case Action::stop:{
                if(failStop)return core::Status::failure(core::Error{
                    core::ErrorCode::IoFailure,"TEST_PAIRED_STOP_REFUSED"});
                const auto cleared=sink.clear();
                if(!cleared)return cleared;
                const auto detached=view.detach_private_paired_controls(*this);
                if(detached)lease.reset();
                return detached;
            }}
            return core::Status::failure(core::Error{core::ErrorCode::InvalidState,"TEST_UNKNOWN_COMMAND"});
        }
    };
    Session session;
    const auto frames=*core::FrameCount::create(256).value();
    const auto rate=*core::SampleRate::create(48000).value();
    const auto range=[](std::int64_t a,std::int64_t b){
        return *core::FrameRange::create(core::FrameIndex{a},core::FrameIndex{b}).value();
    };
    const auto saved=range(3,10),initial=range(20,40),edited=range(30,60);
    session.region.source_committed(frames,rate);
    session.region.set_waveform_ready(true);
    QVERIFY(session.region.set_region(saved));
    QVERIFY(!session.region.loop_enabled());
    unsigned canonicalAdmissions=0;
    session.region.set_private_m18_region_mutation_admission([&](const char*){
        ++canonicalAdmissions;
        return core::Status::failure(core::Error{core::ErrorCode::InvalidState,"TEST_CANONICAL_REGION_LOCK"});
    });
    session.referenceRegion.source_committed(frames,rate);
    session.referenceRegion.set_waveform_ready(true);
    const auto reference=range(6,14);
    QVERIFY(session.referenceRegion.set_region(reference));
    QSignalSpy referenceCanonical(&session.referenceRegion,&app::AuditionRegionViewModel::changed);
    QSignalSpy canonical(&session.region,&app::AuditionRegionViewModel::changed);
    QSignalSpy presentation(&session.region,&app::AuditionRegionViewModel::presentationChanged);
    auto& sink=*session.observed;
    sink.state=State::STOPPED;sink.duration=frames;sink.loop=initial;sink.position=initial.begin();
    TestPort pair{sink,session.transport},alien{sink,session.transport};
    QVERIFY(session.transport.bind_private_paired_controls(pair));
    QVERIFY(session.transport.paired_audition_active());
    QVERIFY(!session.transport.bind_private_paired_controls(alien));
    QVERIFY(!session.transport.detach_private_paired_controls(alien));
    QVERIFY(!session.transport.detach_private_paired_controls(pair));
    QVERIFY(session.transport.can_play()&&session.transport.can_stop());
    QVERIFY(!session.transport.linked_activity_source_rate());
    QVERIFY(session.region.region()==saved&&!session.region.loop_enabled());
    QVERIFY(session.region.display_region()==initial&&session.region.display_loop_enabled());
    QCOMPARE(session.region.start_frame_text(),QStringLiteral("20"));
    QCOMPARE(session.region.end_frame_text(),QStringLiteral("40"));
    QVERIFY(!session.region.can_loop());
    QVERIFY(!session.referenceRegion.can_loop());
    QVERIFY(!session.referenceRegion.set_region(edited));
    QVERIFY(!session.referenceRegion.clear_region());
    QVERIFY(!session.referenceRegion.set_loop_enabled(true));
    QVERIFY(!session.referenceRegion.seek(core::FrameIndex{7}));
    QVERIFY(session.referenceRegion.region()==reference);
    QVERIFY(!session.region.clear_region());
    QVERIFY(!session.region.set_loop_enabled(false));
    QVERIFY(session.region.set_loop_enabled(true));
    QVERIFY(!session.transport.stop_and_clear());
    QVERIFY(!session.transport.seek_target_frame(core::FrameIndex{5}));
    QVERIFY(!session.transport.set_loop_source_range(saved));
    QVERIFY(!session.transport.set_loop_reference_range(saved));
    QCOMPARE(pair.commands,0U);
    session.transport.playOrResume();
    QVERIFY(sink.state==State::PLAYING&&session.transport.is_playing());
    const auto ownerKey=QStringLiteral("owner"),sessionKey=QStringLiteral("9007199254740993");
    QVERIFY(!session.transport.requestPairedAuditionAutomatic(ownerKey,QStringLiteral("9007199254740994"),false));
    QCOMPARE(pair.policyCommands,0U);
    QVERIFY(session.transport.requestPairedAuditionAutomatic(ownerKey,sessionKey,false));
    QVERIFY(!session.transport.paired_audition_selector().value(QStringLiteral("automatic")).toBool());
    QVERIFY(session.transport.requestPairedAuditionToggle(ownerKey,sessionKey,QStringLiteral("without")));
    QCOMPARE(session.transport.paired_audition_selector().value(QStringLiteral("arm")).toString(),QStringLiteral("without"));
    QCOMPARE(pair.policyCommands,2U);
    QVERIFY(session.region.set_region(edited));
    QVERIFY(session.region.display_region()==edited);
    QCOMPARE(pair.loopEdits,1U);
    QCOMPARE(pair.seeks,0U); // hot loop edits must never cause a second seek
    QVERIFY(session.region.seek(core::FrameIndex{35}));
    QCOMPARE(pair.seeks,1U);
    QCOMPARE(session.transport.position_frames(),qint64(35));
    session.transport.pause();
    QVERIFY(session.transport.is_paused());
    pair.allows=false;
    const auto commands=pair.commands;
    session.transport.playOrResume();
    QVERIFY(!session.region.set_region(initial));
    QCOMPARE(pair.commands,commands);
    QVERIFY(session.transport.can_stop());
    pair.failStop=true;
    session.transport.stop();
    QVERIFY(session.transport.paired_audition_active());
    QVERIFY(sink.state==State::PAUSED);
    pair.failStop=false;
    session.transport.stop();
    QVERIFY(!session.transport.paired_audition_active());
    QVERIFY(session.transport.paired_audition_selector().isEmpty());
    QVERIFY(sink.state==State::NO_SOURCE);
    QVERIFY(session.region.region()==saved&&session.region.display_region()==saved);
    QVERIFY(!session.region.loop_enabled()&&!session.region.display_loop_enabled());
    QCOMPARE(canonicalAdmissions,0U);
    QCOMPARE(canonical.count(),0);
    QCOMPARE(referenceCanonical.count(),0);
    QVERIFY(session.referenceRegion.region()==reference&&!session.referenceRegion.loop_enabled());
    QVERIFY(presentation.count()>0);
    // Expired liveness blocks even Stop rather than falling through to
    // an ordinary service command or dereferencing a dead controller.
    sink.state=State::STOPPED;sink.duration=frames;sink.loop=initial;sink.position=initial.begin();
    TestPort expired{sink,session.transport};
    QVERIFY(session.transport.bind_private_paired_controls(expired));
    expired.lease.reset();
    const auto genericStops=sink.stopCalls;
    session.transport.stop();
    QCOMPARE(expired.commands,0U);
    QCOMPARE(sink.stopCalls,genericStops);
    QVERIFY(session.transport.paired_audition_active());
    QVERIFY(!session.transport.stop_and_clear());
    QVERIFY(sink.clear()); // fixture's exact external owner retires
    QVERIFY(session.transport.detach_private_paired_controls(expired));
}

void ProjectSessionTest::rpRestorePhysicalEpochAdmitsOnePreparedChild()
{
    using namespace platform::windows::internal;
    const M18ProductExportIdentity identity{11U,12U,13U,0U,48000U,2U};
    auto authority=std::make_shared<M18ProductEpochTicketAuthority>(150U,identity);
    M18OwnerMutationFanout fanout{authority,150U,identity};
    const auto prior=fanout.current_owner_snapshot();
    QVERIFY(prior);
    bool called=false,child=false,nestedRefused=false,otherRefused=false,
        duplicateRefused=false,exportUnavailable=false;
    const auto admit=fanout.status_admission();
    const auto apply=[&]{
        called=true;
        child=static_cast<bool>(admit("set_prepared"));
        duplicateRefused=!admit("set_prepared");
        otherRefused=!admit("gain_parameters");
        const auto now=fanout.current_owner_snapshot();
        nestedRefused=now&&!fanout.with_exclusive_restore_commit(*now,[]{
            return core::Status::success();
        });
        exportUnavailable=!fanout.can_install_full_product_guards();
        return core::Status::success();
    };
    QVERIFY(fanout.with_exclusive_restore_commit(*prior,apply));
    QVERIFY(called&&child&&nestedRefused&&otherRefused&&duplicateRefused&&exportUnavailable);
    const auto after=fanout.current_owner_snapshot();
    QVERIFY(after);
    QCOMPARE(after->epoch,prior->epoch+1U);
    QCOMPARE(after->identity.source_generation,prior->identity.source_generation);
    QCOMPARE(after->identity.project_generation,prior->identity.project_generation);
    QCOMPARE(after->identity.master_generation,prior->identity.master_generation+1U);
    QVERIFY(!fanout.m17_verified_epoch_current());
    called=false;
    QVERIFY(!fanout.with_exclusive_restore_commit(*prior,apply));
    QVERIFY(!called);
    QVERIFY(!fanout.with_exclusive_restore_commit(*after,[]{return core::Status::success();}));
    QVERIFY(fanout.can_install_full_product_guards());
    QVERIFY(admit("gain_parameters"));
}

void ProjectSessionTest::rpProjectReplacementRequiresOrdinaryParkedOwner()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path=wav(directory,QStringLiteral("rp-project-preflight.wav"),1);
    QVERIFY(!path.isEmpty());
    Session session;
    session.source.selectSource(QUrl::fromLocalFile(path));
    const auto prepared=session.selector.prepared_realization_snapshot();
    QVERIFY(prepared);
    session.previewController->set_snapshot_provider([&session]{
        return session.selector.prepared_realization_snapshot();
    });
    QVERIFY(!session.project.private_rp_prepared_replacement_available(prepared));
    using Token=core::Result<std::shared_ptr<const void>>;
    const auto unused=[]()->Token{
        return Token::failure(core::Error{core::ErrorCode::InvalidState,"test lease not acquired"});
    };
    session.project.set_private_m18_project_open_batch_begin(unused);
    session.project.set_private_m18_project_save_batch_begin(unused);
    session.project.set_private_canonical_epoch_probe([](std::uint64_t){return false;});
    QVERIFY(!session.project.private_rp_prepared_replacement_available(prepared));
    // The local read-only preflight requires an empty sink; this does not
    // grant a physical batch or consent, which the eventual action needs.
    QVERIFY(session.transport.stop_and_clear());
    QVERIFY(session.project.private_rp_prepared_replacement_available(prepared));
    QVERIFY(!session.project.private_rp_prepared_replacement_available({}));
    QVERIFY(session.selector.prepared_realization_snapshot()==prepared);
}

void ProjectSessionTest::rpDcPrototypeArchiveRoundtrip()
{
    using namespace app::internal;
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path=wav(directory,QStringLiteral("rp-recipe.wav"),1);
    QVERIFY(!path.isEmpty());
    Session session;
    session.source.selectSource(QUrl::fromLocalFile(path));
    QVERIFY(session.source.has_source());
    const auto ordinary=session.selector.prepared_realization_snapshot();
    QVERIFY(ordinary);
    const auto raw=ordinary->view(); // empty ordinary repair chain
    const auto full=raw.absolute_range();
    const auto block=core::FrameCount::create(7);
    std::array<double,2> offsets{1.0/32768.0,1.0/65536.0};
    const auto params=dsp::DcCorrectionParameters::create(raw.format().channel_layout(),
        std::span<const double>(offsets.data(),raw.format().channel_count()));
    QVERIFY(block&&params);
    const auto corrected=dsp::materialize_stored_dc_window(*params.value(),full,raw,full,full,*block.value());
    QVERIFY(corrected);
    const auto recipe=RpDcPersistenceRecipe::create(raw.format(),full,full,*params.value(),
        rp_native_pcm_sha256_v1(raw),rp_native_pcm_sha256_v1(corrected.value()->view()));
    QVERIFY(recipe);
    const auto originalPath=directory.filePath(QStringLiteral("ordinary.rgsml"));
    session.project.saveProjectAs(QUrl::fromLocalFile(originalPath));
    const auto original=load_project(originalPath);
    QVERIFY(original);
    QVERIFY(!RpDcProjectCarrier::has_prototype(original.value()->document()));
    const auto chain=core::Uuid::parse("ae390000-0000-4000-8000-000000000001");
    const auto instance=core::Uuid::parse("ae390000-0000-4000-8000-000000000002");
    QVERIFY(chain&&instance);
    const auto carrier=RpDcProjectCarrier::encode_prototype(*original.value(),*chain.value(),*instance.value(),*recipe.value());
    QVERIFY(carrier);
    QVERIFY(RpDcProjectCarrier::has_prototype(carrier.value()->document()));
    QVERIFY(!RpDcProjectCarrier::encode_prototype(*carrier.value(),*chain.value(),*instance.value(),*recipe.value()));
    QCOMPARE(carrier.value()->document().chains.size(),original.value()->document().chains.size()+1U);
    QVERIFY(carrier.value()->document().pipeline.masteringChainId==original.value()->document().pipeline.masteringChainId);
    const auto archive=directory.filePath(QStringLiteral("restore-prototype.rgsml"));
    QVERIFY(write_project(archive,*carrier.value()));
    const auto reopened=load_project(archive);
    QVERIFY(reopened);
    const auto decoded=RpDcProjectCarrier::decode_prototype(reopened.value()->document());
    QVERIFY(decoded);
    const auto ordinaryProjection=RpDcProjectCarrier::ordinary_preflight_document(reopened.value()->document());
    QVERIFY(ordinaryProjection);
    QVERIFY(!ordinaryProjection.value()->pipeline.repairChainId);
    QVERIFY(!RpDcProjectCarrier::has_prototype(*ordinaryProjection.value()));
    QCOMPARE(ordinaryProjection.value()->chains.size(),original.value()->document().chains.size());
    QVERIFY(ordinaryProjection.value()->pipeline.masteringChainId==original.value()->document().pipeline.masteringChainId);
    QVERIFY(RpDcProjectCarrier::has_prototype(reopened.value()->document()));
    // Exercise the Project owner's read-only archive capture, not a
    // second open that could substitute an identically shaped archive.
    RpProductRawSession resources;
    int openAdmissions=0,saveAdmissions=0;
    std::uint64_t epoch=91U;
    auto archiveOwnerStorage=std::make_unique<Session>();
    auto& archiveOwner=*archiveOwnerStorage;
    const auto url=QUrl::fromLocalFile(archive);
    QVERIFY(!archiveOwner.project.capture_private_rp_reopen_archive(url));
    archiveOwner.project.set_private_m18_project_open_batch_begin([&]{
        ++openAdmissions;
        return core::Result<std::shared_ptr<const void>>::success(std::make_shared<const int>(1));
    });
    archiveOwner.project.set_private_m18_project_save_batch_begin([&]{
        ++saveAdmissions;
        return core::Result<std::shared_ptr<const void>>::success(std::make_shared<const int>(1));
    });
    QVERIFY(!archiveOwner.project.capture_private_rp_reopen_archive(QUrl::fromLocalFile(originalPath)));
    auto unknownDoc=reopened.value()->document();
    const auto unknownPlans=project::OpaqueJsonValue::parse("[{}]");
    QVERIFY(unknownPlans);
    unknownDoc.plans=*unknownPlans.value();
    const auto unknownArchive=project::ProjectSnapshot::create(std::move(unknownDoc),
        reopened.value()->optional_entries());
    QVERIFY(unknownArchive);
    const auto unknownPath=directory.filePath(QStringLiteral("restore-unknown-plans.rgsml"));
    QVERIFY(write_project(unknownPath,*unknownArchive.value()));
    const auto refused=archiveOwner.project.capture_private_rp_reopen_archive(QUrl::fromLocalFile(unknownPath));
    QVERIFY(!refused);
    QCOMPARE(QString::fromStdString(refused.error()->message()),
        QStringLiteral("RP_REOPEN_PROJECT_CAPTURE_UNSUPPORTED_SEMANTICS"));
    const auto captured=archiveOwner.project.capture_private_rp_reopen_archive(url);
    const auto capturedAgain=archiveOwner.project.capture_private_rp_reopen_archive(url);
    QVERIFY(captured&&capturedAgain);
    const auto exactArchive=*captured.value();
    QVERIFY(exactArchive!=*capturedAgain.value());
    QVERIFY(RpDcProjectCarrier::has_prototype(exactArchive->document()));
    QVERIFY(!archiveOwner.source.has_source()&&!archiveOwner.selector.prepared_available());
    QVERIFY(!archiveOwner.project.private_rp_reopen_source_dispatch());
    QCOMPARE(openAdmissions,0);
    QCOMPARE(saveAdmissions,0);
    const auto request=RpDcReopenArchiveRequest::capture(exactArchive,1U,*block.value());
    QVERIFY(request);
    QVERIFY(!RpDcReopenArchiveRequest::capture({},2U,*block.value()));
    using L=app::offline::ResourceLedger;
    constexpr std::uint64_t mib=1024ULL*1024;
    auto now=L::Clock::now();
    const auto sample=[&]{
        now+=std::chrono::milliseconds{1};
        return L::Sample{now,{8*1024*mib,6*1024*mib},{1024*mib,1024*mib},true};
    };
    const auto first=sample(),second=sample();
    auto pair=resources.acquire_reopen_pair(request.value()->job().raw_allocation_request(),
        request.value()->job().prepared_allocation_request(),first,first.at,second,second.at);
    QVERIFY(pair);
    {
        const auto staged=request.value()->job().materialize(pair->raw,pair->prepared,ordinary->chain_revision());
        QVERIFY(staged);
        QVERIFY(request.value()->matches(exactArchive,*staged.value()));
        const auto differentArchiveOwner=std::make_shared<const project::ProjectSnapshot>(*reopened.value());
        QVERIFY(!request.value()->matches(differentArchiveOwner,*staged.value()));
        // Exercise the real selector with a separate empty owner. This
        // is not a Project Open or a physical M18 integration witness.
        Session fresh;
        QVERIFY(fresh.transport.stop_and_clear());
        const auto& probed=*session.source.source_resource();
        const auto adopt=[&](const auto& owner){
            return request.value()->adopt_inactive_for_owner(fresh.selector,owner,probed,*staged.value());
        };
        QVERIFY(!adopt(exactArchive)); // no M18 guard
        bool allow=false;
        int admissions=0;
        fresh.selector.set_private_m18_mutation_admission([&](const char* operation){
            ++admissions;
            return allow&&std::string_view{operation}=="source_committed"?
                core::Status::success():core::Status::failure(core::Error{
                    core::ErrorCode::InvalidState,"TEST_RP_REOPEN_ADMISSION_DENIED"});
        });
        QVERIFY(!adopt(differentArchiveOwner));
        QCOMPARE(admissions,0);
        QVERIFY(!adopt(exactArchive));
        QCOMPARE(admissions,1);
        QVERIFY(!fresh.selector.raw_available()&&!fresh.selector.prepared_available());
        allow=true;
        QVERIFY(adopt(exactArchive));
        QCOMPARE(admissions,2);
        const auto installedRaw=fresh.selector.raw_source_snapshot();
        QVERIFY(installedRaw&&installedRaw->pcm==staged.value()->raw());
        QCOMPARE(installedRaw->selector_source_epoch,std::uint64_t{1});
        QVERIFY(fresh.selector.prepared_realization_snapshot()==staged.value()->prepared());
        QVERIFY(!fresh.selector.active_target()&&!fresh.selector.processed_available());
        QVERIFY(!adopt(exactArchive)); // prospective epoch consumed
        QCOMPARE(admissions,2);
        pair.reset();
        QCOMPARE(resources.collect(),std::size_t{0});
    }
    QCOMPARE(resources.collect(),std::size_t{2});
    {
        Session fresh;
        QVERIFY(!RpDcReopenArchiveRequest::capture_for_selector(fresh.selector,exactArchive,*block.value()));
        fresh.selector.set_private_m18_mutation_admission([](const char*){
            return core::Status::success();});
        const auto bound=RpDcReopenArchiveRequest::capture_for_selector(fresh.selector,exactArchive,*block.value());
        const auto equalButDifferent=RpDcReopenArchiveRequest::capture_for_selector(fresh.selector,
            std::make_shared<const project::ProjectSnapshot>(*reopened.value()),*block.value());
        QVERIFY(bound&&equalButDifferent);
        RpDcReopenCoordinator coordinator{resources};
        const auto a=sample(),b=sample();
        QVERIFY(bound.value()->start_for_owner(coordinator,71U,ordinary->chain_revision(),true,true,
            RpDcReopenCoordinator::Profile::balanced,a,a.at,b,b.at));
        QTRY_VERIFY((coordinator.poll(71U,true),!coordinator.busy()));
        QVERIFY(bound.value()->current_for_owner(coordinator,71U,coordinator.revision()));
        QVERIFY(!equalButDifferent.value()->current_for_owner(coordinator,71U,coordinator.revision()));
        QVERIFY(!bound.value()->current_for_owner(coordinator,72U,coordinator.revision()));
        QVERIFY(!bound.value()->current_for_owner(coordinator,71U,coordinator.revision()+1U));
        const auto revision=coordinator.revision();
        QVERIFY(!RpDcReopenSourceDispatch::capture(fresh.selector,fresh.source,*bound.value(),exactArchive,coordinator,72U,revision));
        auto dispatch=RpDcReopenSourceDispatch::capture(fresh.selector,fresh.source,*bound.value(),exactArchive,
            coordinator,71U,revision);
        QVERIFY(dispatch);
        const auto* ready=bound.value()->current_for_owner(coordinator,71U,revision);
        const auto expectedRaw=ready->raw();
        const auto expectedPrepared=ready->prepared();
        coordinator.discard();
        // Exercise the real SOURCE selection/checked callback, not a second
        // decode in its selector. The fixture batch token is not physical M18.
        int batches=0;
        fresh.source.set_private_m18_source_batch_begin([&]{
            ++batches;
            return core::Result<std::shared_ptr<const void>>::success(std::make_shared<const int>(1));
        });
        fresh.source.set_private_m18_source_candidate_preflight([&](const audio::SourceResource& candidate){
            return dispatch.value()->preflight(fresh.selector,fresh.source,candidate);
        });
        fresh.source.set_private_m18_checked_source_committed_handler([&](const core::ResourceReference& resource){
            return dispatch.value()->consume(fresh.selector,fresh.source,resource);
        });
        const auto& originalSource=*session.source.source_resource();
        QVERIFY(dispatch.value()->ready_for_project(fresh.selector,fresh.source,exactArchive,originalSource));
        QVERIFY(!dispatch.value()->ready_for_project(fresh.selector,fresh.source,
            std::make_shared<const project::ProjectSnapshot>(*reopened.value()),originalSource));
        QVERIFY(!dispatch.value()->ready_for_project(session.selector,fresh.source,exactArchive,originalSource));
        QVERIFY(!dispatch.value()->installed());
        QVERIFY(!dispatch.value()->preflight(fresh.selector,fresh.source,originalSource));
        QVERIFY(!dispatch.value()->consume(fresh.selector,fresh.source,originalSource.reference()));
        QVERIFY(fresh.transport.stop_and_clear());
        fresh.source.selectSource(QUrl::fromLocalFile(path));
        QVERIFY(fresh.source.has_source());
        QCOMPARE(batches,1);
        QVERIFY(dispatch.value()->installed());
        QVERIFY(!dispatch.value()->ready_for_project(fresh.selector,fresh.source,exactArchive,originalSource));
        const auto currentRaw=fresh.selector.raw_source_snapshot();
        QVERIFY(currentRaw&&currentRaw->pcm==expectedRaw);
        QVERIFY(fresh.selector.prepared_realization_snapshot()==expectedPrepared);
        // A second picker cannot reuse the offered pair or start a new batch.
        fresh.source.selectSource(QUrl::fromLocalFile(path));
        QCOMPARE(batches,1);
        QVERIFY(fresh.source.has_source());
        QVERIFY(fresh.selector.prepared_realization_snapshot()==expectedPrepared);
        QCOMPARE(resources.outstanding(),std::size_t{2});
    }
    QCOMPARE(resources.collect(),std::size_t{2});
    {
        archiveOwner.project.set_private_canonical_epoch_probe([&](std::uint64_t expected){
            return expected==epoch;
        });
        archiveOwner.selector.set_private_m18_mutation_admission([](const char*){
            return core::Status::success();});
        RpDcProjectReopenSession reopenSession{archiveOwner.project,archiveOwner.selector,
            archiveOwner.source,resources};
        const auto a=sample(),b=sample();
        const auto start=[&](std::uint64_t ownerEpoch,bool admit){
            return reopenSession.start(url,*block.value(),ownerEpoch,ordinary->chain_revision(),admit,true,
                RpDcProjectReopenSession::Profile::balanced,a,a.at,b,b.at);
        };
        QVERIFY(!start(epoch,false));
        QVERIFY(!start(epoch+1U,true));
        QVERIFY(start(epoch,true));
        QFile competingArchive(archive),competingSource(path);
        QVERIFY(!competingArchive.open(QIODevice::ReadWrite));
        QVERIFY(!competingSource.open(QIODevice::ReadWrite));
        QTRY_VERIFY((reopenSession.poll(epoch,true),!reopenSession.busy()));
        QVERIFY(reopenSession.state()==RpDcReopenCoordinator::State::ready);
        QVERIFY(!reopenSession.take_offer(epoch,false,true));
        QVERIFY(!reopenSession.take_offer(epoch+1U,true,true));
        QVERIFY(!archiveOwner.source.has_source()&&!archiveOwner.selector.prepared_available());
        auto offer=reopenSession.take_offer(epoch,true,true);
        QVERIFY(offer);
        QVERIFY(!reopenSession.take_offer(epoch,true,true));
        QVERIFY(!offer.value()->installed());
        QVERIFY(offer.value()->belongs_to_project(archiveOwner.project,epoch));
        QVERIFY(!offer.value()->belongs_to_project(session.project,epoch));
        QVERIFY(!offer.value()->belongs_to_project(archiveOwner.project,epoch+1U));
        QVERIFY(!archiveOwner.project.preflight_private_rp_reopen(*offer.value(),epoch+1U));
        QVERIFY(!session.project.preflight_private_rp_reopen(*offer.value(),epoch));
        QVERIFY(archiveOwner.project.preflight_private_rp_reopen(*offer.value(),epoch));
        QVERIFY(archiveOwner.project.preflight_private_rp_reopen(*offer.value(),epoch));
        QVERIFY(!offer.value()->installed());
        QVERIFY(!archiveOwner.source.has_source()&&!archiveOwner.selector.prepared_available());
        QVERIFY(!competingArchive.open(QIODevice::ReadWrite));
        QVERIFY(!competingSource.open(QIODevice::ReadWrite));
        QCOMPARE(openAdmissions,0);
        QCOMPARE(saveAdmissions,0);
        // Native empty-owner Project transaction, not a physical M18 witness.
        archiveOwner.previewController->set_snapshot_provider([&]{
            return archiveOwner.selector.prepared_realization_snapshot();});
        archiveOwner.source.set_private_m18_source_batch_begin([]{
            return core::Result<std::shared_ptr<const void>>::success(std::make_shared<const int>(1));});
        archiveOwner.source.set_private_m18_source_candidate_preflight([&](const audio::SourceResource& candidate){
            auto* active=archiveOwner.project.private_rp_reopen_source_dispatch();
            return active?active->preflight(archiveOwner.selector,archiveOwner.source,candidate):
                core::Status::failure(core::Error{core::ErrorCode::InvalidState,"TEST_NO_OFFER"});});
        archiveOwner.source.set_private_m18_checked_source_committed_handler([&](const core::ResourceReference& resource){
            auto* active=archiveOwner.project.private_rp_reopen_source_dispatch();
            if(!active)return core::Status::failure(core::Error{core::ErrorCode::InvalidState,"TEST_NO_OFFER"});
            const auto* probed=archiveOwner.source.source_resource();
            archiveOwner.region.source_committed(probed->wav_info().frame_count(),probed->wav_info().audio_format().sample_rate());
            return active->consume(archiveOwner.selector,archiveOwner.source,resource);
        });
        QVERIFY(!archiveOwner.project.commit_private_rp_reopen(*offer.value(),epoch,false));
        QVERIFY(!archiveOwner.project.commit_private_rp_reopen(*offer.value(),epoch+1U,true));
        QCOMPARE(openAdmissions,0);
        QVERIFY(archiveOwner.project.commit_private_rp_reopen(*offer.value(),epoch,true));
        QCOMPARE(openAdmissions,1);
        QVERIFY(offer.value()->installed_pair_current());
        QVERIFY(archiveOwner.source.has_source()&&archiveOwner.selector.raw_available());
        QCOMPARE(rp_native_pcm_sha256_v1(archiveOwner.selector.prepared_realization_snapshot()->view()),
            recipe.value()->prepared_digest());
        QVERIFY(!archiveOwner.project.can_save_project());
        const auto prohibited=directory.filePath(QStringLiteral("prototype-must-not-issue.rgsml"));
        archiveOwner.project.saveProjectAs(QUrl::fromLocalFile(prohibited));
        QVERIFY(!QFileInfo::exists(prohibited));
        QCOMPARE(archiveOwner.project.error_message(),QStringLiteral("RP_PROTOTYPE_ARCHIVE_NOT_ISSUING"));
        QVERIFY(!archiveOwner.project.commit_private_rp_reopen(*offer.value(),epoch,true));
        QCOMPARE(openAdmissions,1);
        QCOMPARE(saveAdmissions,0);
    }
    QCOMPARE(resources.outstanding(),std::size_t{2});
    archiveOwnerStorage.reset();
    QCOMPARE(resources.collect(),std::size_t{2});
    // Do not open the non-issuing test archive as if the repair had
    // already been reconstructed, or mutate the current live source.
    const auto sourceOwner=session.source.source_resource()->reference();
    const auto preparedOwner=session.selector.prepared_realization_snapshot();
    session.project.openProject(QUrl::fromLocalFile(archive));
    QCOMPARE(session.project.error_message(),QStringLiteral("RP_PROTOTYPE_ARCHIVE_NOT_ADMITTED"));
    QVERIFY(session.source.source_resource()->reference().same_resource_identity(sourceOwner));
    QVERIFY(session.selector.prepared_realization_snapshot()==preparedOwner);
    QVERIFY(session.project.can_save_project());
    const auto restored=decoded.value()->reconstruct(raw,*block.value());
    QVERIFY(restored);
    QCOMPARE(rp_native_pcm_sha256_v1(restored.value()->view()),recipe.value()->prepared_digest());
    auto wrong=reopened.value()->document();
    wrong.sourceResourceId=*chain.value();
    QVERIFY(!RpDcProjectCarrier::decode_prototype(wrong));
    wrong=reopened.value()->document();
    wrong.chains.back().modules.front().userBypass=true;
    QVERIFY(!RpDcProjectCarrier::decode_prototype(wrong));
}

void ProjectSessionTest::rpRuntimePreparedCannotSaveAsUnrepairedSource()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path=wav(directory,QStringLiteral("rp-save-guard.wav"),1);
    QVERIFY(!path.isEmpty());
    Session session;
    session.source.selectSource(QUrl::fromLocalFile(path));
    QVERIFY(session.source.has_source());
    const auto ordinary=session.selector.prepared_realization_snapshot();
    QVERIFY(ordinary&&!ordinary->runtime_restore_candidate());
    session.previewController->set_snapshot_provider([&session]{
        return session.selector.prepared_realization_snapshot();
    });
    QVERIFY(session.project.can_save_project());
    const auto view=ordinary->view();
    auto pcm=audio::AudioBuffer::create(view.format(),audio::FrameDomainId::SOURCE_PROCESSING_RATE,
        view.absolute_start_frame(),view.frame_count());
    QVERIFY(pcm);
    auto candidate=render::RenderResult::wrap_native_prepared_candidate(std::move(*pcm.value()),
        view.format(),view.absolute_range(),ordinary->chain_revision());
    QVERIFY(candidate&&candidate.value()->runtime_restore_candidate());
    QVERIFY(session.selector.set_prepared_realization(std::move(*candidate.value())));
    QVERIFY(!session.project.can_save_project());
    const auto blocked=directory.filePath(QStringLiteral("blocked.rgsml"));
    session.project.saveProjectAs(QUrl::fromLocalFile(blocked));
    QVERIFY(!QFileInfo::exists(blocked));
    QCOMPARE(session.project.error_message(),QStringLiteral("RP_RUNTIME_RESTORE_REQUIRES_PROJECT_PERSISTENCE"));
    session.source.selectSource(QUrl::fromLocalFile(path));
    QVERIFY(session.selector.prepared_realization_snapshot());
    QVERIFY(!session.selector.prepared_realization_snapshot()->runtime_restore_candidate());
    QVERIFY(session.project.can_save_project());
}

void ProjectSessionTest::source_save_open_existing_fail()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const auto source = wav(dir, QStringLiteral("source.wav"), 0);
    QVERIFY(!source.isEmpty());
    Session session;
    QVERIFY(!session.project.can_save_project());
    session.source.selectSource(QUrl::fromLocalFile(source));
    QVERIFY(session.project.can_save_project());
    const auto path = dir.filePath(QStringLiteral("fresh.rgsml"));
    session.project.saveProjectAs(QUrl::fromLocalFile(path));
    QCOMPARE(session.project.error_message(), QString());
    QVERIFY(QFile::exists(path));
    auto firstSnapshot = load_project(path);
    QVERIFY(firstSnapshot);
    const auto before = QFile(path).size();
    session.project.saveProjectAs(QUrl::fromLocalFile(path));
    QVERIFY(!session.project.error_message().isEmpty());
    QCOMPARE(QFile(path).size(), before);
    Session restored;
    restored.project.openProject(QUrl::fromLocalFile(path));
    QCOMPARE(restored.project.error_message(), QString());
    QCOMPARE(restored.source.source_resource()->reference().locator(),
             session.source.source_resource()->reference().locator());
    QCOMPARE(restored.project.project_display_name(), QStringLiteral("fresh"));
    const auto anotherPath = dir.filePath(QStringLiteral("another.rgsml"));
    restored.project.saveProjectAs(QUrl::fromLocalFile(anotherPath));
    QCOMPARE(restored.project.error_message(), QString());
    auto secondSnapshot = load_project(anotherPath);
    QVERIFY(secondSnapshot);
    QCOMPARE(secondSnapshot.value()->document().projectId.to_string(),
             firstSnapshot.value()->document().projectId.to_string());
    QCOMPARE(secondSnapshot.value()->document().sourceResourceId.to_string(),
             firstSnapshot.value()->document().sourceResourceId.to_string());
}

void ProjectSessionTest::gold_region_roundtrip()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const auto source = wav(dir, QStringLiteral("source.wav"), 0);
    const auto gold = wav(dir, QStringLiteral("gold.wav"), 1);
    Session session;
    session.source.selectSource(QUrl::fromLocalFile(source));
    session.gold.selectGold(QUrl::fromLocalFile(gold));
    QVERIFY(session.gold.has_gold());
    auto range = core::FrameRange::create(core::FrameIndex{7}, core::FrameIndex{19});
    QVERIFY(range);
    QVERIFY(session.region.set_region(*range.value()));
    const auto path = dir.filePath(QStringLiteral("gold.rgsml"));
    session.project.saveProjectAs(QUrl::fromLocalFile(path));
    QCOMPARE(session.project.error_message(), QString());
    Session restored;
    restored.project.openProject(QUrl::fromLocalFile(path));
    QCOMPARE(restored.project.error_message(), QString());
    QVERIFY(restored.gold.has_gold());
    QCOMPARE(restored.region.region()->begin().value(), std::int64_t{7});
    QCOMPARE(restored.region.region()->end().value(), std::int64_t{19});
    // Region is remembered but Loop was absent/disabled in the old schema:
    // no forced transport seek on an unarmed Region.
    QVERIFY(!restored.region.loop_enabled());
    QCOMPARE(restored.observed->position.value(),std::int64_t{0});
}

void ProjectSessionTest::reference_region_and_independent_loop_project_roundtrip()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const auto source=wav(dir,QStringLiteral("source.wav"),0,48'000U,256U);
    const auto reference=wav(dir,QStringLiteral("reference.wav"),1,44'100U,512U);
    Session session;
    session.source.selectSource(QUrl::fromLocalFile(source));
    session.gold.selectGold(QUrl::fromLocalFile(reference));
    QVERIFY(session.gold.has_gold());
    const auto sourceRange=core::FrameRange::create(
        core::FrameIndex{7},core::FrameIndex{19});
    const auto referenceRange=core::FrameRange::create(
        core::FrameIndex{123},core::FrameIndex{321});
    QVERIFY(sourceRange &&referenceRange);
    QVERIFY(session.region.set_region(*sourceRange.value()));
    QVERIFY(session.region.set_loop_enabled(true));
    QVERIFY(session.referenceRegion.set_region(*referenceRange.value()));
    QVERIFY(session.selector.switch_to(app::AuditionTarget::GOLD));
    QVERIFY(session.referenceRegion.set_loop_enabled(true));
    QVERIFY(session.referenceRegion.loop_enabled());
    QVERIFY(session.region.loop_enabled());
    QVERIFY(session.observed->loop &&*session.observed->loop==*referenceRange.value());

    const auto path=dir.filePath(QStringLiteral("independent-loops.rgsml"));
    session.project.saveProjectAs(QUrl::fromLocalFile(path));
    QCOMPARE(session.project.error_message(),QString());
    const auto snapshot=load_project(path);
    QVERIFY(snapshot);
    QCOMPARE(snapshot.value()->document().timeSelections.auditionRegions.size(),
             std::size_t{2});
    const auto& saved=snapshot.value()->document().timeSelections.auditionRegions;
    QVERIFY(saved[0].frameDomain=="SOURCE");
    QVERIFY(saved[1].frameDomain=="REFERENCE");
    QVERIFY(saved[0].loopEnabled &&saved[1].loopEnabled);
    QCOMPARE(saved[0].startFrame,std::int64_t{7});
    QCOMPARE(saved[1].startFrame,std::int64_t{123});

    Session reopened;
    reopened.project.openProject(QUrl::fromLocalFile(path));
    QCOMPARE(reopened.project.error_message(),QString());
    QVERIFY(reopened.gold.has_gold());
    QVERIFY(reopened.region.region() &&reopened.referenceRegion.region());
    QCOMPARE(reopened.region.region()->begin().value(),std::int64_t{7});
    QCOMPARE(reopened.referenceRegion.region()->begin().value(),std::int64_t{123});
    QCOMPARE(reopened.referenceRegion.region()->end().value(),std::int64_t{321});
    QVERIFY(reopened.region.loop_enabled());
    QVERIFY(reopened.referenceRegion.loop_enabled());
    // An armed SOURCE loop must position the stopped playhead at its
    // first frame on Project Open, exactly like selecting REFERENCE.
    QVERIFY(reopened.observed->state==core::PlaybackState::STOPPED);
    QCOMPARE(reopened.observed->position.value(),std::int64_t{7});
    QCOMPARE(reopened.observed->playCalls,0);
    QVERIFY(reopened.observed->loop &&*reopened.observed->loop==*sourceRange.value());
    QVERIFY(reopened.selector.switch_to(app::AuditionTarget::GOLD));
    QVERIFY(reopened.observed->loop &&*reopened.observed->loop==*referenceRange.value());
    QCOMPARE(reopened.observed->position.value(),std::int64_t{123});
    QVERIFY(reopened.selector.switch_to(app::AuditionTarget::PREPARED));
    QVERIFY(reopened.observed->loop &&*reopened.observed->loop==*sourceRange.value());
    QCOMPARE(reopened.observed->position.value(),std::int64_t{7});
    QCOMPARE(reopened.observed->playCalls,0);
    QCOMPARE(reopened.region.region()->begin().value(),std::int64_t{7});
    QCOMPARE(reopened.referenceRegion.region()->begin().value(),std::int64_t{123});

    // Wrong REFERENCE frame clock is refused before SOURCE/Project changes.
    auto badDoc=snapshot.value()->document();
    badDoc.timeSelections.auditionRegions[1].endFrameExclusive=9000;
    auto badSnapshot=project::ProjectSnapshot::create(badDoc);
    QVERIFY(badSnapshot);
    const auto invalidPath=dir.filePath(QStringLiteral("invalid-reference.rgsml"));
    QVERIFY(write_project(invalidPath,*badSnapshot.value()));
    const auto priorSource=reopened.source.source_resource()->reference().locator();
    const auto priorReference=reopened.gold.gold_resource()->reference().locator();
    reopened.project.openProject(QUrl::fromLocalFile(invalidPath));
    QVERIFY(!reopened.project.error_message().isEmpty());
    QCOMPARE(reopened.source.source_resource()->reference().locator(),priorSource);
    QCOMPARE(reopened.gold.gold_resource()->reference().locator(),priorReference);
    QCOMPARE(reopened.referenceRegion.region()->begin().value(),std::int64_t{123});
    QVERIFY(reopened.referenceRegion.loop_enabled());
}

void ProjectSessionTest::missing_source_preflight_preserves_live_session()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const auto source = wav(dir, QStringLiteral("source.wav"), 0);
    Session session;
    session.source.selectSource(QUrl::fromLocalFile(source));
    const auto path = dir.filePath(QStringLiteral("missing.rgsml"));
    session.project.saveProjectAs(QUrl::fromLocalFile(path));
    QCOMPARE(session.project.error_message(), QString());
    const auto previous = session.source.source_resource()->reference().locator();
    QVERIFY(QFile::remove(source));
    session.project.openProject(QUrl::fromLocalFile(path));
    QVERIFY(!session.project.error_message().isEmpty());
    QCOMPARE(session.source.source_resource()->reference().locator(), previous);
}

void ProjectSessionTest::clear_region_and_replace_source_save_as()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const auto firstSource = wav(dir, QStringLiteral("first.wav"), 0);
    const auto secondSource = wav(dir, QStringLiteral("second.wav"), 1);
    Session session;
    session.source.selectSource(QUrl::fromLocalFile(firstSource));
    const auto range = core::FrameRange::create(core::FrameIndex{7},
                                               core::FrameIndex{19});
    QVERIFY(range);
    QVERIFY(session.region.set_region(*range.value()));
    const auto firstProject = dir.filePath(QStringLiteral("first.rgsml"));
    session.project.saveProjectAs(QUrl::fromLocalFile(firstProject));
    QCOMPARE(session.project.error_message(), QString());

    QVERIFY(session.region.clear_region());
    const auto clearedProject = dir.filePath(QStringLiteral("cleared.rgsml"));
    session.project.saveProjectAs(QUrl::fromLocalFile(clearedProject));
    QCOMPARE(session.project.error_message(), QString());
    Session cleared;
    cleared.project.openProject(QUrl::fromLocalFile(clearedProject));
    QCOMPARE(cleared.project.error_message(), QString());
    QVERIFY(!cleared.region.region());

    session.source.selectSource(QUrl::fromLocalFile(secondSource));
    const auto replacedProject = dir.filePath(QStringLiteral("replaced.rgsml"));
    session.project.saveProjectAs(QUrl::fromLocalFile(replacedProject));
    QCOMPARE(session.project.error_message(), QString());
    Session replaced;
    replaced.project.openProject(QUrl::fromLocalFile(replacedProject));
    QCOMPARE(replaced.project.error_message(), QString());
    QCOMPARE(replaced.source.source_resource()->reference().locator(),
             session.source.source_resource()->reference().locator());
    QVERIFY(!replaced.region.region());
}

void ProjectSessionTest::invalid_gold_and_hardlink_preflight_preserve_session()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const auto source = wav(dir, QStringLiteral("source.wav"), 0);
    const auto gold = wav(dir, QStringLiteral("gold.wav"), 1);
    const auto live = wav(dir, QStringLiteral("live.wav"), 2);
    Session author;
    author.source.selectSource(QUrl::fromLocalFile(source));
    author.gold.selectGold(QUrl::fromLocalFile(gold));
    QVERIFY(author.gold.has_gold());
    const auto path = dir.filePath(QStringLiteral("gold.rgsml"));
    author.project.saveProjectAs(QUrl::fromLocalFile(path));
    QCOMPARE(author.project.error_message(), QString());
    Session session;
    session.source.selectSource(QUrl::fromLocalFile(live));
    const auto prior = session.source.source_resource()->reference().locator();
    QVERIFY(QFile::remove(gold));
    session.project.openProject(QUrl::fromLocalFile(path));
    QVERIFY(!session.project.error_message().isEmpty());
    QCOMPARE(session.source.source_resource()->reference().locator(), prior);
    std::error_code ec;
    std::filesystem::create_hard_link(std::filesystem::path(source.toStdWString()),
                                      std::filesystem::path(gold.toStdWString()), ec);
    QVERIFY2(!ec, ec.message().c_str());
    session.project.openProject(QUrl::fromLocalFile(path));
    QVERIFY(!session.project.error_message().isEmpty());
    QCOMPARE(session.source.source_resource()->reference().locator(), prior);
}

void ProjectSessionTest::region_bounds_and_degraded_opaque_preservation()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const auto source = wav(dir, QStringLiteral("source.wav"), 0);
    const auto live = wav(dir, QStringLiteral("live.wav"), 1);
    Session author;
    author.source.selectSource(QUrl::fromLocalFile(source));
    const auto first = dir.filePath(QStringLiteral("first.rgsml"));
    author.project.saveProjectAs(QUrl::fromLocalFile(first));
    QCOMPARE(author.project.error_message(), QString());
    auto original = load_project(first);
    QVERIFY(original);
    auto doc = original.value()->document();
    auto regionId = core::Uuid::parse("a4444444-4444-4444-8444-444444444444");
    QVERIFY(regionId);
    doc.timeSelections.auditionRegions.push_back({*regionId.value(),
        doc.sourceResourceId, "SOURCE", 1, 1000});
    auto invalidRegion = project::ProjectSnapshot::create(doc);
    QVERIFY(invalidRegion);
    const auto badPath = dir.filePath(QStringLiteral("out-of-range.rgsml"));
    QVERIFY(write_project(badPath, *invalidRegion.value()));
    Session session;
    session.source.selectSource(QUrl::fromLocalFile(live));
    const auto prior = session.source.source_resource()->reference().locator();
    session.project.openProject(QUrl::fromLocalFile(badPath));
    QVERIFY(!session.project.error_message().isEmpty());
    QCOMPARE(session.source.source_resource()->reference().locator(), prior);

    doc = original.value()->document();
    auto future = project::OpaqueJsonValue::parse("{\"future\":{\"enabled\":true}}");
    QVERIFY(future);
    doc.extensions = *future.value();
    auto degraded = project::ProjectSnapshot::create(doc);
    QVERIFY(degraded);
    const auto futurePath = dir.filePath(QStringLiteral("future.rgsml"));
    QVERIFY(write_project(futurePath, *degraded.value()));
    session.project.openProject(QUrl::fromLocalFile(futurePath));
    QCOMPARE(session.project.error_message(), QString());
    QVERIFY(session.project.degraded());
    QVERIFY(session.project.status_text().contains(QStringLiteral("degraded")));
    const auto saved = dir.filePath(QStringLiteral("preserved.rgsml"));
    session.project.saveProjectAs(QUrl::fromLocalFile(saved));
    QCOMPARE(session.project.error_message(), QString());
    auto reopened = load_project(saved);
    QVERIFY(reopened);
    QCOMPARE(reopened.value()->document().extensions.canonical_utf8(),
             future.value()->canonical_utf8());
}

void ProjectSessionTest::externally_opened_invalid_processing_rejected_atomically()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const auto source = wav(dir, QStringLiteral("source.wav"), 0);
    const auto live = wav(dir, QStringLiteral("live.wav"), 1);

    Session author;
    author.source.selectSource(QUrl::fromLocalFile(source));
    const auto first = dir.filePath(QStringLiteral("first.rgsml"));
    author.project.saveProjectAs(QUrl::fromLocalFile(first));
    QCOMPARE(author.project.error_message(), QString());

    auto original = load_project(first);
    QVERIFY(original);
    auto doc = original.value()->document();

    // B4.5 contract: an active mastering chain with incompatible topology is
    // rejected, not preserved as inactive/degraded processing.
    const auto externalChainId = *core::Uuid::parse(
        "90000000-0000-4000-8000-000000000001").value();
    doc.pipeline.masteringChainId = externalChainId;
    project::Chain extChain;
    extChain.chainId = externalChainId;
    extChain.stage = "MASTER";
    extChain.segment = "MANUAL";
    doc.chains.clear();
    doc.chains.push_back(extChain); // invalid supported-B4 topology: zero modules

    auto future = project::OpaqueJsonValue::parse(
        "{\"future\":{\"enabled\":true}}");
    QVERIFY(future);
    doc.extensions = *future.value();

    auto externalProject = project::ProjectSnapshot::create(doc);
    QVERIFY(externalProject);
    const auto externalPath = dir.filePath(QStringLiteral("external.rgsml"));
    QVERIFY(write_project(externalPath, *externalProject.value()));

    Session session;
    session.source.selectSource(QUrl::fromLocalFile(live));
    auto liveGain = dsp::GainParameters::create(-2.0);
    QVERIFY(liveGain);
    QVERIFY(session.masteringChainState->set_gain_parameters(*liveGain.value()));

    const auto priorSource =
        session.source.source_resource()->reference().locator();
    const auto priorChainId = session.masteringChainState->chain_id();

    session.project.openProject(QUrl::fromLocalFile(externalPath));

    QVERIFY(!session.project.error_message().isEmpty());
    QCOMPARE(session.source.source_resource()->reference().locator(), priorSource);
    QCOMPARE(session.masteringChainState->chain_id(), priorChainId);
    QCOMPARE(session.masteringChainState->gain_parameters().gain_db(), -2.0);
}

void ProjectSessionTest::mastering_chain_normal_save()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const auto source = wav(dir, QStringLiteral("source.wav"), 0);

    Session session;
    session.source.selectSource(QUrl::fromLocalFile(source));

    // Configure non-default Gain
    auto gainParams = dsp::GainParameters::create(6.0);
    QVERIFY(gainParams);
    QVERIFY(session.masteringChainState->set_gain_parameters(*gainParams.value()));
    QVERIFY(session.masteringChainState->set_user_bypass(session.gainId, true));

    // Configure genuinely non-default EQ
    auto bandId1 = core::Uuid::parse("10000000-0000-0000-0000-000000000001");
    auto bandId2 = core::Uuid::parse("10000000-0000-0000-0000-000000000002");
    QVERIFY(bandId1 && bandId2);
    auto band1 = dsp::EqBandParameters::create(*bandId1.value(), true, dsp::EqFilterType::BELL,
        dsp::EqRouting::STEREO, dsp::BellPayload{500.0, -3.5, 1.2});
    auto band2 = dsp::EqBandParameters::create(*bandId2.value(), true, dsp::EqFilterType::HIGH_SHELF,
        dsp::EqRouting::STEREO, dsp::ShelfPayload{8000.0, 2.0, 0.707});
    QVERIFY(band1 && band2);
    auto eqParams = dsp::ParametricEqParameters::create({*band1.value(), *band2.value()});
    QVERIFY(eqParams);
    QVERIFY(session.masteringChainState->set_parametric_eq_parameters(*eqParams.value()));

    const auto projectPath = dir.filePath(QStringLiteral("mastering_chain.rgsml"));
    session.project.saveProjectAs(QUrl::fromLocalFile(projectPath));
    QCOMPARE(session.project.error_message(), QString());
    QVERIFY(!session.project.degraded());

    auto snapshot = load_project(projectPath);
    QVERIFY(snapshot);
    const auto& doc = snapshot.value()->document();

    // Verify pipeline.masteringChainId matches authoritative chain ID
    QVERIFY(doc.pipeline.masteringChainId.has_value());
    QCOMPARE(*doc.pipeline.masteringChainId, session.chainId);

    // Verify MASTER / MANUAL chain
    QCOMPARE(doc.chains.size(), std::size_t{1});
    const auto& chain = doc.chains.front();
    QCOMPARE(chain.chainId, session.chainId);
    QCOMPARE(chain.stage, std::string("MASTER"));
    QCOMPARE(chain.segment, std::string("MANUAL"));
    QCOMPARE(chain.revision, session.masteringChainState->chain().revision());
    QCOMPARE(chain.modules.size(), std::size_t{3});

    // Verify Module 0: Input Gain
    auto gainInstance = session.masteringChainState->gain_instance();
    QVERIFY(gainInstance);
    const auto& gainAuthority = gainInstance.value()->get();
    const auto& m0 = chain.modules[0];
    QCOMPARE(m0.instanceId, session.gainId.uuid());
    QCOMPARE(m0.typeId, std::string("rgsml.dsp.gain"));
    QCOMPARE(m0.enabled, gainAuthority.enabled());
    QCOMPARE(m0.userBypass, gainAuthority.user_bypass());
    QCOMPARE(m0.controllerSuspended, gainAuthority.controller_suspended());
    QCOMPARE(m0.domainSuspended, gainAuthority.domain_suspended());
    QVERIFY(m0.userBypass);
    QCOMPARE(m0.provenance, std::string("MANUAL"));
    QCOMPARE(m0.owner, std::string("USER"));
    QCOMPARE(m0.linkState, std::string("UNLINKED"));
    QVERIFY(m0.semanticNodeId == gainAuthority.semantic_node_id());
    QVERIFY(m0.algorithmVersion.has_value());
    QCOMPARE(*m0.algorithmVersion, std::string("1.0.0"));
    QVERIFY(m0.parameterSchemaId.has_value());
    QCOMPARE(*m0.parameterSchemaId, std::string("rgsml.dsp.gain.parameters/1.0.0"));

    auto decodedGain = dsp::decode_gain_parameters_json(m0.parameters.canonical_utf8());
    QVERIFY(decodedGain);
    QCOMPARE(*decodedGain.value(), *gainParams.value());

    // Verify Module 1: Parametric EQ
    auto eqInstance = session.masteringChainState->eq_instance();
    QVERIFY(eqInstance);
    const auto& eqAuthority = eqInstance.value()->get();
    const auto& m1 = chain.modules[1];
    QCOMPARE(m1.instanceId, session.eqId.uuid());
    QCOMPARE(m1.typeId, std::string("rgsml.dsp.parametric-eq"));
    QCOMPARE(m1.enabled, eqAuthority.enabled());
    QCOMPARE(m1.userBypass, eqAuthority.user_bypass());
    QCOMPARE(m1.controllerSuspended, eqAuthority.controller_suspended());
    QCOMPARE(m1.domainSuspended, eqAuthority.domain_suspended());
    QVERIFY(!m1.userBypass);
    QCOMPARE(m1.provenance, std::string("MANUAL"));
    QCOMPARE(m1.owner, std::string("USER"));
    QCOMPARE(m1.linkState, std::string("UNLINKED"));
    QVERIFY(m1.semanticNodeId == eqAuthority.semantic_node_id());
    QVERIFY(m1.algorithmVersion.has_value());
    QCOMPARE(*m1.algorithmVersion, std::string("1.0.0"));
    QVERIFY(m1.parameterSchemaId.has_value());
    QCOMPARE(*m1.parameterSchemaId, std::string("rgsml.dsp.parametric-eq.parameters/1.0.0"));

    auto decodedEq = dsp::decode_parametric_eq_parameters_json(m1.parameters.canonical_utf8());
    QVERIFY(decodedEq);
    QCOMPARE(*decodedEq.value(), *eqParams.value());
    QCOMPARE(decodedEq.value()->bands().size(), std::size_t{2});
    QCOMPARE(decodedEq.value()->bands()[0].band_id(), *bandId1.value());
    QCOMPARE(decodedEq.value()->bands()[1].band_id(), *bandId2.value());

    // Verify Module 2: Compressor
    auto compInstance = session.masteringChainState->compressor_instance();
    QVERIFY(compInstance);
    const auto& compAuthority = compInstance.value()->get();
    const auto& m2 = chain.modules[2];
    QCOMPARE(m2.instanceId, session.compId.uuid());
    QCOMPARE(m2.typeId, std::string("rgsml.dsp.compressor"));
    QCOMPARE(m2.enabled, compAuthority.enabled());
    QCOMPARE(m2.userBypass, compAuthority.user_bypass());
    QCOMPARE(m2.controllerSuspended, compAuthority.controller_suspended());
    QCOMPARE(m2.domainSuspended, compAuthority.domain_suspended());
    QVERIFY(m2.userBypass); // Compressor initially user-bypassed
    QCOMPARE(m2.provenance, std::string("MANUAL"));
    QCOMPARE(m2.owner, std::string("USER"));
    QCOMPARE(m2.linkState, std::string("UNLINKED"));
    QVERIFY(m2.semanticNodeId == compAuthority.semantic_node_id());
    QVERIFY(m2.algorithmVersion.has_value());
    QCOMPARE(*m2.algorithmVersion, std::string("1.0.0"));
    QVERIFY(m2.parameterSchemaId.has_value());
    QCOMPARE(*m2.parameterSchemaId, std::string("rgsml.dsp.compressor.parameters/1.0.0"));

    auto decodedComp = dsp::decode_compressor_parameters_json(m2.parameters.canonical_utf8());
    QVERIFY(decodedComp);
    QVERIFY(*decodedComp.value() == *dsp::CompressorParameters::create_default().value());
}

void ProjectSessionTest::mastering_chain_repeated_save()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const auto source = wav(dir, QStringLiteral("source.wav"), 0);

    Session session;
    session.source.selectSource(QUrl::fromLocalFile(source));

    const auto firstPath = dir.filePath(QStringLiteral("save1.rgsml"));
    session.project.saveProjectAs(QUrl::fromLocalFile(firstPath));
    QCOMPARE(session.project.error_message(), QString());

    // Modify BOTH Gain and EQ
    auto updatedGain = dsp::GainParameters::create(-3.0);
    QVERIFY(updatedGain);
    QVERIFY(session.masteringChainState->set_gain_parameters(*updatedGain.value()));

    auto bandIdNew = core::Uuid::parse("10000000-0000-0000-0000-000000000003");
    QVERIFY(bandIdNew);
    auto bandMod = dsp::EqBandParameters::create(*bandIdNew.value(), true, dsp::EqFilterType::BELL,
        dsp::EqRouting::STEREO, dsp::BellPayload{1000.0, 4.5, 2.0});
    QVERIFY(bandMod);
    auto updatedEq = dsp::ParametricEqParameters::create({*bandMod.value()});
    QVERIFY(updatedEq);
    QVERIFY(session.masteringChainState->set_parametric_eq_parameters(*updatedEq.value()));

    const auto secondPath = dir.filePath(QStringLiteral("save2.rgsml"));
    session.project.saveProjectAs(QUrl::fromLocalFile(secondPath));
    QCOMPARE(session.project.error_message(), QString());

    auto snapshot = load_project(secondPath);
    QVERIFY(snapshot);
    const auto& doc = snapshot.value()->document();

    QCOMPARE(doc.chains.size(), std::size_t{1});
    const auto& chain = doc.chains.front();
    QCOMPARE(chain.chainId, session.chainId);
    QCOMPARE(chain.modules[0].instanceId, session.gainId.uuid());
    QCOMPARE(chain.modules[1].instanceId, session.eqId.uuid());

    auto decodedGain = dsp::decode_gain_parameters_json(chain.modules[0].parameters.canonical_utf8());
    QVERIFY(decodedGain);
    QCOMPARE(decodedGain.value()->gain_db(), -3.0);

    auto decodedEq = dsp::decode_parametric_eq_parameters_json(chain.modules[1].parameters.canonical_utf8());
    QVERIFY(decodedEq);
    QCOMPARE(*decodedEq.value(), *updatedEq.value());
}

void ProjectSessionTest::mastering_chain_source_replacement_regression()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const auto firstSource = wav(dir, QStringLiteral("first.wav"), 0);
    const auto secondSource = wav(dir, QStringLiteral("second.wav"), 1);

    Session session;
    session.source.selectSource(QUrl::fromLocalFile(firstSource));

    const auto firstProject = dir.filePath(QStringLiteral("first.rgsml"));
    session.project.saveProjectAs(QUrl::fromLocalFile(firstProject));
    QCOMPARE(session.project.error_message(), QString());

    // Replace Source
    session.source.selectSource(QUrl::fromLocalFile(secondSource));

    const auto replacedProject = dir.filePath(QStringLiteral("replaced.rgsml"));
    session.project.saveProjectAs(QUrl::fromLocalFile(replacedProject));
    QCOMPARE(session.project.error_message(), QString());
    QVERIFY(!session.project.degraded());

    auto snapshot = load_project(replacedProject);
    QVERIFY(snapshot);
    const auto& doc = snapshot.value()->document();

    QCOMPARE(doc.chains.size(), std::size_t{1});
    QCOMPARE(doc.chains.front().chainId, session.chainId);
    QCOMPARE(doc.chains.front().modules[0].instanceId, session.gainId.uuid());
    QCOMPARE(doc.chains.front().modules[1].instanceId, session.eqId.uuid());
}

void ProjectSessionTest::supported_b4_open_and_viewmodel_refresh()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const auto source = wav(dir, QStringLiteral("source.wav"), 0);
    const auto gold = wav(dir, QStringLiteral("gold.wav"), 1);

    Session session;
    session.source.selectSource(QUrl::fromLocalFile(source));
    session.gold.selectGold(QUrl::fromLocalFile(gold));
    QVERIFY(session.gold.has_gold());
    auto region = core::FrameRange::create(core::FrameIndex{7}, core::FrameIndex{19});
    QVERIFY(region);
    QVERIFY(session.region.set_region(*region.value()));

    auto gainParams = dsp::GainParameters::create(4.5);
    QVERIFY(gainParams);
    QVERIFY(session.masteringChainState->set_gain_parameters(*gainParams.value()));
    QVERIFY(session.masteringChainState->set_user_bypass(session.gainId, true));

    auto bandId1 = core::Uuid::parse("20000000-0000-0000-0000-000000000001");
    auto bandId2 = core::Uuid::parse("20000000-0000-0000-0000-000000000002");
    QVERIFY(bandId1 && bandId2);
    auto band1 = dsp::EqBandParameters::create(*bandId1.value(), true, dsp::EqFilterType::BELL,
        dsp::EqRouting::STEREO, dsp::BellPayload{800.0, -2.5, 1.5});
    auto band2 = dsp::EqBandParameters::create(*bandId2.value(), true, dsp::EqFilterType::HIGH_SHELF,
        dsp::EqRouting::STEREO, dsp::ShelfPayload{10000.0, 3.0, 0.707});
    QVERIFY(band1 && band2);
    auto eqParams = dsp::ParametricEqParameters::create({*band1.value(), *band2.value()});
    QVERIFY(eqParams);
    QVERIFY(session.masteringChainState->set_parametric_eq_parameters(*eqParams.value()));

    const auto savedPath = dir.filePath(QStringLiteral("supported_b4_saved.rgsml"));
    session.project.saveProjectAs(QUrl::fromLocalFile(savedPath));
    QCOMPARE(session.project.error_message(), QString());

    auto saved = load_project(savedPath);
    QVERIFY(saved);
    auto doc = saved.value()->document();
    QVERIFY(doc.pipeline.masteringChainId.has_value());
    QCOMPARE(doc.chains.size(), std::size_t{1});
    QCOMPARE(doc.chains[0].modules.size(), std::size_t{3});

    constexpr std::uint64_t persistedRevision = 42U;
    doc.chains[0].revision = persistedRevision;
    doc.chains[0].modules[0].enabled = false;
    doc.chains[0].modules[0].controllerSuspended = true;
    doc.chains[0].modules[1].domainSuspended = true;

    auto explicitSnapshot = project::ProjectSnapshot::create(doc);
    QVERIFY(explicitSnapshot);
    const auto path = dir.filePath(QStringLiteral("supported_b4_explicit.rgsml"));
    QVERIFY(write_project(path, *explicitSnapshot.value()));

    Session target;
    target.project.openProject(QUrl::fromLocalFile(path));
    QCOMPARE(target.project.error_message(), QString());
    QVERIFY(!target.project.degraded());

    QCOMPARE(target.source.source_resource()->reference().locator(),
             session.source.source_resource()->reference().locator());
    QVERIFY(target.gold.has_gold());
    QVERIFY(target.region.region().has_value());
    QCOMPARE(target.region.region()->begin().value(), std::int64_t{7});
    QCOMPARE(target.region.region()->end().value(), std::int64_t{19});

    QCOMPARE(target.masteringChainState->chain_id(), doc.chains[0].chainId);
    QCOMPARE(target.masteringChainState->chain().revision(), persistedRevision);
    QCOMPARE(target.masteringChainState->module_count(), std::size_t{3});
    QCOMPARE(target.masteringChainState->gain_instance_id().uuid(),
             doc.chains[0].modules[0].instanceId);
    QCOMPARE(target.masteringChainState->eq_instance_id().uuid(),
             doc.chains[0].modules[1].instanceId);
    QCOMPARE(target.masteringChainState->compressor_instance_id().uuid(),
             doc.chains[0].modules[2].instanceId);

    const auto instances = target.masteringChainState->instances();
    QCOMPARE(instances[0].module_type_id(), std::string_view{"rgsml.dsp.gain"});
    QCOMPARE(instances[1].module_type_id(), std::string_view{"rgsml.dsp.parametric-eq"});
    QCOMPARE(instances[2].module_type_id(), std::string_view{"rgsml.dsp.compressor"});
    QCOMPARE(instances[0].enabled(), doc.chains[0].modules[0].enabled);
    QCOMPARE(instances[0].user_bypass(), doc.chains[0].modules[0].userBypass);
    QCOMPARE(instances[0].controller_suspended(), doc.chains[0].modules[0].controllerSuspended);
    QCOMPARE(instances[0].domain_suspended(), doc.chains[0].modules[0].domainSuspended);
    QCOMPARE(instances[1].enabled(), doc.chains[0].modules[1].enabled);
    QCOMPARE(instances[1].user_bypass(), doc.chains[0].modules[1].userBypass);
    QCOMPARE(instances[1].controller_suspended(), doc.chains[0].modules[1].controllerSuspended);
    QCOMPARE(instances[1].domain_suspended(), doc.chains[0].modules[1].domainSuspended);
    QCOMPARE(instances[2].enabled(), doc.chains[0].modules[2].enabled);
    QCOMPARE(instances[2].user_bypass(), doc.chains[0].modules[2].userBypass);
    QCOMPARE(instances[2].controller_suspended(), doc.chains[0].modules[2].controllerSuspended);
    QCOMPARE(instances[2].domain_suspended(), doc.chains[0].modules[2].domainSuspended);
    QCOMPARE(instances[0].provenance(), dsp::ModuleProvenance::MANUAL);
    QCOMPARE(instances[0].owner(), dsp::ModuleOwner::USER);
    QCOMPARE(instances[0].link_state(), dsp::ModuleLinkState::UNLINKED);
    QVERIFY(!instances[0].semantic_node_id().has_value());
    QCOMPARE(instances[1].provenance(), dsp::ModuleProvenance::MANUAL);
    QCOMPARE(instances[1].owner(), dsp::ModuleOwner::USER);
    QCOMPARE(instances[1].link_state(), dsp::ModuleLinkState::UNLINKED);
    QVERIFY(!instances[1].semantic_node_id().has_value());
    QCOMPARE(instances[2].provenance(), dsp::ModuleProvenance::MANUAL);
    QCOMPARE(instances[2].owner(), dsp::ModuleOwner::USER);
    QCOMPARE(instances[2].link_state(), dsp::ModuleLinkState::UNLINKED);
    QVERIFY(!instances[2].semantic_node_id().has_value());

    auto gainDescriptor = target.masteringChainState->find_descriptor("rgsml.dsp.gain");
    auto eqDescriptor = target.masteringChainState->find_descriptor("rgsml.dsp.parametric-eq");
    auto compDescriptor = target.masteringChainState->find_descriptor("rgsml.dsp.compressor");
    QVERIFY(gainDescriptor && eqDescriptor && compDescriptor);
    QVERIFY(gainDescriptor.value()->get().algorithm_version().has_value());
    QVERIFY(gainDescriptor.value()->get().parameter_schema_id().has_value());
    QVERIFY(eqDescriptor.value()->get().algorithm_version().has_value());
    QVERIFY(eqDescriptor.value()->get().parameter_schema_id().has_value());
    QVERIFY(compDescriptor.value()->get().algorithm_version().has_value());
    QVERIFY(compDescriptor.value()->get().parameter_schema_id().has_value());
    QCOMPARE(*gainDescriptor.value()->get().algorithm_version(), std::string("1.0.0"));
    QCOMPARE(*gainDescriptor.value()->get().parameter_schema_id(),
             std::string("rgsml.dsp.gain.parameters/1.0.0"));
    QCOMPARE(*eqDescriptor.value()->get().algorithm_version(), std::string("1.0.0"));
    QCOMPARE(*eqDescriptor.value()->get().parameter_schema_id(),
             std::string("rgsml.dsp.parametric-eq.parameters/1.0.0"));
    QCOMPARE(*compDescriptor.value()->get().algorithm_version(), std::string("1.0.0"));
    QCOMPARE(*compDescriptor.value()->get().parameter_schema_id(),
             std::string("rgsml.dsp.compressor.parameters/1.0.0"));

    QCOMPARE(target.masteringChainState->gain_parameters(), *gainParams.value());
    QCOMPARE(target.masteringChainState->parametric_eq_parameters(), *eqParams.value());
    auto persistedComp = dsp::decode_compressor_parameters_json(
        doc.chains[0].modules[2].parameters.canonical_utf8());
    QVERIFY(persistedComp);
    QVERIFY(target.masteringChainState->compressor_parameters() == *persistedComp.value());

    QCOMPARE(target.gainViewModel->gain_db(), 4.5);
    QVERIFY(target.gainViewModel->bypass());
    QCOMPARE(target.eqViewModel->band_count(), 2);
    QCOMPARE(target.eqViewModel->selected_band_id(),
             QString::fromStdString(bandId1.value()->to_string()));
    QVERIFY(!target.eqViewModel->bypass());
    QCOMPARE(target.masteringChainState->parametric_eq_parameters(), *eqParams.value());
}

void ProjectSessionTest::open_save_as_identity_revision_preservation()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const auto source = wav(dir, QStringLiteral("source.wav"), 0);

    Session session;
    session.source.selectSource(QUrl::fromLocalFile(source));
    auto gain = dsp::GainParameters::create(-4.25);
    QVERIFY(gain);
    QVERIFY(session.masteringChainState->set_gain_parameters(*gain.value()));
    auto bandId = core::Uuid::parse("21000000-0000-0000-0000-000000000001");
    QVERIFY(bandId);
    auto band = dsp::EqBandParameters::create(*bandId.value(), true, dsp::EqFilterType::BELL,
        dsp::EqRouting::MID, dsp::BellPayload{1250.0, 2.25, 1.1});
    QVERIFY(band);
    auto eq = dsp::ParametricEqParameters::create({*band.value()});
    QVERIFY(eq);
    QVERIFY(session.masteringChainState->set_parametric_eq_parameters(*eq.value()));

    const auto authoredPath = dir.filePath(QStringLiteral("authored.rgsml"));
    session.project.saveProjectAs(QUrl::fromLocalFile(authoredPath));
    QCOMPARE(session.project.error_message(), QString());

    auto authored = load_project(authoredPath);
    QVERIFY(authored);
    auto doc = authored.value()->document();
    constexpr std::uint64_t persistedRevision = 77U;
    doc.chains[0].revision = persistedRevision;
    doc.chains[0].modules[0].enabled = false;
    doc.chains[0].modules[0].controllerSuspended = true;
    doc.chains[0].modules[1].domainSuspended = true;

    auto explicitSnapshot = project::ProjectSnapshot::create(doc);
    QVERIFY(explicitSnapshot);
    const auto inputPath = dir.filePath(QStringLiteral("input.rgsml"));
    QVERIFY(write_project(inputPath, *explicitSnapshot.value()));

    Session target;
    target.project.openProject(QUrl::fromLocalFile(inputPath));
    QCOMPARE(target.project.error_message(), QString());

    const auto outputPath = dir.filePath(QStringLiteral("output.rgsml"));
    target.project.saveProjectAs(QUrl::fromLocalFile(outputPath));
    QCOMPARE(target.project.error_message(), QString());

    auto output = load_project(outputPath);
    QVERIFY(output);
    const auto& doc2 = output.value()->document();

    QVERIFY(doc2.pipeline.masteringChainId == doc.pipeline.masteringChainId);
    QCOMPARE(doc2.chains.size(), doc.chains.size());
    const auto& c1 = doc.chains.front();
    const auto& c2 = doc2.chains.front();
    QCOMPARE(c2.chainId, c1.chainId);
    QCOMPARE(c2.stage, c1.stage);
    QCOMPARE(c2.segment, c1.segment);
    QCOMPARE(c2.revision, persistedRevision);
    QCOMPARE(c2.modules.size(), c1.modules.size());

    for (std::size_t i = 0; i < c1.modules.size(); ++i) {
        const auto& m1 = c1.modules[i];
        const auto& m2 = c2.modules[i];
        QCOMPARE(m2.instanceId, m1.instanceId);
        QCOMPARE(m2.typeId, m1.typeId);
        QCOMPARE(m2.enabled, m1.enabled);
        QCOMPARE(m2.userBypass, m1.userBypass);
        QCOMPARE(m2.controllerSuspended, m1.controllerSuspended);
        QCOMPARE(m2.domainSuspended, m1.domainSuspended);
        QCOMPARE(m2.provenance, m1.provenance);
        QCOMPARE(m2.owner, m1.owner);
        QCOMPARE(m2.linkState, m1.linkState);
        QVERIFY(m2.semanticNodeId == m1.semanticNodeId);
        QVERIFY(m2.algorithmVersion == m1.algorithmVersion);
        QVERIFY(m2.parameterSchemaId == m1.parameterSchemaId);
        QCOMPARE(m2.parameters.canonical_utf8(), m1.parameters.canonical_utf8());
    }

    auto g1 = dsp::decode_gain_parameters_json(c1.modules[0].parameters.canonical_utf8());
    auto g2 = dsp::decode_gain_parameters_json(c2.modules[0].parameters.canonical_utf8());
    auto e1 = dsp::decode_parametric_eq_parameters_json(c1.modules[1].parameters.canonical_utf8());
    auto e2 = dsp::decode_parametric_eq_parameters_json(c2.modules[1].parameters.canonical_utf8());
    QVERIFY(g1 && g2 && e1 && e2);
    QCOMPARE(*g2.value(), *g1.value());
    QCOMPARE(*e2.value(), *e1.value());
}

void ProjectSessionTest::atomic_rejection()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const auto candidateSource = wav(dir, QStringLiteral("candidate.wav"), 0);
    const auto liveSource = wav(dir, QStringLiteral("live.wav"), 1);

    Session session;
    session.source.selectSource(QUrl::fromLocalFile(candidateSource));
    const auto validPath = dir.filePath(QStringLiteral("valid.rgsml"));
    session.project.saveProjectAs(QUrl::fromLocalFile(validPath));
    QCOMPARE(session.project.error_message(), QString());

    auto baseSnap = load_project(validPath);
    QVERIFY(baseSnap);

    session.source.selectSource(QUrl::fromLocalFile(liveSource));
    auto liveGain = dsp::GainParameters::create(-3.0);
    QVERIFY(liveGain);
    QVERIFY(session.masteringChainState->set_gain_parameters(*liveGain.value()));
    auto liveBandId = core::Uuid::parse("22000000-0000-0000-0000-000000000001");
    QVERIFY(liveBandId);
    auto liveBand = dsp::EqBandParameters::create(*liveBandId.value(), true,
        dsp::EqFilterType::BELL, dsp::EqRouting::STEREO,
        dsp::BellPayload{900.0, -1.5, 1.3});
    QVERIFY(liveBand);
    auto liveEq = dsp::ParametricEqParameters::create({*liveBand.value()});
    QVERIFY(liveEq);
    QVERIFY(session.masteringChainState->set_parametric_eq_parameters(*liveEq.value()));

    const auto priorSource = session.source.source_resource()->reference().locator();
    const auto priorChainId = session.masteringChainState->chain_id();

    const auto verify_live_session_unchanged = [&] {
        QCOMPARE(session.source.source_resource()->reference().locator(), priorSource);
        QCOMPARE(session.masteringChainState->chain_id(), priorChainId);
        QCOMPARE(session.masteringChainState->gain_parameters(), *liveGain.value());
        QCOMPARE(session.masteringChainState->parametric_eq_parameters(), *liveEq.value());
        QCOMPARE(session.gainViewModel->gain_db(), -3.0);
        QVERIFY(!session.gold.has_gold());
        QVERIFY(!session.region.region().has_value());
    };

    const auto reject_document = [&](project::ProjectDocument doc, const QString& name) {
        auto badSnap = project::ProjectSnapshot::create(std::move(doc));
        QVERIFY(badSnap);
        const auto badPath = dir.filePath(name);
        QVERIFY(write_project(badPath, *badSnap.value()));
        session.project.openProject(QUrl::fromLocalFile(badPath));
        QVERIFY(!session.project.error_message().isEmpty());
        verify_live_session_unchanged();
    };

    {
        auto doc = baseSnap.value()->document();
        doc.chains[0].modules[0].parameters =
            *project::OpaqueJsonValue::parse("{\"invalid\":true}").value();
        reject_document(std::move(doc), QStringLiteral("bad_gain_json.rgsml"));
    }
    {
        auto doc = baseSnap.value()->document();
        doc.chains[0].modules[1].parameters =
            *project::OpaqueJsonValue::parse("{\"invalid\":true}").value();
        reject_document(std::move(doc), QStringLiteral("bad_eq_json.rgsml"));
    }
    {
        auto doc = baseSnap.value()->document();
        doc.chains[0].modules[0].algorithmVersion = "2.0.0";
        reject_document(std::move(doc), QStringLiteral("bad_version.rgsml"));
    }
    {
        auto doc = baseSnap.value()->document();
        doc.chains[0].modules[1].parameterSchemaId =
            "rgsml.dsp.parametric-eq.parameters/2.0.0";
        reject_document(std::move(doc), QStringLiteral("bad_schema.rgsml"));
    }
    {
        auto doc = baseSnap.value()->document();
        std::swap(doc.chains[0].modules[0], doc.chains[0].modules[1]);
        reject_document(std::move(doc), QStringLiteral("bad_order.rgsml"));
    }
    {
        auto doc = baseSnap.value()->document();
        doc.chains[0].modules[1].typeId = "rgsml.dsp.future-eq";
        reject_document(std::move(doc), QStringLiteral("unknown_active_module.rgsml"));
    }
    {
        auto doc = baseSnap.value()->document();
        doc.chains[0].modules[0].provenance = "AUTOMATED";
        reject_document(std::move(doc), QStringLiteral("bad_provenance.rgsml"));
    }
    {
        auto doc = baseSnap.value()->document();
        doc.chains[0].modules[0].owner = "SYSTEM";
        reject_document(std::move(doc), QStringLiteral("bad_owner.rgsml"));
    }
    {
        auto doc = baseSnap.value()->document();
        doc.chains[0].modules[0].linkState = "LINKED";
        reject_document(std::move(doc), QStringLiteral("bad_link.rgsml"));
    }
    {
        auto doc = baseSnap.value()->document();
        auto semantic = core::Uuid::parse("23000000-0000-0000-0000-000000000001");
        QVERIFY(semantic);
        doc.chains[0].modules[0].semanticNodeId = *semantic.value();
        reject_document(std::move(doc), QStringLiteral("bad_semantic.rgsml"));
    }

    // ProjectSnapshot enforces referential integrity before a malformed package
    // can be produced through the supported writer. This is the authoritative
    // pre-open rejection for a missing referenced mastering chain.
    {
        auto doc = baseSnap.value()->document();
        auto missing = core::Uuid::parse("24000000-0000-0000-0000-000000000001");
        QVERIFY(missing);
        doc.pipeline.masteringChainId = *missing.value();
        auto impossible = project::ProjectSnapshot::create(std::move(doc));
        QVERIFY(!impossible);
        verify_live_session_unchanged();
    }
}

void ProjectSessionTest::legacy_pre_b4_materialization_and_save_as()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const auto source = wav(dir, QStringLiteral("source.wav"), 0);

    Session author;
    author.source.selectSource(QUrl::fromLocalFile(source));
    const auto tempPath = dir.filePath(QStringLiteral("temp.rgsml"));
    author.project.saveProjectAs(QUrl::fromLocalFile(tempPath));
    QCOMPARE(author.project.error_message(), QString());

    auto snap = load_project(tempPath);
    QVERIFY(snap);
    auto doc = snap.value()->document();
    doc.pipeline.masteringChainId.reset();
    doc.chains.clear();

    auto legacySnap = project::ProjectSnapshot::create(doc);
    QVERIFY(legacySnap);
    const auto legacyPath = dir.filePath(QStringLiteral("legacy.rgsml"));
    QVERIFY(write_project(legacyPath, *legacySnap.value()));

    const std::array<core::Uuid, 4> generated{
        *core::Uuid::parse("25000000-0000-4000-8000-000000000001").value(),
        *core::Uuid::parse("25000000-0000-4000-8000-000000000002").value(),
        *core::Uuid::parse("25000000-0000-4000-8000-000000000003").value(),
        *core::Uuid::parse("25000000-0000-4000-8000-000000000004").value()
    };
    auto next = std::make_shared<std::size_t>(0);
    Session target{[generated, next] {
        Q_ASSERT(*next < generated.size());
        return generated[(*next)++];
    }};

    const auto previousChainId = target.masteringChainState->chain_id();
    const auto previousGainId = target.masteringChainState->gain_instance_id();
    const auto previousEqId = target.masteringChainState->eq_instance_id();

    // Exercise the real ProjectSessionViewModel::openProject coordination path:
    // preserve the conceptual EQ selection while the persisted project materializes
    // a mastering chain with different ModuleInstanceId values.
    target.adapterModel->selectModuleByInstanceId(
        QString::fromStdString(previousEqId.to_string()));
    const auto previousSelectedInstanceId = target.adapterModel->selected_instance_id();
    QCOMPARE(target.adapterModel->selected_index(), 1);

    target.project.openProject(QUrl::fromLocalFile(legacyPath));
    QCOMPARE(target.project.error_message(), QString());

    QCOMPARE(target.masteringChainState->chain_id(), generated[0]);
    QCOMPARE(target.masteringChainState->gain_instance_id().uuid(), generated[1]);
    QCOMPARE(target.masteringChainState->eq_instance_id().uuid(), generated[2]);
    QCOMPARE(target.masteringChainState->compressor_instance_id().uuid(), generated[3]);
    QVERIFY(target.masteringChainState->chain_id() != previousChainId);
    QVERIFY(target.masteringChainState->gain_instance_id() != previousGainId);
    QVERIFY(target.masteringChainState->eq_instance_id() != previousEqId);

    const auto restoredEqInstanceId =
        QString::fromStdString(target.masteringChainState->eq_instance_id().to_string());
    QVERIFY(target.adapterModel->selected_instance_id() != previousSelectedInstanceId);
    QCOMPARE(target.adapterModel->selected_instance_id(), restoredEqInstanceId);
    QVERIFY(target.adapterModel->active_module() != nullptr);
    QCOMPARE(target.adapterModel->active_module()->instance_id(), restoredEqInstanceId);
    QCOMPARE(target.adapterModel->selected_index(), 1);
    QCOMPARE(target.adapterModel->active_module()->type_id(),
             QStringLiteral("rgsml.dsp.parametric-eq"));

    QCOMPARE(target.masteringChainState->gain_parameters().gain_db(), 0.0);
    QVERIFY(!target.gainViewModel->bypass());
    QVERIFY(target.eqViewModel->is_default());
    QVERIFY(!target.eqViewModel->bypass());

    const auto savedLegacyPath = dir.filePath(QStringLiteral("saved_legacy.rgsml"));
    target.project.saveProjectAs(QUrl::fromLocalFile(savedLegacyPath));
    QCOMPARE(target.project.error_message(), QString());

    auto resavedSnap = load_project(savedLegacyPath);
    QVERIFY(resavedSnap);
    const auto& resavedDoc = resavedSnap.value()->document();
    QVERIFY(resavedDoc.pipeline.masteringChainId.has_value());
    QCOMPARE(*resavedDoc.pipeline.masteringChainId, generated[0]);
    QCOMPARE(resavedDoc.chains.size(), std::size_t{1});
    QCOMPARE(resavedDoc.chains[0].chainId, generated[0]);
    QCOMPARE(resavedDoc.chains[0].stage, std::string("MASTER"));
    QCOMPARE(resavedDoc.chains[0].segment, std::string("MANUAL"));
    QCOMPARE(resavedDoc.chains[0].modules.size(), std::size_t{3});
    QCOMPARE(resavedDoc.chains[0].modules[0].instanceId, generated[1]);
    QCOMPARE(resavedDoc.chains[0].modules[0].typeId, std::string("rgsml.dsp.gain"));
    QCOMPARE(resavedDoc.chains[0].modules[1].instanceId, generated[2]);
    QCOMPARE(resavedDoc.chains[0].modules[1].typeId,
             std::string("rgsml.dsp.parametric-eq"));
    QCOMPARE(resavedDoc.chains[0].modules[2].instanceId, generated[3]);
    QCOMPARE(resavedDoc.chains[0].modules[2].typeId,
             std::string("rgsml.dsp.compressor"));

    const auto savedLegacyPath2 = dir.filePath(QStringLiteral("saved_legacy2.rgsml"));
    target.project.saveProjectAs(QUrl::fromLocalFile(savedLegacyPath2));
    QCOMPARE(target.project.error_message(), QString());

    auto resavedSnap2 = load_project(savedLegacyPath2);
    QVERIFY(resavedSnap2);
    const auto& second = resavedSnap2.value()->document();
    QCOMPARE(*second.pipeline.masteringChainId, generated[0]);
    QCOMPARE(second.chains[0].chainId, generated[0]);
    QCOMPARE(second.chains[0].modules[0].instanceId, generated[1]);
    QCOMPARE(second.chains[0].modules[1].instanceId, generated[2]);
    QCOMPARE(second.chains[0].modules[2].instanceId, generated[3]);
}

void ProjectSessionTest::legacy_two_module_gain_eq_migration()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const auto source = wav(dir, QStringLiteral("source.wav"), 0);

    // Build a 2-module Gain + EQ project document manually
    const auto chainId = *core::Uuid::parse("30000000-0000-4000-8000-000000000001").value();
    const auto gainId = *core::Uuid::parse("30000000-0000-4000-8000-000000000010").value();
    const auto eqId = *core::Uuid::parse("30000000-0000-4000-8000-000000000020").value();
    const auto sourceId = *core::Uuid::parse("30000000-0000-4000-8000-000000000090").value();
    const auto projectId = *core::Uuid::parse("30000000-0000-4000-8000-000000000000").value();

    project::ProjectDocument doc;
    doc.projectId = projectId;
    doc.displayName = "legacy_two_module";
    doc.sourceResourceId = sourceId;

    const auto sourceUtf8 = source.toUtf8().toStdString();
    const auto sourceName = QFileInfo{source}.fileName().toUtf8().toStdString();
    const auto providerId = std::string(platform::windows::WindowsResourceReader::provider_id());
    doc.resources.push_back(project::Resource{sourceId, "AUDIO", {
        project::LocatorHint{providerId, sourceUtf8, sourceName}
    }, std::nullopt});

    doc.pipeline.masteringChainId = chainId;
    project::Chain chain;
    chain.chainId = chainId;
    chain.stage = "MASTER";
    chain.segment = "MANUAL";
    chain.revision = 1U;

    auto gainParams = dsp::GainParameters::create(-3.5);
    QVERIFY(gainParams);
    auto gainJson = dsp::encode_gain_parameters_json(*gainParams.value());
    QVERIFY(gainJson);

    project::Module m0;
    m0.instanceId = gainId;
    m0.typeId = "rgsml.dsp.gain";
    m0.enabled = true;
    m0.userBypass = false;
    m0.provenance = "MANUAL";
    m0.owner = "USER";
    m0.linkState = "UNLINKED";
    m0.algorithmVersion = "1.0.0";
    m0.parameterSchemaId = "rgsml.dsp.gain.parameters/1.0.0";
    m0.parameters = *project::OpaqueJsonValue::parse(*gainJson.value()).value();
    chain.modules.push_back(m0);

    auto bandId = *core::Uuid::parse("30000000-0000-0000-0000-000000000001").value();
    auto band = dsp::EqBandParameters::create(bandId, true, dsp::EqFilterType::BELL, dsp::EqRouting::STEREO, dsp::BellPayload{1000.0, 2.0, 1.0});
    QVERIFY(band);
    auto eqParams = dsp::ParametricEqParameters::create({*band.value()});
    QVERIFY(eqParams);
    auto eqJson = dsp::encode_parametric_eq_parameters_json(*eqParams.value());
    QVERIFY(eqJson);

    project::Module m1;
    m1.instanceId = eqId;
    m1.typeId = "rgsml.dsp.parametric-eq";
    m1.enabled = true;
    m1.userBypass = true; // EQ bypassed in legacy doc
    m1.provenance = "MANUAL";
    m1.owner = "USER";
    m1.linkState = "UNLINKED";
    m1.algorithmVersion = "1.0.0";
    m1.parameterSchemaId = "rgsml.dsp.parametric-eq.parameters/1.0.0";
    m1.parameters = *project::OpaqueJsonValue::parse(*eqJson.value()).value();
    chain.modules.push_back(m1);

    doc.chains.push_back(chain);

    auto legacySnap = project::ProjectSnapshot::create(doc);
    QVERIFY(legacySnap);
    const auto legacyPath = dir.filePath(QStringLiteral("legacy_2mod.rgsml"));
    QVERIFY(write_project(legacyPath, *legacySnap.value()));

    const auto compUuid = *core::Uuid::parse("30000000-0000-4000-8000-000000000030").value();
    Session target{[compUuid] { return compUuid; }};

    target.project.openProject(QUrl::fromLocalFile(legacyPath));
    QCOMPARE(target.project.error_message(), QString());

    // Verify Gain & EQ instance IDs and parameters preserved
    QCOMPARE(target.masteringChainState->gain_instance_id().uuid(), gainId);
    QCOMPARE(target.masteringChainState->eq_instance_id().uuid(), eqId);
    QCOMPARE(target.masteringChainState->gain_parameters().gain_db(), -3.5);
    QCOMPARE(target.masteringChainState->parametric_eq_parameters(), *eqParams.value());

    auto gainBypass = target.masteringChainState->is_bypassed(target.masteringChainState->gain_instance_id());
    QVERIFY(gainBypass);
    QVERIFY(!*gainBypass.value());

    auto eqBypass = target.masteringChainState->is_bypassed(target.masteringChainState->eq_instance_id());
    QVERIFY(eqBypass);
    QVERIFY(*eqBypass.value());

    // Verify Compressor instance created with default parameters & user bypass = true
    QCOMPARE(target.masteringChainState->compressor_instance_id().uuid(), compUuid);
    QVERIFY(target.masteringChainState->compressor_parameters() == *dsp::CompressorParameters::create_default().value());

    auto compBypass = target.masteringChainState->is_bypassed(target.masteringChainState->compressor_instance_id());
    QVERIFY(compBypass);
    QVERIFY(*compBypass.value()); // Must be user-bypassed!

    // Save As and verify 3-module roundtrip
    const auto resavedPath = dir.filePath(QStringLiteral("migrated_3mod.rgsml"));
    target.project.saveProjectAs(QUrl::fromLocalFile(resavedPath));
    QCOMPARE(target.project.error_message(), QString());

    auto resavedSnap = load_project(resavedPath);
    QVERIFY(resavedSnap);
    const auto& resavedDoc = resavedSnap.value()->document();
    QCOMPARE(resavedDoc.chains[0].modules.size(), std::size_t{3});
    QCOMPARE(resavedDoc.chains[0].modules[0].instanceId, gainId);
    QCOMPARE(resavedDoc.chains[0].modules[1].instanceId, eqId);
    QCOMPARE(resavedDoc.chains[0].modules[2].instanceId, compUuid);
    QVERIFY(resavedDoc.chains[0].modules[2].userBypass);
}

void ProjectSessionTest::future_opaque_preservation_and_non_degraded_b4()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const auto source = wav(dir, QStringLiteral("source.wav"), 0);

    Session session;
    session.source.selectSource(QUrl::fromLocalFile(source));
    const auto b4Path = dir.filePath(QStringLiteral("normal_b4.rgsml"));
    session.project.saveProjectAs(QUrl::fromLocalFile(b4Path));
    QCOMPARE(session.project.error_message(), QString());

    Session targetNormal;
    targetNormal.project.openProject(QUrl::fromLocalFile(b4Path));
    QCOMPARE(targetNormal.project.error_message(), QString());
    QVERIFY(!targetNormal.project.degraded());

    auto snap = load_project(b4Path);
    QVERIFY(snap);
    auto doc = snap.value()->document();
    doc.extensions = *project::OpaqueJsonValue::parse("{\"opaque_future\":123}").value();

    auto futureSnap = project::ProjectSnapshot::create(doc);
    QVERIFY(futureSnap);
    const auto futurePath = dir.filePath(QStringLiteral("future_b4.rgsml"));
    QVERIFY(write_project(futurePath, *futureSnap.value()));

    Session targetFuture;
    targetFuture.project.openProject(QUrl::fromLocalFile(futurePath));
    QCOMPARE(targetFuture.project.error_message(), QString());
    QVERIFY(targetFuture.project.degraded());
    QCOMPARE(targetFuture.masteringChainState->chain_id(), session.chainId);

    const auto preservedPath = dir.filePath(QStringLiteral("future_preserved.rgsml"));
    targetFuture.project.saveProjectAs(QUrl::fromLocalFile(preservedPath));
    QCOMPARE(targetFuture.project.error_message(), QString());
    auto preserved = load_project(preservedPath);
    QVERIFY(preserved);
    QCOMPARE(preserved.value()->document().extensions.canonical_utf8(),
             doc.extensions.canonical_utf8());
    QVERIFY(preserved.value()->document().pipeline.masteringChainId.has_value());
    QCOMPARE(*preserved.value()->document().pipeline.masteringChainId, session.chainId);
}

void ProjectSessionTest::source_reset_vs_project_open()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const auto source1 = wav(dir, QStringLiteral("s1.wav"), 0);
    const auto source2 = wav(dir, QStringLiteral("s2.wav"), 1);

    Session session;
    session.source.selectSource(QUrl::fromLocalFile(source1));

    QVERIFY(session.gainViewModel->setGainDb(5.0));
    QVERIFY(session.gainViewModel->can_undo());
    auto bandId = core::Uuid::parse("26000000-0000-0000-0000-000000000001");
    QVERIFY(bandId);
    auto band = dsp::EqBandParameters::create(*bandId.value(), true,
        dsp::EqFilterType::BELL, dsp::EqRouting::SIDE,
        dsp::BellPayload{1400.0, -2.0, 1.4});
    QVERIFY(band);
    auto persistedEq = dsp::ParametricEqParameters::create({*band.value()});
    QVERIFY(persistedEq);
    QVERIFY(session.masteringChainState->set_parametric_eq_parameters(*persistedEq.value()));
    session.eqViewModel->refreshFromAuthority();

    const auto projectPath = dir.filePath(QStringLiteral("project.rgsml"));
    session.project.saveProjectAs(QUrl::fromLocalFile(projectPath));
    QCOMPARE(session.project.error_message(), QString());

    session.source.selectSource(QUrl::fromLocalFile(source2));
    QCOMPARE(session.gainViewModel->gain_db(), 0.0);
    QVERIFY(!session.gainViewModel->can_undo());
    QVERIFY(!session.gainViewModel->can_redo());
    QVERIFY(session.eqViewModel->is_default());
    QVERIFY(!session.gainViewModel->bypass());
    QVERIFY(!session.eqViewModel->bypass());

    Session openedSession;
    openedSession.project.openProject(QUrl::fromLocalFile(projectPath));
    QCOMPARE(openedSession.project.error_message(), QString());
    QCOMPARE(openedSession.gainViewModel->gain_db(), 5.0);
    QVERIFY(!openedSession.gainViewModel->can_undo());
    QVERIFY(!openedSession.gainViewModel->can_redo());
    QCOMPARE(openedSession.masteringChainState->parametric_eq_parameters(),
             *persistedEq.value());
    QCOMPARE(openedSession.eqViewModel->band_count(), 1);
    QCOMPARE(openedSession.eqViewModel->selected_band_id(),
             QString::fromStdString(bandId.value()->to_string()));
}


void ProjectSessionTest::product_manual_match_dsps_project_roundtrip()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const auto source=wav(dir,QStringLiteral("manual-match-source.wav"),31);
    QVERIFY(!source.isEmpty());
    const auto uuid=[](const char* s){return *core::Uuid::parse(s).value();};
    const auto id=[&](const char* s){return *dsp::ModuleInstanceId::from_uuid(uuid(s)).value();};
    const auto stereo=id("73110000-0000-4000-8000-000000000015");
    const auto dynamic=id("73110000-0000-4000-8000-000000000016");
    const auto transient=id("73110000-0000-4000-8000-000000000017");
    dsp::DynamicEqBandSpec spec;
    spec.band_id=uuid("73110000-0000-4000-8000-000000000021");
    spec.control.threshold_dbfs=-47.5;
    spec.control.range_db=-3.0;
    auto band=dsp::DynamicEqBandParameters::create(spec);QVERIFY(band);
    auto de=dsp::DynamicEqParameters::create({*band.value()});QVERIFY(de);
    auto ts=dsp::TransientShaperParameters::create(3.5,-2.0);QVERIFY(ts);
    const auto enable=[&](Session& session){
        auto base=dsp::ModuleRegistry::create_dsp_package_v1();
        if(!base)return false;
        auto c01=dsp::ModuleRegistry::with_dynamic_eq_offline(std::move(*base.value()));
        if(!c01)return false;
        auto c00=dsp::ModuleRegistry::with_transient_shaper_offline(std::move(*c01.value()));
        if(!c00)return false;
        auto original=app::MasteringChainState::create_product_default(*c00.value(),
            session.chainId,session.gainId,session.eqId,session.compId,stereo);
        if(!original)return false;
        auto extended=app::MasteringChainState::with_manual_match_dsps(
            std::move(*original.value()),dynamic,*de.value(),transient,*ts.value());
        if(!extended)return false;
        session.masteringChainState->adopt_chain_after_authorized_project_open(std::move(*extended.value()));
        session.adapterModel->refreshFromAuthority();
        return session.masteringChainState->module_count()==6U;
    };
    Session legacy;
    legacy.source.selectSource(QUrl::fromLocalFile(source));
    const auto legacyPath=dir.filePath(QStringLiteral("legacy.rgsml"));
    legacy.project.saveProjectAs(QUrl::fromLocalFile(legacyPath));
    QVERIFY2(QFileInfo::exists(legacyPath),legacy.project.error_message().toUtf8().constData());
    Session author;QVERIFY(enable(author));
    author.source.selectSource(QUrl::fromLocalFile(source));
    QVERIFY(author.masteringChainState->set_user_bypass(dynamic,false));
    const auto expected=author.masteringChainState->execution_bindings();
    const auto revision=author.masteringChainState->chain().revision();
    const auto path=dir.filePath(QStringLiteral("manual-match.rgsml"));
    author.project.saveProjectAs(QUrl::fromLocalFile(path));
    QVERIFY2(QFileInfo::exists(path),author.project.error_message().toUtf8().constData());
    auto saved=load_project(path);QVERIFY(saved);
    QCOMPARE(saved.value()->document().chains.front().modules.size(),std::size_t{6});
    legacy.project.openProject(QUrl::fromLocalFile(path));
    QVERIFY(!legacy.project.error_message().isEmpty());
    QCOMPARE(legacy.masteringChainState->module_count(),std::size_t{3});
    Session reopened;QVERIFY(enable(reopened));
    // Opening an older project retains factory capability but does not
    // insert new DSPs or change the persisted chain's sound.
    reopened.project.openProject(QUrl::fromLocalFile(legacyPath));
    QVERIFY2(reopened.project.error_message().isEmpty(),reopened.project.error_message().toUtf8().constData());
    QCOMPARE(reopened.masteringChainState->module_count(),std::size_t{3});
    QVERIFY(reopened.masteringChainState->registry_snapshot()->has_factory("rgsml.dsp.dynamic-eq"));
    reopened.project.openProject(QUrl::fromLocalFile(path));
    QVERIFY2(reopened.project.error_message().isEmpty(),reopened.project.error_message().toUtf8().constData());
    QVERIFY(!reopened.project.degraded());
    QCOMPARE(reopened.masteringChainState->chain().revision(),revision);
    QVERIFY(reopened.masteringChainState->execution_bindings()==expected);
    QVERIFY(!*reopened.masteringChainState->is_bypassed(dynamic).value());
    QVERIFY(*reopened.masteringChainState->is_bypassed(transient).value());
    const auto againPath=dir.filePath(QStringLiteral("manual-match-again.rgsml"));
    reopened.project.saveProjectAs(QUrl::fromLocalFile(againPath));
    QVERIFY2(QFileInfo::exists(againPath),reopened.project.error_message().toUtf8().constData());
    auto again=load_project(againPath);QVERIFY(again);
    const auto& a=saved.value()->document().chains.front();
    const auto& b=again.value()->document().chains.front();
    QCOMPARE(a.chainId,b.chainId);
    QCOMPARE(a.revision,b.revision);
    QCOMPARE(a.modules.size(),b.modules.size());
    for(std::size_t i=0;i<a.modules.size();++i){
        QCOMPARE(a.modules[i].instanceId,b.modules[i].instanceId);
        QCOMPARE(a.modules[i].typeId,b.modules[i].typeId);
        QCOMPARE(a.modules[i].userBypass,b.modules[i].userBypass);
        QCOMPARE(a.modules[i].parameters.canonical_utf8(),b.modules[i].parameters.canonical_utf8());
    }
    auto corrupt=saved.value()->document();
    corrupt.chains.front().modules[2].parameters=*project::OpaqueJsonValue::parse("{}").value();
    auto bad=project::ProjectSnapshot::create(corrupt);QVERIFY(bad);
    const auto badPath=dir.filePath(QStringLiteral("invalid-match.rgsml"));
    QVERIFY(write_project(badPath,*bad.value()));
    reopened.project.openProject(QUrl::fromLocalFile(badPath));
    QVERIFY(!reopened.project.error_message().isEmpty());
    QCOMPARE(reopened.masteringChainState->chain().revision(),revision);
    QVERIFY(reopened.masteringChainState->execution_bindings()==expected);
}

void ProjectSessionTest::product_manual_match_transfer_transaction_data()
{
    QTest::addColumn<std::uint32_t>("sampleRateHz");
    QTest::newRow("44k1")<<std::uint32_t{44100};
    QTest::newRow("48k")<<std::uint32_t{48000};
    QTest::newRow("88k2")<<std::uint32_t{88200};
    QTest::newRow("96k")<<std::uint32_t{96000};
    QTest::newRow("176k4")<<std::uint32_t{176400};
    QTest::newRow("192k")<<std::uint32_t{192000};
}

void ProjectSessionTest::product_manual_match_transfer_transaction()
{
    QFETCH(std::uint32_t,sampleRateHz);
    namespace a=app::l3_automatch;
    namespace m=a::m12_frozen;
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const auto source=stereo_wav_for_m22(dir,QStringLiteral("transfer-source.wav"),sampleRateHz,2048U);
    const auto reference=stereo_wav_for_m22(dir,QStringLiteral("transfer-reference.wav"),sampleRateHz,2048U);
    QVERIFY(!source.isEmpty()&&!reference.isEmpty());
    const auto uuid=[](const char* s){return *core::Uuid::parse(s).value();};
    const auto id=[&](const char* s){return *dsp::ModuleInstanceId::from_uuid(uuid(s)).value();};
    const auto stereo=id("73120000-0000-4000-8000-000000000015");
    const auto dynamic=id("73120000-0000-4000-8000-000000000016");
    const auto transient=id("73120000-0000-4000-8000-000000000017");
    const auto linkedTransient=id("73120000-0000-4000-8000-000000000031");
    const auto linkedDynamic=id("73120000-0000-4000-8000-000000000032");
    const auto de=dsp::DynamicEqParameters::create_default(uuid("73120000-0000-4000-8000-000000000021"));
    const auto ts=dsp::TransientShaperParameters::create_default();
    const auto winner=dsp::TransientShaperParameters::create(3.0,-2.0);
    QVERIFY(de&&ts&&winner);
    const auto enable=[&](Session& session){
        auto base=dsp::ModuleRegistry::create_dsp_package_v1();
        if(!base)return false;
        auto c01=dsp::ModuleRegistry::with_dynamic_eq_offline(std::move(*base.value()));
        if(!c01)return false;
        auto c00=dsp::ModuleRegistry::with_transient_shaper_offline(std::move(*c01.value()));
        if(!c00)return false;
        auto original=app::MasteringChainState::create_product_default(*c00.value(),
            session.chainId,session.gainId,session.eqId,session.compId,stereo);
        if(!original)return false;
        auto extended=app::MasteringChainState::with_manual_match_dsps(
            std::move(*original.value()),dynamic,*de.value(),transient,*ts.value());
        if(!extended)return false;
        session.masteringChainState->adopt_chain_after_authorized_project_open(std::move(*extended.value()));
        session.adapterModel->refreshFromAuthority();
        return session.masteringChainState->module_count()==6U;
    };
    const auto acquire=[](bool& busy)->core::Result<std::shared_ptr<const void>> {
        using R=core::Result<std::shared_ptr<const void>>;
        if(busy)return R::failure(core::Error{core::ErrorCode::InvalidState,"TRANSFER_TEST_BUSY"});
        busy=true;
        return R::success(std::shared_ptr<const void>{new int{1},[&busy](const void* p){
            delete static_cast<const int*>(p);busy=false;}});
    };
    bool busy=false;
    std::shared_ptr<const render::RenderResult> processed;
    Session author;
    QVERIFY(enable(author));
    author.previewController->set_snapshot_provider([&author]{return author.selector.prepared_realization_snapshot();});
    author.previewController->set_publisher([&processed](render::RenderResult result){
        processed=std::make_shared<const render::RenderResult>(std::move(result));
        return core::Status::success();});
    author.previewController->set_accepted_processed_provider([&processed]{return processed;});
    author.source.selectSource(QUrl::fromLocalFile(source));
    author.gold.selectGold(QUrl::fromLocalFile(reference));
    const auto beforePath=dir.filePath(QStringLiteral("transfer-before.rgsml"));
    author.project.saveProjectAs(QUrl::fromLocalFile(beforePath));
    QVERIFY2(QFileInfo::exists(beforePath),author.project.error_message().toUtf8().constData());
    auto before=load_project(beforePath);
    QVERIFY(before);
    const auto registry=author.masteringChainState->registry_snapshot();
    const auto prepared=author.selector.prepared_realization_snapshot();
    QVERIFY(registry&&prepared);
    const auto bindings=author.masteringChainState->execution_bindings();
    QVERIFY(*author.masteringChainState->is_bypassed(transient).value());
    QVERIFY(*author.masteringChainState->is_bypassed(dynamic).value());
    const m::AcceptedPlanAndOwner plan{
        uuid("73120000-0000-4000-8000-000000000041"),
        uuid("73120000-0000-4000-8000-000000000042"),
        "transfer-plan","transfer-winner","transfer-protected","transfer-scope",
        1U,true,true,true,false};
    const std::vector<m::ExactLinkedNode> nodes{
        {linkedTransient,uuid("73120000-0000-4000-8000-000000000051"),
            "rgsml.dsp.transient-shaper",*winner.value()},
        {linkedDynamic,uuid("73120000-0000-4000-8000-000000000052"),
            "rgsml.dsp.dynamic-eq",*de.value()}};
    auto staged=m::stage_exact_m12_native_ref_linked(
        plan,author.masteringChainState->chain(),bindings,registry,nodes);
    QVERIFY(staged);
    const auto chain=uuid("73120000-0000-4000-8000-000000000061");
    auto carrier=m::encode_exact_ref_linked_project_carrier(*staged.value(),chain);
    QVERIFY(carrier);
    const auto& doc=before.value()->document();
    const m::M12ProjectTransactionExpected expected{doc.sourceResourceId,
        *doc.references.activeReferenceId,*doc.pipeline.masteringChainId,doc.chains.front(),
        std::nullopt,true,true};
    auto draft=m::prepare_exact_m12_project_transaction(*before.value(),*carrier.value(),*staged.value(),expected);
    QVERIFY(draft);
    author.project.set_private_m18_project_open_batch_begin([&]{return acquire(busy);});
    author.project.set_private_m18_project_save_batch_begin([&]{return acquire(busy);});
    auto accepted=author.project.apply_private_m12_materialization(*draft.value(),registry,prepared);
    QVERIFY2(accepted,accepted.error()?accepted.error()->message().c_str():"");
    const auto priorTicket=author.previewController->private_m12_product_preview_ticket();
    const auto frozen=author.project.capture_private_manual_match_transfer(linkedTransient.uuid());
    QVERIFY2(frozen,frozen.error()?frozen.error()->message().c_str():"");
    auto rendered=a::ManualMatchTransferAudition::create(
        *frozen.value(),*core::FrameCount::create(4096).value());
    QVERIFY2(rendered,rendered.error()?rendered.error()->message().c_str():"");
    auto audition=std::make_shared<const a::ManualMatchTransferAudition>(std::move(*rendered.value()));
    const a::ManualMatchTransferConfirmation confirmation{
        audition->capture().product_epoch,audition->capture().project.identity.sha256};
    QVERIFY(author.project.private_manual_match_transfer_still_current(audition->capture()));
    const auto oldProcessed=author.selector.processed_realization_snapshot();
    const auto oldProcessedId=author.selector.processed_realization_id();
    const auto candidatePcm=std::shared_ptr<const render::RenderResult>(audition,&audition->rendered());
    QVERIFY(author.selector.switch_to(app::AuditionTarget::PREPARED));
    QVERIFY(!author.selector.begin_private_transfer_audition(candidatePcm,{}));
    QVERIFY(author.selector.begin_private_transfer_audition(candidatePcm,prepared));
    QVERIFY(author.selector.private_transfer_audition_active());
    QVERIFY(!author.selector.active_target());
    QVERIFY(!author.selector.source_playhead_visible());
    QVERIFY(!author.transport.linked_activity_source_rate());
    QVERIFY(author.transport.is_playing());
    QVERIFY(author.selector.processed_realization_snapshot()==oldProcessed);
    QVERIFY(author.selector.processed_realization_id()==oldProcessedId);
    QVERIFY(!author.selector.capture_terminal_activation_intent());
    QVERIFY(!author.selector.authorize_offline_processed_for_final_master());
    QVERIFY(author.selector.end_private_transfer_audition());
    QVERIFY(!author.selector.private_transfer_audition_active());
    QVERIFY(author.selector.active_target()==app::AuditionTarget::PREPARED);
    QVERIFY(!author.transport.is_playing());
    QVERIFY(author.selector.begin_private_transfer_audition(candidatePcm,prepared));
    QVERIFY(author.selector.switch_to(app::AuditionTarget::PREPARED));
    QVERIFY(!author.selector.private_transfer_audition_active());
    QVERIFY(author.project.private_manual_match_transfer_still_current(audition->capture()));
    QVERIFY(!author.project.apply_private_manual_match_transfer(audition,{}));
    busy=true;
    QVERIFY(!author.project.apply_private_manual_match_transfer(audition,confirmation));
    busy=false;
    QVERIFY(author.previewController->private_m12_product_preview_ticket()==priorTicket);
    QVERIFY(author.masteringChainState->execution_bindings()==bindings);
    auto applied=author.project.apply_private_manual_match_transfer(audition,confirmation);
    QVERIFY2(applied,applied.error()?applied.error()->message().c_str():"");
    QVERIFY(!busy);
    QVERIFY(!author.previewController->private_m12_product_preview_ticket());
    const auto transferred=author.previewController->private_manual_transfer_preview_ticket();
    QVERIFY(transferred);
    const auto remaining=a::inspect_current_linked_editors(
        *author.previewController,*author.masteringChainState);
    QVERIFY(remaining);
    QCOMPARE(remaining->size(),std::size_t{1});
    QVERIFY(remaining->front().instance.instance_id()==linkedDynamic);
    QVERIFY(remaining->front().instance.active());
    QVERIFY(app::DspModuleAdapter::linked_match_type_active(
        author.previewController.get(),"rgsml.dsp.dynamic-eq"));
    QVERIFY(!app::DspModuleAdapter::linked_match_type_active(
        author.previewController.get(),"rgsml.dsp.transient-shaper"));
    QVERIFY(remaining->front().provisional_owner==transferred);
    QVERIFY(!remaining->front().exact_owner);
    QVERIFY(!remaining->front().activity_authorized());
    const auto projected=a::project_linked_editor_parameters(remaining->front());
    QVERIFY(!projected.isEmpty());
    QVERIFY(!projected.value(QStringLiteral("manualEditable")).toBool());
    a::LinkedDspModuleAdapter remainingAdapter(
        remaining->front(),*author.previewController,*author.masteringChainState,
        QStringLiteral("Mastering"));
    QVERIFY(remainingAdapter.linked_read_only());
    QVERIFY(remainingAdapter.configuration_state().contains(QStringLiteral("Not verified")));
    QVERIFY(!*author.masteringChainState->is_bypassed(transient).value());
    QVERIFY(*author.masteringChainState->transient_shaper_parameters()==*winner.value());
    QVERIFY(*author.masteringChainState->is_bypassed(dynamic).value());
    QVERIFY(author.project.can_save_project());
    QVERIFY(!author.project.capture_private_m13_fresh_postmaterialization_probe(0.0));
    QVERIFY(!author.project.private_manual_match_transfer_still_current(audition->capture()));
    const auto provisionalBindings=author.masteringChainState->execution_bindings();
    const auto provisionalRevision=author.masteringChainState->chain().revision();
    const auto premature=dsp::TransientShaperParameters::create(5.0,-3.0);
    QVERIFY(premature);
    QVERIFY(!author.masteringChainState->set_transient_shaper_parameters(*premature.value()));
    QVERIFY(!author.masteringChainState->set_user_bypass(dynamic,false));
    QVERIFY(!author.masteringChainState->set_gain_parameters(*dsp::GainParameters::create(-3.0).value()));
    QCOMPARE(author.masteringChainState->chain().revision(),provisionalRevision);
    QVERIFY(author.masteringChainState->execution_bindings()==provisionalBindings);
    QVERIFY(author.project.can_save_project());
    app::ManualTransientShaperModuleAdapter provisionalEditor(
        author.masteringChainState.get(),author.previewController.get(),QStringLiteral("Mastering"));
    QVERIFY(provisionalEditor.manual_editable());
    QVERIFY(provisionalEditor.reset_supported());
    QVERIFY(provisionalEditor.bypass_supported());
    busy=true;
    QVERIFY(!provisionalEditor.setAttackAmountDb(7.0));
    busy=false;
    QVERIFY(author.masteringChainState->execution_bindings()==provisionalBindings);
    QVERIFY(author.project.can_undo_private_manual_match_transfer());
    QVERIFY(!author.project.can_redo_private_manual_match_transfer());
    QVERIFY(author.project.undo_private_manual_match_transfer());
    QVERIFY(author.previewController->private_m12_product_preview_ticket()==priorTicket);
    QVERIFY(author.masteringChainState->execution_bindings()==bindings);
    QVERIFY(remainingAdapter.has_error());
    QVERIFY(provisionalEditor.manual_editable());
    QVERIFY(author.project.can_redo_private_manual_match_transfer());
    QVERIFY(author.project.redo_private_manual_match_transfer());
    QVERIFY(author.previewController->private_manual_transfer_preview_ticket()==transferred);
    QVERIFY(!author.project.can_redo_private_manual_match_transfer());
    QVERIFY(provisionalEditor.setAttackAmountDb(5.0));
    QVERIFY(provisionalEditor.setSustainAmountDb(-3.0));
    const auto fineTuned=author.previewController->private_manual_transfer_preview_ticket();
    QVERIFY(fineTuned&&fineTuned!=transferred);
    QCOMPARE(author.masteringChainState->transient_shaper_parameters()->attack_amount_db(),5.0);
    QCOMPARE(author.masteringChainState->transient_shaper_parameters()->sustain_amount_db(),-3.0);
    QCOMPARE(author.masteringChainState->chain().revision(),provisionalRevision+2U);
    QVERIFY(author.project.can_undo_private_transferred_manual_edit());
    QVERIFY(!author.project.can_redo_private_transferred_manual_edit());
    QVERIFY(author.project.undo_private_transferred_manual_edit());
    QCOMPARE(author.masteringChainState->transient_shaper_parameters()->attack_amount_db(),5.0);
    QCOMPARE(author.masteringChainState->transient_shaper_parameters()->sustain_amount_db(),-2.0);
    QVERIFY(author.project.undo_private_transferred_manual_edit());
    QVERIFY(author.previewController->private_manual_transfer_preview_ticket()==transferred);
    QVERIFY(author.masteringChainState->execution_bindings()==provisionalBindings);
    QVERIFY(author.project.can_undo_private_manual_match_transfer());
    QVERIFY(author.project.undo_private_manual_match_transfer());
    QVERIFY(author.previewController->private_m12_product_preview_ticket()==priorTicket);
    QVERIFY(!author.project.can_redo_private_transferred_manual_edit());
    QVERIFY(author.project.redo_private_manual_match_transfer());
    QVERIFY(author.project.redo_private_transferred_manual_edit());
    QVERIFY(author.project.redo_private_transferred_manual_edit());
    QVERIFY(author.previewController->private_manual_transfer_preview_ticket()==fineTuned);
    QVERIFY(!author.project.can_redo_private_transferred_manual_edit());
    provisionalEditor.setBypass(true);
    QVERIFY(provisionalEditor.bypass());
    QVERIFY(!author.previewController->private_m12_product_preview_ticket());
    QVERIFY(author.project.can_undo_private_transferred_manual_edit());
    QVERIFY(author.project.undo_private_transferred_manual_edit());
    QVERIFY(!provisionalEditor.bypass());
    QVERIFY(author.previewController->private_manual_transfer_preview_ticket()==fineTuned);
    QVERIFY(author.project.redo_private_transferred_manual_edit());
    QVERIFY(provisionalEditor.bypass());
    QVERIFY(author.project.undo_private_transferred_manual_edit());
    QVERIFY(!provisionalEditor.bypass());
    QVERIFY(author.previewController->private_manual_transfer_preview_ticket()==fineTuned);
    QVERIFY(author.project.can_save_project());
    QVERIFY(!author.project.capture_private_m13_fresh_postmaterialization_probe(0.0));
    QVERIFY(!author.project.apply_private_transferred_manual_parameter_edit(dynamic,*de.value()));
    QTRY_COMPARE_WITH_TIMEOUT(author.previewController->preview_status(),QStringLiteral("READY"),10000);
    QVERIFY(processed);
    // Provisional transfer telemetry is genuine PCM evidence, not M13
    // certification or an accepted-plan receipt borrowed from the old graph.
    const auto& transferredActivity=processed->linked_activity_sidecar();
    QVERIFY(transferredActivity&&transferredActivity->capture&&transferredActivity->capture->sealed());
    QCOMPARE(transferredActivity->exact_plan_checksum,std::string(render::linked_activity::kTransferPreviewActivityIdentity));
    QVERIFY(!transferredActivity->capture->transient_history(transient).empty());
    QVERIFY(transferredActivity->capture->transient_history(linkedTransient).empty());
    QVERIFY(!transferredActivity->capture->dynamic_history(linkedDynamic).empty());
    QVERIFY(transferredActivity->capture->dynamic_history(dynamic).empty());
    const QVariantList transferAmounts{72,0,84,96,55};
    QVERIFY(author.project.setAutoMatchAmounts(transferAmounts));
    QVERIFY(author.project.can_save_project());
    const auto savedPath=dir.filePath(QStringLiteral("transfer-after.rgsml"));
    author.project.saveProjectAs(QUrl::fromLocalFile(savedPath));
    QVERIFY2(QFileInfo::exists(savedPath),author.project.error_message().toUtf8().constData());
    auto saved=load_project(savedPath);
    QVERIFY(saved);
    auto expectedTransferDoc=fineTuned->project_state().document();
    const auto transferExtension=app::l3_automatch::with_project_amounts(expectedTransferDoc.extensions,
        app::l3_automatch::ProjectAmounts{72,0,84,96,55});
    QVERIFY(transferExtension);
    expectedTransferDoc.extensions=*transferExtension.value();
    const auto expectedTransferArchive=project::ProjectSnapshot::create(std::move(expectedTransferDoc),
        fineTuned->project_state().optional_entries());
    QVERIFY(expectedTransferArchive&&m::m12_exact_project_snapshot_equal(*expectedTransferArchive.value(),*saved.value()));
    QVERIFY(!transferred->matches_project(*saved.value()));
    QVERIFY(!m::decode_exact_m12_ref_linked_product_state(saved.value()->document(),registry));
    bool reopenBusy=false;
    std::shared_ptr<const render::RenderResult> reopenProcessed;
    Session imported;
    QVERIFY(enable(imported));
    imported.previewController->set_snapshot_provider([&imported]{
        return imported.selector.prepared_realization_snapshot();});
    imported.previewController->set_publisher([&reopenProcessed](render::RenderResult result){
        reopenProcessed=std::make_shared<const render::RenderResult>(std::move(result));
        return core::Status::success();});
    imported.previewController->set_accepted_processed_provider([&reopenProcessed]{return reopenProcessed;});
    imported.project.set_private_m18_project_open_batch_begin([&]{return acquire(reopenBusy);});
    imported.project.set_private_m18_project_save_batch_begin([&]{return acquire(reopenBusy);});
    imported.project.openProject(QUrl::fromLocalFile(savedPath));
    QVERIFY2(imported.project.error_message().isEmpty(),imported.project.error_message().toUtf8().constData());
    QVERIFY(!imported.project.degraded());
    QVERIFY(imported.project.can_save_project());
    QVERIFY(!reopenBusy);
    QVERIFY(!imported.previewController->private_m12_product_preview_ticket());
    const auto reopenTicket=imported.previewController->private_manual_transfer_preview_ticket();
    QVERIFY(reopenTicket);
    QVERIFY(reopenTicket->matches_project(*saved.value()));
    QCOMPARE(imported.project.auto_match_amounts(),transferAmounts);
    QVERIFY(!imported.project.private_canonical_clean_route_available());
    QVERIFY(reopenTicket->matches_prepared(imported.selector.prepared_realization_snapshot()));
    QVERIFY(imported.masteringChainState->execution_bindings()==author.masteringChainState->execution_bindings());
    QVERIFY(!imported.project.can_undo_private_manual_match_transfer()); // session-local history
    QVERIFY(!imported.project.capture_private_m13_fresh_postmaterialization_probe(0.0));
    QTRY_COMPARE_WITH_TIMEOUT(imported.previewController->preview_status(),QStringLiteral("READY"),10000);
    QVERIFY(reopenProcessed);
    const auto transferReopenPcm=app::l3_automatch::canonical::compare_pcm(processed->view(),reopenProcessed->view());
    QVERIFY(transferReopenPcm&&transferReopenPcm->bit_identical());
    const auto& reopenedActivity=reopenProcessed->linked_activity_sidecar();
    QVERIFY(reopenedActivity&&reopenedActivity->capture&&reopenedActivity->capture->sealed());
    QCOMPARE(reopenedActivity->exact_plan_checksum,std::string(render::linked_activity::kTransferPreviewActivityIdentity));
    QVERIFY(!reopenedActivity->capture->transient_history(transient).empty());
    QVERIFY(reopenedActivity->capture->transient_history(linkedTransient).empty());
    QVERIFY(!reopenedActivity->capture->dynamic_history(linkedDynamic).empty());
    QVERIFY(reopenedActivity->capture->dynamic_history(dynamic).empty());
    const auto reopenedPath=dir.filePath(QStringLiteral("transfer-after-reopened.rgsml"));
    imported.project.saveProjectAs(QUrl::fromLocalFile(reopenedPath));
    QVERIFY2(QFileInfo::exists(reopenedPath),imported.project.error_message().toUtf8().constData());
    auto reopened=load_project(reopenedPath);
    QVERIFY(reopened&&reopenTicket->matches_project(*reopened.value()));
    auto tampered=saved.value()->document();
    auto metadata=QJsonDocument::fromJson(QByteArray::fromStdString(
        tampered.referenceMatch.canonical_utf8())).object();
    auto record=metadata.value(QStringLiteral("manualTransferCandidate")).toObject();
    record.insert(QStringLiteral("identitySha256"),QString(64,QLatin1Char('0')));
    metadata.insert(QStringLiteral("manualTransferCandidate"),record);
    auto corrupt=project::OpaqueJsonValue::parse(
        QJsonDocument(metadata).toJson(QJsonDocument::Compact).toStdString());
    QVERIFY(corrupt);
    tampered.referenceMatch=*corrupt.value();
    auto bad=project::ProjectSnapshot::create(tampered);
    QVERIFY(bad);
    const auto badPath=dir.filePath(QStringLiteral("transfer-invalid.rgsml"));
    QVERIFY(write_project(badPath,*bad.value()));
    imported.project.openProject(QUrl::fromLocalFile(badPath));
    QVERIFY(!imported.project.error_message().isEmpty());
    QVERIFY(imported.previewController->private_manual_transfer_preview_ticket()==reopenTicket);
    QVERIFY(imported.masteringChainState->execution_bindings()==author.masteringChainState->execution_bindings());

}

void ProjectSessionTest::all_expanded_ordinary_editor_families_archive_roundtrip()
{
    namespace can=app::l3_automatch::canonical;
    QTemporaryDir dir;QVERIFY(dir.isValid());
    const auto source=wav(dir,QStringLiteral("expanded-all-families.wav"),43);
    QVERIFY(!source.isEmpty());
    const auto uuid=[](const char* s){return *core::Uuid::parse(s).value();};
    const auto id=[&](const char* s){return *dsp::ModuleInstanceId::from_uuid(uuid(s)).value();};
    const auto stereo=id("de200000-0000-4000-8000-000000000001");
    const auto dynamic=id("de200000-0000-4000-8000-000000000002");
    const auto transient=id("de200000-0000-4000-8000-000000000003");
    const auto extraDE=id("de200000-0000-4000-8000-000000000004");
    const auto extraTS=id("de200000-0000-4000-8000-000000000005");
    const auto extraComp=id("de200000-0000-4000-8000-000000000006");
    const auto extraStereo=id("de200000-0000-4000-8000-000000000007");
    const auto extraGain=id("de200000-0000-4000-8000-000000000008");
    const auto extraEQ=id("de200000-0000-4000-8000-000000000009");
    const auto bandId=uuid("de200000-0000-4000-8000-000000000010");
    const auto extraBand=uuid("de200000-0000-4000-8000-000000000011");
    const auto peqBand=uuid("de200000-0000-4000-8000-000000000012");
    const auto native=id("de200000-0000-4000-8000-000000000013");
    std::vector<core::Uuid> nativeIds;
    for(std::size_t i=0;i<32U;++i){
        core::Uuid::Bytes bytes{};bytes[0]=0xde;bytes[1]=0x20;bytes[6]=0x40;bytes[8]=0x80;
        bytes[14]=1;bytes[15]=static_cast<std::uint8_t>(i+1U);
        nativeIds.emplace_back(bytes);
    }
    const auto neutral=dsp::native_mbeq_neutral(nativeIds);QVERIFY(neutral);
    const auto de=dsp::DynamicEqParameters::create_default(bandId);
    const auto de2=dsp::DynamicEqParameters::create_default(extraBand);
    const auto ts=dsp::TransientShaperParameters::create(3.0,-2.0);
    const auto cp=dsp::CompressorParameters::create_default();
    const auto sm=dsp::StereoMsParameters::create_default();
    const auto gain=dsp::GainParameters::create(2.0);
    const auto band=dsp::EqBandParameters::create(peqBand,true,dsp::EqFilterType::BELL,
        dsp::EqRouting::STEREO,dsp::BellPayload{1200.0,2.0,0.707});
    QVERIFY(de&&de2&&ts&&cp&&sm&&gain&&band);
    const auto eq=dsp::ParametricEqParameters::create({*band.value()});QVERIFY(eq);
    const auto enable=[&](Session& s){
        auto base=dsp::ModuleRegistry::create_dsp_package_v1();if(!base)return false;
        auto c01=dsp::ModuleRegistry::with_dynamic_eq_offline(std::move(*base.value()));if(!c01)return false;
        auto c00=dsp::ModuleRegistry::with_transient_shaper_offline(std::move(*c01.value()));if(!c00)return false;
        auto mb=dsp::ModuleRegistry::with_multiband_eq(*c00.value());if(!mb)return false;
        auto p=app::MasteringChainState::create_product_default(*mb.value(),s.chainId,s.gainId,s.eqId,s.compId,stereo);
        if(!p)return false;
        auto all=app::MasteringChainState::with_manual_match_dsps(std::move(*p.value()),dynamic,*de.value(),transient,*ts.value());
        if(!all)return false;
        auto nativeState=app::MasteringChainState::with_native_mbeq(std::move(*all.value()),native,*neutral.value());
        if(!nativeState)return false;
        s.masteringChainState->adopt_chain_after_authorized_project_open(std::move(*nativeState.value()));
        s.adapterModel->refreshFromAuthority();
        return true;
    };
    Session author({},true);QVERIFY(enable(author));
    author.source.selectSource(QUrl::fromLocalFile(source));QVERIFY(author.source.has_source());
    auto& state=*author.masteringChainState;
    auto customBands=neutral.value()->bands();
    const auto customBand=dsp::EqBandParameters::create(nativeIds[10],true,dsp::EqFilterType::BELL,
        dsp::EqRouting::STEREO,dsp::BellPayload{500.0,2.0,1.0});QVERIFY(customBand);
    customBands[10]=*customBand.value();
    const auto custom=dsp::MultiBandEqParameters::create(customBands);QVERIFY(custom);
    QVERIFY(state.set_instance_parameters(native,*custom.value()));
    QVERIFY(state.native_mbeq_instance_id()==native);
    QVERIFY(!state.is_removable_ordinary_addition(native));
    const auto original=state.execution_bindings();
    const std::vector<can::OrdinaryAddition> additions{
        {2U,extraEQ,"rgsml.dsp.parametric-eq",*eq.value()},
        {3U,extraDE,"rgsml.dsp.dynamic-eq",*de2.value()},
        {4U,extraTS,"rgsml.dsp.transient-shaper",*ts.value()},
        {5U,extraComp,"rgsml.dsp.compressor",*cp.value()},
        {6U,extraStereo,"rgsml.dsp.stereo-ms",*sm.value()},
        {6U,extraGain,"rgsml.dsp.gain",*gain.value()}};
    const auto staged=can::stage_ordinary_additions(state.registry_snapshot(),state.chain(),original,additions);
    QVERIFY(staged);
    auto expanded=state.prepare_ordinary_additions_state(staged->chain,staged->bindings);QVERIFY(expanded);
    QVERIFY(author.adapterModel->supports_expanded_ordinary_editors(*expanded.value(),author.previewController.get()));
    state.adopt_chain_after_authorized_project_open(std::move(*expanded.value()));
    author.adapterModel->refreshFromAuthority();
    QCOMPARE(state.module_count(),std::size_t{13});
    for(const auto& add:additions)QVERIFY(state.set_user_bypass(add.instance,true));
    const auto expected=state.execution_bindings();
    const auto first=dir.filePath(QStringLiteral("expanded-all-first.rgsml"));
    author.project.saveProjectAs(QUrl::fromLocalFile(first));
    QVERIFY2(QFileInfo::exists(first),qPrintable(author.project.error_message()));
    const auto disk=load_project(first);QVERIFY(disk);
    Session reopened({},true);QVERIFY(enable(reopened));
    reopened.project.openProject(QUrl::fromLocalFile(first));
    QVERIFY2(reopened.project.error_message().isEmpty(),qPrintable(reopened.project.error_message()));
    QVERIFY(!reopened.project.degraded());
    QCOMPARE(reopened.masteringChainState->module_count(),std::size_t{13});
    QVERIFY(reopened.masteringChainState->execution_bindings()==expected);
    QVERIFY(reopened.masteringChainState->native_mbeq_instance_id()==native);
    QVERIFY(!reopened.masteringChainState->is_removable_ordinary_addition(native));
    QVERIFY(*reopened.masteringChainState->is_bypassed(native).value());
    reopened.adapterModel->selectModuleByInstanceId(QString::fromStdString(native.to_string()));
    const auto* nativeEditor=reopened.adapterModel->selected_module();
    QVERIFY(nativeEditor&&nativeEditor->eq_view_model()&&nativeEditor->eq_view_model()->is_multiband());
    QCOMPARE(nativeEditor->eq_view_model()->band_count(),32);
    for(const auto& add:additions){
        reopened.adapterModel->selectModuleByInstanceId(QString::fromStdString(add.instance.to_string()));
        auto* editor=reopened.adapterModel->active_module();QVERIFY(editor);
        QCOMPARE(editor->instance_id(),QString::fromStdString(add.instance.to_string()));
        QVERIFY(!editor->linked_read_only()&&editor->bypass_supported()&&editor->bypass());
        editor->setBypass(false);QVERIFY(!editor->bypass());
    }
    for(const auto& prior:original)QVERIFY(reopened.masteringChainState->execution_binding(prior.instance_id)==std::optional{prior});
    const auto again=dir.filePath(QStringLiteral("expanded-all-again.rgsml"));
    reopened.project.saveProjectAs(QUrl::fromLocalFile(again));
    QVERIFY2(QFileInfo::exists(again),qPrintable(reopened.project.error_message()));
    const auto saved=load_project(again);QVERIFY(saved);
    const auto decoded=can::stage_expanded_ordinary_project_restore(*saved.value(),reopened.masteringChainState->registry_snapshot());
    QVERIFY(decoded&&decoded->execution_bindings()==expected&&decoded->native_mbeq_instance_id()==native);
    // Exercise the complementary active native-bank archive path through
    // the real editor owner, not just the default bypassed archive.
    reopened.adapterModel->selectModuleByInstanceId(QString::fromStdString(native.to_string()));
    auto* activeNativeEditor=reopened.adapterModel->active_module();QVERIFY(activeNativeEditor);
    QVERIFY(activeNativeEditor->bypass_supported()&&activeNativeEditor->bypass());
    activeNativeEditor->setBypass(false);
    QVERIFY(!activeNativeEditor->bypass());
    QVERIFY(!*reopened.masteringChainState->is_bypassed(native).value());
    const auto activeExpected=reopened.masteringChainState->execution_bindings();
    const auto activePath=dir.filePath(QStringLiteral("expanded-all-native-active.rgsml"));
    reopened.project.saveProjectAs(QUrl::fromLocalFile(activePath));
    QVERIFY2(QFileInfo::exists(activePath),qPrintable(reopened.project.error_message()));
    Session activeReopened({},true);QVERIFY(enable(activeReopened));
    activeReopened.project.openProject(QUrl::fromLocalFile(activePath));
    QVERIFY2(activeReopened.project.error_message().isEmpty(),qPrintable(activeReopened.project.error_message()));
    QVERIFY(!activeReopened.project.degraded());
    QVERIFY(activeReopened.masteringChainState->native_mbeq_instance_id()==native);
    QVERIFY(!activeReopened.masteringChainState->is_removable_ordinary_addition(native));
    QVERIFY(!*activeReopened.masteringChainState->is_bypassed(native).value());
    QVERIFY(activeReopened.masteringChainState->execution_bindings()==activeExpected);
    activeReopened.adapterModel->selectModuleByInstanceId(QString::fromStdString(native.to_string()));
    auto* restoredEditor=activeReopened.adapterModel->active_module();QVERIFY(restoredEditor);
    QVERIFY(restoredEditor->eq_view_model()&&restoredEditor->eq_view_model()->is_multiband());
    QCOMPARE(restoredEditor->eq_view_model()->band_count(),32);
    QVERIFY(!restoredEditor->bypass());
    // Replacing an active project with its earlier bypassed archive must
    // restore the owner state and editor together, not leak active state.
    activeReopened.project.openProject(QUrl::fromLocalFile(first));
    QVERIFY2(activeReopened.project.error_message().isEmpty(),qPrintable(activeReopened.project.error_message()));
    QVERIFY(!activeReopened.project.degraded());
    QVERIFY(activeReopened.masteringChainState->native_mbeq_instance_id()==native);
    QVERIFY(!activeReopened.masteringChainState->is_removable_ordinary_addition(native));
    QVERIFY(*activeReopened.masteringChainState->is_bypassed(native).value());
    QVERIFY(activeReopened.masteringChainState->execution_bindings()==expected);
    activeReopened.adapterModel->selectModuleByInstanceId(QString::fromStdString(native.to_string()));
    auto* bypassedEditor=activeReopened.adapterModel->active_module();QVERIFY(bypassedEditor);
    QVERIFY(bypassedEditor->bypass());
    // Without C01/C00 factories or native editor owner, refuse atomically.
    Session unavailable;
    unavailable.source.selectSource(QUrl::fromLocalFile(source));
    const auto before=unavailable.masteringChainState->execution_bindings();
    unavailable.project.openProject(QUrl::fromLocalFile(first));
    QVERIFY(!unavailable.project.error_message().isEmpty());
    QVERIFY(unavailable.masteringChainState->execution_bindings()==before);
}

void ProjectSessionTest::ordinary_extra_removal_owner_undo_redo_and_reopen()
{
    namespace can=app::l3_automatch::canonical;
    // Preserve the original Gain/Gain regression and exercise the same
    // transaction with a distinct real typed MBEQ as the first addition.
    for(const bool useMbeq:{false,true}){
    QTemporaryDir dir;QVERIFY(dir.isValid());
    const auto source=wav(dir,QStringLiteral("ordinary-removal.wav"),57);
    QVERIFY(!source.isEmpty());
    Session author({},false,useMbeq);
    author.source.selectSource(QUrl::fromLocalFile(source));QVERIFY(author.source.has_source());
    auto& live=*author.masteringChainState;
    const auto uuid=[](const char* s){return *core::Uuid::parse(s).value();};
    const auto id=[&](const char* s){return *dsp::ModuleInstanceId::from_uuid(uuid(s)).value();};
    const auto firstId=id("de310000-0000-4000-8000-000000000001");
    const auto secondId=id("de310000-0000-4000-8000-000000000002");
    const auto gain=dsp::GainParameters::create(2.0);QVERIFY(gain);
    const auto prior=live.execution_bindings();
    dsp::ModuleParameterPayload firstPayload=*gain.value();
    std::string firstType="rgsml.dsp.gain";
    if(useMbeq){
        const auto band=dsp::EqBandParameters::create(
            uuid("de310000-0000-4000-8000-000000000003"),true,
            dsp::EqFilterType::BELL,dsp::EqRouting::STEREO,dsp::BellPayload{1200.0,2.0,1.0});
        QVERIFY(band);
        const auto eq=dsp::MultiBandEqParameters::create({*band.value()});QVERIFY(eq);
        firstPayload=*eq.value();firstType=std::string(can::multiband_eq_type);
    }
    const std::vector<can::OrdinaryAddition> additions{
        {2U,firstId,firstType,firstPayload},
        {3U,secondId,"rgsml.dsp.gain",*gain.value()}};
    const auto stage=can::stage_ordinary_additions(live.registry_snapshot(),live.chain(),prior,additions);
    QVERIFY(stage);
    auto expanded=live.prepare_ordinary_additions_state(stage->chain,stage->bindings);QVERIFY(expanded);
    live.adopt_chain_after_authorized_project_open(std::move(*expanded.value()));
    author.adapterModel->refreshFromAuthority();
    QVERIFY(live.set_user_bypass(firstId,true));
    const auto withExtras=live.execution_bindings();
    const auto path=dir.filePath(QStringLiteral("ordinary-removal-before.rgsml"));
    author.project.saveProjectAs(QUrl::fromLocalFile(path));
    QVERIFY2(QFileInfo::exists(path),qPrintable(author.project.error_message()));
    Session target({},false,useMbeq);
    target.previewController->set_snapshot_provider([&target]{return target.selector.prepared_realization_snapshot();});
    target.previewController->set_publisher([&target](render::RenderResult result){
        return target.selector.set_processed_realization(std::move(result));});
    target.previewController->set_accepted_processed_provider([&target]{
        return target.selector.processed_realization_snapshot();});
    target.project.openProject(QUrl::fromLocalFile(path));
    QVERIFY2(target.project.error_message().isEmpty(),qPrintable(target.project.error_message()));
    auto& chain=*target.masteringChainState;
    auto& model=*target.adapterModel;
    QVERIFY(chain.execution_bindings()==withExtras);
    const auto str=[](const auto& value){return QString::fromStdString(value.to_string());};
    QVERIFY(!model.canRemoveOrdinaryModule(str(firstId))); // no Product mutation lease
    bool deny=true;
    int grants=0;
    // Exact session transaction with explicit injected lease denial/grant.
    // The full M18 physical-export owner remains a separate Product witness.
    target.masteringChainState->set_private_m18_chain_mutation_admission(
        [](const char*){return core::Status::success();});
    target.project.set_private_m18_project_save_batch_begin([&]{
        using R=core::Result<std::shared_ptr<const void>>;
        if(deny)return R::failure(core::Error{core::ErrorCode::InvalidState,"test lease denied"});
        ++grants;
        return R::success(std::make_shared<const int>(grants));
    });
    target.transport.stop();
    QVERIFY(model.canRemoveOrdinaryModule(str(firstId)));
    QVERIFY(!model.canRemoveOrdinaryModule(str(target.gainId)));
    if(useMbeq){
        model.selectModuleByInstanceId(str(firstId));
        const auto* editor=model.selected_module();
        QVERIFY(editor&&editor->eq_view_model()&&editor->eq_view_model()->is_multiband());
        QCOMPARE(editor->eq_view_model()->band_count(),1);
    }
    const auto revision=chain.chain().revision();
    QVERIFY(!model.requestRemoveOrdinaryModule(str(firstId)));
    QCOMPARE(chain.chain().revision(),revision);
    QVERIFY(chain.execution_bindings()==withExtras);
    deny=false;
    QVERIFY(model.requestRemoveOrdinaryModule(str(firstId)));
    QCOMPARE(grants,1);
    QCOMPARE(chain.chain().revision(),revision+1U);
    QVERIFY(!chain.execution_binding(firstId)&&chain.execution_binding(secondId));
    QVERIFY(model.canChangeOrdinaryRemovalHistory(false));
    QVERIFY(!model.canChangeOrdinaryRemovalHistory(true));
    QVERIFY(model.requestChangeOrdinaryRemovalHistory(false));
    QCOMPARE(chain.chain().revision(),revision+2U);
    QVERIFY(chain.execution_bindings()==withExtras);
    QVERIFY(*chain.is_bypassed(firstId).value());
    QVERIFY(model.canChangeOrdinaryRemovalHistory(true));
    QVERIFY(model.requestChangeOrdinaryRemovalHistory(true));
    QCOMPARE(chain.chain().revision(),revision+3U);
    QVERIFY(!chain.execution_binding(firstId)&&chain.execution_binding(secondId));
    QVERIFY(model.requestRemoveOrdinaryModule(str(secondId)));
    QVERIFY(chain.execution_bindings()==prior);
    QCOMPARE(chain.additional_ordinary_bindings().size(),std::size_t{0});
    const auto finalPath=dir.filePath(QStringLiteral("ordinary-removal-after.rgsml"));
    target.project.saveProjectAs(QUrl::fromLocalFile(finalPath));
    QVERIFY2(QFileInfo::exists(finalPath),qPrintable(target.project.error_message()));
    const auto disk=load_project(finalPath);QVERIFY(disk);
    const auto primary=can::read_ordinary_primary_identity(disk.value()->document().extensions);
    QVERIFY(primary&&!primary.value()->has_value());
    Session reopened({},false,useMbeq);
    reopened.project.openProject(QUrl::fromLocalFile(finalPath));
    QVERIFY2(reopened.project.error_message().isEmpty(),qPrintable(reopened.project.error_message()));
    QVERIFY(reopened.masteringChainState->execution_bindings()==prior);
    QVERIFY(!reopened.adapterModel->canChangeOrdinaryRemovalHistory(false));
    qInfo("Ordinary removal transaction: %s remove/undo/redo/save/reopen PASS",
        useMbeq?"MBEQ":"Gain");
    }
}

void ProjectSessionTest::expanded_ordinary_editors_save_open_and_atomic_rejection()
{
    namespace can=app::l3_automatch::canonical;
    QTemporaryDir dir;QVERIFY(dir.isValid());
    const auto source=wav(dir,QStringLiteral("expanded-ordinary.wav"),37);
    QVERIFY(!source.isEmpty());
    Session author;
    author.source.selectSource(QUrl::fromLocalFile(source));
    QVERIFY(author.source.has_source());
    auto& live=*author.masteringChainState;
    const auto uuid=[](const char* s){return *core::Uuid::parse(s).value();};
    const auto id=[&](const char* s){return *dsp::ModuleInstanceId::from_uuid(uuid(s)).value();};
    const auto eqId=id("de100000-0000-4000-8000-000000000001");
    const auto gainId=id("de100000-0000-4000-8000-000000000002");
    const auto band=dsp::EqBandParameters::create(uuid("de100000-0000-4000-8000-000000000003"),
        true,dsp::EqFilterType::BELL,dsp::EqRouting::STEREO,dsp::BellPayload{1200.0,2.0,0.707});
    QVERIFY(band);
    const auto eq=dsp::ParametricEqParameters::create({*band.value()});
    const auto gain=dsp::GainParameters::create(3.0);QVERIFY(eq&&gain);
    const std::vector<can::OrdinaryAddition> additions{
        {2U,eqId,"rgsml.dsp.parametric-eq",*eq.value()},
        {3U,gainId,"rgsml.dsp.gain",*gain.value()}};
    const auto prior=live.execution_bindings();
    const auto stage=can::stage_ordinary_additions(live.registry_snapshot(),live.chain(),prior,additions);
    QVERIFY(stage);
    auto prepared=live.prepare_ordinary_additions_state(stage->chain,stage->bindings);
    QVERIFY(prepared);
    QVERIFY(author.adapterModel->supports_expanded_ordinary_editors(*prepared.value(),author.previewController.get()));
    // Test setup only: owner adoption is not an AutoMatch Apply receipt.
    live.adopt_chain_after_authorized_project_open(std::move(*prepared.value()));
    author.adapterModel->refreshFromAuthority();
    QCOMPARE(author.adapterModel->modules().size(),5);
    QVERIFY(live.set_user_bypass(eqId,true));
    const auto originalBindings=live.execution_bindings();
    const auto first=dir.filePath(QStringLiteral("expanded-first.rgsml"));
    author.project.saveProjectAs(QUrl::fromLocalFile(first));
    QVERIFY2(QFileInfo::exists(first),qPrintable(author.project.error_message()));
    const auto saved=load_project(first);QVERIFY(saved);
    const auto primary=can::read_ordinary_primary_identity(saved.value()->document().extensions);
    QVERIFY(primary&&primary.value()->has_value());
    QVERIFY(can::ordinary_primary_identity_equal(primary.value()->value(),can::ordinary_primary_identity_of(live)));

    Session reopened;
    reopened.project.openProject(QUrl::fromLocalFile(first));
    QVERIFY2(reopened.project.error_message().isEmpty(),qPrintable(reopened.project.error_message()));
    QVERIFY(!reopened.project.degraded());
    QCOMPARE(reopened.masteringChainState->module_count(),std::size_t{5});
    QVERIFY(reopened.masteringChainState->execution_bindings()==originalBindings);
    QVERIFY(*reopened.masteringChainState->is_bypassed(eqId).value());
    reopened.adapterModel->selectModuleByInstanceId(QString::fromStdString(eqId.to_string()));
    auto* eqAdapter=reopened.adapterModel->active_module();QVERIFY(eqAdapter&&eqAdapter->eq_view_model());
    QVERIFY(eqAdapter->eq_view_model()!=reopened.eqViewModel.get());
    eqAdapter->setBypass(false);
    eqAdapter->eq_view_model()->setDraftGain(-2.0);QVERIFY(eqAdapter->eq_view_model()->commitDraft());
    reopened.adapterModel->selectModuleByInstanceId(QString::fromStdString(gainId.to_string()));
    auto* gainAdapter=reopened.adapterModel->active_module();QVERIFY(gainAdapter&&gainAdapter->gain_view_model());
    QVERIFY(gainAdapter->gain_view_model()!=reopened.gainViewModel.get());
    QVERIFY(gainAdapter->gain_view_model()->setGainDb(4.0));
    QCOMPARE(reopened.gainViewModel->gain_db(),0.0);
    const auto edited=reopened.masteringChainState->execution_bindings();
    const auto second=dir.filePath(QStringLiteral("expanded-second.rgsml"));
    reopened.project.saveProjectAs(QUrl::fromLocalFile(second));
    QVERIFY2(QFileInfo::exists(second),qPrintable(reopened.project.error_message()));
    reopened.project.openProject(QUrl::fromLocalFile(second));
    QVERIFY2(reopened.project.error_message().isEmpty(),qPrintable(reopened.project.error_message()));
    QVERIFY(reopened.masteringChainState->execution_bindings()==edited);
    QVERIFY(!*reopened.masteringChainState->is_bypassed(eqId).value());

    // Wrong role identity must be rejected before replacing the live graph.
    auto invalidDoc=saved.value()->document();
    auto invalidPrimary=primary.value()->value();
    invalidPrimary.ids.eq=gainId;
    const auto invalidExtension=can::with_ordinary_primary_identity(invalidDoc.extensions,invalidPrimary);
    QVERIFY(invalidExtension);invalidDoc.extensions=*invalidExtension.value();
    const auto invalid=project::ProjectSnapshot::create(std::move(invalidDoc),saved.value()->optional_entries());
    QVERIFY(invalid);
    const auto bad=dir.filePath(QStringLiteral("expanded-invalid.rgsml"));
    QVERIFY(write_project(bad,*invalid.value()));
    const auto beforeLocator=reopened.source.source_resource()->reference().locator();
    const auto beforeName=reopened.project.project_display_name();
    reopened.project.openProject(QUrl::fromLocalFile(bad));
    QVERIFY(!reopened.project.error_message().isEmpty());
    QVERIFY(reopened.masteringChainState->execution_bindings()==edited);
    QCOMPARE(reopened.source.source_resource()->reference().locator(),beforeLocator);
    QCOMPARE(reopened.project.project_display_name(),beforeName);

    const auto newSource=wav(dir,QStringLiteral("expanded-new-source.wav"),38);
    QVERIFY(!newSource.isEmpty());
    reopened.source.selectSource(QUrl::fromLocalFile(newSource));
    QCOMPARE(reopened.masteringChainState->module_count(),std::size_t{5});
    reopened.adapterModel->selectModuleByInstanceId(QString::fromStdString(eqId.to_string()));
    auto* resetEq=reopened.adapterModel->active_module();QVERIFY(resetEq&&resetEq->eq_view_model());
    QVERIFY(resetEq->eq_view_model()->is_default());
    QVERIFY(!resetEq->can_undo());QVERIFY(!resetEq->bypass());
    reopened.adapterModel->selectModuleByInstanceId(QString::fromStdString(gainId.to_string()));
    auto* resetGain=reopened.adapterModel->active_module();QVERIFY(resetGain&&resetGain->gain_view_model());
    QCOMPARE(resetGain->gain_view_model()->gain_db(),0.0);
    QVERIFY(!resetGain->can_undo());QVERIFY(!resetGain->bypass());
}

void ProjectSessionTest::product_default_stereo_ms_project_save_open_save_identity()
{
    // Product-startup M15 is a real fourth persisted module, but the legacy
    // 2/3-node project factories remain unchanged and never auto-insert it.
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const auto wavPath = wav(dir, QStringLiteral("product_default_source.wav"), 9);
    QVERIFY(!wavPath.isEmpty());

    Session author;
    author.source.selectSource(QUrl::fromLocalFile(wavPath));
    QVERIFY(author.source.source_resource());
    const auto stereoUuid = core::Uuid::parse(
        "17000000-0000-4000-8000-000000000015");
    QVERIFY(stereoUuid);
    const auto stereoId = dsp::ModuleInstanceId::from_uuid(*stereoUuid.value());
    QVERIFY(stereoId);
    auto registry = dsp::ModuleRegistry::create_dsp_package_v1();
    QVERIFY(registry);
    auto product = app::MasteringChainState::create_product_default(
        *registry.value(), author.chainId, author.gainId, author.eqId,
        author.compId, *stereoId.value());
    QVERIFY(product);
    *author.masteringChainState = std::move(*product.value());
    author.adapterModel->refreshFromAuthority();
    QCOMPARE(author.masteringChainState->module_count(), std::size_t{4});
    const auto defaults = dsp::StereoMsParameters::create_default();
    QVERIFY(defaults);
    QCOMPARE(author.masteringChainState->stereo_ms_parameters(),
             std::optional{*defaults.value()});
    auto bypass = author.masteringChainState->is_bypassed(*stereoId.value());
    QVERIFY(bypass);
    QVERIFY(*bypass.value());

    const auto firstPath = dir.filePath(QStringLiteral("product_default_four.rgsml"));
    author.project.saveProjectAs(QUrl::fromLocalFile(firstPath));
    QCOMPARE(author.project.error_message(), QString{});
    auto first = load_project(firstPath);
    QVERIFY(first);
    const auto& authored = first.value()->document().chains;
    QCOMPARE(authored.size(), std::size_t{1});
    QCOMPARE(authored[0].modules.size(), std::size_t{4});
    QCOMPARE(authored[0].modules[0].typeId, std::string("rgsml.dsp.gain"));
    QCOMPARE(authored[0].modules[1].typeId, std::string("rgsml.dsp.parametric-eq"));
    QCOMPARE(authored[0].modules[2].typeId, std::string("rgsml.dsp.compressor"));
    QCOMPARE(authored[0].modules[3].typeId, std::string("rgsml.dsp.stereo-ms"));
    QCOMPARE(authored[0].modules[3].instanceId, *stereoUuid.value());
    QCOMPARE(authored[0].modules[3].userBypass, true);

    Session reopened;
    reopened.project.openProject(QUrl::fromLocalFile(firstPath));
    QCOMPARE(reopened.project.error_message(), QString{});
    QVERIFY(!reopened.project.degraded());
    QCOMPARE(reopened.masteringChainState->module_count(), std::size_t{4});
    QCOMPARE(reopened.masteringChainState->chain_id(), author.chainId);
    QCOMPARE(reopened.masteringChainState->stereo_ms_instance_id(),
             std::optional{*stereoId.value()});
    QCOMPARE(reopened.masteringChainState->stereo_ms_parameters(),
             std::optional{*defaults.value()});
    bypass = reopened.masteringChainState->is_bypassed(*stereoId.value());
    QVERIFY(bypass);
    QVERIFY(*bypass.value());

    const auto secondPath = dir.filePath(QStringLiteral("product_default_four_again.rgsml"));
    reopened.project.saveProjectAs(QUrl::fromLocalFile(secondPath));
    QCOMPARE(reopened.project.error_message(), QString{});
    auto second = load_project(secondPath);
    QVERIFY(second);
    const auto& roundtripped = second.value()->document().chains;
    QCOMPARE(roundtripped.size(), std::size_t{1});
    QCOMPARE(roundtripped[0].chainId, authored[0].chainId);
    QCOMPARE(roundtripped[0].revision, authored[0].revision);
    QCOMPARE(roundtripped[0].modules.size(), std::size_t{4});
    for (std::size_t i = 0; i < 4U; ++i) {
        QCOMPARE(roundtripped[0].modules[i].typeId, authored[0].modules[i].typeId);
        QCOMPARE(roundtripped[0].modules[i].instanceId, authored[0].modules[i].instanceId);
        QCOMPARE(roundtripped[0].modules[i].userBypass, authored[0].modules[i].userBypass);
        QCOMPARE(roundtripped[0].modules[i].parameters.canonical_utf8(),
                 authored[0].modules[i].parameters.canonical_utf8());
    }
}

void ProjectSessionTest::stereo_ms_four_module_project_roundtrip_and_atomic_rejection()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const auto wavPath = wav(dir, QStringLiteral("m15_source.wav"), 8);
    QVERIFY(!wavPath.isEmpty());

    Session author;
    author.source.selectSource(QUrl::fromLocalFile(wavPath));
    QVERIFY(author.source.source_resource());
    const auto msUuid = core::Uuid::parse(
        "15000000-0000-4000-8000-000000000015");
    QVERIFY(msUuid);
    auto msId = dsp::ModuleInstanceId::from_uuid(*msUuid.value());
    QVERIFY(msId);
    auto params = dsp::StereoMsParameters::create(
        -1.5, 2.5, false, dsp::MonoBassMode::LR24, 125.0, 35.0);
    QVERIFY(params);
    auto registry = dsp::ModuleRegistry::create_dsp_package_v1();
    QVERIFY(registry);
    auto optIn = app::MasteringChainState::create_with_stereo_ms(
        *registry.value(), author.chainId, author.gainId, author.eqId,
        author.compId, *msId.value(), *params.value(), true);
    QVERIFY(optIn);
    *author.masteringChainState = std::move(*optIn.value());
    // Preserve non-default chain revision and independent bypass state.
    QVERIFY(author.masteringChainState->set_user_bypass(author.compId, false));
    const auto revision = author.masteringChainState->chain().revision();

    const auto firstPath = dir.filePath(QStringLiteral("four_modules.rgsml"));
    author.project.saveProjectAs(QUrl::fromLocalFile(firstPath));
    QCOMPARE(author.project.error_message(), QString{});
    auto first = load_project(firstPath);
    QVERIFY(first);
    const auto& original = first.value()->document();
    QCOMPARE(original.chains.size(), std::size_t{1});
    QCOMPARE(original.chains[0].modules.size(), std::size_t{4});
    const auto& fourth = original.chains[0].modules[3];
    QCOMPARE(fourth.typeId, std::string("rgsml.dsp.stereo-ms"));
    QCOMPARE(fourth.instanceId, *msUuid.value());
    QCOMPARE(fourth.userBypass, true);
    QCOMPARE(original.chains[0].revision, revision);
    QCOMPARE(fourth.parameterSchemaId,
             std::optional<std::string>{"rgsml.dsp.stereo-ms.parameters/1.0.0"});
    QCOMPARE(fourth.algorithmVersion, std::optional<std::string>{"1.0.0"});
    auto decoded = dsp::decode_stereo_ms_parameters_json(
        fourth.parameters.canonical_utf8());
    QVERIFY(decoded);
    QCOMPARE(*decoded.value(), *params.value());

    Session target;
    target.project.openProject(QUrl::fromLocalFile(firstPath));
    QCOMPARE(target.project.error_message(), QString{});
    QVERIFY(!target.project.degraded());
    QCOMPARE(target.masteringChainState->module_count(), std::size_t{4});
    QCOMPARE(target.masteringChainState->chain_id(), author.chainId);
    QCOMPARE(target.masteringChainState->chain().revision(), revision);
    QCOMPARE(target.masteringChainState->stereo_ms_instance_id(),
             std::optional{*msId.value()});
    QCOMPARE(target.masteringChainState->stereo_ms_parameters(),
             std::optional{*params.value()});
    QCOMPARE(target.masteringChainState->instances()[3].instance_id(),
             *msId.value());
    auto bypass = target.masteringChainState->is_bypassed(*msId.value());
    QVERIFY(bypass);
    QVERIFY(*bypass.value());
    auto bindings = target.masteringChainState->execution_bindings();
    QCOMPARE(bindings.size(), std::size_t{4});
    QCOMPARE(std::get<dsp::StereoMsParameters>(bindings[3].parameters),
             *params.value());

    // Save-as from the reopened session must retain exactly the canonical
    // descriptor, typed parameters, stable IDs, revision and bypass.
    const auto secondPath = dir.filePath(QStringLiteral("four_modules_again.rgsml"));
    target.project.saveProjectAs(QUrl::fromLocalFile(secondPath));
    QCOMPARE(target.project.error_message(), QString{});
    auto second = load_project(secondPath);
    QVERIFY(second);
    const auto& again = second.value()->document().chains[0];
    QCOMPARE(again.revision, revision);
    QCOMPARE(again.modules.size(), std::size_t{4});
    for (std::size_t i = 0; i < 4U; ++i) {
        QCOMPARE(again.modules[i].instanceId,
                 original.chains[0].modules[i].instanceId);
        QCOMPARE(again.modules[i].typeId,
                 original.chains[0].modules[i].typeId);
        QCOMPARE(again.modules[i].userBypass,
                 original.chains[0].modules[i].userBypass);
        QCOMPARE(again.modules[i].parameters.canonical_utf8(),
                 original.chains[0].modules[i].parameters.canonical_utf8());
    }

    // Reject malformed four-node input BEFORE stopping playback or
    // mutating the currently open project/chain/source.
    const auto currentSource = target.source.source_resource()->reference().locator();
    const auto verifyStillOpen = [&]() {
        QCOMPARE(target.source.source_resource()->reference().locator(), currentSource);
        QCOMPARE(target.masteringChainState->chain_id(), author.chainId);
        QCOMPARE(target.masteringChainState->chain().revision(), revision);
        QCOMPARE(target.masteringChainState->stereo_ms_instance_id(),
                 std::optional{*msId.value()});
        QCOMPARE(target.masteringChainState->stereo_ms_parameters(),
                 std::optional{*params.value()});
    };
    const auto reject = [&](project::ProjectDocument bad, const QString& name) {
        auto candidate = project::ProjectSnapshot::create(std::move(bad));
        QVERIFY(candidate);
        const auto path = dir.filePath(name);
        QVERIFY(write_project(path, *candidate.value()));
        target.project.openProject(QUrl::fromLocalFile(path));
        QVERIFY2(!target.project.error_message().isEmpty(),
                 "Corrupt Stereo/M-S project must fail closed before adoption");
        verifyStillOpen();
    };
    {
        auto bad = original;
        bad.chains[0].modules[3].parameters =
            *project::OpaqueJsonValue::parse("{\"invalid\":true}").value();
        reject(std::move(bad), QStringLiteral("bad_ms_payload.rgsml"));
    }
    {
        auto bad = original;
        bad.chains[0].modules[3].parameterSchemaId =
            "rgsml.dsp.stereo-ms.parameters/2.0.0";
        reject(std::move(bad), QStringLiteral("bad_ms_schema.rgsml"));
    }
    {
        auto bad = original;
        bad.chains[0].modules[3].typeId = "rgsml.dsp.unknown-stereo";
        reject(std::move(bad), QStringLiteral("bad_ms_type.rgsml"));
    }
    {
        auto bad = original;
        std::swap(bad.chains[0].modules[2], bad.chains[0].modules[3]);
        reject(std::move(bad), QStringLiteral("bad_ms_order.rgsml"));
    }
    {
        auto bad = original;
        bad.chains[0].modules[3].provenance = "AUTOMATED";
        reject(std::move(bad), QStringLiteral("bad_ms_provenance.rgsml"));
    }
}


void ProjectSessionTest::product_p2_slot_session_and_project_roundtrip_data()
{
    QTest::addColumn<bool>("canonical");
    QTest::newRow("legacy-four")<<false;
    QTest::newRow("canonical-six")<<true;
}

void ProjectSessionTest::product_p2_slot_session_and_project_roundtrip()
{
    QFETCH(bool,canonical);
    const auto ordinaryCount=canonical?std::size_t{6}:std::size_t{4};
    // The preference codec must coexist with Requested amounts and
    // preserve opaque vendor fields. Removing it must not delete any
    // unrelated project metadata or create processing nodes.
    namespace preferences=app::l3_automatch;
    const auto unrelated=project::OpaqueJsonValue::parse(
        R"({"rgsml.autoMatchAmounts.v1":[67,81,73,92,55],"vendor.future":{"a":[true,7,"keep"]}})");
    QVERIFY(unrelated);
    const auto draftOnly=dsp::StreamingTruePeakLimiterParameters::create(-3.25,2.5,5);
    QVERIFY(draftOnly);
    const auto combined=preferences::with_project_p2_draft(*unrelated.value(),std::optional{*draftOnly.value()});
    QVERIFY(combined);
    const auto restoredDraft=preferences::read_project_p2_draft(*combined.value());
    QVERIFY(restoredDraft&&*restoredDraft.value()==std::optional{*draftOnly.value()});
    const auto amounts=preferences::read_project_amounts(*combined.value());
    QVERIFY(amounts&&amounts.value()->has_value());
    const preferences::ProjectAmounts expectedAmounts{67,81,73,92,55};
    QVERIFY(**amounts.value()==expectedAmounts);
    QVERIFY(!preferences::only_known_presentation_extensions(*combined.value()));
    const auto removed=preferences::with_project_p2_draft(*combined.value(),std::nullopt);
    QVERIFY(removed&&*removed.value()==*unrelated.value());
    const auto empty=preferences::with_project_p2_draft(project::OpaqueJsonValue::empty_object(),std::optional{*draftOnly.value()});
    QVERIFY(empty&&preferences::only_known_presentation_extensions(*empty.value()));

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const auto sourcePath=wav(dir,QStringLiteral("p2-slot-source.wav"),31);
    QVERIFY(!sourcePath.isEmpty());
    const auto stereoId=*dsp::ModuleInstanceId::from_uuid(
        *core::Uuid::parse("73200000-0000-4000-8000-000000000015").value()).value();
    const auto p2Id=*dsp::ModuleInstanceId::from_uuid(
        *core::Uuid::parse("73200000-0000-4000-8000-000000000019").value()).value();
    const auto untouchedPath=dir.filePath(QStringLiteral("p2-slot-no-draft.rgsml"));
    const auto activePath=dir.filePath(QStringLiteral("p2-slot-active.rgsml"));
    const auto bypassPath=dir.filePath(QStringLiteral("p2-slot-bypass.rgsml"));
    const auto configure=[&](Session& session) {
        auto base=dsp::ModuleRegistry::create_dsp_package_v1();
        if(!base)return false;
        auto reg=dsp::ModuleRegistry::with_streaming_true_peak_automatch(std::move(*base.value()));
        if(!reg)return false;
        if(canonical){
            auto de=dsp::ModuleRegistry::with_dynamic_eq_offline(std::move(*reg.value()));
            if(!de)return false;
            auto ts=dsp::ModuleRegistry::with_transient_shaper_offline(std::move(*de.value()));
            if(!ts)return false;
            reg=std::move(ts);
        }
        auto initial=app::MasteringChainState::create_product_default(*reg.value(),
            session.chainId,session.gainId,session.eqId,session.compId,stereoId);
        if(!initial)return false;
        if(canonical){
            const auto deId=dsp::ModuleInstanceId::from_uuid(*core::Uuid::parse("73200000-0000-4000-8000-000000000021").value());
            const auto tsId=dsp::ModuleInstanceId::from_uuid(*core::Uuid::parse("73200000-0000-4000-8000-000000000022").value());
            const auto de=dsp::DynamicEqParameters::create_default(*core::Uuid::parse("73200000-0000-4000-8000-000000000023").value());
            const auto ts=dsp::TransientShaperParameters::create_default();
            if(!deId||!tsId||!de||!ts)return false;
            auto extended=app::MasteringChainState::with_manual_match_dsps(std::move(*initial.value()),
                *deId.value(),*de.value(),*tsId.value(),*ts.value());
            if(!extended)return false;
            initial=std::move(extended);
        }
        session.masteringChainState->adopt_chain_after_authorized_project_open(std::move(*initial.value()));
        session.adapterModel->enableProductP2Slot(p2Id);
        return true;
    };
    const auto slot=[](Session& session)->app::StreamingTruePeakPreviewModuleAdapter* {
        app::StreamingTruePeakPreviewModuleAdapter* found=nullptr;
        for(const auto& row:session.adapterModel->modules()) {
            auto* item=row.value<app::DspModuleAdapter*>();
            if(!item||item->type_id()!=QStringLiteral("rgsml.dsp.streaming-true-peak-limiter"))continue;
            if(found)return nullptr;
            found=qobject_cast<app::StreamingTruePeakPreviewModuleAdapter*>(item);
            if(!found)return nullptr;
        }
        return found;
    };
    Session author{{},canonical};
    QVERIFY(configure(author));
    QCOMPARE(author.masteringChainState->module_count(),ordinaryCount);
    author.source.selectSource(QUrl::fromLocalFile(sourcePath));
    QVERIFY(author.source.has_source());
    auto* p=slot(author);
    QVERIFY(p&&p->bypass());
    QVERIFY(!author.masteringChainState->streaming_p2_preview_instance_id());
    author.project.saveProjectAs(QUrl::fromLocalFile(untouchedPath));
    QVERIFY(QFileInfo::exists(untouchedPath));
    const QVariantList p2Amounts{67,81,73,92,55};
    QVERIFY(author.project.setAutoMatchAmounts(p2Amounts));
    const auto beforeDormantRevision=author.masteringChainState->chain().revision();
    const auto beforeDormantBindings=author.masteringChainState->execution_bindings();
    p->setCeilingDbTp(-4.5);
    p->setDriveDb(7.0);
    p->setMarginPercent(5);
    QCOMPARE(author.masteringChainState->chain().revision(),beforeDormantRevision);
    QVERIFY(author.masteringChainState->execution_bindings()==beforeDormantBindings);
    QCOMPARE(author.masteringChainState->module_count(),ordinaryCount);
    QVERIFY(!author.masteringChainState->streaming_p2_preview_instance_id());
    p->setBypass(false);
    QVERIFY(!p->bypass());
    QVERIFY(author.masteringChainState->streaming_p2_preview_instance_id());
    const auto settings=dsp::StreamingTruePeakLimiterParameters::create(-4.5,7.0,5);
    QVERIFY(settings);
    QCOMPARE(author.masteringChainState->streaming_p2_preview_parameters(),std::optional{*settings.value()});
    author.project.saveProjectAs(QUrl::fromLocalFile(activePath));
    QVERIFY2(QFileInfo::exists(activePath),author.project.error_message().toUtf8().constData());
    const auto activeSaved=load_project(activePath);
    QVERIFY(activeSaved);
    QCOMPARE(activeSaved.value()->document().chains.size(),std::size_t{1});
    const auto& activeModules=activeSaved.value()->document().chains.front().modules;
    QCOMPARE(activeModules.size(),ordinaryCount+1U);
    QCOMPARE(activeModules.back().instanceId,p2Id.uuid());
    QCOMPARE(activeModules.back().typeId,std::string("rgsml.dsp.streaming-true-peak-limiter"));
    QVERIFY(!activeModules.back().userBypass);
    const auto persistedActiveAmounts=preferences::read_project_amounts(activeSaved.value()->document().extensions);
    QVERIFY(persistedActiveAmounts&&persistedActiveAmounts.value()->has_value()&&**persistedActiveAmounts.value()==expectedAmounts);
    const auto activeDraft=app::l3_automatch::read_project_p2_draft(activeSaved.value()->document().extensions);
    QVERIFY(activeDraft&&!activeDraft.value()->has_value());
    p->setBypass(true);
    QVERIFY(p->bypass());
    QVERIFY(author.masteringChainState->streaming_p2_preview_instance_id()==std::optional{p2Id});
    QCOMPARE(author.masteringChainState->module_count(),ordinaryCount+1U);
    QCOMPARE(p->ceiling_db_tp(),-4.5);
    QCOMPARE(p->drive_db(),7.0);
    QCOMPARE(p->margin_percent(),5);
    author.adapterModel->refreshFromAuthority();
    p=slot(author);
    QVERIFY(p&&p->bypass());
    QCOMPARE(p->ceiling_db_tp(),-4.5);
    QCOMPARE(p->drive_db(),7.0);
    QCOMPARE(p->margin_percent(),5);
    author.project.saveProjectAs(QUrl::fromLocalFile(bypassPath));
    QVERIFY2(QFileInfo::exists(bypassPath),author.project.error_message().toUtf8().constData());
    const auto saved=load_project(bypassPath);
    QVERIFY(saved);
    QCOMPARE(saved.value()->document().chains.size(),std::size_t{1});
    const auto persistedDormantAmounts=preferences::read_project_amounts(saved.value()->document().extensions);
    QVERIFY(persistedDormantAmounts&&persistedDormantAmounts.value()->has_value()&&**persistedDormantAmounts.value()==expectedAmounts);
    const auto dormant=app::l3_automatch::read_project_p2_draft(saved.value()->document().extensions);
    QVERIFY(dormant&&!dormant.value()->has_value());
    const auto& modules=saved.value()->document().chains.front().modules;
    QCOMPARE(modules.size(),ordinaryCount+1U);
    QCOMPARE(modules.back().instanceId,p2Id.uuid());
    QCOMPARE(modules.back().typeId,std::string("rgsml.dsp.streaming-true-peak-limiter"));
    QVERIFY(modules.back().userBypass);
    p->setBypass(false);
    QCOMPARE(author.masteringChainState->streaming_p2_preview_parameters(),std::optional{*settings.value()});

    // Both active and bypassed projects restore the same real typed
    // module even when the receiving Product starts with an empty slot.
    Session reopened{{},canonical};
    QVERIFY(configure(reopened));
    QCOMPARE(reopened.masteringChainState->module_count(),ordinaryCount);
    reopened.project.openProject(QUrl::fromLocalFile(activePath));
    QVERIFY2(reopened.project.error_message().isEmpty(),reopened.project.error_message().toUtf8().constData());
    QCOMPARE(reopened.masteringChainState->streaming_p2_preview_parameters(),std::optional{*settings.value()});
    QCOMPARE(reopened.project.auto_match_amounts(),p2Amounts);
    p=slot(reopened);
    QVERIFY(p&&!p->bypass());
    QCOMPARE(p->ceiling_db_tp(),-4.5);
    QCOMPARE(p->drive_db(),7.0);
    p->setBypass(true);
    QCOMPARE(p->drive_db(),7.0);
    reopened.project.openProject(QUrl::fromLocalFile(bypassPath));
    QVERIFY2(reopened.project.error_message().isEmpty(),reopened.project.error_message().toUtf8().constData());
    p=slot(reopened);
    QVERIFY(p&&p->bypass());
    QVERIFY(reopened.masteringChainState->streaming_p2_preview_instance_id()==std::optional{p2Id});
    QCOMPARE(reopened.masteringChainState->module_count(),ordinaryCount+1U);
    QVERIFY(!reopened.project.degraded());
    QCOMPARE(reopened.project.auto_match_amounts(),p2Amounts);
    QCOMPARE(p->ceiling_db_tp(),-4.5);
    QCOMPARE(p->drive_db(),7.0);
    QCOMPARE(p->margin_percent(),5);
    // Invalid dormant metadata and contradictory active/dormant states
    // must fail before touching the current project, draft or DSP graph.
    const auto priorRevision=reopened.masteringChainState->chain().revision();
    const auto priorBindings=reopened.masteringChainState->execution_bindings();
    const auto priorSource=reopened.source.source_resource()->reference().locator();
    const auto priorAmounts=reopened.project.auto_match_amounts();
    const auto priorName=reopened.project.project_display_name();
    auto invalidDoc=saved.value()->document();
    const auto invalidExtension=project::OpaqueJsonValue::parse(
        R"({"rgsml.streamingP2Draft.v1":{"ceilingDbTp":-4.5,"driveDb":99,"marginPercent":5}})");
    QVERIFY(invalidExtension);
    invalidDoc.extensions=*invalidExtension.value();
    const auto invalidSnapshot=project::ProjectSnapshot::create(std::move(invalidDoc));
    QVERIFY(invalidSnapshot);
    const auto invalidPath=dir.filePath(QStringLiteral("p2-invalid-draft.rgsml"));
    QVERIFY(write_project(invalidPath,*invalidSnapshot.value()));
    reopened.project.openProject(QUrl::fromLocalFile(invalidPath));
    QVERIFY(!reopened.project.error_message().isEmpty());
    QCOMPARE(reopened.masteringChainState->chain().revision(),priorRevision);
    QCOMPARE(reopened.source.source_resource()->reference().locator(),priorSource);
    QCOMPARE(reopened.project.auto_match_amounts(),priorAmounts);
    QCOMPARE(reopened.project.project_display_name(),priorName);
    QVERIFY(reopened.masteringChainState->execution_bindings()==priorBindings);
    p=slot(reopened);
    QVERIFY(p&&p->bypass());
    QCOMPARE(p->drive_db(),7.0);
    auto conflict=activeSaved.value()->document();
    const auto conflictExtension=app::l3_automatch::with_project_p2_draft(
        conflict.extensions,std::optional{*settings.value()});
    QVERIFY(conflictExtension);
    conflict.extensions=*conflictExtension.value();
    const auto conflictSnapshot=project::ProjectSnapshot::create(std::move(conflict));
    QVERIFY(conflictSnapshot);
    const auto conflictPath=dir.filePath(QStringLiteral("p2-conflict-draft.rgsml"));
    QVERIFY(write_project(conflictPath,*conflictSnapshot.value()));
    reopened.project.openProject(QUrl::fromLocalFile(conflictPath));
    QVERIFY(!reopened.project.error_message().isEmpty());
    QCOMPARE(reopened.masteringChainState->chain().revision(),priorRevision);
    QCOMPARE(reopened.source.source_resource()->reference().locator(),priorSource);
    QCOMPARE(reopened.project.auto_match_amounts(),priorAmounts);
    QCOMPARE(reopened.project.project_display_name(),priorName);
    QVERIFY(reopened.masteringChainState->execution_bindings()==priorBindings);
    p=slot(reopened);
    QVERIFY(p&&p->bypass());
    QCOMPARE(p->drive_db(),7.0);
    p->setBypass(false);
    QCOMPARE(reopened.masteringChainState->streaming_p2_preview_parameters(),std::optional{*settings.value()});
    // A project written without a dormant preference resets to defaults.
    reopened.project.openProject(QUrl::fromLocalFile(untouchedPath));
    QVERIFY2(reopened.project.error_message().isEmpty(),reopened.project.error_message().toUtf8().constData());
    p=slot(reopened);
    QVERIFY(p&&p->bypass());
    QVERIFY(!reopened.masteringChainState->streaming_p2_preview_instance_id());
    const auto defaults=dsp::StreamingTruePeakLimiterParameters::create_default();
    QVERIFY(defaults);
    QCOMPARE(p->ceiling_db_tp(),defaults.value()->ceiling_db_tp());
    QCOMPARE(p->drive_db(),defaults.value()->drive_db());
    QCOMPARE(p->margin_percent(),defaults.value()->margin_percent());
    QCOMPARE(reopened.project.auto_match_amounts(),(QVariantList{100,100,100,100,100}));
    QCOMPARE(reopened.masteringChainState->module_count(),ordinaryCount);
    qInfo("P2 project policy: ordinary=%zu dormant non-audible, active terminal unique, Amount roundtrip",ordinaryCount);
}

void ProjectSessionTest::p2_fifth_module_project_roundtrip_and_atomic_rejection()
{
    // The I2 opt-in fifth MANUAL DSP must survive SaveAs, physical file
    // readback, Open and SaveAs again with exact typed parameters / bypass.
    // A legacy-only Product must reject the file BEFORE source/DSP mutation.
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const auto sourcePath = wav(dir, QStringLiteral("p2-persistent-source.wav"), 31);
    QVERIFY(!sourcePath.isEmpty());
    const auto firstPath = dir.filePath(QStringLiteral("p2-first.rgsml"));
    const auto secondPath = dir.filePath(QStringLiteral("p2-reopened.rgsml"));
    const auto stereoId = *dsp::ModuleInstanceId::from_uuid(
        *core::Uuid::parse("73100000-0000-4000-8000-000000000015").value()).value();
    const auto p2Id = *dsp::ModuleInstanceId::from_uuid(
        *core::Uuid::parse("73100000-0000-4000-8000-000000000019").value()).value();
    const auto settings = dsp::StreamingTruePeakLimiterParameters::create(-4.5,7.0,5);
    QVERIFY(settings);

    auto enableP2 = [&](Session& session) -> bool {
        auto baseline = dsp::ModuleRegistry::create_dsp_package_v1();
        if (!baseline) return false;
        auto optIn = dsp::ModuleRegistry::with_streaming_true_peak_preview(
            std::move(*baseline.value()));
        if (!optIn) return false;
        auto original = app::MasteringChainState::create_product_default(
            *optIn.value(),session.chainId,session.gainId,session.eqId,
            session.compId,stereoId);
        if (!original) return false;
        auto fifth = app::MasteringChainState::with_streaming_true_peak_preview(
            std::move(*original.value()),p2Id,*settings.value(),false);
        if (!fifth) return false;
        session.masteringChainState->adopt_chain_after_authorized_project_open(
            std::move(*fifth.value()));
        return session.masteringChainState->module_count()==5U;
    };

    Session author;
    QVERIFY(enableP2(author));
    author.source.selectSource(QUrl::fromLocalFile(sourcePath));
    QVERIFY(author.source.has_source());
    QVERIFY(author.project.can_save_project());
    const auto writtenRevision = author.masteringChainState->chain().revision();
    author.project.saveProjectAs(QUrl::fromLocalFile(firstPath));
    QVERIFY2(QFileInfo::exists(firstPath),
             author.project.error_message().toUtf8().constData());
    auto saved = load_project(firstPath);
    QVERIFY(saved);
    QCOMPARE(saved.value()->document().chains.size(),std::size_t{1});
    const auto& persisted = saved.value()->document().chains[0];
    QCOMPARE(persisted.modules.size(),std::size_t{5});
    QCOMPARE(persisted.revision,writtenRevision);
    const auto& p2 = persisted.modules[4];
    QCOMPARE(p2.instanceId,p2Id.uuid());
    QCOMPARE(p2.typeId,std::string{"rgsml.dsp.streaming-true-peak-limiter"});
    QCOMPARE(p2.algorithmVersion,
             std::optional<std::string>{"0.1.0-preview"});
    QCOMPARE(p2.parameterSchemaId,
             std::optional<std::string>{
                 "rgsml.dsp.streaming-true-peak-limiter.parameters/0.1.0"});
    QVERIFY(!p2.userBypass);
    auto decoded = dsp::decode_streaming_true_peak_limiter_parameters_json(
        p2.parameters.canonical_utf8());
    QVERIFY(decoded);
    QCOMPARE(*decoded.value(),*settings.value());

    Session legacy;
    legacy.source.selectSource(QUrl::fromLocalFile(sourcePath));
    QVERIFY(legacy.source.has_source());
    const auto oldSource = legacy.source.source_resource()->reference().locator();
    const auto oldRevision = legacy.masteringChainState->chain().revision();
    legacy.project.openProject(QUrl::fromLocalFile(firstPath));
    QVERIFY(!legacy.project.error_message().isEmpty());
    QCOMPARE(legacy.masteringChainState->chain().revision(),oldRevision);
    QCOMPARE(legacy.masteringChainState->module_count(),std::size_t{3});
    QCOMPARE(legacy.source.source_resource()->reference().locator(),oldSource);

    Session reopened;
    QVERIFY(enableP2(reopened));
    reopened.project.openProject(QUrl::fromLocalFile(firstPath));
    QVERIFY2(reopened.project.error_message().isEmpty(),
             reopened.project.error_message().toUtf8().constData());
    QVERIFY(reopened.source.has_source());
    QVERIFY(!reopened.project.degraded());
    QCOMPARE(reopened.masteringChainState->module_count(),std::size_t{5});
    QCOMPARE(reopened.masteringChainState->chain().revision(),writtenRevision);
    QCOMPARE(reopened.masteringChainState->streaming_p2_preview_instance_id(),
             std::optional{p2Id});
    QCOMPARE(reopened.masteringChainState->streaming_p2_preview_parameters(),
             std::optional{*settings.value()});
    auto bypass = reopened.masteringChainState->is_bypassed(p2Id);
    QVERIFY(bypass);
    QVERIFY(!*bypass.value());
    QCOMPARE(reopened.masteringChainState->execution_bindings().size(),
             std::size_t{5});
    QVERIFY(std::holds_alternative<dsp::StreamingTruePeakLimiterParameters>(
        reopened.masteringChainState->execution_bindings()[4].parameters));
    QVERIFY(reopened.project.can_save_project());
    reopened.project.saveProjectAs(QUrl::fromLocalFile(secondPath));
    QVERIFY2(QFileInfo::exists(secondPath),
             reopened.project.error_message().toUtf8().constData());
    auto again = load_project(secondPath);
    QVERIFY(again);
    QCOMPARE(again.value()->document().chains[0].modules[4].instanceId,p2Id.uuid());
    QCOMPARE(again.value()->document().chains[0].modules[4].parameters.canonical_utf8(),
             p2.parameters.canonical_utf8());

    const auto expectedRevision = reopened.masteringChainState->chain().revision();
    const auto retainedSource = reopened.source.source_resource()->reference().locator();
    const auto reject = [&](project::ProjectDocument doc,const QString& name) {
        auto invalidSnapshot = project::ProjectSnapshot::create(std::move(doc));
        QVERIFY(invalidSnapshot);
        const auto path = dir.filePath(name);
        QVERIFY(write_project(path,*invalidSnapshot.value()));
        reopened.project.openProject(QUrl::fromLocalFile(path));
        QVERIFY2(!reopened.project.error_message().isEmpty(),
                 "P2 invalid fifth module must fail atomically");
        QCOMPARE(reopened.masteringChainState->chain().revision(),expectedRevision);
        QCOMPARE(reopened.masteringChainState->streaming_p2_preview_instance_id(),
                 std::optional{p2Id});
        QCOMPARE(reopened.source.source_resource()->reference().locator(),retainedSource);
    };
    {
        auto doc = saved.value()->document();
        doc.chains[0].modules[4].parameterSchemaId =
            "rgsml.dsp.streaming-true-peak-limiter.parameters/999";
        reject(std::move(doc),QStringLiteral("p2-invalid-schema.rgsml"));
    }
    {
        auto doc = saved.value()->document();
        doc.chains[0].modules[4].parameters =
            *project::OpaqueJsonValue::parse(
                R"({"ceilingDbTp":-4.5,"driveDb":7.0,"marginPercent":9})").value();
        reject(std::move(doc),QStringLiteral("p2-invalid-parameters.rgsml"));
    }
    {
        auto doc = saved.value()->document();
        std::swap(doc.chains[0].modules[3],doc.chains[0].modules[4]);
        reject(std::move(doc),QStringLiteral("p2-invalid-order.rgsml"));
    }
}

}  // namespace rgsml::tests

QTEST_GUILESS_MAIN(rgsml::tests::ProjectSessionTest)
#include "test_project_session.moc"