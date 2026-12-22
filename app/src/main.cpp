#include "audition_region_view_model.hpp"
#include "rgsml_build_provenance.hpp"
#include "audition_source_selector.hpp"
#include "compressor_view_model.hpp"
#include "dsp_chain_adapter_model.hpp"
#include "dsp_preset_controller.hpp"
#include "eq_view_model.hpp"
#include "internal/l3_canonical_ordinary_additions.hpp"
#include "gain_view_model.hpp"
#include "gold_selection_view_model.hpp"
#include "live_spectrum_view_model.hpp"
#include "mastering_chain_state.hpp"
#include <rgsml/dsp/multiband_eq_defaults.hpp>
#include "mastering_preview_controller.hpp"
#include "playback_transport_view_model.hpp"
#include <rgsml/analysis/live_spectrum_analyzer.hpp>
#include <rgsml/audio/external_playback_fir_assets.hpp>
#include <rgsml/dsp/module_registry.hpp>
#include "prepare_memory_advice_view_model.hpp"
#include "master_output_rate_state.hpp"
#include "project_session_view_model.hpp"
#include "source_selection_view_model.hpp"
#include "source_waveform_view_model.hpp"
#include "stereo_ms_view_model.hpp"
#include "terminal_candidate_gate.hpp"
#include "terminal_audio_session_gate.hpp"
#include "terminal_private_publication_coordinator.hpp"
#include "terminal_private_render_controller.hpp"
#include "terminal_consumed_output_binding.hpp"
#include "terminal_private_gr_view_model.hpp"
#include "terminal_post_limiter_true_peak_coordinator.hpp"
#include "terminal_product_activation_coordinator.hpp"
#include "terminal_private_product_session.hpp"
#include "m18_product_export_view_model.hpp"
#include "automatch_view_model.hpp"
#include "m21_product_status_view_model.hpp"
#include "internal/m21_private_product_analysis_coordinator.hpp"
// Compile-check L3 Product Qt owner admission in the genuine app target,
// not an unrelated standalone PreviewController unit target.
#include "internal/l3_product_qt_owner_admission.hpp"
#include "internal/m18_product_complete_binding.hpp"
#include "internal/rp_product_raw_session.hpp"
#include "internal/rp_private_review_main_host.hpp"
#include "internal/rp_private_offline_main_host.hpp"
#include "internal/rp_private_review_product_port.hpp"
#include "internal/rp_dc_reopen_source_dispatch.hpp"
#include "internal/rp_dc_audition_entry.hpp"
#include "rp_dc_analysis_view_model.hpp"
#include "internal/rp_dehum_h1_projection.hpp"
#include "rp_dehum_h1_readout_view_model.hpp"
#include "rp_offline_scan_view_model.hpp"
#include "rp_math_insight_diagnostic_view_model.hpp"
#include "overtone_diagnostic_view_model.hpp"
#include "internal/offline_process_memory.hpp"
#include "internal/offline_playback_admission.hpp"
#include "terminal_monitor_view_model.hpp"
#include "terminal_limiter_state.hpp"
#include "terminal_limiter_view_model.hpp"
#include "true_peak_static_coordinator.hpp"
#include "true_peak_live_coordinator.hpp"

#include "waveform_presentation.hpp"

#include <rgsml/platform/windows/windows_audio_playback_service.hpp>

#include <QGuiApplication>
#include <QFile>
#include <QDataStream>
#include <QTemporaryDir>
#include <QDateTime>
#include <QStringList>
#include <filesystem>
#include <functional>
#include <QIcon>
#include <QLibraryInfo>
#include <QUuid>
#include <QQmlApplicationEngine>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQuickWindow>
#include <QPointer>
#include <QScreen>
#include <QQuickItem>
#include <QVariant>
#include <QImage>
#include <QFont>
#include <QPainter>
#include <QMetaObject>
#include <cmath>
#include <QQuickStyle>
#include <QSettings>
#include <QUrl>

#include <array>
#include <optional>
#include <variant>
#include <QTimer>
#include <QEventLoop>

#include <cstdio>
#include <cstdlib>
#include <memory>
#include <optional>

namespace {

// Shared fixture geometry at namespace scope avoids MSVC's local constexpr
// unused-variable diagnostic for constants referenced only inside nested lambdas.
constexpr qint32 kRpRawEvidenceFrames=48000;
constexpr qint32 kRpRawEvidencePayloadBytes=kRpRawEvidenceFrames*4;

bool smokeWarningObserved = false;

void smokeMessageHandler(QtMsgType type, const QMessageLogContext&, const QString& message)
{
    if (type == QtWarningMsg || type == QtCriticalMsg || type == QtFatalMsg) {
        smokeWarningObserved = true;
        std::fprintf(stderr, "%s\n", message.toLocal8Bit().constData());
    }
}

}  // namespace

int main(int argc, char* argv[])
{
    QQuickStyle::setStyle(QStringLiteral("Basic"));
    QGuiApplication application(argc, argv);
    application.setApplicationName(QStringLiteral("RGS MasterLab"));
    // Frozen playback FIRs are installed *beside* the executable, never
    // linked as coefficient arrays. Resolve the real executable directory
    // once on the GUI/control thread before a playback adapter can exist.
#ifdef _WIN32
    const auto appAssetRoot=std::filesystem::path{
        QCoreApplication::applicationDirPath().toStdWString()};
#else
    const auto appAssetRoot=std::filesystem::path{
        QCoreApplication::applicationDirPath().toStdString()};
#endif
    rgsml::audio::configure_external_playback_fir_root(
        (appAssetRoot/"resources"/"fir").u16string());
    // Same optimized icon as the native Windows executable.
    application.setWindowIcon(QIcon(QStringLiteral(
        ":/rgsml/resources/RGS_MasterLab_optimized.ico")));
    const bool deploySmoke = application.arguments().contains(QStringLiteral("--rgsml-deploy-smoke"));
    // Strict research-only opt-in, NEVER a Product default. The CI-installed
    // research-only ZIP carries this explicit opt-in marker BESIDE its EXE,
    // so Windows double-click of bin/RGSMasterLab.exe exposes P2 without
    // asking a nontechnical tester to provide CLI arguments. Ordinary builds
    // do not install this marker; their ordinary Product chain is separate.
    // The exact contents avoid accidental enablement from a stray filename.
    QFile researchMarker(QCoreApplication::applicationDirPath()
        + QStringLiteral("/P2_I2_RESEARCH_ONLY.enabled"));
    const bool researchBundleOptIn = researchMarker.open(QIODevice::ReadOnly)
        && researchMarker.readAll().trimmed()
            == QByteArrayLiteral("RGSML_R1D_P2_I2_STANDALONE_RESEARCH_ONLY");
    const bool p2PreviewOptIn = researchBundleOptIn
        || application.arguments().contains(
            QStringLiteral("--rgsml-p2-i2-preview"));
    const bool rpRawExplicit=application.arguments().contains(
        QStringLiteral("--rgsml-rp-raw-preview"));
    const bool rpLegacyDiscard=application.arguments().contains(
        QStringLiteral("--rgsml-rp-legacy-discard"));
    // The ordinary Windows Product now retains RAW through the same checked
    // M18 source/preflight/lease path previously qualified as explicit preview.
    // No new restoration/correction authority is implied.
#if defined(_WIN32) && defined(_M_X64)
    const bool rpRawDefault=!p2PreviewOptIn&&!rpLegacyDiscard;
#else
    const bool rpRawDefault=false;
#endif
    const bool rpRawPreview=rpRawExplicit||rpRawDefault;
    if(rpRawExplicit&&rpLegacyDiscard){
        std::fprintf(stderr,"RP_RAW_STARTUP_MODE_CONFLICT\n");
        return EXIT_FAILURE;
    }
    const bool rpRawEvidence=application.arguments().contains(
        QStringLiteral("--rgsml-rp-raw-evidence"));
    const bool rpH1Evidence=application.arguments().contains(
        QStringLiteral("--rgsml-rp-h1-evidence"));
    if(rpH1Evidence&&!rpRawEvidence){
        std::fprintf(stderr,"RP_H1_EVIDENCE_REQUIRES_RAW_EVIDENCE\n");
        return EXIT_FAILURE;
    }
    if(rpRawEvidence&&!rpRawExplicit){
        std::fprintf(stderr,"RP_RAW_EVIDENCE_REQUIRES_PREVIEW\n");
        return EXIT_FAILURE;
    }
    if(rpRawPreview&&p2PreviewOptIn){
        std::fprintf(stderr,"RP_RAW_PREVIEW_RESEARCH_P2_CONFLICT\n");
        return EXIT_FAILURE;
    }
    const bool directAutoMatchRequested=application.arguments().contains(
        QStringLiteral("--rgsml-automatch-direct-product"));
    const bool legacyAmountRequested=application.arguments().contains(
        QStringLiteral("--rgsml-automatch-legacy-amount"));
    if((directAutoMatchRequested&&legacyAmountRequested)||
       (p2PreviewOptIn&&(directAutoMatchRequested||legacyAmountRequested))){
        std::fprintf(stderr,"AUTOMATCH_PRODUCT_STARTUP_MODE_CONFLICT\n");
        return EXIT_FAILURE;
    }
    // Explicit recovery access to the prior Amount implementation is
    // retained independently from the eventual direct Product default.
    if(legacyAmountRequested){
        qunsetenv("RGSML_AM_ENDPOINT_DIRECT_TEST");
        qunsetenv("RGSML_AM_ENDPOINT_BUTTON_TEST");
        qunsetenv("RGSML_L3_LEGACY_ORDINARY_RECOVERY");
        qunsetenv("RGSML_L3_EXISTING_INSTANCE_SEARCH");
        qunsetenv("RGSML_L3_MIXED_ORDINARY_SEARCH");
        qunsetenv("RGSML_AUTOMATCH_CANONICAL_PREVIEW");
    }
    const bool p2GuiSmoke = application.arguments().contains(
        QStringLiteral("--rgsml-p2-i2-gui-smoke"));
    if (p2GuiSmoke && !p2PreviewOptIn) {
        std::fprintf(stderr, "P2_I2_GUI_SMOKE_REQUIRES_OPT_IN\n");
        return EXIT_FAILURE;
    }
    // New ordinary Product sessions include the two bypassed manual DSPs.
    // The historical P2 research bundle keeps its independently qualified
    // topology; its combined graph is still a separate qualification.
    const bool manualMatchSmoke=application.arguments().contains(
        QStringLiteral("--rgsml-manual-match-dsp-smoke"));
    const bool manualMatchRequested=manualMatchSmoke || application.arguments().contains(
        QStringLiteral("--rgsml-manual-match-dsps"));
    const bool manualMatchOptIn=!p2PreviewOptIn;
    if(manualMatchRequested&&p2PreviewOptIn) {
        std::fprintf(stderr,"MANUAL_MATCH_DSP_RESEARCH_P2_COMBINATION_NOT_QUALIFIED\n");
        return EXIT_FAILURE;
    }
    // Opt-in CI-only REAL product Main Qt screenshot; never a user render path.
    const bool m17MainEvidence = application.arguments().contains(
        QStringLiteral("--rgsml-m17-ui-evidence"));
    if (deploySmoke) {
        qInstallMessageHandler(smokeMessageHandler);
    }

    // The local evidence fixture directory outlives every native reader
    // and PCM owner, including asynchronous waveform/analysis workers.
    std::unique_ptr<QTemporaryDir> rpEvidenceDirectory;
    if(rpRawEvidence){
        rpEvidenceDirectory=std::make_unique<QTemporaryDir>();
        if(!rpEvidenceDirectory->isValid())return EXIT_FAILURE;
    }
    // Outlive the playback service and all Product PCM owners.
    rgsml::app::internal::RpProductRawSession rpRawSession{rpRawPreview};
    rgsml::analysis::LiveSpectrumAnalyzer spectrumAnalyzer;
    spectrumAnalyzer.start();

    auto playbackService = std::make_unique<
        rgsml::platform::windows::WindowsAudioPlaybackService>();
    auto* windowsPlayback = playbackService.get();
    if (p2PreviewOptIn) {
        const auto proofMode =
            windowsPlayback->set_research_p2_src_handoff_recovery(true);
        if (!proofMode) {
            std::fprintf(stderr,
                "P2_I2_RESEARCH_SRC_HANDOFF_RECOVERY_ENABLE=FAIL\n");
            return EXIT_FAILURE;
        }
        std::fprintf(stderr,
            "P2_I2_RESEARCH_SRC_HANDOFF_RECOVERY_ENABLE=PASS\n");
    }
    windowsPlayback->attach_analyzer(&spectrumAnalyzer);

    rgsml::app::LiveSpectrumViewModel liveSpectrumViewModel{&spectrumAnalyzer};
    rgsml::app::PlaybackTransportViewModel playbackTransport{
        std::move(playbackService)};
    playbackTransport.set_pcm_prepare_handler(
        [windowsPlayback](
            rgsml::audio::AudioBufferView source,
            std::shared_ptr<const void> lifetime,
            std::optional<rgsml::core::RealizationId> realizationId) {
            return windowsPlayback->prepare_pcm(
                source, std::move(lifetime), realizationId);
        });
    playbackTransport.set_pcm_handoff_handler(
        [windowsPlayback](
            rgsml::audio::AudioBufferView source,
            std::shared_ptr<const void> lifetime,
            std::optional<rgsml::core::RealizationId> realizationId) {
            return windowsPlayback->handoff_pcm(
                source, std::move(lifetime), realizationId);
        });
    rgsml::ui::WaveformPresentation waveformPresentation;
    // AutoHeal shares only the immutable SOURCE summary, not the
    // interactive viewport, region, playhead or seek handler.
    rgsml::ui::WaveformPresentation autoHealWaveform;
    QObject::connect(&waveformPresentation,&rgsml::ui::WaveformPresentation::changed,
        &autoHealWaveform,[&waveformPresentation,&autoHealWaveform]{
            const auto state=waveformPresentation.state_token();
            if(waveformPresentation.ready()){
                const auto summary=waveformPresentation.summary();
                if(autoHealWaveform.summary()!=summary)autoHealWaveform.publish_ready(summary);
            }else if(autoHealWaveform.state_token()!=state){
                if(state==QStringLiteral("BUILDING"))autoHealWaveform.publish_building();
                else if(state==QStringLiteral("FAILED"))autoHealWaveform.publish_failed(waveformPresentation.status_text());
                else autoHealWaveform.publish_empty();
            }
        });
    rgsml::app::AuditionRegionViewModel auditionRegion{&playbackTransport};
    rgsml::app::SourceWaveformViewModel sourceWaveform{
        &waveformPresentation};
    // Independent visual evidence: REFERENCE is not the SOURCE waveform.
    // A separate cancellable worker and viewport keep both WAVs cached
    // through A/B switches; this never touches M19–M21 or the audio DSP.
    rgsml::ui::WaveformPresentation referenceWaveformPresentation;
    rgsml::app::SourceWaveformViewModel referenceWaveform{
        &referenceWaveformPresentation};
    // Independent REFERENCE region: no M18 SOURCE/Product epoch admission,
    // no DSP processing, no effect on the immutable full-file M16 analysis.
    rgsml::app::AuditionRegionViewModel referenceRegion{
        &playbackTransport,nullptr,true};
    rgsml::app::SourceSelectionViewModel sourceSelection;
    rgsml::app::MasterOutputRateState masterOutputRate;
    rgsml::app::PrepareMemoryAdviceViewModel prepareRateAdvisor{
        &sourceSelection, windowsPlayback};
    rgsml::app::AuditionSourceSelector auditionSelector{&playbackTransport};
    if (p2PreviewOptIn)
        auditionSelector.set_research_p2_seamless_target_switch(true);
    rgsml::app::TruePeakStaticCoordinator staticTruePeak;
    // C2D7: audio device callback untouched; only independently bound
    // PROCESSED sink-consumed samples reach the off-thread M16 FIR worker.
    rgsml::app::TruePeakLiveCoordinator liveTruePeak{
        [windowsPlayback] {
            return windowsPlayback->consumed_output_prefix();
        },
        [&playbackTransport] {
            return playbackTransport.playback_snapshot();
        },
        [&auditionSelector, &sourceSelection]()
            -> std::optional<rgsml::app::TruePeakLiveSource> {
            if (auditionSelector.active_target()
                    != rgsml::app::AuditionTarget::PROCESSED)
                return std::nullopt;
            const auto render = auditionSelector.processed_realization_snapshot();
            const auto id = auditionSelector.processed_realization_id();
            const auto count = rgsml::core::FrameCount::create(
                sourceSelection.frame_count());
            const auto rate = rgsml::core::SampleRate::create(
                sourceSelection.sample_rate_hz());
            const int channels = sourceSelection.channel_count();
            if (!render || !id || !count || !rate ||
                (channels != 1 && channels != 2)) return std::nullopt;
            return rgsml::app::TruePeakLiveSource{
                render, *id, rgsml::app::TruePeakExpectedSource{
                    *count.value(), *rate.value(),
                    channels == 1 ? rgsml::audio::ChannelLayout::MONO_C
                                  : rgsml::audio::ChannelLayout::STEREO_LR}};
        }};
    // Source/target/render change invalidates LIVE in the SAME Qt event,
    // before any later worker publication or the next 50-ms observer tick.
    QObject::connect(
        &auditionSelector, &rgsml::app::AuditionSourceSelector::changed,
        &liveTruePeak, &rgsml::app::TruePeakLiveCoordinator::invalidate);
    // Publication of PROCESSED never implies that it is already audible.
    QObject::connect(
        &auditionSelector, &rgsml::app::AuditionSourceSelector::changed,
        &staticTruePeak, [&auditionSelector, &staticTruePeak] {
            staticTruePeak.processed_changed(
                auditionSelector.processed_realization_snapshot(),
                auditionSelector.processed_realization_id());
        });
    auditionSelector.set_source_loop_provider([&auditionRegion] {
        return auditionRegion.loop_enabled()
            ? auditionRegion.region()
            : std::nullopt;
    });
    auditionSelector.set_reference_loop_provider([&referenceRegion] {
        return referenceRegion.loop_enabled()
            ? referenceRegion.region()
            : std::nullopt;
    });
    if (p2PreviewOptIn) {
        // Research-only M16 observation. Source/PCM/callback processing and
        // frozen provenance contract remain untouched. One 1-Hz GUI-owner
        // sample explains the exact rejected proof; never invent a peak.
        const QString tracePath =
            QCoreApplication::applicationDirPath()
                + QStringLiteral("/P2_I2_M16_DIAGNOSTIC.tsv");
        auto collectM16 = [&auditionSelector, &playbackTransport,
                           &sourceSelection, &liveTruePeak,
                           windowsPlayback, tracePath]() {
            const auto playback = playbackTransport.playback_snapshot();
            const auto consumed = windowsPlayback->consumed_output_prefix();
            const auto selected = auditionSelector.active_target();
            const bool processed = selected
                && *selected == rgsml::app::AuditionTarget::PROCESSED;
            const auto owner = auditionSelector.processed_realization_snapshot();
            const auto id = auditionSelector.processed_realization_id();
            const auto sourceCount = rgsml::core::FrameCount::create(
                sourceSelection.frame_count());
            const auto sourceRate = rgsml::core::SampleRate::create(
                sourceSelection.sample_rate_hz());
            const int channels = sourceSelection.channel_count();
            QString binding = QStringLiteral("NO_PROCESSED_TARGET");
            if (processed && !owner) binding = QStringLiteral("NO_PROCESSED_OWNER");
            else if (processed && !id) binding = QStringLiteral("NO_PROCESSED_ID");
            else if (processed && !playback) binding = QStringLiteral("NO_PLAYBACK_SNAPSHOT");
            else if (processed && !consumed) binding = QStringLiteral("NO_CONSUMED_PREFIX");
            else if (processed && (!sourceCount || !sourceRate
                                  || (channels != 1 && channels != 2)))
                binding = QStringLiteral("SOURCE_METADATA_INVALID");
            else if (processed && owner && id && playback && consumed
                     && sourceCount && sourceRate) {
                const auto source = rgsml::app::TruePeakExpectedSource{
                    *sourceCount.value(), *sourceRate.value(),
                    channels == 1 ? rgsml::audio::ChannelLayout::MONO_C
                                  : rgsml::audio::ChannelLayout::STEREO_LR};
                const auto proof = rgsml::app::bind_processed_live_input(
                    owner, *id, source, *playback.value(), *consumed.value());
                binding = proof ? QStringLiteral("PROVEN")
                    : QString::fromStdString(
                        std::string(proof.error()->message()));
            }
            const auto audible = playback
                ? playback.value()->audibleRealization.realizationId
                : std::optional<rgsml::core::RealizationId>{};
            const QStringList cols{
                QDateTime::currentDateTimeUtc().toString(
                    Qt::ISODateWithMs),
                selected ? QString::number(static_cast<int>(*selected))
                         : QStringLiteral("-1"),
                QString::number(sourceSelection.sample_rate_hz()),
                QString::number(channels),
                id ? QString::number(id->value) : QStringLiteral("0"),
                audible ? QString::number(audible->value) : QStringLiteral("0"),
                playback ? QString::number(
                    static_cast<int>(playback.value()->state))
                    : QStringLiteral("-1"),
                playback ? QString::number(
                    static_cast<int>(
                        playback.value()->audibleRealization.phase))
                    : QStringLiteral("-1"),
                consumed ? QString::number(
                    static_cast<int>(consumed.value()->reason))
                    : QStringLiteral("-1"),
                consumed ? QString::number(
                    consumed.value()->processedWatermarkExclusive)
                    : QStringLiteral("-1"),
                consumed ? QString::number(consumed.value()->srcInputRateHz)
                    : QStringLiteral("0"),
                consumed ? QString::number(consumed.value()->srcOutputRateHz)
                    : QStringLiteral("0"),
                consumed && consumed.value()->srcRetiredSourceEnd
                    ? QString::number(*consumed.value()->srcRetiredSourceEnd)
                    : QStringLiteral("-1"),
                binding.replace('\t', ' ').replace('\n', ' '),
                liveTruePeak.status_text()
            };
            QFile file(tracePath);
            if (!file.open(QIODevice::WriteOnly | QIODevice::Append
                           | QIODevice::Text)) return;
            if (file.size() == 0) {
                file.write(
                    "utc\ttarget\tsource_hz\tchannels\tprocessed_id"
                    "\taudible_id\tplay_state\taudible_phase"
                    "\tcoverage_reason\tconsumed_output_exclusive"
                    "\tsrc_input_hz\tsrc_output_hz\tsrc_retired_end"
                    "\tbinding_result\tmeter_status\n");
            }
            file.write(cols.join(QChar('\t')).toUtf8());
            file.write("\n");
        };
        // Bootstrap evidence even in a short Windows Qt cold smoke.
        collectM16();
        auto* m16DiagnosticTimer = new QTimer(&application);
        m16DiagnosticTimer->setInterval(1000);
        QObject::connect(m16DiagnosticTimer, &QTimer::timeout,
            &application, collectM16);
        m16DiagnosticTimer->start();
    }
    auto moduleRegistry = rgsml::dsp::ModuleRegistry::create_dsp_package_v1();
    if (!moduleRegistry) {
        std::fprintf(stderr, "DSP registry bootstrap refused: %s\n",
                     moduleRegistry.error()->message().c_str());
        return EXIT_FAILURE;
    }
    // Factory capability is independent from actual manual ownership.
    {
        moduleRegistry = p2PreviewOptIn
            ?rgsml::dsp::ModuleRegistry::with_streaming_true_peak_preview(std::move(*moduleRegistry.value()))
            :rgsml::dsp::ModuleRegistry::with_streaming_true_peak_automatch(std::move(*moduleRegistry.value()));
        if (!moduleRegistry) {
            std::fprintf(stderr, "Research P2 registry opt-in refused: %s\n",
                         moduleRegistry.error()->message().c_str());
            return EXIT_FAILURE;
        }
    }
    if(manualMatchOptIn) {
        moduleRegistry=rgsml::dsp::ModuleRegistry::with_dynamic_eq_offline(
            std::move(*moduleRegistry.value()));
        if(!moduleRegistry)return EXIT_FAILURE;
        moduleRegistry=rgsml::dsp::ModuleRegistry::with_transient_shaper_offline(
            std::move(*moduleRegistry.value()));
        if(!moduleRegistry)return EXIT_FAILURE;
    }
    // MBEQ is an optional ordinary capability, not a new default node.
    // The existing PEQ and every primary slot remain unchanged.
    moduleRegistry=rgsml::dsp::ModuleRegistry::with_multiband_eq(
        std::move(*moduleRegistry.value()));
    if(!moduleRegistry) {
        std::fprintf(stderr,"MBEQ registry bootstrap refused: %s\n",
            moduleRegistry.error()->message().c_str());
        return EXIT_FAILURE;
    }
    const auto chainUuid = *rgsml::core::Uuid::parse(QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString()).value();
    const auto gainUuid = *rgsml::core::Uuid::parse(QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString()).value();
    const auto eqUuid = *rgsml::core::Uuid::parse(QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString()).value();
    const auto compUuid = *rgsml::core::Uuid::parse(QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString()).value();
    const auto stereoMsUuid = *rgsml::core::Uuid::parse(QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString()).value();
    const auto terminalLimiterUuid = *rgsml::core::Uuid::parse(
        QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString()).value();
    const auto p2Uuid = *rgsml::core::Uuid::parse(
        QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString()).value();
    const auto gainInstanceId = *rgsml::dsp::ModuleInstanceId::from_uuid(gainUuid).value();
    const auto eqInstanceId = *rgsml::dsp::ModuleInstanceId::from_uuid(eqUuid).value();
    const auto compInstanceId = *rgsml::dsp::ModuleInstanceId::from_uuid(compUuid).value();
    const auto stereoMsInstanceId = *rgsml::dsp::ModuleInstanceId::from_uuid(stereoMsUuid).value();
    const auto terminalLimiterInstanceId = *rgsml::dsp::ModuleInstanceId::from_uuid(
        terminalLimiterUuid).value();
    const auto p2InstanceId = *rgsml::dsp::ModuleInstanceId::from_uuid(
        p2Uuid).value();
    // Create the canonical base first, then extend new ordinary sessions.
    // Historic saved graphs retain their exact persisted order and sound.
    auto masteringChainStateRes = rgsml::app::MasteringChainState::create_product_default(
        *moduleRegistry.value(), chainUuid, gainInstanceId, eqInstanceId,
        compInstanceId, stereoMsInstanceId);
    if (!masteringChainStateRes) {
        std::fprintf(stderr, "Manual chain bootstrap refused: %s\n",
                     masteringChainStateRes.error()->message().c_str());
        return EXIT_FAILURE;
    }
    // Install the fifth real MANUAL module before the M18 single-writer
    // admission is installed, never as an artificial presentation row.
    // The immutable registry snapshot and typed bindings travel into each
    // MasteringPreviewController job and the actual PCM renderer.
    if (p2PreviewOptIn) {
        auto parameters = rgsml::dsp::StreamingTruePeakLimiterParameters::create_default();
        if (!parameters) {
            std::fprintf(stderr, "Research P2 defaults refused: %s\n",
                         parameters.error()->message().c_str());
            return EXIT_FAILURE;
        }
        masteringChainStateRes =
            rgsml::app::MasteringChainState::with_streaming_true_peak_preview(
                std::move(*masteringChainStateRes.value()), p2InstanceId,
                *parameters.value(), false);
        if (!masteringChainStateRes) {
            std::fprintf(stderr, "Research P2 MANUAL chain refused: %s\n",
                         masteringChainStateRes.error()->message().c_str());
            return EXIT_FAILURE;
        }
    }
    if(manualMatchOptIn) {
        const auto newUuid=[](){
            return *rgsml::core::Uuid::parse(
                QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString()).value();
        };
        const auto dynamicId=rgsml::dsp::ModuleInstanceId::from_uuid(newUuid());
        const auto transientId=rgsml::dsp::ModuleInstanceId::from_uuid(newUuid());
        auto dynamic=rgsml::dsp::DynamicEqParameters::create_default(newUuid());
        auto transient=rgsml::dsp::TransientShaperParameters::create_default();
        if(!dynamicId||!transientId||!dynamic||!transient)return EXIT_FAILURE;
        masteringChainStateRes=rgsml::app::MasteringChainState::with_manual_match_dsps(
            std::move(*masteringChainStateRes.value()),*dynamicId.value(),
            std::move(*dynamic.value()),*transientId.value(),std::move(*transient.value()));
        if(!masteringChainStateRes) {
            std::fprintf(stderr,"MANUAL_MATCH_DSP_BOOTSTRAP_REFUSED=%s\n",
                masteringChainStateRes.error()->message().c_str());
            return EXIT_FAILURE;
        }
    }
    // Explicit screenshot-only bootstrap. A real typed additional
    // ordinary module is installed before the live owner epoch, never
    // in the default project or as a synthetic QML adapter.
    const auto mbeqShotDir=qEnvironmentVariable("RGSML_MBEQ_SCREENSHOT_DIR");
    const auto mbeqShotCount=qEnvironmentVariableIntValue("RGSML_MBEQ_SCREENSHOT_BANDS");
    if(!mbeqShotDir.isEmpty()){
        namespace can=rgsml::app::l3_automatch::canonical;
        namespace dsp=rgsml::dsp;
        if((mbeqShotCount!=6&&mbeqShotCount!=32)||p2PreviewOptIn||manualMatchSmoke)return EXIT_FAILURE;
        const auto newUuid=[](){
            return *rgsml::core::Uuid::parse(QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString()).value();
        };
        auto& base=*masteringChainStateRes.value();
        const auto instance=dsp::ModuleInstanceId::from_uuid(newUuid());
        std::vector<dsp::EqBandParameters> bands;
        for(int i=0;i<mbeqShotCount;++i){
            const auto t=static_cast<double>(i)/(mbeqShotCount-1);
            const auto band=dsp::EqBandParameters::create(newUuid(),true,dsp::EqFilterType::BELL,
                dsp::EqRouting::STEREO,dsp::BellPayload{60.0*std::pow(200.0,t),
                    1.7*std::sin(12.0*t)-0.25,1.4});
            if(!band)return EXIT_FAILURE;
            bands.push_back(*band.value());
        }
        const auto payload=dsp::MultiBandEqParameters::create(bands);
        if(!instance||!payload)return EXIT_FAILURE;
        const can::OrdinaryAddition add{base.instances().size()-(base.streaming_p2_preview_instance_id()?1U:0U),
            *instance.value(),std::string(can::multiband_eq_type),*payload.value()};
        const auto graph=can::stage_ordinary_additions(base.registry_snapshot(),base.chain(),
            base.execution_bindings(),std::span<const can::OrdinaryAddition>{&add,1});
        if(!graph)return EXIT_FAILURE;
        auto staged=base.prepare_ordinary_additions_state(graph->chain,graph->bindings);
        if(!staged)return EXIT_FAILURE;
        masteringChainStateRes=std::move(staged);
    }
    // Historical explicit screenshot/P2 fixture paths retain their
    // qualified topology; normal Product bootstrap uses the native bank.
    if(mbeqShotDir.isEmpty()&&!manualMatchSmoke&&!p2GuiSmoke){
        const auto newUuid=[](){
            return *rgsml::core::Uuid::parse(
                QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString()).value();
        };
        std::array<rgsml::core::Uuid,32> ids;
        for(auto& id:ids)id=newUuid();
        const auto instance=rgsml::dsp::ModuleInstanceId::from_uuid(newUuid());
        const auto payload=rgsml::dsp::native_mbeq_neutral(ids);
        if(!instance||!payload)return EXIT_FAILURE;
        masteringChainStateRes=rgsml::app::MasteringChainState::with_native_mbeq(
            std::move(*masteringChainStateRes.value()),*instance.value(),*payload.value());
        if(!masteringChainStateRes){
            std::fprintf(stderr,"NATIVE_MBEQ_BOOTSTRAP_REFUSED=%s\n",
                masteringChainStateRes.error()->message().c_str());
            return EXIT_FAILURE;
        }
    }
    auto masteringChainState = std::move(*masteringChainStateRes.value());
    if(mbeqShotDir.isEmpty()&&!manualMatchSmoke&&!p2GuiSmoke){
        const auto nativeId=masteringChainState.native_mbeq_instance_id();
        const auto nodes=masteringChainState.instances();
        const auto p2=masteringChainState.streaming_p2_preview_instance_id();
        const auto* params=nativeId
            ?masteringChainState.parameters_for_instance<rgsml::dsp::MultiBandEqParameters>(*nativeId):nullptr;
        const auto terminalCount=p2?2U:1U;
        const bool positionOk=nativeId&&nodes.size()>=terminalCount&&
            nodes[nodes.size()-terminalCount].instance_id()==*nativeId&&
            (!p2||nodes.back().instance_id()==*p2);
        const auto bypass=nativeId?masteringChainState.is_bypassed(*nativeId):
            rgsml::core::Result<bool>::failure(rgsml::core::Error{
                rgsml::core::ErrorCode::InvalidState,"NATIVE_MBEQ_MISSING"});
        const bool nativeOk=positionOk&&params&&rgsml::dsp::is_native_mbeq_neutral(*params)&&
            bypass&&*bypass.value()&&!masteringChainState.is_removable_ordinary_addition(*nativeId);
        if(deploySmoke||!nativeOk)
            std::fprintf(stdout,"NATIVE_MBEQ_DEFAULT position=%d bands=%zu bypass=%d result=%s\n",
                positionOk?1:0,params?params->bands().size():std::size_t{0},
                bypass&&*bypass.value()?1:0,nativeOk?"PASS":"FAIL");
        if(!nativeOk)return EXIT_FAILURE;
    }

    // M17 has its own real MASTER/TERMINAL DSP segment, distinct from
    // manual Gain/EQ/Compressor/Stereo-M/S and the M16 analysis-only meter.
    // The current Product audition renderer is still SOURCE_PROCESSING_RATE.
    // Do NOT route this terminal state through Render Preview or pretend
    // that it participates in audible PROCESSED until the output-rate
    // resource/identity handoff is integrated and verified.
    auto terminalLimiterStateResult =
        rgsml::app::TerminalLimiterState::create_default(
            *moduleRegistry.value(), terminalLimiterInstanceId);
    if (!terminalLimiterStateResult) {
        std::fprintf(stderr, "M17 terminal bootstrap refused: %s\n",
                     terminalLimiterStateResult.error()->message().c_str());
        return EXIT_FAILURE;
    }
    auto terminalLimiterState = std::move(*terminalLimiterStateResult.value());
    // Real typed Ceiling VM, but no accepted-render callback until the
    // production terminal job and its stale-result guard exist. QML editor
    // still remains fail-closed with limiterViewModel: null at this milestone.
    rgsml::app::TerminalLimiterViewModel terminalLimiterViewModel{
        &terminalLimiterState};
    // Product-owned but still PRIVATE: no terminal PCM/RealizationId is
    // published by this gate. It will only stage future independently
    // accepted complete OUTPUT_RATE candidates.
    rgsml::app::TerminalCandidateGate terminalCandidateGate;
    // The exact-rate Windows device seam is registered but cannot be
    // invoked by the product until a separate Processed publisher allocates
    // a unique M17 identity and authorizes an end-to-end SOURCE controller.
    rgsml::app::TerminalAudioSessionGate terminalAudioSessionGate{
        terminalCandidateGate,*windowsPlayback,
        [windowsPlayback](
            rgsml::audio::AudioBufferView pcm,
            std::shared_ptr<const void> lifetime,
            rgsml::core::RealizationId terminalIdentity) {
            return windowsPlayback->prepare_terminal_output_pcm(
                pcm,std::move(lifetime),terminalIdentity);
        }};
    // Product-owned but not callable from the UI yet: prepare a single
    // transaction entrypoint that reserves the actual selector's common
    // RealizationId namespace before installing an independently owned PCM.
    rgsml::app::TerminalPrivatePublicationCoordinator privateTerminalPublisher{
        terminalCandidateGate, terminalAudioSessionGate, playbackTransport,
        [&auditionSelector](
            std::shared_ptr<const rgsml::render::RenderResult> prepared,
            std::shared_ptr<const rgsml::render::RenderResult> manual,
            std::optional<rgsml::core::RealizationId> id) {
            return auditionSelector.reserve_private_terminal_realization_id(
                std::move(prepared),std::move(manual),id);
        }};
    static_cast<void>(privateTerminalPublisher);
    // Product-private rendering worker. OUTPUT_RATE is an explicit caller
    // parameter; no assumption about the active Windows device rate.
    rgsml::app::TerminalPrivateRenderController privateTerminalRenderer{
        terminalCandidateGate,terminalLimiterState,
        [&auditionSelector] {return auditionSelector.prepared_realization_snapshot();},
        [&auditionSelector] {return auditionSelector.processed_realization_snapshot();},
        [&auditionSelector] {return auditionSelector.processed_realization_id();},
        [&masteringChainState] {return masteringChainState.chain();}};

    // Original 14-Q0 FIRs are private and never embedded in PUBLIC FQ.
    // Standalone product reads its own EXE-relative immutable 16-FIR bank.
    // An explicit developer-only environment variable remains available for
    // native isolation tests, never for official FQ deploy smoke. No saved
    // user-profile directory can silently repair an incomplete installation.
    // Every startup independently verifies the frozen SHA/shape pins.
    const auto originalFirRoot=qgetenv("RGSML_FINAL_SRC_Q0_PRIVATE_DIR");
    // FQ cold-deploy mode never allows a developer/CI environment override
    // to disguise missing installed FIR resources. Only the application-
    // relative authenticated bank is authoritative in that mode.
    if(!deploySmoke && !originalFirRoot.isEmpty()) {
#ifdef _WIN32
        privateTerminalRenderer.set_original_q0_fir_root(
            std::filesystem::path{
                QString::fromLocal8Bit(originalFirRoot).toStdWString()});
#else
        privateTerminalRenderer.set_original_q0_fir_root(
            std::filesystem::path{originalFirRoot.constData()});
#endif
    } else {
        // A copied/moved Windows installer locates the same authenticated
        // bank beside THAT executable. Missing assets remain a truthful,
        // recoverable unavailable state (reinstall), never a profile rescue.
        privateTerminalRenderer.set_original_q0_fir_root(
            appAssetRoot/"resources"/"fir");
    }
    // One source-pinned authority shared by M17, all 6 Fs choices and
    // RAM/timing advice. A newly selected existing folder becomes effective
    // without restarting, but never changes a completed candidate.
    const auto publishFirAvailability=[&] {
        const bool ready=privateTerminalRenderer.full_original_q0_family_ready();
        masterOutputRate.set_original_q0_family_ready(ready);
        prepareRateAdvisor.set_original_q0_family_ready(ready);
    };
    QObject::connect(&privateTerminalRenderer,
        &rgsml::app::TerminalPrivateRenderController::originalQ0FamilyChanged,
        &masterOutputRate,publishFirAvailability);
    publishFirAvailability();
    if(deploySmoke&&!privateTerminalRenderer.full_original_q0_family_ready()) {
        // The official installed ZIP/EXE, not a developer's profile or
        // manual folder dialog, must authenticate all 14 original Q0 FIRs.
        std::fprintf(stderr,
            "FQ_DEPLOY_EXE_LOCAL_14_Q0_FIR_UNAVAILABLE\n");
        return EXIT_FAILURE;
    }
    rgsml::app::MasteringPreviewController previewController{
        &masteringChainState,
        [&auditionSelector] {
            return auditionSelector.prepared_realization_snapshot();
        },
        [&auditionSelector](rgsml::render::RenderResult result) {
            return auditionSelector.set_processed_realization(std::move(result));
        }
    };
    // The Product's accepted immutable PROCESSED owner is the only
    // legitimate provenance of a ready preview. Merely matching DSP
    // parameter values does not prove that playback/analysis still
    // refers to the accepted PCM after a SOURCE or Project handoff.
    previewController.set_accepted_processed_provider(
        [&auditionSelector] {
            return auditionSelector.processed_realization_snapshot();
        });
    // The opt-in research bundle writes timing evidence next to its EXE.
    // No file I/O occurs in the audio callback or on the Qt GUI thread.
    if (p2PreviewOptIn) {
        previewController.set_research_p2_timing_log_path(
            QCoreApplication::applicationDirPath()
                + QStringLiteral("/P2_I2_RENDER_TIMINGS.tsv"));
    }

    // All invalidations atomically revoke terminal device ownership and
    // discard pending OUTPUT_RATE renders before any future publication.
    // This PRIVATE session coordinator is never exposed to QML/UI yet.
    rgsml::app::TerminalPrivateProductSession privateProductSession{
        privateTerminalRenderer,privateTerminalPublisher,
        terminalCandidateGate,playbackTransport,
        [&auditionSelector] {return auditionSelector.prepared_realization_snapshot();},
        [&auditionSelector] {return auditionSelector.processed_realization_snapshot();},
        [&auditionSelector] {return auditionSelector.processed_realization_id();},
        [&auditionRegion] {
            return auditionRegion.loop_enabled()
                ? auditionRegion.region() : std::nullopt;
        },
        [&auditionSelector] {
            return auditionSelector.active_target()
                ==rgsml::app::AuditionTarget::PROCESSED;
        }};
    privateProductSession.set_offline_final_master_selection_checker(
        [&auditionSelector,&previewController,&masteringChainState] {
            const auto manual=auditionSelector.processed_realization_snapshot();
            return manual
                &&previewController.preview_status()==QStringLiteral("READY")
                &&manual->chain_revision()==masteringChainState.chain().revision()
                &&auditionSelector.offline_processed_selected_for_final_master();
        });
    privateProductSession.set_offline_source_provenance_checker(
        [&auditionSelector,&previewController,&masteringChainState] {
            const auto manual=auditionSelector.processed_realization_snapshot();
            return manual
                &&previewController.preview_status()==QStringLiteral("READY")
                &&manual->chain_revision()==masteringChainState.chain().revision()
                &&auditionSelector.offline_processed_provenance_current();
        });
    privateProductSession.set_preferred_output_rate_probe(
        [windowsPlayback](rgsml::audio::ChannelLayout layout) {
            return windowsPlayback->preferred_terminal_output_rate(layout);
        });
    // Real Windows OS-backed IMMINENT monitoring allocation is connected to
    // the verified MASTER private bridge, but NOT invoked automatically.
    // Future explicit caller MUST supply its own memory decision. There is
    // no silent admission, no rate retarget and no monitor sink installation.
    privateProductSession.set_monitoring_preflight_materializer(
        [windowsPlayback](
            rgsml::audio::AudioBufferView immutableMaster,
            rgsml::core::FrameCount block,
            std::uint64_t otherReserveBytes,
            const rgsml::app::TerminalPrivateProductSession::
                MonitoringPreallocationDecision& decision) {
            return windowsPlayback->materialize_monitoring_pcm_with_preflight(
                immutableMaster,block,otherReserveBytes,decision);
        });
    // Private-only STOPPED handoff with exact conditional device retirement
    // and MANUAL restoration via the existing selector gate. No QML entry,
    // implicit Play/Pause, SOURCE-loop mapping or M16 LIVE certificate.
    privateProductSession.set_private_monitor_transport(
        [windowsPlayback](auto pcm) {
            return windowsPlayback->prepare_monitoring_output_pcm(
                std::move(pcm));
        },
        [windowsPlayback](auto pcm) {
            return windowsPlayback->monitoring_output_is_owned(
                std::move(pcm));
        },
        [windowsPlayback](auto pcm) {
            return windowsPlayback->retire_monitoring_output_if_owned(
                std::move(pcm));
        },
        [&auditionSelector](auto manual,rgsml::core::RealizationId id,
                            rgsml::core::FrameIndex cue) {
            return auditionSelector.restore_manual_processed_after_terminal(
                std::move(manual),id,cue);
        });
    // Before Return to Source can retire a valid MASTER monitoring sink,
    // verify that the original immutable MANUAL PCM can be negotiated onto
    // the CURRENT Windows device using the exact authenticated Playback FIR.
    // This is a probe only: no QAudioSink start, no retargeting and no Stop.
    privateProductSession.set_private_monitor_manual_restore_preflight(
        [windowsPlayback](auto manual) -> rgsml::core::Status {
            if(!manual)return rgsml::core::Status::failure(rgsml::core::Error{
                rgsml::core::ErrorCode::InvalidState,
                "MONITOR_RETURN_SOURCE_OWNER_MISSING_AT_PREFLIGHT"});
            return windowsPlayback->preflight_source_pcm(manual->view());
        });
    // Exact monitor retirement precedes any SOURCE-region mutation.
    // Reject a competing region instead of silently overwriting user intent.
    privateProductSession.set_private_monitor_source_loop_reconciliation(
        [&auditionRegion](rgsml::core::FrameRange projected) {
            if(auditionRegion.loop_enabled()
               ||(auditionRegion.has_region()
                  &&auditionRegion.region()!=std::optional{projected}))
                return rgsml::core::Status::failure(rgsml::core::Error{
                    rgsml::core::ErrorCode::InvalidState,
                    "MONITOR_SOURCE_REGION_CONFLICT"});
            auto region=auditionRegion.set_region(projected);
            if(!region)return region;
            return auditionRegion.set_loop_enabled(true);
        });
    // Monitor-specific exact owner command/snapshot: Play/Pause/Stop and
    // MASTER-coordinate seek/loop. This is still PRIVATE, not QML visible;
    // no LIVE measurement or device sample rate substituted for MASTER.
    privateProductSession.set_private_monitor_controls(
        [windowsPlayback](auto owned,auto request) {
            return windowsPlayback->control_monitoring_output_if_owned(
                std::move(owned),request);
        },
        [windowsPlayback](auto owned) {
            return windowsPlayback->monitoring_master_snapshot_if_owned(
                std::move(owned));
        });
    // Explicit user-only Windows MASTER->DEVICE monitor, with no LIVE identity.
    rgsml::app::TerminalMonitorViewModel terminalMonitorViewModel{
        privateProductSession,playbackTransport};
    // PO physical #89: a denied target switch while M17 is RENDERING
    // must protect the running worker, but its precise error may not
    // remain red after the final M17 outcome. Dispatch AFTER the session
    // has notified all its native owners, avoiding reentrant target
    // callbacks; never clear unrelated SOURCE/REFERENCE/transport faults.
    QObject::connect(&privateProductSession,
        &rgsml::app::TerminalPrivateProductSession::changed,
        &auditionSelector,
        [&privateProductSession,&auditionSelector] {
            const auto status=privateProductSession.status();
            if(status==QStringLiteral("READY_TO_INSTALL")
               ||status==QStringLiteral("MEASURED_NONCONFORMING_READY")
               ||status==QStringLiteral("ERROR")
               ||status==QStringLiteral("STALE")
               ||status==QStringLiteral("IDLE"))
                auditionSelector.clear_completed_m17_render_switch_refusal();
        },Qt::QueuedConnection);
    // PREPARED/REFERENCE->PROCESSED can change Master eligibility while
    // preserving STOPPED state, duration and cue. No playbackChanged()
    // occurs in that case; publish the verified Listen affordance now,
    // without a fake Play action or additional M17 render.
    QObject::connect(&auditionSelector,
        &rgsml::app::AuditionSourceSelector::changed,
        &terminalMonitorViewModel,
        &rgsml::app::TerminalMonitorViewModel::refresh_install_availability);
    // The Qt-facing Windows service probes endpoint, negotiated rate and
    // fresh OS headroom BEFORE and AFTER the off-thread FIR. No Qt device
    // objects or memory probes ever run on the background DSP worker.
    const auto monitorMemoryDecision=[](bool allowCaution) {
        return [allowCaution](
            const rgsml::audio::MonitoringPcmPreallocationAdvice& advice)
            ->rgsml::core::Status {
            using Kind=rgsml::audio::MonitoringMemoryAdviceKind;
            if(advice.kind==Kind::RECOMMENDED_MEMORY_ONLY
                ||(advice.kind==Kind::CAUTION_LIMITED_HEADROOM&&allowCaution))
                return rgsml::core::Status::success();
            return rgsml::core::Status::failure(rgsml::core::Error{
                rgsml::core::ErrorCode::InvalidState,
                "MONITOR_MEMORY_NOT_APPROVED_OR_UNAVAILABLE"});
        };
    };
    terminalMonitorViewModel.set_async_monitoring_device(
        [windowsPlayback,monitorMemoryDecision](
            rgsml::audio::AudioBufferView master,bool allowCaution) {
            return windowsPlayback->probe_monitoring_async_device(
                master,monitorMemoryDecision(allowCaution));
        },
        [windowsPlayback,monitorMemoryDecision](
            const rgsml::platform::windows::MonitoringAsyncDevicePlan& plan,
            rgsml::audio::AudioBufferView master,bool allowCaution) {
            return windowsPlayback->recheck_monitoring_async_device(
                plan,master,monitorMemoryDecision(allowCaution));
        });
    terminalMonitorViewModel.set_offline_master_authorizer(
        [&auditionSelector,&previewController,&masteringChainState]
            () -> rgsml::core::Status {
            if(auditionSelector.active_target()
                ==rgsml::app::AuditionTarget::PROCESSED)
                return rgsml::core::Status::success();
            const auto manual=auditionSelector.processed_realization_snapshot();
            if(!manual
               ||previewController.preview_status()!=QStringLiteral("READY")
               ||manual->chain_revision()!=masteringChainState.chain().revision())
                return rgsml::core::Status::failure(rgsml::core::Error{
                    rgsml::core::ErrorCode::InvalidState,
                    "OFFLINE_MASTER_REQUIRES_CURRENT_MANUAL_CHAIN_REVISION"});
            return auditionSelector.authorize_offline_processed_for_final_master();
        },
        [&auditionSelector,&previewController,&masteringChainState] {
            const auto processed=auditionSelector.processed_realization_snapshot();
            return processed && previewController.preview_status()==QStringLiteral("READY")
                && processed->chain_revision()==masteringChainState.chain().revision();
        });
    QObject::connect(&previewController,&rgsml::app::MasteringPreviewController::changed,
        &terminalMonitorViewModel,
        &rgsml::app::TerminalMonitorViewModel::refresh_install_availability);
    // Product-private output rate is now explicitly discoverable but no
    // automatic call or QML sonic activation takes place.
    // A PRIVATE read-only GR presenter. It observes actual Windows-worker
    // consumed OUTPUT_RATE frames and their exact active M17 applied gains.
    // No user-accessible activation/publishing is introduced by this wiring;
    // absent private sink ownership remains UNAVAILABLE (never fake zero).
    rgsml::app::TerminalPrivateGrViewModel terminalPrivateGrViewModel{
        [&privateProductSession,windowsPlayback] {
            return rgsml::app::observe_private_terminal_consumed_output(
                privateProductSession,
                [windowsPlayback](std::optional<std::uint64_t> generation) {
                    return windowsPlayback->consumed_output_prefix(generation);
                });
        }};
    terminalPrivateGrViewModel.set_offline_observation(
        [&privateProductSession] {
            return privateProductSession.capture_offline_gr_for_display();
        });
    rgsml::app::TerminalPostLimiterTruePeakCoordinator terminalPostMeter{
        [&privateProductSession,windowsPlayback] {
            return rgsml::app::observe_private_terminal_consumed_output(
                privateProductSession,
                [windowsPlayback](std::optional<std::uint64_t> generation) {
                    return windowsPlayback->consumed_output_prefix(generation);
                });
        }};
    QObject::connect(&privateProductSession,
        &rgsml::app::TerminalPrivateProductSession::changed,
        &terminalPostMeter,
        &rgsml::app::TerminalPostLimiterTruePeakCoordinator::invalidate);
    QObject::connect(&playbackTransport,
        &rgsml::app::PlaybackTransportViewModel::playbackChanged,
        &terminalPrivateGrViewModel,
        &rgsml::app::TerminalPrivateGrViewModel::refresh);
    QObject::connect(&privateProductSession,
        &rgsml::app::TerminalPrivateProductSession::changed,
        &terminalPrivateGrViewModel,
        &rgsml::app::TerminalPrivateGrViewModel::invalidate);
    QObject::connect(&privateProductSession,
        &rgsml::app::TerminalPrivateProductSession::changed,
        &terminalPrivateGrViewModel,
        &rgsml::app::TerminalPrivateGrViewModel::refresh);
    // The only product ON/BYPASS conductor. The adapter calls the typed
    // ViewModel; its accepted-state signal now drives exact-source,
    // reversible, output-owned device installation (no modal rate prompt).
    // Device-rate SRC applies only to audition, never to final WAV master.
    rgsml::app::TerminalProductActivationCoordinator terminalProductActivation{
        terminalLimiterState,terminalLimiterViewModel,auditionSelector,
        playbackTransport,privateProductSession};
    terminalProductActivation.set_master_rate_state(masterOutputRate);
    // The selector must ask the established M17 coordinator to park an
    // accepted Master BEFORE an independent target switch retires DEVICE
    // playback. SOURCE/REFERENCE waveform navigation never rerenders M17.
    auditionSelector.set_independent_audition_preflight(
        [&terminalProductActivation](rgsml::app::AuditionTarget target) {
            return terminalProductActivation.can_begin_independent_audition(target);
        });
    auditionSelector.set_before_independent_audition(
        [&terminalProductActivation](rgsml::app::AuditionTarget target) {
            return terminalProductActivation.before_independent_audition(target);
        });
    // Separate from sourceDerivedActive_: the M17 monitor can own an
    // anonymous DEVICE while SOURCE routing is suspended. REFERENCE
    // Region must never send set_loop to that foreign audio owner.
    playbackTransport.set_reference_audition_checker(
        [&auditionSelector,&terminalMonitorViewModel] {
            // A newly installed GOLD file owns the playback service
            // before AuditionSourceSelector publishes activeTarget=GOLD.
            // Permit only its synchronous loop rearm interval as well as
            // steady-state GOLD. Anonymous M17 monitor stays excluded.
            return (auditionSelector.gold_active()
                    ||auditionSelector.reference_device_installing())
                &&!terminalMonitorViewModel.monitor_exclusive();
        });
    // Cross-rate measured NON-CONFORMING preview uses the same Windows
    // endpoint/RAM evidence as verified Master Audition, but NOT its
    // verified master transport ticket. Caution is denied unless a separate
    // future GUI consent action explicitly authorizes that RAM policy.
    terminalProductActivation.set_measured_device_async(
        [windowsPlayback,monitorMemoryDecision](
            rgsml::audio::AudioBufferView measuredMaster) {
            return windowsPlayback->probe_monitoring_async_device(
                measuredMaster,monitorMemoryDecision(false));
        },
        [windowsPlayback,monitorMemoryDecision](
            const rgsml::platform::windows::MonitoringAsyncDevicePlan& plan,
            rgsml::audio::AudioBufferView measuredMaster) {
            return windowsPlayback->recheck_monitoring_async_device(
                plan,measuredMaster,monitorMemoryDecision(false));
        });
    terminalMonitorViewModel.set_installed_m17_handoff(
        [&terminalProductActivation] {
            return terminalProductActivation.can_handoff_installed_to_monitor();
        },
        [&terminalProductActivation] {
            return terminalProductActivation.handoff_installed_to_monitor();
        },
        [&terminalProductActivation] {
            terminalProductActivation.restore_ready_after_monitor_return();
        });
    // Historical ACT is visible ONLY when the current MANUAL PCM is still
    // the exact chain revision and the M17 terminal state/parameters are
    // unchanged. A->B->A Ceiling edits never resurrect old measurements.
    prepareRateAdvisor.set_active_ceiling_provider(
        [&terminalLimiterViewModel] {
            return terminalLimiterViewModel.ceiling_db_tp();
        });
    prepareRateAdvisor.set_active_revision_provider(
        [&auditionSelector,&masteringChainState,&terminalLimiterState]()
            ->std::optional<rgsml::app::AcceptedPrepareRevisionKey> {
            const auto manual=auditionSelector.processed_realization_snapshot();
            if(!manual
               ||manual->chain_revision()!=masteringChainState.chain().revision())
                return std::nullopt;
            return rgsml::app::AcceptedPrepareRevisionKey{
                manual->chain_revision(),
                terminalLimiterState.chain().revision(),
                terminalLimiterState.parameter_revision()};
        });
    // The same host-advice policy gates whole-Prepare ranges: >=3 accepted
    // complete runs, matching active source/rate/ceiling/revisions. No
    // synthetic CPU benchmark is a stand-in for Final SRC or M16 cost.
    terminalProductActivation.set_host_total_eta_provider(
        [&prepareRateAdvisor](std::int64_t targetRate) {
            return prepareRateAdvisor.predicted_whole_prepare_us(targetRate);
        });
    terminalProductActivation.set_provisional_dsp_eta_provider(
        [&prepareRateAdvisor](std::int64_t targetRate) {
            return prepareRateAdvisor.provisional_dsp_compute_us(targetRate);
        });
    QObject::connect(&terminalLimiterViewModel,
        &rgsml::app::TerminalLimiterViewModel::acceptedStateChanged,
        &prepareRateAdvisor,
        &rgsml::app::PrepareMemoryAdviceViewModel::current_revision_changed);
    // A committed M17 edit may immediately trigger a real terminal render.
    // Stop the disposable six-rate CPU calibration so it cannot compete
    // with the single product Prepare. Draft edits and repaint do not abort.
    QObject::connect(&terminalLimiterViewModel,
        &rgsml::app::TerminalLimiterViewModel::acceptedStateChanged,
        &prepareRateAdvisor,
        &rgsml::app::PrepareMemoryAdviceViewModel::cancel_calibration);
    QObject::connect(&previewController,
        &rgsml::app::MasteringPreviewController::changed,
        &prepareRateAdvisor,
        &rgsml::app::PrepareMemoryAdviceViewModel::current_revision_changed);
    // Read-only exact-owner telemetry: real immutable MASTER has already
    // passed the terminal M16 gate. No re-render, no device or PCM allocation.
    QObject::connect(&privateTerminalRenderer,
        &rgsml::app::TerminalPrivateRenderController::changed,
        &prepareRateAdvisor,
        [&privateTerminalRenderer,&prepareRateAdvisor] {
            // A direct C++ request_private() can bypass prepareRequested.
            // Revoke disposable CPU calibration as soon as the authoritative
            // renderer signals RENDERING; a prior completed ACT stays read-only.
            if(privateTerminalRenderer.status()==QStringLiteral("RENDERING")) {
                prepareRateAdvisor.cancel_calibration();
                return;
            }
            const auto x=privateTerminalRenderer.last_approved_prepare_timing();
            if(!x)return;
            if(x->layout!=rgsml::audio::ChannelLayout::MONO_C
               &&x->layout!=rgsml::audio::ChannelLayout::STEREO_LR)return;
            const auto channels=x->layout==rgsml::audio::ChannelLayout::MONO_C
                ?1:2;
            const rgsml::app::AcceptedPrepareObservation observed{
                privateTerminalRenderer.render_invocation_count(),
                x->source_rate.value(),x->master_rate.value(),
                x->source_frames.value(),channels,x->ceiling_db_tp,
                x->manual_chain_revision,x->terminal_chain_revision,
                x->terminal_parameter_revision,
                x->queue_us,x->render_wall_us,x->src_us,
                x->m17_core_us,x->m16_primary_us};
            prepareRateAdvisor.observe_approved_prepare(observed);
        });
    // A real full-track M17 Prepare supersedes disposable host benchmarks.
    // Cancel at the exact request signal, before any renderer CPU work,
    // without touching the source/MANUAL playback identity.
    QObject::connect(&terminalLimiterViewModel,
        &rgsml::app::TerminalLimiterViewModel::prepareRequested,
        &prepareRateAdvisor,
        &rgsml::app::PrepareMemoryAdviceViewModel::cancel_calibration);
    // Never let a disposable high-CPU microbenchmark overlap an exact
    // DEVICE audition lease. The verified MASTER itself is untouched.
    QObject::connect(&privateProductSession,
        &rgsml::app::TerminalPrivateProductSession::changed,
        &prepareRateAdvisor,
        [&privateProductSession,&prepareRateAdvisor] {
            if(privateProductSession.monitoring_transaction_active())
                prepareRateAdvisor.cancel_calibration();
        });
    // The C++ service must enforce the same exclusivity as the QML button:
    // callers can invoke calibrate() directly when the popup is not shown.
    const auto rpDcActivity=std::make_shared<std::atomic<bool>>(false);
    prepareRateAdvisor.set_calibration_activity_guard(
        [&privateProductSession,&privateTerminalRenderer,rpDcActivity] {
            return !rpDcActivity->load(std::memory_order_acquire)&&
                !privateProductSession.monitoring_transaction_active()
                &&privateTerminalRenderer.status()!=QStringLiteral("RENDERING");
        });
    masterOutputRate.set_target_selection_guard(
        [&privateProductSession]() noexcept {
            return !privateProductSession.monitoring_transaction_active();
        });
    QObject::connect(&privateProductSession,
        &rgsml::app::TerminalPrivateProductSession::changed,
        &masterOutputRate,
        [&masterOutputRate] { masterOutputRate.refresh_selection_availability(); });
    // Ordinary manual-preview updates are not terminal AUDIO errors. The
    // conductor retires a live terminal before publication of a new MANUAL
    // owner; the old blanket cancel-on-changed caused ERROR/BYPASS instead.
    QObject::connect(&previewController,
        &rgsml::app::MasteringPreviewController::changed,
        &terminalProductActivation,
        [&previewController,&terminalProductActivation] {
            terminalProductActivation.manual_preview_changed(
                previewController.preview_status());
        });
    QObject::connect(&auditionRegion,
        &rgsml::app::AuditionRegionViewModel::changed,
        &terminalProductActivation,
        &rgsml::app::TerminalProductActivationCoordinator::loop_context_changed);
    rgsml::app::GainViewModel gainViewModel{&masteringChainState, &previewController};
    rgsml::app::EqViewModel eqViewModel{&masteringChainState, &previewController};
    rgsml::app::CompressorViewModel compressorViewModel{&masteringChainState, &previewController};
    compressorViewModel.setTelemetryProviders(
        [&auditionSelector]()
            -> std::shared_ptr<const rgsml::render::CompressorTelemetrySidecar> {
            const auto processed =
                auditionSelector.processed_realization_snapshot();
            if (processed == nullptr) {
                return {};
            }
            const auto& sidecar =
                processed->compressor_telemetry_sidecar();
            if (!sidecar.has_value() || !sidecar->valid) {
                return {};
            }
            return std::shared_ptr<const rgsml::render::CompressorTelemetrySidecar>(
                processed, &*sidecar);
        },
        [&playbackTransport]() {
            return playbackTransport.playback_snapshot();
        },
        [&auditionSelector]() {
            const auto target = auditionSelector.active_target();
            if (!target.has_value()) {
                return rgsml::render::AuditionTarget::PREPARED;
            }
            switch (*target) {
            case rgsml::app::AuditionTarget::RAW:
                // No compressor telemetry belongs to RAW. PREPARED here
                // is the existing non-PROCESSED telemetry suppression.
            case rgsml::app::AuditionTarget::PREPARED:
                return rgsml::render::AuditionTarget::PREPARED;
            case rgsml::app::AuditionTarget::PROCESSED:
                return rgsml::render::AuditionTarget::PROCESSED;
            case rgsml::app::AuditionTarget::GOLD:
                return rgsml::render::AuditionTarget::GOLD;
            }
            return rgsml::render::AuditionTarget::PREPARED;
        },
        [&auditionSelector, &masteringChainState]()
            -> std::optional<rgsml::core::RealizationId> {
            const auto accepted = auditionSelector.processed_realization_snapshot();
            const auto id = auditionSelector.processed_realization_id();
            if (!accepted || !id) {
                return std::nullopt;
            }
            for (const auto& signature : accepted->signatures()) {
                if (signature.instance_id == masteringChainState.compressor_instance_id() &&
                    signature.type_id == "rgsml.dsp.compressor" &&
                    signature.disposition ==
                        rgsml::render::ModuleExecutionDisposition::BYPASS_IDENTITY &&
                    std::holds_alternative<
                        rgsml::render::CompressorExecutionSignaturePayload>(
                            signature.payload)) {
                    // This is a published immutable render signature; the
                    // resolver still checks that ID is ACTUALLY audible.
                    return id;
                }
            }
            return std::nullopt;
        });
    // B4c2c: bind M/S observation to PUBLISHED render identity and the
    // independent audible playback clock. Creating the observer does not
    // opt a Stereo/M-S DSP node into legacy three-module projects.
    rgsml::app::StereoMsViewModel stereoMsViewModel{
        &masteringChainState, &previewController};
    stereoMsViewModel.setTelemetryProviders(
        [&auditionSelector]() -> rgsml::app::StereoMsViewModel::AcceptedRenderEvidence {
            return {
                auditionSelector.processed_realization_snapshot(),
                auditionSelector.processed_realization_id()};
        },
        [&playbackTransport]() {
            return playbackTransport.playback_snapshot();
        },
        [&auditionSelector]() {
            const auto target = auditionSelector.active_target();
            return target.has_value() &&
                   *target == rgsml::app::AuditionTarget::PROCESSED;
        });
    // PO 2026-10-22: restore standalone REAL-TIME M16 ANALYSIS entry.
    // It is NOT a ProcessingChain DSP and modifies no PCM. M17 is a
    // distinct MASTER/TERMINAL finalization row, below the LIVE chain.
    // This supersedes ONLY the former shared-editor UI presentation.
    rgsml::app::DspChainAdapterModel dspChainAdapterModel{
        &gainViewModel, &eqViewModel, &compressorViewModel,
        &masteringChainState, QStringLiteral("Mastering"),
        nullptr, &stereoMsViewModel, true,
        &terminalLimiterState, &terminalLimiterViewModel,
        &terminalMonitorViewModel, &previewController};

    if(!p2PreviewOptIn)dspChainAdapterModel.enableProductP2Slot(p2InstanceId);

    rgsml::app::DspPresetController dspPresetController{
        &masteringChainState,&previewController,&dspChainAdapterModel};

    rgsml::app::GoldSelectionViewModel goldSelection{
        &auditionSelector};
    // The Gold picker is the ONLY owner of the REFERENCE resource and
    // selection revision. Redundant Qt changed signals must never cause
    // the 3-minute REFERENCE waveform to be rebuilt or re-read.
    QObject::connect(&goldSelection,
        &rgsml::app::GoldSelectionViewModel::changed,
        &referenceWaveformPresentation,
        [&goldSelection,&referenceWaveform,&referenceRegion,
         lastRevision=std::uint64_t{0}]() mutable {
            const auto selected=goldSelection.selection_revision();
            if(selected==lastRevision)return;
            lastRevision=selected;
            const auto* resource=goldSelection.gold_resource();
            if(resource) {
                const auto& info=resource->wav_info();
                referenceRegion.source_committed(
                    info.frame_count(),info.audio_format().sample_rate());
                referenceWaveform.source_committed(resource->reference());
            } else {
                referenceRegion.clear_independent_reference();
                referenceWaveform.clear();
            }
        });
    rgsml::app::ProjectSessionViewModel projectSession{
        &sourceSelection, &goldSelection, &auditionRegion, &playbackTransport,
        &masteringChainState, &gainViewModel, &eqViewModel, &dspChainAdapterModel, &previewController};
    projectSession.set_master_output_rate_state(&masterOutputRate);
    projectSession.set_reference_region_view_model(&referenceRegion);
    sourceSelection.set_source_committed_handler(
        [&sourceWaveform, &sourceSelection, &auditionRegion,
         &auditionSelector, &goldSelection, &dspChainAdapterModel, &projectSession,
         &stereoMsViewModel, &compressorViewModel,
         &staticTruePeak, &liveTruePeak, &terminalProductActivation,
         &masterOutputRate](
            const rgsml::core::ResourceReference& source) {
            // Prevent a prior source's slow C1 and C2 work becoming current.
            liveTruePeak.invalidate();
            staticTruePeak.invalidate_source();
            const auto frameCount = rgsml::core::FrameCount::create(
                sourceSelection.frame_count());
            // Preferred Project/Render rate only; M17 device-derived render
            // remains unchanged until master/device ownership is integrated.
            masterOutputRate.source_committed(sourceSelection.sample_rate_hz());
            const auto sampleRate = rgsml::core::SampleRate::create(
                sourceSelection.sample_rate_hz());
            if (frameCount && sampleRate) {
                auditionRegion.source_committed(
                    *frameCount.value(), *sampleRate.value());
            }
            const auto prepared = auditionSelector.source_committed(source);
            if (prepared) {
                // New accepted SOURCE provenance may clear a stale M17
                // audio error, never resurrect an old private/device owner.
                terminalProductActivation.source_committed_successfully();
            }
            if (prepared && frameCount && sampleRate) {
                const int channelCount = sourceSelection.channel_count();
                if (channelCount == 1 || channelCount == 2) {
                    staticTruePeak.source_committed(
                        source, rgsml::app::TruePeakExpectedSource{
                            *frameCount.value(), *sampleRate.value(),
                            channelCount == 1
                                ? rgsml::audio::ChannelLayout::MONO_C
                                : rgsml::audio::ChannelLayout::STEREO_LR});
                    staticTruePeak.processed_changed(
                        auditionSelector.processed_realization_snapshot(),
                        auditionSelector.processed_realization_id());
                }
            }
            if (prepared) {
                // New source identity: clear previous GR regardless of whether
                // project-open is restoring existing DSP parameter values.
                compressorViewModel.resetTelemetryForNewSource();
                static_cast<void>(auditionSelector.switch_to(
                    rgsml::app::AuditionTarget::PREPARED));
                if (!projectSession.is_committing_project_open()) {
                    dspChainAdapterModel.resetForNewSource();
                }
            }
            goldSelection.sourceChanged();
            sourceWaveform.source_committed(source);
            // Use the committed source's real format AFTER the adapter's
            // new-source reset has invalidated prior format evidence.
            stereoMsViewModel.setSignalFormat(
                static_cast<double>(sourceSelection.sample_rate_hz()),
                sourceSelection.channel_count());
        });
    // M18 active Product wiring. The M17 legacy void SOURCE callback above
    // remains for compatibility with unguarded tests and historical paths;
    // after the complete M18 binder is installed below, this checked
    // status-returning route exclusively handles real SOURCE commits.
    // The physical SOURCE batch spans all nested Product resets, including
    // M17 terminal retirement and M11–15 reset-to-default operations.
    sourceSelection.set_private_m18_checked_source_committed_handler(
        [&sourceWaveform, &sourceSelection, &auditionRegion,
         &auditionSelector, &goldSelection, &dspChainAdapterModel,
         &projectSession, &stereoMsViewModel, &compressorViewModel,
         &staticTruePeak, &liveTruePeak, &terminalProductActivation,
         &masterOutputRate,&rpRawSession,rpRawPreview,&playbackTransport](
            const rgsml::core::ResourceReference& source)
                ->rgsml::core::Status {
            liveTruePeak.invalidate();
            staticTruePeak.invalidate_source();
            const auto frameCount=rgsml::core::FrameCount::create(
                sourceSelection.frame_count());
            if(!frameCount)
                return rgsml::core::Status::failure(*frameCount.error());
            const auto rate=rgsml::core::SampleRate::create(
                sourceSelection.sample_rate_hz());
            if(!rate)
                return rgsml::core::Status::failure(*rate.error());
            // The old void rate reset would be silently ignored under an
            // installed M18 gate. The bool child admission shares SOURCE's
            // already-held physical epoch and must fail closed on BUSY.
            if(!masterOutputRate.try_source_committed_for_m18(
                    sourceSelection.sample_rate_hz()))
                return rgsml::core::Status::failure(rgsml::core::Error{
                    rgsml::core::ErrorCode::InvalidState,
                    "M18_PRODUCT_SOURCE_RATE_MUTATION_REFUSED"});
            auditionRegion.source_committed(*frameCount.value(),*rate.value());
            using Selector=rgsml::app::AuditionSourceSelector;
            auto* reopen=projectSession.private_rp_reopen_source_dispatch();
            if(reopen&&!rpRawPreview)
                return rgsml::core::Status::failure(rgsml::core::Error{
                    rgsml::core::ErrorCode::InvalidState,"RP_REOPEN_REQUIRES_RAW_PREVIEW"});
            auto prepared=reopen?
                reopen->consume(auditionSelector,sourceSelection,source):
                rpRawPreview?
                auditionSelector.source_committed(source,nullptr,Selector::RawRetention::retain_immutable,{},
                    [&rpRawSession,&playbackTransport](const Selector::RawAllocationRequest& request){
                        return rpRawSession.acquire_current(request,
                            rgsml::app::offline::transport_idle_for_concurrency(playbackTransport.playback_snapshot()));
                    }):
                auditionSelector.source_committed(source);
            if(!prepared)return prepared;
            // The terminal M17 device handoff and QML displays may only
            // observe an accepted fresh SOURCE. Consent is never minted here.
            terminalProductActivation.source_committed_successfully();
            const int channels=sourceSelection.channel_count();
            if(channels==1 ||channels==2) {
                staticTruePeak.source_committed(
                    source,rgsml::app::TruePeakExpectedSource{
                        *frameCount.value(),*rate.value(),
                        channels==1?rgsml::audio::ChannelLayout::MONO_C
                                   :rgsml::audio::ChannelLayout::STEREO_LR});
                staticTruePeak.processed_changed(
                    auditionSelector.processed_realization_snapshot(),
                    auditionSelector.processed_realization_id());
            }
            compressorViewModel.resetTelemetryForNewSource();
            const auto switched=auditionSelector.switch_to(
                rgsml::app::AuditionTarget::PREPARED);
            if(!switched)return switched;
            if(!projectSession.is_committing_project_open())
                dspChainAdapterModel.resetForNewSource();
            goldSelection.sourceChanged();
            sourceWaveform.source_committed(source);
            stereoMsViewModel.setSignalFormat(
                static_cast<double>(sourceSelection.sample_rate_hz()),
                sourceSelection.channel_count());
            return rgsml::core::Status::success();
        });
    if(rpRawPreview){
        sourceSelection.set_private_m18_source_candidate_preflight(
            [&rpRawSession,&playbackTransport,&projectSession,&auditionSelector,&sourceSelection](
                const rgsml::audio::SourceResource& candidate){
                if(auto* reopen=projectSession.private_rp_reopen_source_dispatch())
                    return reopen->preflight(auditionSelector,sourceSelection,candidate);
                return rpRawSession.preflight_current(candidate,
                    rgsml::app::offline::transport_idle_for_concurrency(playbackTransport.playback_snapshot()));
            });
    }
    // M18 Product authority: install once, before QML can issue Export.
    // No SOURCE is selected at startup. The supported seed rate below is
    // only a valid, UNCONSENTED identity; it grants NO right to export.
    // The first physical SOURCE batch advances its generation, and the
    // queued post-publication reconciliation records the real rate/revision.
    using M18Binding=rgsml::app::internal::M18ProductCompleteBinding;
    using M18Identity=rgsml::platform::windows::internal::M18ProductExportIdentity;
    using M18TicketAuthority=rgsml::platform::windows::internal::
        M18ProductEpochTicketAuthority;
    const auto m18StartupRate=masterOutputRate.has_supported_master_rate()
        ?static_cast<std::uint32_t>(masterOutputRate.master_rate_hz())
        :std::uint32_t{48000};
    const M18Identity m18InitialIdentity{
        1U,1U,1U,masteringChainState.chain().revision(),
        m18StartupRate,masterOutputRate.rate_revision()};
    auto m18TicketAuthority=std::make_shared<M18TicketAuthority>(
        1U,m18InitialIdentity);
    rgsml::platform::windows::internal::M18OwnerMutationFanout m18Fanout{
        m18TicketAuthority,1U,m18InitialIdentity};
    M18Binding::Controllers m18Controllers{{
        projectSession,sourceSelection,masterOutputRate,
        masteringChainState,auditionSelector,auditionRegion,
        goldSelection,terminalLimiterState},
        privateProductSession,terminalCandidateGate};
    const auto m18Bound=M18Binding::bind(m18Controllers,m18Fanout);
    if(!m18Bound) {
        std::fprintf(stderr,"M18 Product guard bootstrap refused: %s\\n",
            m18Bound.error()->message().c_str());
        return EXIT_FAILURE; // Fail closed: never expose an unguarded Export.
    }
    // A single Product action owns consent, worker and acknowledgement.
    // Destruction order is UI -> action/cancel -> fanout -> ticket authority;
    // the detached worker sees only immutable PCM and a revocable Qt-free
    // lease, never the QObject or its controller references.
    rgsml::app::internal::M18PrivateProductExportAction m18ExportAction{
        m18Controllers,m18Fanout};
    rgsml::app::M18ProductExportViewModel m18ExportViewModel{
        m18ExportAction,m18Controllers};
    // Keep the large native action storage off the Windows main stack,
    // just as in the actual qualified ViewModel lifecycle fixture.
    // Writer181 activation candidate. Promotion of this commit requires
    // successful CI180 Product and changed-path musical qualification.
    // Explicit legacy recovery remains available; no implicit downgrade
    // or project migration.
    constexpr bool directOrdinaryProductDefault=true;
    const bool directOrdinaryProductCandidate=!p2PreviewOptIn&&!legacyAmountRequested&&
        (directOrdinaryProductDefault||directAutoMatchRequested);
    using AutoMatchEngine=rgsml::app::AutoMatchViewModel::EngineComposition;
#if defined(RGSML_PRODUCT_AUTOMATCH_V2)
    const auto autoMatchEngine=directOrdinaryProductCandidate?AutoMatchEngine::v2_product:AutoMatchEngine::v1;
#else
    constexpr auto autoMatchEngine=AutoMatchEngine::v1;
#endif
    const auto offlineProfilePreference=std::make_shared<rgsml::app::offline::ProcessingProfilePreference>();
    const auto autoMatchOwner=std::make_unique<rgsml::app::AutoMatchViewModel>(
        m18Controllers,m18Fanout,auditionSelector,goldSelection,nullptr,directOrdinaryProductCandidate,
        directOrdinaryProductCandidate,autoMatchEngine,offlineProfilePreference);
    auto& autoMatchViewModel=*autoMatchOwner;
    autoMatchViewModel.bind_offline_transport(playbackTransport);
    if(deploySmoke){
        std::fprintf(stdout,"RP_RAW_PRODUCT_MODE=%s\n",rpRawExplicit?"explicit-preview":rpRawDefault?"guarded-default":"legacy-discard");
        const auto mode=autoMatchViewModel.endpoint_direct_mode()?"direct":
            autoMatchViewModel.endpoint_button_mode()?"toggle":"legacy-amount";
        std::fprintf(stdout,"AUTOMATCH_PRODUCT_STARTUP_MODE=%s\n",mode);
        std::fprintf(stdout,"AUTOMATCH_PRODUCT_ENGINE=%s\n",autoMatchEngine==AutoMatchEngine::v2_product?"V2":"V1");
        std::fflush(stdout);
    }
    // CI #120 qualified the real canonical owner lifecycle. Clean ordinary
    // projects now use it by default; exact historic linked owners retain
    // compatibility, and incompatible graphs never migrate silently.
    // The explicit canonical preview remains stricter than the default.
    if(!p2PreviewOptIn){
        if(qEnvironmentVariableIntValue("RGSML_AUTOMATCH_CANONICAL_PREVIEW")==1)
            autoMatchViewModel.enable_canonical_product_preview();
        else autoMatchViewModel.enable_canonical_product_default();
    }

    // M19-M21 use the real M18 Product authority and independent
    // SOURCE / REFERENCE owners. The status envelope remains strictly
    // readiness-only; a separate PO-authorized DEVELOPMENT readout
    // exposes genuine current numerical evidence without granting
    // Phase-6 certified publication or export consent.
    rgsml::app::internal::M21ProductPublicationInbox m21ProductInbox;
    rgsml::app::M21ProductStatusViewModel m21ProductStatusViewModel{
        m18Controllers,m18Fanout,auditionSelector,goldSelection,
        m21ProductInbox};
    // Private Product evidence only: a single Qt-free worker analyzes
    // immutable PREPARED, independent REFERENCE, or genuine PROCESSED.
    // The 250ms owner loop never performs PCM I/O or numerical DSP;
    // each completion is reauthenticated under the current M18 owner.
    // AnalysisReadouts is DEVELOPMENT-only; Phase-6 release stays gated.
    rgsml::app::internal::RpDcAnalysisCoordinator rpDcCoordinator{
        auditionSelector,sourceSelection,m18Fanout};
    rgsml::app::internal::RpDehumH1Coordinator rpH1Coordinator{
        auditionSelector,sourceSelection,m18Fanout,rpRawSession};
    autoMatchViewModel.bind_rp_diagnostic_activity(rpH1Coordinator.activity_signal());
    m18ExportViewModel.bind_rp_diagnostic_activity(rpH1Coordinator.activity_signal());
    privateTerminalRenderer.bind_rp_diagnostic_activity(rpH1Coordinator.activity_signal());
    autoMatchViewModel.bind_rp_intervention_activity(rpDcActivity);
    m18ExportViewModel.bind_rp_intervention_activity(rpDcActivity);
    privateTerminalRenderer.bind_rp_intervention_activity(rpDcActivity);
    previewController.bind_rp_intervention_activity(rpDcActivity);
    terminalMonitorViewModel.bind_rp_intervention_activity(rpDcActivity);
    terminalProductActivation.bind_rp_intervention_activity(rpDcActivity);
    const auto rpOfflineScanActivity=std::make_shared<std::atomic<bool>>(false);
    rgsml::app::internal::M21PrivateProductAnalysisCoordinator
        m21AnalysisCoordinator{
            m18Controllers,m18Fanout,auditionSelector,goldSelection,
            m21ProductInbox,m21ProductStatusViewModel,
            [&previewController] {
                return previewController.published_preview_matches_current_bindings();
            },
            [&autoMatchViewModel,&rpDcCoordinator,&rpH1Coordinator,rpDcActivity,rpOfflineScanActivity] {
                return !rpOfflineScanActivity->load(std::memory_order_acquire)&&
                    !rpDcActivity->load(std::memory_order_acquire)&&
                    !autoMatchViewModel.busy()&&!rpDcCoordinator.busy()&&!rpH1Coordinator.busy();}};
    rgsml::app::RpDcAnalysisViewModel rpDcViewModel{rpDcCoordinator,
        [&autoMatchViewModel,&m21AnalysisCoordinator,&playbackTransport,&m18ExportViewModel,&rpH1Coordinator,rpDcActivity]{
            return !rpDcActivity->load(std::memory_order_acquire)&&!rpH1Coordinator.busy()&&!autoMatchViewModel.busy()&&!m21AnalysisCoordinator.busy()&&
                !m18ExportViewModel.export_in_progress()&&
                rgsml::app::offline::transport_idle_for_concurrency(playbackTransport.playback_snapshot());
        }};
    // Native intervention composition only. No UI correction or consent
    // entry until the complete Product admission boundary is qualified.
    // In particular, do not use transport-idle in this shared predicate:
    // the existing paired A/B owner must retain admission while playing.
    rgsml::app::internal::RpDcProductInterventionOwner rpDcIntervention{
        projectSession,auditionSelector,sourceSelection,m18Fanout,rpRawSession,playbackTransport,
        [&,rpRawPreview]{
            return rpRawPreview&&!projectSession.degraded()&&
                !rpOfflineScanActivity->load(std::memory_order_acquire)&&
                !projectSession.is_committing_project_open()&&
                !rpDcCoordinator.busy()&&!rpH1Coordinator.busy()&&!m21AnalysisCoordinator.busy()&&
                !autoMatchViewModel.busy()&&!autoMatchViewModel.adoption_pending()&&
                !autoMatchViewModel.transfer_ready()&&!autoMatchViewModel.transfer_listening()&&
                !m18ExportViewModel.export_in_progress()&&
                !previewController.native_work_outstanding()&&
                !terminalProductActivation.rp_intervention_conflict()&&
                !prepareRateAdvisor.native_calibration_work_outstanding()&&
                !privateTerminalRenderer.native_work_outstanding()&&
                privateTerminalRenderer.status()!=QStringLiteral("RENDERING")&&
                !privateProductSession.monitoring_transaction_active()&&
                !terminalMonitorViewModel.monitor_preparing()&&!terminalMonitorViewModel.monitor_cancelling()&&
                !terminalMonitorViewModel.monitor_exclusive();
        },rpDcActivity};
    QTimer rpDcInterventionPollTimer;
    rpDcInterventionPollTimer.setInterval(125);
    if(rpRawPreview){
        QObject::connect(&rpDcInterventionPollTimer,&QTimer::timeout,&application,
            [&rpDcIntervention,&autoMatchViewModel,&m18ExportViewModel,&terminalMonitorViewModel,
             rpDcActivity,lastActivity=false]() mutable{
                if(rpDcIntervention.busy()||rpDcIntervention.review_status().state())
                    (void)rpDcIntervention.poll();
                const bool current=rpDcActivity->load(std::memory_order_acquire);
                if(current!=lastActivity){
                    lastActivity=current;
                    autoMatchViewModel.refresh_rp_intervention_admission();
                    m18ExportViewModel.refresh();
                    terminalMonitorViewModel.refresh_rp_intervention_admission();
                }
            });
        rpDcInterventionPollTimer.start();
    }
    QTimer rpDcPollTimer;
    rpDcPollTimer.setInterval(125);
    QObject::connect(&rpDcPollTimer,&QTimer::timeout,&rpDcViewModel,
        &rgsml::app::RpDcAnalysisViewModel::refresh);
    rpDcPollTimer.start();
    rgsml::app::RpDehumH1ReadoutViewModel rpH1Readout{rpH1Coordinator};
    QTimer rpH1ReadoutTimer;
    rpH1ReadoutTimer.setInterval(125);
    if(rpRawPreview){
        QObject::connect(&rpH1ReadoutTimer,&QTimer::timeout,&rpH1Readout,
            &rgsml::app::RpDehumH1ReadoutViewModel::refresh);
        rpH1ReadoutTimer.start();
    }
    // Ordinary GUI diagnostic entry. Real transport, project, owner and
    // resource checks; no synthetic fixture authority or correction path.
    QPointer<QObject> rpOfflineScanRoot;
    using OfflineScan=rgsml::app::internal::RpOfflineDiagnosticScan;
    OfflineScan rpOfflineScan{auditionSelector,sourceSelection,m18Fanout,
        rpDcCoordinator,rpH1Coordinator,
        [&]{
            return rpRawPreview&&!rpRawEvidence&&rpOfflineScanRoot&&
                rpOfflineScanRoot->property("privateAutoHealOfflineRosterBlocked").isValid()&&
                !rpOfflineScanRoot->property("privateAutoHealOfflineRosterBlocked").toBool()&&
                !rpOfflineScanRoot->property("privateAutoHealOfflineRosterReady").toBool()&&
                !projectSession.degraded()&&!projectSession.is_committing_project_open()&&
                !rpDcActivity->load(std::memory_order_acquire)&&
                !m21AnalysisCoordinator.busy()&&!autoMatchViewModel.busy()&&
                !autoMatchViewModel.adoption_pending()&&!autoMatchViewModel.transfer_ready()&&
                !autoMatchViewModel.transfer_listening()&&!m18ExportViewModel.export_in_progress()&&
                !previewController.native_work_outstanding()&&
                !terminalProductActivation.rp_intervention_conflict()&&
                !prepareRateAdvisor.native_calibration_work_outstanding()&&
                !privateTerminalRenderer.native_work_outstanding()&&
                privateTerminalRenderer.status()!=QStringLiteral("RENDERING")&&
                !privateProductSession.monitoring_transaction_active()&&
                !terminalMonitorViewModel.monitor_preparing()&&!terminalMonitorViewModel.monitor_cancelling()&&
                !terminalMonitorViewModel.monitor_exclusive()&&
                rgsml::app::offline::transport_idle_for_concurrency(playbackTransport.playback_snapshot());
        },[&]{
            return rgsml::app::offline::current_resource_sample_unadjusted(
                rgsml::app::offline::transport_idle_for_concurrency(playbackTransport.playback_snapshot()));
        },[] {return OfflineScan::Ledger::Clock::now();},rpOfflineScanActivity};
    rpDcViewModel.set_offline_scan_lock([&rpOfflineScan]{return rpOfflineScan.holds_diagnostics();});
    rgsml::app::RpOfflineScanViewModel rpOfflineScanViewModel{rpOfflineScan};
    QTimer rpOfflineScanTimer;
    rpOfflineScanTimer.setInterval(125);
    QObject::connect(&rpOfflineScanTimer,&QTimer::timeout,&rpOfflineScanViewModel,
        &rgsml::app::RpOfflineScanViewModel::refresh);
    if(rpRawPreview&&!rpRawEvidence)rpOfflineScanTimer.start();
    // AH-03R ordinary Product wiring: read-only Math Insight diagnostic/
    // contextual carrier ViewModel. The provider captures the current
    // authenticated RAW snapshot on the owner thread; the worker copies
    // samples privately and never mutates PCM/project/repair authority.
    rgsml::app::RpMathInsightDiagnosticViewModel rpMathInsightDiagnosticViewModel;
    rpMathInsightDiagnosticViewModel.set_product_source(
        [&auditionSelector,&sourceSelection,&m18Fanout](const QString&,
            rgsml::app::ah_insight::Id revision, QString& reason)
            -> std::optional<rgsml::app::ah_insight::diagnostic::ProductDiagnosticCapture> {
            const auto raw=auditionSelector.raw_source_snapshot();
            if(!raw||!raw->pcm){
                reason=QStringLiteral("RAW source snapshot not retained/current");
                return std::nullopt;
            }
            const auto request=rgsml::app::internal::capture_raw_dc_product_request(
                sourceSelection,m18Fanout,revision);
            if(!request){
                reason=QStringLiteral("SOURCE/M18 owner request unavailable");
                return std::nullopt;
            }
            const auto& req=*request.value();
            if(!raw->resource.same_resource_identity(req.resource)||
               raw->pcm->view().format()!=req.native_format||
               raw->pcm->view().absolute_range()!=req.source_range){
                reason=QStringLiteral("RAW snapshot no longer matches SOURCE identity");
                return std::nullopt;
            }
            return rgsml::app::ah_insight::diagnostic::ProductDiagnosticCapture{
                raw->pcm,raw->pcm->view(),raw->resource,raw->selector_source_epoch,
                req.owner_epoch,req.source_generation,req.request_revision,
                req.source_range,req.analysis_range};
        },
        [&auditionSelector,&sourceSelection,&m18Fanout](
            const rgsml::app::ah_insight::diagnostic::ProductDiagnosticCapture& capture){
            if(QThread::currentThread()!=auditionSelector.thread()||
               QThread::currentThread()!=sourceSelection.thread())return false;
            const auto raw=auditionSelector.raw_source_snapshot();
            if(!raw||!raw->pcm||raw->pcm.get()!=capture.owner.get()||
               raw->selector_source_epoch!=capture.selector_source_epoch)return false;
            const auto request=rgsml::app::internal::capture_raw_dc_product_request(
                sourceSelection,m18Fanout,capture.request_revision);
            if(!request)return false;
            const auto& req=*request.value();
            return req.owner_epoch==capture.owner_epoch&&
                req.source_generation==capture.source_generation&&
                req.request_revision==capture.request_revision&&
                req.native_format==capture.view.format()&&
                req.source_range==capture.source_range&&
                req.analysis_range==capture.analysis_range;
        });
    QTimer rpMathInsightOwnerTimer;
    rpMathInsightOwnerTimer.setInterval(250);
    QObject::connect(&rpMathInsightOwnerTimer,&QTimer::timeout,
        &rpMathInsightDiagnosticViewModel,
        &rgsml::app::RpMathInsightDiagnosticViewModel::refreshOwner);
    rpMathInsightOwnerTimer.start();
    QObject::connect(&sourceSelection,&rgsml::app::SourceSelectionViewModel::sourceChanged,
        &rpMathInsightDiagnosticViewModel,
        [&rpMathInsightDiagnosticViewModel]{rpMathInsightDiagnosticViewModel.invalidateProject();});
    QObject::connect(&auditionSelector,&rgsml::app::AuditionSourceSelector::changed,
        &rpMathInsightDiagnosticViewModel,
        [&rpMathInsightDiagnosticViewModel]{rpMathInsightDiagnosticViewModel.refreshOwner();});
    QTimer m21AnalysisPollTimer;
    m21AnalysisPollTimer.setInterval(250);
    QObject::connect(&m21AnalysisPollTimer,&QTimer::timeout,
        &application,[&m21AnalysisCoordinator] {
            m21AnalysisCoordinator.tick();
        });
    m21AnalysisPollTimer.start();
    QTimer rpRawCollectionTimer;
    if(rpRawPreview){
        rpRawCollectionTimer.setInterval(250);
        QObject::connect(&rpRawCollectionTimer,&QTimer::timeout,&application,
            [&rpRawSession]{(void)rpRawSession.collect();});
        rpRawCollectionTimer.start();
    }
    // Master listening is a service behind M17 and Main transport, not a
    // separate Product selector row. Keep native monitor ownership intact.
    dspChainAdapterModel.setLegacyMonitorRowVisible(false);
    // Real numeric publication still requires Phase-6 Product gates.
    dspChainAdapterModel.bindAnalysisStatusViewModel(
        &m21ProductStatusViewModel);
    dspChainAdapterModel.bindLinkedEditorPreviewController(&previewController);
    dspChainAdapterModel.bindLinkedEditorActivity(&auditionSelector,&playbackTransport);
    // All these signals are QUEUED: the full Product mutation has
    // finished before we reconcile the three independent measurements.
    // Reauthenticate cache first, THEN refresh QML, instead of showing
    // a transient STALE frame for up to the next 250-ms worker poll.
    const auto refreshM21AfterReconcile=
        [&m21AnalysisCoordinator,&m21ProductStatusViewModel] {
            m21AnalysisCoordinator.tick();
            m21ProductStatusViewModel.refresh();
        };
    // Direct SOURCE commit observer: some successful source batches
    // retire old PCM before audition routing emits its own changed().
    // Queue until the Product-wide mutation/epoch lease has unwound.
    QObject::connect(&sourceSelection,
        &rgsml::app::SourceSelectionViewModel::sourceChanged,
        &m21ProductStatusViewModel,
        refreshM21AfterReconcile,
        Qt::QueuedConnection);
    QObject::connect(&auditionSelector,
        &rgsml::app::AuditionSourceSelector::changed,
        &m21ProductStatusViewModel,
        refreshM21AfterReconcile,
        Qt::QueuedConnection);
    QObject::connect(&goldSelection,
        &rgsml::app::GoldSelectionViewModel::changed,
        &m21ProductStatusViewModel,
        refreshM21AfterReconcile,
        Qt::QueuedConnection);
    QObject::connect(&projectSession,
        &rgsml::app::ProjectSessionViewModel::changed,
        &m21ProductStatusViewModel,
        refreshM21AfterReconcile,
        Qt::QueuedConnection);
    QObject::connect(&previewController,
        &rgsml::app::MasteringPreviewController::changed,
        &m21ProductStatusViewModel,
        refreshM21AfterReconcile,
        Qt::QueuedConnection);
    // Master clock and M17 terminal revisions can stale M21 Product
    // evidence without a SOURCE/REFERENCE picker event. The genuine
    // owner gates in Bridge::capture decide which states are current;
    // the queued observer only refreshes the status-only view.
    QObject::connect(&masterOutputRate,
        &rgsml::app::MasterOutputRateState::changed,
        &m21ProductStatusViewModel,
        refreshM21AfterReconcile,
        Qt::QueuedConnection);
    QObject::connect(&terminalLimiterViewModel,
        &rgsml::app::TerminalLimiterViewModel::acceptedStateChanged,
        &m21ProductStatusViewModel,
        refreshM21AfterReconcile,
        Qt::QueuedConnection);

    // Invalidate the *visible* Export affordance whenever a Product
    // signal can retire the current verified M17 stage. The real Product
    // consent gate remains the source of truth; these are UI refreshes
    // only and cannot mint a ticket or advance an epoch.
    QObject::connect(&previewController,
        &rgsml::app::MasteringPreviewController::changed,
        &m18ExportViewModel,
        &rgsml::app::M18ProductExportViewModel::refresh);
    QObject::connect(&terminalLimiterViewModel,
        &rgsml::app::TerminalLimiterViewModel::acceptedStateChanged,
        &m18ExportViewModel,
        &rgsml::app::M18ProductExportViewModel::refresh);
    QObject::connect(&auditionSelector,
        &rgsml::app::AuditionSourceSelector::changed,
        &m18ExportViewModel,
        &rgsml::app::M18ProductExportViewModel::refresh);
    QObject::connect(&projectSession,
        &rgsml::app::ProjectSessionViewModel::changed,
        &m18ExportViewModel,
        &rgsml::app::M18ProductExportViewModel::refresh);

    // SOURCE and Project batches hold an exclusive physical epoch through
    // their synchronous Qt signals. Reconcile only AFTER those RAII leases
    // have unwound; a direct connection here would spuriously report BUSY.
    // The binder checks the actual accepted SOURCE, chain and rate before
    // allowing any new user-consented worker ticket.
    const auto m18Reconcile=[&m18Controllers,&m18Fanout,
                             &m18ExportViewModel] {
        if(!m18Controllers.upstream.source.has_source()
           ||!m18Controllers.upstream.rate.has_supported_master_rate())
            return;
        const auto reconciled=M18Binding::reconcile_after_product_mutation(
            m18Controllers,m18Fanout);
        // During a live export a legitimate unrelated Qt notification may
        // arrive, but this reconciliation MUST NOT revoke its consent.
        // All actual physical mutations remain gated by the same authority.
        if(reconciled)m18ExportViewModel.refresh();
    };
    QObject::connect(&sourceSelection,
        &rgsml::app::SourceSelectionViewModel::sourceChanged,
        &application,m18Reconcile,Qt::QueuedConnection);
    QObject::connect(&masterOutputRate,
        &rgsml::app::MasterOutputRateState::changed,
        &application,m18Reconcile,Qt::QueuedConnection);
    QObject::connect(&previewController,
        &rgsml::app::MasteringPreviewController::changed,
        &application,m18Reconcile,Qt::QueuedConnection);
    QObject::connect(&projectSession,
        &rgsml::app::ProjectSessionViewModel::changed,
        &application,m18Reconcile,Qt::QueuedConnection);

    waveformPresentation.set_seek_handler(
        [&auditionRegion](rgsml::core::FrameIndex position) {
            return auditionRegion.seek(position);
        });
    referenceWaveformPresentation.set_seek_handler(
        [&auditionSelector,&playbackTransport](rgsml::core::FrameIndex position) {
            if(!auditionSelector.gold_active())
                return rgsml::core::Status::failure(rgsml::core::Error{
                    rgsml::core::ErrorCode::InvalidState,
                    "REFERENCE_WAVEFORM_SEEK_REQUIRES_ACTIVE_REFERENCE"});
            // seek_target_frame() addresses the actual REFERENCE file's
            // sample-rate/timebase, NOT the SOURCE region or source cue.
            return playbackTransport.seek_target_frame(position);
        });
    waveformPresentation.set_region_commit_handler(
        [&auditionRegion](rgsml::core::FrameRange candidate) {
            return auditionRegion.set_region(candidate);
        });
    referenceWaveformPresentation.set_region_commit_handler(
        [&referenceRegion](rgsml::core::FrameRange candidate) {
            return referenceRegion.set_region(candidate);
        });
    QObject::connect(&referenceRegion,
        &rgsml::app::AuditionRegionViewModel::changed,
        &referenceWaveformPresentation,
        [&referenceRegion,&referenceWaveformPresentation] {
            referenceWaveformPresentation.set_displayed_region(
                referenceRegion.region());
        });
    QObject::connect(&referenceWaveformPresentation,
        &rgsml::ui::WaveformPresentation::changed,
        &referenceRegion,
        [&referenceRegion,&referenceWaveformPresentation] {
            referenceRegion.set_waveform_ready(
                referenceWaveformPresentation.ready());
        });
    QObject::connect(
        &auditionRegion,
        &rgsml::app::AuditionRegionViewModel::presentationChanged,
        &waveformPresentation,
        [&auditionRegion, &waveformPresentation] {
            waveformPresentation.set_displayed_region(auditionRegion.display_region());
        });
    QObject::connect(
        &waveformPresentation,
        &rgsml::ui::WaveformPresentation::changed,
        &auditionRegion,
        [&waveformPresentation, &auditionRegion] {
            auditionRegion.set_waveform_ready(waveformPresentation.ready());
        });
    // Dormant until an independently authorized native review is supplied.
    // No UI installation entry or authority provider is registered.
    rgsml::app::internal::RpPrivateReviewProductPort privateReviewPort;
    rgsml::app::OvertoneDiagnosticViewModel overtoneDiagnostic{
        [&]{
            return rpOfflineScanRoot&&
                !rpOfflineScanRoot->property("privateAutoHealOfflineRosterBlocked").toBool()&&
                !rpOfflineScan.busy()&&!rpDcActivity->load(std::memory_order_acquire)&&
                !rpDcCoordinator.busy()&&!rpH1Coordinator.busy()&&!autoMatchViewModel.busy()&&
                !m21AnalysisCoordinator.busy()&&!m18ExportViewModel.export_in_progress()&&
                !projectSession.is_committing_project_open()&&!previewController.native_work_outstanding()&&
                !terminalMonitorViewModel.monitor_exclusive()&&
                rgsml::app::offline::transport_idle_for_concurrency(playbackTransport.playback_snapshot());
        }};
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("overtoneDiagnosticViewModel"),&overtoneDiagnostic);
    engine.rootContext()->setContextProperty(QStringLiteral("privateReviewProductPort"),&privateReviewPort);
    engine.addImportPath(QLibraryInfo::path(QLibraryInfo::QmlImportsPath));
    engine.rootContext()->setContextProperty(
        QStringLiteral("rpDcAnalysisViewModel"),&rpDcViewModel);
    engine.rootContext()->setContextProperty(QStringLiteral("rpOfflineScanViewModel"),
        static_cast<QObject*>(rpRawPreview&&!rpRawEvidence?&rpOfflineScanViewModel:nullptr));
    engine.rootContext()->setContextProperty(
        QStringLiteral("rpDehumH1ReadoutViewModel"),
        static_cast<QObject*>(rpRawPreview?&rpH1Readout:nullptr));
    engine.rootContext()->setContextProperty(
        QStringLiteral("rpMathInsightDiagnosticViewModel"),
        &rpMathInsightDiagnosticViewModel);
    engine.rootContext()->setContextProperty(
        QStringLiteral("m18ProductExportViewModel"),&m18ExportViewModel);
    engine.rootContext()->setContextProperty(
        QStringLiteral("autoMatchViewModel"),&autoMatchViewModel);
    // Real Product-backed M19/M20/M21 readiness only. This QML
    // context never certifies Phase-6 or exposes synthetic/demo numbers.
    engine.rootContext()->setContextProperty(
        QStringLiteral("m21ProductStatusViewModel"),
        &m21ProductStatusViewModel);
    engine.rootContext()->setContextProperty(
        QStringLiteral("sourceSelection"),
        &sourceSelection);
    engine.rootContext()->setContextProperty(
        QStringLiteral("masterOutputRateState"), &masterOutputRate);
    engine.rootContext()->setContextProperty(
        QStringLiteral("privateOriginalFirLibrary"),&privateTerminalRenderer);
    engine.rootContext()->setContextProperty(
        QStringLiteral("prepareRateAdvisor"),
        &prepareRateAdvisor);
    engine.rootContext()->setContextProperty(
        QStringLiteral("playbackTransport"),
        &playbackTransport);
    engine.rootContext()->setContextProperty(
        QStringLiteral("sourceWaveform"),
        &waveformPresentation);
    engine.rootContext()->setContextProperty(
        QStringLiteral("autoHealWaveform"),&autoHealWaveform);
    engine.rootContext()->setContextProperty(
        QStringLiteral("referenceWaveform"),
        &referenceWaveformPresentation);
    engine.rootContext()->setContextProperty(
        QStringLiteral("auditionRegion"),
        &auditionRegion);
    engine.rootContext()->setContextProperty(
        QStringLiteral("referenceRegion"),
        &referenceRegion);
    engine.rootContext()->setContextProperty(
        QStringLiteral("auditionSelector"),
        &auditionSelector);
    engine.rootContext()->setContextProperty(
        QStringLiteral("goldSelection"),
        &goldSelection);
    engine.rootContext()->setContextProperty(
        QStringLiteral("projectSession"),
        &projectSession);
    engine.rootContext()->setContextProperty(
        QStringLiteral("gainViewModel"),
        &gainViewModel);
    engine.rootContext()->setContextProperty(
        QStringLiteral("eqViewModel"),
        &eqViewModel);
    engine.rootContext()->setContextProperty(
        QStringLiteral("compressorViewModel"),
        &compressorViewModel);
    // Read-only telemetry properties are ready for B4c3 QML; no fake
    // visual points or default DSP activation are introduced here.
    engine.rootContext()->setContextProperty(
        QStringLiteral("stereoMsViewModel"),
        &stereoMsViewModel);
    // Real candidate state is inspectable, but no M17 sonic adapter or
    // UI control may activate until PROCESSED routes authentic terminal PCM.
    engine.rootContext()->setContextProperty(
        QStringLiteral("terminalLimiterViewModel"),
        &terminalLimiterViewModel);
    engine.rootContext()->setContextProperty(
        QStringLiteral("terminalMonitorViewModel"),
        &terminalMonitorViewModel);
    // The exact direct M17 DEVICE owner is distinct from anonymous
    // Master Audition. Only its coordinator may restore original SOURCE.
    engine.rootContext()->setContextProperty(
        QStringLiteral("terminalProductActivation"),
        &terminalProductActivation);
    engine.rootContext()->setContextProperty(
        QStringLiteral("terminalPrivateGrViewModel"),
        &terminalPrivateGrViewModel);
    engine.rootContext()->setContextProperty(
        QStringLiteral("terminalPostLimiterTruePeak"),
        &terminalPostMeter);
    engine.rootContext()->setContextProperty(
        QStringLiteral("dspChainAdapterModel"),
        &dspChainAdapterModel);
    engine.rootContext()->setContextProperty(
        QStringLiteral("dspPresetController"),&dspPresetController);
    engine.rootContext()->setContextProperty(
        QStringLiteral("truePeakStatic"), &staticTruePeak);
    engine.rootContext()->setContextProperty(
        QStringLiteral("truePeakLive"), &liveTruePeak);
    engine.rootContext()->setContextProperty(
        QStringLiteral("liveSpectrumViewModel"),
        &liveSpectrumViewModel);
    // ALWAYS publish the configured binary identity. In FQ80 the old
    // conditional -D could omit the property and silently show "DEV".
    engine.rootContext()->setContextProperty(
        QStringLiteral("buildProvenance"),
        rgsml::app::configured_build_provenance());
    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreationFailed,
        &application,
        [] { QCoreApplication::exit(EXIT_FAILURE); },
        Qt::QueuedConnection);
    QObject::connect(
        &engine,
        &QQmlEngine::quit,
        &application,
        &QCoreApplication::quit,
        Qt::QueuedConnection);
    engine.loadFromModule("Rgsml.Ui", "Main");
    if(!engine.rootObjects().isEmpty()&&!privateReviewPort.set_root(*engine.rootObjects().first()))
        return EXIT_FAILURE;
    if(!engine.rootObjects().isEmpty())rpOfflineScanRoot=engine.rootObjects().first();

    // Explicit, local Windows evidence harness. Requires a usable native
    // output device; never counted as a headless CI or formal audio proof.
    // No playback, project save or external source mutation.
    if(rpRawEvidence){
        if(engine.rootObjects().isEmpty())return EXIT_FAILURE;
        auto* evidenceWindow=qobject_cast<QQuickWindow*>(engine.rootObjects().first());
        if(!evidenceWindow)return EXIT_FAILURE;
        const auto evidenceShotDir=qEnvironmentVariable("RGSML_RP_H1_PHYSICAL_SHOT_DIR");
        QTimer::singleShot(0,&application,[&application,&sourceSelection,&auditionSelector,&rpRawSession,&rpEvidenceDirectory,
            evidenceWindow,evidenceShotDir,&rpH1Readout,
            rpH1Evidence,&rpH1Coordinator,&rpDcCoordinator,&m21AnalysisCoordinator,&m18Fanout,
            &autoMatchViewModel,&m18ExportViewModel,&playbackTransport,&privateTerminalRenderer,&privateProductSession,&terminalMonitorViewModel,rpDcActivity]{
            const auto& directory=*rpEvidenceDirectory;
            const auto createWav=[&](const QString& name,qint16 left,qint16 right){
                const auto path=directory.filePath(name);
                QFile file(path);
                if(!file.open(QIODevice::WriteOnly|QIODevice::NewOnly))return QString{};
                QDataStream out(&file);
                out.setByteOrder(QDataStream::LittleEndian);
                if(out.writeRawData("RIFF",4)!=4)return QString{};
                out<<quint32(36+kRpRawEvidencePayloadBytes);
                if(out.writeRawData("WAVEfmt ",8)!=8)return QString{};
                out<<quint32(16)<<quint16(1)<<quint16(2)<<quint32(48000)
                   <<quint32(192000)<<quint16(4)<<quint16(16);
                if(out.writeRawData("data",4)!=4)return QString{};
                out<<quint32(kRpRawEvidencePayloadBytes);
                for(qint32 i=0;i<kRpRawEvidenceFrames;++i)out<<left<<right;
                if(out.status()!=QDataStream::Ok||!file.flush())return QString{};
                file.close();return path;
            };
            const auto verify=[&](const auto& raw,const auto& prepared,qint16 left,qint16 right){
                if(!raw||!raw->pcm||!prepared)return false;
                const auto a=raw->pcm->view(),b=prepared->view();
                if(a.format()!=b.format()||a.format().sample_rate().value()!=48000||
                   a.format().channel_count()!=2||a.frame_count().value()!=kRpRawEvidenceFrames||
                   b.frame_count().value()!=kRpRawEvidenceFrames)return false;
                for(std::size_t channel=0;channel<2;++channel){
                    const auto x=a.channel(channel),y=b.channel(channel);
                    if(!x||!y)return false;
                    const auto target=static_cast<double>(channel==0?left:right)/32768.0;
                    for(std::size_t i=0;i<x.value()->size();++i)
                        if((*x.value())[i]!=target||(*y.value())[i]!=target)return false;
                }
                return true;
            };
            const auto reportMemory=[](const char* stage){
                const auto memory=rgsml::app::offline::observe_process_memory();
                if(memory)std::fprintf(stdout,"RP_RAW_PROCESS_MEMORY %s working_set=%llu private_commit=%llu\n",
                    stage,static_cast<unsigned long long>(memory->working_set),
                    static_cast<unsigned long long>(memory->private_commit));
            };
            if(!directory.isValid()){application.exit(EXIT_FAILURE);return;}
            const auto first=createWav(QStringLiteral("rp-evidence-first.wav"),1024,-2048);
            const auto second=createWav(QStringLiteral("rp-evidence-second.wav"),3072,-4096);
            if(first.isEmpty()||second.isEmpty()){application.exit(EXIT_FAILURE);return;}
            reportMemory("before");
            sourceSelection.selectSource(QUrl::fromLocalFile(first));
            auto oldRaw=auditionSelector.raw_source_snapshot();
            auto oldPrepared=auditionSelector.prepared_realization_snapshot();
            const bool firstOk=sourceSelection.has_source()&&sourceSelection.error_message().isEmpty()&&
                verify(oldRaw,oldPrepared,1024,-2048)&&rpRawSession.outstanding()==2;
            std::fprintf(stdout,"RP_RAW_ACTUAL_FIRST=%s\n",firstOk?"PASS":"FAIL");
            reportMemory("first");
            if(!firstOk){
                std::fprintf(stderr,"RP_RAW_SOURCE_OPEN_ERROR=%s\n",
                    sourceSelection.error_message().toUtf8().constData());
                application.exit(EXIT_FAILURE);return;
            }
            sourceSelection.selectSource(QUrl::fromLocalFile(second));
            const auto newRaw=auditionSelector.raw_source_snapshot();
            const auto newPrepared=auditionSelector.prepared_realization_snapshot();
            const bool replaced=sourceSelection.has_source()&&sourceSelection.error_message().isEmpty()&&
                newRaw&&oldRaw&&newRaw->pcm!=oldRaw->pcm&&
                verify(newRaw,newPrepared,3072,-4096)&&verify(oldRaw,oldPrepared,1024,-2048)&&
                rpRawSession.outstanding()>=4;
            std::fprintf(stdout,"RP_RAW_ACTUAL_REPLACEMENT=%s\n",replaced?"PASS":"FAIL");
            reportMemory("retained-old");
            oldRaw.reset();oldPrepared.reset();
            const auto collected=rpRawSession.collect();
            std::fprintf(stdout,"RP_RAW_COLLECTION released=%zu remaining=%zu\n",collected,rpRawSession.outstanding());
            reportMemory("after-collection");
            std::fflush(stdout);
            if(!replaced||!rpH1Evidence){
                application.exit(replaced?EXIT_SUCCESS:EXIT_FAILURE);return;
            }
            // The real Product emits queued M18 reconciliation on SOURCE,
            // preview and project changes. Do not start a diagnostic on
            // the transitional epoch or count a retiring old RAW charge
            // as its baseline. Wait on the owner event loop for the same
            // replacement tap and three consecutive stable snapshots.
            if(!evidenceShotDir.isEmpty()){
                evidenceWindow->setWidth(1184);evidenceWindow->setHeight(688);
                auto* panel=evidenceWindow->findChild<QQuickItem*>(QStringLiteral("adaptiveContextWorkspace"));
                if(!panel){application.exit(EXIT_FAILURE);return;}
                panel->setProperty("activeContextMode",QStringLiteral("PREPARE_RESTORATION"));
            }
            using H1Job=rgsml::app::internal::RpDehumH1SnapshotJob;
            auto* settleTimer=new QTimer(&application);
            settleTimer->setInterval(125);
            QObject::connect(settleTimer,&QTimer::timeout,&application,
                [settleTimer,&application,&sourceSelection,&auditionSelector,&rpRawSession,&m18Fanout,
                 &rpH1Coordinator,&rpDcCoordinator,&m21AnalysisCoordinator,&autoMatchViewModel,
                 &m18ExportViewModel,&playbackTransport,&privateTerminalRenderer,&privateProductSession,
                 &terminalMonitorViewModel,evidenceWindow,evidenceShotDir,&rpH1Readout,
                 newPrepared,newRaw,verify,rpDcActivity,previous=std::optional<H1Job>{},stable=0,settleAttempts=0]() mutable{
                (void)rpRawSession.collect();
                const auto snapshot=H1Job::capture(auditionSelector,sourceSelection,m18Fanout,1U,
                    newPrepared->view().absolute_range());
                const auto raw=auditionSelector.raw_source_snapshot();
                const bool sameTap=raw&&raw->pcm==newRaw->pcm&&
                    auditionSelector.prepared_realization_snapshot()==newPrepared;
                const auto mismatch=previous?previous->owner_mismatch(auditionSelector,sourceSelection,m18Fanout,1U):1U;
                if(snapshot&&sameTap&&rpRawSession.outstanding()==2U){
                    stable=mismatch==0?stable+1:1;
                }else stable=0;
                previous=snapshot;
                if(stable<3){
                    if(++settleAttempts<80)return;
                    settleTimer->stop();
                    std::fprintf(stdout,"RP_H1_SETTLE=FAIL mismatch=%u same_tap=%u outstanding=%zu\n",
                        mismatch,sameTap?1U:0U,rpRawSession.outstanding());
                    application.exit(EXIT_FAILURE);return;
                }
                settleTimer->stop();
                settleTimer->deleteLater();
                std::fprintf(stdout,"RP_H1_SETTLE=PASS attempts=%d outstanding=%zu\n",
                    settleAttempts+1,rpRawSession.outstanding());
            // Explicit physical diagnostic fixture only. Frequencies and
            // support below are test inputs, not Product policy/defaults.
            const bool idle=rgsml::app::offline::transport_idle_for_concurrency(
                playbackTransport.playback_snapshot());
            const bool admitted=!rpDcActivity->load(std::memory_order_acquire)&&
                !rpDcCoordinator.busy()&&!m21AnalysisCoordinator.busy()&&
                !autoMatchViewModel.busy()&&!autoMatchViewModel.adoption_pending()&&
                !autoMatchViewModel.transfer_ready()&&!autoMatchViewModel.transfer_listening()&&
                !m18ExportViewModel.export_in_progress()&&
                !privateTerminalRenderer.native_work_outstanding()&&
                privateTerminalRenderer.status()!=QStringLiteral("RENDERING")&&
                !privateProductSession.monitoring_transaction_active()&&
                !terminalMonitorViewModel.monitor_preparing()&&!terminalMonitorViewModel.monitor_cancelling();
            const auto baseline=rpRawSession.outstanding();
            const std::array<double,2> requested{50.0,60.0};
            using L=rgsml::app::offline::ResourceLedger;
            const auto sample=rgsml::app::offline::current_resource_sample_unadjusted(idle);
            if(!newPrepared||!rpH1Coordinator.start(newPrepared->view().absolute_range(),65536,
                requested,admitted,idle,rgsml::app::offline::ProcessingProfile::balanced,true,
                sample,L::Clock::now())){
                std::fprintf(stdout,"RP_H1_ACTUAL_ADMISSION=REFUSED\n");
                application.exit(EXIT_FAILURE);return;
            }
            auto* timer=new QTimer(&application);
            timer->setInterval(125);
            QObject::connect(timer,&QTimer::timeout,&application,
                [timer,&application,&rpH1Coordinator,&rpRawSession,&auditionSelector,&playbackTransport,
                 evidenceWindow,evidenceShotDir,&rpH1Readout,
                 newPrepared,newRaw,baseline,verify,ticks=0,settleTicks=0,timedOut=false,drainTicks=0]() mutable{
                    const bool stillIdle=rgsml::app::offline::transport_idle_for_concurrency(
                        playbackTransport.playback_snapshot());
                    (void)rpH1Coordinator.poll(stillIdle);
                    if(rpH1Coordinator.busy()){
                        if(!timedOut&&++ticks<240)return;
                        if(!timedOut){
                            timedOut=true;
                            const auto progress=rpH1Coordinator.worker_progress();
                            std::fprintf(stdout,"RP_H1_TIMEOUT state=%u stage=%u started=%u finished=%u idle=%u outstanding=%zu baseline=%zu\n",
                                static_cast<unsigned>(rpH1Coordinator.state()),progress.stage,progress.started,progress.finished,
                                stillIdle?1U:0U,rpRawSession.outstanding(),baseline);
                            rpH1Coordinator.discard(); // request cooperative cancellation, not completed release
                            std::fflush(stdout);
                            return;
                        }
                        if(++drainTicks<240)return;
                    }
                    if(timedOut){
                        const auto progress=rpH1Coordinator.worker_progress();
                        std::fprintf(stdout,"RP_H1_TIMEOUT_DRAIN=%s stage=%u started=%u finished=%u outstanding=%zu baseline=%zu\n",
                            !rpH1Coordinator.busy()&&rpRawSession.outstanding()==baseline?"PASS":"FAIL",
                            progress.stage,progress.started,progress.finished,rpRawSession.outstanding(),baseline);
                    }
                    if(!evidenceShotDir.isEmpty()&&rpH1Coordinator.current()&&stillIdle&&settleTicks++<3){
                        rpH1Readout.refresh();
                        return; // settle real QML/framebuffer without nested event loop
                    }
                    timer->stop();
                    const auto projection=rgsml::app::internal::RpDehumH1Projection::from_current(rpH1Coordinator);
                    const auto receipt=rpH1Coordinator.current_batch_receipt();
                    const bool measured=!timedOut&&projection&&receipt&&receipt->reconciled()&&receipt->jobs==2U&&
                        projection->scope().region==newPrepared->view().absolute_range()&&
                        projection->frequency_count()==2U&&
                        auditionSelector.prepared_realization_snapshot()==newPrepared&&
                        verify(newRaw,newPrepared,3072,-4096)&&rpRawSession.outstanding()==baseline+1U;
                    if(receipt)std::fprintf(stdout,"RP_H1_BATCH jobs=%u submitted=%u companion_completed=%u inline=%u\n",
                        static_cast<unsigned>(receipt->jobs),static_cast<unsigned>(receipt->submitted),
                        static_cast<unsigned>(receipt->companion_completed),static_cast<unsigned>(receipt->inline_completed));
                    bool guiOk=true;
                    if(!evidenceShotDir.isEmpty()){
                        auto* panel=evidenceWindow->findChild<QQuickItem*>(QStringLiteral("adaptiveContextWorkspace"));
                        auto* status=evidenceWindow->findChild<QQuickItem*>(QStringLiteral("rpDehumH1Status"));
                        auto* measurement=evidenceWindow->findChild<QQuickItem*>(QStringLiteral("rpDehumH1Measurement"));
                        auto* insight=evidenceWindow->findChild<QQuickItem*>(QStringLiteral("autoHealMathInsightDiagram"));
                        auto* insightStatus=evidenceWindow->findChild<QQuickItem*>(QStringLiteral("autoHealMathInsightStatus"));
                        const auto findVisual=[](auto&& self,QQuickItem* item,const QString& name)->QQuickItem*{
                            if(!item)return nullptr;
                            if(item->objectName()==name)return item;
                            for(auto* child:item->childItems())
                                if(auto* found=self(self,child,name))return found;
                            return nullptr;
                        };
                        auto* humIndicator=findVisual(findVisual,evidenceWindow->contentItem(),QStringLiteral("autoHealIndicator_HUM"));
                        auto* dcContext=evidenceWindow->findChild<QQuickItem*>(QStringLiteral("autoHealMathInsightContext"));
                        QVariant geometry;
                        const auto image=evidenceWindow->grabWindow();
                        const bool saved=!image.isNull()&&image.save(
                            evidenceShotDir+QStringLiteral("/minimum-autoheal-h1-measured.png"),"PNG");
                        guiOk=measured&&stillIdle&&saved&&panel&&status&&measurement&&
                            evidenceWindow->width()==1184&&evidenceWindow->height()==688&&
                            status->isVisible()&&measurement->isVisible()&&
                            insight&&insightStatus&&insight->isVisible()&&insightStatus->isVisible()&&
                            insight->property("source").toUrl().fileName()==QStringLiteral("DH-01.svg")&&
                            insightStatus->property("text").toString()==QStringLiteral("HUM · OBSERVATION")&&
                            humIndicator&&humIndicator->isVisible()&&
                            humIndicator->property("activity").toString()==QStringLiteral("inactive")&&
                            dcContext&&!dcContext->isVisible()&&
                            status->property("text").toString()==rpH1Readout.status_text()&&
                            measurement->property("text").toString()==rpH1Readout.measurement_text()&&
                            !rpH1Readout.measurement_text().isEmpty()&&
                            QMetaObject::invokeMethod(panel,"verifyAmountLayout",Q_RETURN_ARG(QVariant,geometry))&&geometry.toBool();
                        std::fprintf(stdout,"RP_H1_MEASURED_GUI_LAYOUT=%s\n",guiOk?"PASS":"FAIL");
                    }
                    std::fprintf(stdout,"RP_H1_FINAL state=%u busy=%u projection=%u receipt=%u idle=%u outstanding=%zu baseline=%zu\n",
                        static_cast<unsigned>(rpH1Coordinator.state()),rpH1Coordinator.busy()?1U:0U,
                        projection?1U:0U,receipt?1U:0U,stillIdle?1U:0U,rpRawSession.outstanding(),baseline);
                    std::fprintf(stdout,"RP_H1_STALE_MASK=%u\n",rpH1Coordinator.stale_reason());
                    rpH1Coordinator.discard();
                    const bool released=!rpH1Coordinator.busy()&&rpRawSession.outstanding()==baseline;
                    std::fprintf(stdout,"RP_H1_ACTUAL_PREPARED=%s\n",measured?"PASS":"FAIL");
                    std::fprintf(stdout,"RP_H1_ACTUAL_RESOURCE_RELEASE=%s\n",released?"PASS":"FAIL");
                    std::fflush(stdout);
                    application.exit(measured&&released&&guiOk?EXIT_SUCCESS:EXIT_FAILURE);
                });
            timer->start();
            });
            settleTimer->start();
        });
    }

    // An explicit real-Main M17/M18 geometry probe must run its delayed
    // physical-layout checks, not exit through the zero-delay deploy smoke.
    const auto h1LayoutDir=qEnvironmentVariable("RGSML_RP_H1_LAYOUT_DIR");
    const bool h1LayoutSmoke=deploySmoke&&rpRawPreview&&!rpRawEvidence&&!h1LayoutDir.isEmpty();
    if(h1LayoutSmoke){
        if(engine.rootObjects().isEmpty())return EXIT_FAILURE;
        auto* window=qobject_cast<QQuickWindow*>(engine.rootObjects().first());
        if(!window)return EXIT_FAILURE;
        window->setWidth(1184);window->setHeight(688);
        QTimer::singleShot(400,&application,[window,&application,&rpH1Readout,h1LayoutDir]{
            auto* panel=window->findChild<QQuickItem*>(QStringLiteral("adaptiveContextWorkspace"));
            if(!panel){application.exit(EXIT_FAILURE);return;}
            panel->setProperty("activeContextMode",QStringLiteral("PREPARE_RESTORATION"));
            QEventLoop settle;QTimer::singleShot(350,&settle,&QEventLoop::quit);settle.exec();
            QVariant check;
            auto* status=window->findChild<QQuickItem*>(QStringLiteral("rpDehumH1Status"));
            auto* measurement=window->findChild<QQuickItem*>(QStringLiteral("rpDehumH1Measurement"));
            auto* insight=window->findChild<QQuickItem*>(QStringLiteral("autoHealMathInsightDiagram"));
            auto* insightStatus=window->findChild<QQuickItem*>(QStringLiteral("autoHealMathInsightStatus"));
            auto* dcContext=window->findChild<QQuickItem*>(QStringLiteral("autoHealMathInsightContext"));
            const auto findVisual=[](auto&& self,QQuickItem* item,const QString& name)->QQuickItem*{
                if(!item)return nullptr;
                if(item->objectName()==name)return item;
                for(auto* child:item->childItems())
                    if(auto* found=self(self,child,name))return found;
                return nullptr;
            };
            auto* humIndicator=findVisual(findVisual,window->contentItem(),QStringLiteral("autoHealIndicator_HUM"));
            auto* dcIndicator=findVisual(findVisual,window->contentItem(),QStringLiteral("autoHealIndicator_DC"));
            const auto shot=window->grabWindow();
            const bool saved=!shot.isNull()&&shot.save(h1LayoutDir+QStringLiteral("/minimum-autoheal-h1-idle.png"),"PNG");
            const bool sizeOk=window->width()==1184&&window->height()==688;
            const bool statusOk=status&&status->isVisible()&&
                status->property("text").toString()==rpH1Readout.status_text();
            const bool measurementOk=measurement&&!measurement->isVisible();
            const bool insightOk=insight&&!insight->isVisible()&&insight->property("source").toUrl().isEmpty();
            const bool insightStatusOk=insightStatus&&insightStatus->isVisible()&&
                insightStatus->property("text").toString()==QStringLiteral("Unavailable");
            const bool contextOk=dcContext&&!dcContext->isVisible();
            const bool lampsOk=humIndicator&&dcIndicator&&humIndicator->isVisible()&&dcIndicator->isVisible()&&
                humIndicator->property("activity").toString()==QStringLiteral("inactive")&&
                dcIndicator->property("activity").toString()==QStringLiteral("inactive");
            const bool geometryOk=QMetaObject::invokeMethod(panel,"verifyAmountLayout",Q_RETURN_ARG(QVariant,check))&&check.toBool();
            std::fprintf(stdout,"RP_H1_IDLE_DETAIL size=%d status=%d measurement=%d diagram=%d insight_status=%d context=%d lamps=%d geometry=%d saved=%d hum_found=%d dc_found=%d\n",
                sizeOk?1:0,statusOk?1:0,measurementOk?1:0,insightOk?1:0,insightStatusOk?1:0,
                contextOk?1:0,lampsOk?1:0,geometryOk?1:0,saved?1:0,humIndicator?1:0,dcIndicator?1:0);
            const bool ok=sizeOk&&statusOk&&measurementOk&&insightOk&&insightStatusOk&&contextOk&&lampsOk&&geometryOk&&saved;
            std::fprintf(stdout,"RP_H1_IDLE_GUI_LAYOUT=%s\n",ok?"PASS":"FAIL");
            application.exit(ok?EXIT_SUCCESS:EXIT_FAILURE);
        });
    }
    if (deploySmoke && !p2GuiSmoke && !m17MainEvidence && !manualMatchSmoke && !rpRawEvidence
        && !h1LayoutSmoke && !engine.rootObjects().isEmpty()) {
        QTimer::singleShot(0, &application, &QCoreApplication::quit);
    }
    // Exercise real native adapters and the two actual QML editor trees
    // before admitting the normal Product topology. No physical device or
    // Source PCM is needed for this initial bootstrap/interaction check.
    if(manualMatchSmoke) {
        if(engine.rootObjects().isEmpty()||masteringChainState.module_count()!=6U)
            return EXIT_FAILURE;
        auto* window=qobject_cast<QQuickWindow*>(engine.rootObjects().first());
        if(!window)return EXIT_FAILURE;
        window->setWidth(1184);
        window->setHeight(688);
        window->show();
        dspChainAdapterModel.setSelectedIndex(2);
        QTimer::singleShot(400,&application,[window,&application,&dspChainAdapterModel,&masteringChainState] {
            auto* dynamic=qobject_cast<rgsml::app::ManualDynamicEqModuleAdapter*>(
                dspChainAdapterModel.selected_module());
            auto* editor=window->findChild<QQuickItem*>(QStringLiteral("dynamicEqEditor"));
            bool ok=dynamic&&editor&&editor->isVisible()&&editor->property("manualEditable").toBool()
                &&dynamic->bypass()&&window->width()==1184&&window->height()==688;
            if(ok) {
                const auto id=QString::fromStdString(
                    masteringChainState.dynamic_eq_parameters()->bands().front().spec().band_id.to_string());
                ok=dynamic->editBandText(id,QStringLiteral("threshold"),QStringLiteral("-47,5"))
                    &&masteringChainState.dynamic_eq_parameters()->bands().front().spec().control.threshold_dbfs==-47.5;
                dynamic->undo();
            }
            const auto output=qEnvironmentVariable("RGSML_MANUAL_MATCH_SCREENSHOT_DIR");
            if(ok&&!output.isEmpty()) {
                const auto image=window->grabWindow();
                ok=!image.isNull()&&image.save(output+QStringLiteral("/manual-dynamic-eq.png"),"PNG");
            }
            // Inspect scene bounds at the actual Product minimum, not just
            // the editor's visibility. Open the in-panel Dynamics without
            // creating a native top-level window or covering the graph.
            std::function<QQuickItem*(QQuickItem*,const QString&)> findDynamicVisual;
            findDynamicVisual=[&](QQuickItem* item,const QString& name)->QQuickItem* {
                if(!item)return nullptr;
                if(item->objectName()==name)return item;
                for(auto* child:item->childItems())
                    if(auto* found=findDynamicVisual(child,name))return found;
                return nullptr;
            };
            const auto inside=[window,editor,&findDynamicVisual](const QString& name) {
                auto* item=findDynamicVisual(editor,name);
                if(!item||!item->isVisible())return false;
                const auto top=item->mapToScene(QPointF(0,0));
                const auto bottom=item->mapToScene(QPointF(item->width(),item->height()));
                const auto editorTop=editor->mapToScene(QPointF(0,0));
                const auto editorBottom=editor->mapToScene(QPointF(editor->width(),editor->height()));
                return top.x()>=editorTop.x()-1&&top.y()>=editorTop.y()-1
                    &&bottom.x()<=editorBottom.x()+1&&bottom.y()<=editorBottom.y()+1
                    &&bottom.x()<=window->width()+1&&bottom.y()<=window->height()+1;
            };
            if(ok) {
                ok=inside(QStringLiteral("parametricEqGraph"))
                    &&inside(QStringLiteral("dynamicEqDynamicsWindowButton"))
                    &&inside(QStringLiteral("removeBandButton"));
                auto* graph=editor->findChild<QQuickItem*>(QStringLiteral("parametricEqGraph"));
                const auto graphBefore=graph?graph->mapToScene(QPointF(0,0)):QPointF{};
                const auto graphSize=graph?QSizeF(graph->width(),graph->height()):QSizeF{};
                const auto before=masteringChainState.execution_bindings();
                editor->setProperty("showDynamics",true);
                QCoreApplication::processEvents();
                ok=ok&&inside(QStringLiteral("dynamicEqDynamicsCompanion"))
                    &&inside(QStringLiteral("dynamicEqControl_range"))
                    &&inside(QStringLiteral("dynamicEqControl_threshold"))
                    &&inside(QStringLiteral("dynamicEqControl_ratio"))
                    &&inside(QStringLiteral("dynamicEqControl_rmsTime"))
                    &&inside(QStringLiteral("dynamicEqControl_attack"))
                    &&inside(QStringLiteral("dynamicEqControl_release"))
                    &&graph&&graph->mapToScene(QPointF(0,0))==graphBefore
                    &&QSizeF(graph->width(),graph->height())==graphSize
                    &&masteringChainState.execution_bindings()==before;
                if(ok&&!output.isEmpty()) {
                    const auto image=window->grabWindow();
                    ok=!image.isNull()&&image.save(output+QStringLiteral("/manual-dynamic-eq-dynamics.png"),"PNG");
                }
                editor->setProperty("showDynamics",false);
                editor->setProperty("showActivity",true);
                QCoreApplication::processEvents();
                auto* activity=findDynamicVisual(editor,QStringLiteral("dynamicEqActivityCompanion"));
                ok=ok&&inside(QStringLiteral("dynamicEqActivityCompanion"))
                    &&inside(QStringLiteral("dynamicEqActivityHistoryGraph"))
                    &&inside(QStringLiteral("dynamicEqActivityBand_0"))
                    &&inside(QStringLiteral("eqFilterGroup"))
                    &&!inside(QStringLiteral("parametricEqGraph"))
                    &&!inside(QStringLiteral("dynamicEqDynamicsCompanion"))
                    &&activity&&activity->mapToScene(QPointF(0,0))==graphBefore
                    &&QSizeF(activity->width(),activity->height())==graphSize
                    &&masteringChainState.execution_bindings()==before;
                if(ok&&!output.isEmpty()) {
                    const auto image=window->grabWindow();
                    ok=!image.isNull()&&image.save(output+QStringLiteral("/manual-dynamic-eq-activity.png"),"PNG");
                }
                editor->setProperty("showDynamics",true);
                QCoreApplication::processEvents();
                ok=ok&&inside(QStringLiteral("dynamicEqActivityCompanion"))
                    &&inside(QStringLiteral("dynamicEqDynamicsCompanion"))
                    &&inside(QStringLiteral("dynamicEqControl_range"))
                    &&!inside(QStringLiteral("eqFilterGroup"))
                    &&!inside(QStringLiteral("parametricEqGraph"))
                    &&activity&&activity->mapToScene(QPointF(0,0))==graphBefore
                    &&QSizeF(activity->width(),activity->height())==graphSize
                    &&masteringChainState.execution_bindings()==before;
                editor->setProperty("showActivity",false);
                QCoreApplication::processEvents();
                ok=ok&&inside(QStringLiteral("parametricEqGraph"))
                    &&inside(QStringLiteral("dynamicEqDynamicsCompanion"))
                    &&!inside(QStringLiteral("dynamicEqActivityCompanion"));
                editor->setProperty("showDynamics",false);
                QCoreApplication::processEvents();
                ok=ok&&inside(QStringLiteral("parametricEqGraph"))
                    &&inside(QStringLiteral("eqFilterGroup"));
            }
            // Exercise the actual QML selection/draft surface, not just the native setter.
            if(ok) {
                const auto vm=[window]() -> QObject* {
                    auto* current=window->findChild<QQuickItem*>(QStringLiteral("dynamicEqEditor"));
                    return current?current->property("viewModel").value<QObject*>():nullptr;
                };
                auto* model=vm();
                ok=model&&model->property("bandCount").toInt()==1;
                for(int count=2;ok&&count<=3;++count) {
                    model=vm();
                    ok=model&&QMetaObject::invokeMethod(model,"addBand");
                    QCoreApplication::processEvents();
                    model=vm();
                    ok=ok&&model&&model->property("bandCount").toInt()==count
                        &&model->property("selectedIndex").toInt()==count-1;
                }
                model=vm();
                if(ok&&model) {
                    const auto selected=model->property("selectedBandId").toString();
                    const auto bindings=masteringChainState.execution_bindings();
                    const auto oldFrequency=model->property("frequency").toDouble();
                    const auto target=oldFrequency==1600.0?1200.0:1600.0;
                    ok=QMetaObject::invokeMethod(model,"setDraftFieldValue",
                        Q_ARG(QVariant,QVariant(QStringLiteral("frequency"))),
                        Q_ARG(QVariant,QVariant(target)));
                    QCoreApplication::processEvents();
                    model=vm();
                    ok=ok&&model&&model->property("selectedBandId").toString()==selected
                        &&model->property("frequency").toDouble()==target
                        &&masteringChainState.execution_bindings()==bindings;
                    if(model)ok=QMetaObject::invokeMethod(model,"commitDraft")&&ok;
                    QCoreApplication::processEvents();
                    model=vm();
                    ok=ok&&model&&model->property("selectedBandId").toString()==selected
                        &&model->property("frequency").toDouble()==target
                        &&masteringChainState.execution_bindings()!=bindings;
                }
                if(ok) {
                    auto* current=window->findChild<QQuickItem*>(QStringLiteral("dynamicEqEditor"));
                    ok=current!=nullptr;
                    if(current) {
                        const auto bindings=masteringChainState.execution_bindings();
                        current->setProperty("showActivity",true);
                        current->setProperty("showDynamics",true);
                        QCoreApplication::processEvents();
                        auto* marker=findDynamicVisual(current,QStringLiteral("dynamicEqActivityBand_1"));
                        ok=ok&&marker&&marker->isVisible()
                            &&QMetaObject::invokeMethod(marker,"clicked");
                        QCoreApplication::processEvents();
                        model=vm();
                        auto* b2=findDynamicVisual(current,QStringLiteral("dynamicEqActivityBand_1"));
                        auto* b3=findDynamicVisual(current,QStringLiteral("dynamicEqActivityBand_2"));
                        ok=ok&&model&&model->property("selectedIndex").toInt()==1
                            &&b2&&b2->property("selectedBand").toBool()
                            &&b3&&!b3->property("selectedBand").toBool()
                            &&current->property("showActivity").toBool()
                            &&current->property("showDynamics").toBool()
                            &&masteringChainState.execution_bindings()==bindings;
                        if(ok&&!output.isEmpty()) {
                            const auto image=window->grabWindow();
                            ok=!image.isNull()&&image.save(output+QStringLiteral("/manual-dynamic-eq-activity-dynamics.png"),"PNG");
                        }
                    }
                }
                std::fprintf(stdout,"MANUAL_DYNAMIC_EQ_SELECTION_DRAFT=%s\n",ok?"PASS":"FAIL");
            }
            std::fprintf(stdout,"MANUAL_DYNAMIC_EQ_NATIVE_GUI=%s\n",ok?"PASS":"FAIL");
            if(!ok){application.exit(EXIT_FAILURE);return;}
            dspChainAdapterModel.setSelectedIndex(3);
            QTimer::singleShot(400,&application,[window,&application,&dspChainAdapterModel,&masteringChainState,output] {
                auto* transient=qobject_cast<rgsml::app::ManualTransientShaperModuleAdapter*>(
                    dspChainAdapterModel.selected_module());
                auto* panel=window->findChild<QQuickItem*>(QStringLiteral("transientShaperEditor"));
                bool valid=transient&&panel&&panel->isVisible()&&panel->property("editorEnabled").toBool()
                    &&transient->bypass();
                if(valid) {
                    valid=transient->setAttackAmountDb(3.0)
                        &&masteringChainState.transient_shaper_parameters()->attack_amount_db()==3.0;
                    transient->undo();
                }
                if(valid&&!output.isEmpty()) {
                    const auto image=window->grabWindow();
                    valid=!image.isNull()&&image.save(output+QStringLiteral("/manual-transient-shaper.png"),"PNG");
                }
                std::fprintf(stdout,"MANUAL_TRANSIENT_SHAPER_NATIVE_GUI=%s\n",valid?"PASS":"FAIL");
                std::fflush(stdout);
                application.exit(valid?EXIT_SUCCESS:EXIT_FAILURE);
            });
        });
    }
    // Product Qt smoke of the actual research-only fifth DSP and its QML
    // editor at 1184x688. This is NOT a physical Windows playback test.
    if (p2GuiSmoke) {
        if (engine.rootObjects().isEmpty()
            || masteringChainState.module_count() != 5U
            || !masteringChainState.streaming_p2_preview_instance_id()
            || dspChainAdapterModel.modules().size() < 6) {
            std::fprintf(stderr, "P2_I2_GUI_SMOKE_BOOTSTRAP_MISSING\n");
            return EXIT_FAILURE;
        }
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
        if (!window) return EXIT_FAILURE;
        window->setWidth(1184);
        window->setHeight(688);
        dspChainAdapterModel.setSelectedIndex(4); // genuine MANUAL P2 instance
        window->show();
        QTimer::singleShot(200, &application,
            [window, &application, &dspChainAdapterModel] {
                const auto* panel = window->findChild<QObject*>(
                    QStringLiteral("streamingTruePeakLimiterEditor"));
                const auto* selected = dspChainAdapterModel.selected_module();
                const auto* ceilingSlider = window->findChild<QObject*>(
                    QStringLiteral("streamingP2CeilingSlider"));
                const auto* driveSlider = window->findChild<QObject*>(
                    QStringLiteral("streamingP2DriveSlider"));
                const bool p2WheelReady = ceilingSlider && driveSlider
                    && ceilingSlider->property("wheelEnabled").toBool()
                    && driveSlider->property("wheelEnabled").toBool()
                    && driveSlider->property("fillFromOrigin").toBool()
                    && driveSlider->property("positionFillOrigin").toDouble() == 0.0;
                std::fprintf(stderr, "P2_I2_INPUT_GAIN_STYLE_WHEEL=%s\n",
                    p2WheelReady ? "PASS" : "FAIL");
                // The View menu is built from the DSP chain's live adapters.
                // Require P2 present in BOTH navigation surfaces.
                const auto* p2ViewItem = window->findChild<QObject*>(
                    QStringLiteral("menuViewStreamingTruePeakLimiter"));
                const bool p2InViewMenu = p2ViewItem
                    && p2ViewItem->property("enabled").toBool()
                    && p2ViewItem->property("text").toString()
                        == QStringLiteral("Streaming TP Limiter");
                std::fprintf(stderr, "P2_I2_VISIBLE_IN_VIEW_MENU=%s\n",
                    p2InViewMenu ? "PASS" : "FAIL");
                // Real QML geometry, fonts, and placement are checked at the
                // frozen minimum 1184x688, not inspected from a mock-up.
                const auto* ceilingItem = qobject_cast<const QQuickItem*>(
                    ceilingSlider);
                const auto* driveItem = qobject_cast<const QQuickItem*>(
                    driveSlider);
                const auto* ceilingDisplay = window->findChild<QObject*>(
                    QStringLiteral("streamingP2CeilingDisplay"));
                const auto* driveDisplay = window->findChild<QObject*>(
                    QStringLiteral("streamingP2DriveDisplay"));
                const auto trackReady = [](const QObject* item) {
                    const auto* track = item
                        ? item->findChild<QQuickItem*>(
                            QStringLiteral("studioSliderTrack")) : nullptr;
                    const auto* thumb = item
                        ? item->findChild<QQuickItem*>(
                            QStringLiteral("studioSliderThumb")) : nullptr;
                    return track && thumb && std::abs(track->height()-8.0)<0.1
                        && std::abs(thumb->height()-18.0)<0.1
                        && std::abs(thumb->width()-18.0)<0.1;
                };
                const auto displayReady = [](const QObject* item) {
                    const QFont font = item
                        ? item->property("font").value<QFont>() : QFont{};
                    return item && font.family() == QStringLiteral("Consolas")
                        && font.pixelSize() == 36 && font.bold();
                };
                const bool p2InputGainLayout = ceilingItem && driveItem
                    && ceilingItem->width() >= 400
                    && ceilingItem->width() <= 641
                    && std::abs(ceilingItem->width() - driveItem->width()) < 1.0
                    && std::abs(ceilingItem->x() - driveItem->x()) < 1.0
                    && std::abs(ceilingItem->height()-24.0) < 1.0
                    && std::abs(driveItem->height()-24.0) < 1.0
                    && trackReady(ceilingSlider) && trackReady(driveSlider)
                    && displayReady(ceilingDisplay) && displayReady(driveDisplay)
                    && driveSlider->property("showOriginTick").toBool()
                    && !ceilingSlider->property("compact").toBool()
                    && !driveSlider->property("compact").toBool();
                std::fprintf(stderr,
                    "P2_I2_INPUT_GAIN_LAYOUT=%s ceiling_width=%.1f drive_width=%.1f\n",
                    p2InputGainLayout ? "PASS" : "FAIL",
                    ceilingItem ? ceilingItem->width() : -1.0,
                    driveItem ? driveItem->width() : -1.0);
                // PO 2026-11-16: the real P2 min-window editor must show
                // TWO independent 120x32 numeric wells after the sliders,
                // 16px Consolas text, and Reset in the external top row.
                const auto* ceilingWell = qobject_cast<const QQuickItem*>(
                    window->findChild<QObject*>(
                        QStringLiteral("streamingP2CeilingNumericWell")));
                const auto* driveWell = qobject_cast<const QQuickItem*>(
                    window->findChild<QObject*>(
                        QStringLiteral("streamingP2DriveNumericWell")));
                const auto* ceilingInput = window->findChild<QObject*>(
                    QStringLiteral("streamingP2CeilingNumericInput"));
                const auto* driveInput = window->findChild<QObject*>(
                    QStringLiteral("streamingP2DriveNumericInput"));
                const auto* resetAction = qobject_cast<const QQuickItem*>(
                    window->findChild<QObject*>(
                        QStringLiteral("streamingP2ResetButton")));
                const auto* p2MainPanel = qobject_cast<const QQuickItem*>(
                    window->findChild<QObject*>(
                        QStringLiteral("streamingP2MainPanel")));
                const auto numericReady = [](const QQuickItem* well,
                                             const QObject* input) {
                    const auto font=input
                        ?input->property("font").value<QFont>():QFont{};
                    return well && input
                        && std::abs(well->width()-120.0)<0.5
                        && std::abs(well->height()-32.0)<0.5
                        && font.family()==QStringLiteral("Consolas")
                        && font.pixelSize()==16
                        && well->isVisible();
                };
                const bool p2NumericReady =
                    numericReady(ceilingWell,ceilingInput)
                    && numericReady(driveWell,driveInput)
                    && p2MainPanel && resetAction
                    && resetAction->isVisible()
                    && resetAction->mapToItem(p2MainPanel,QPointF{}).y()<0.0
                    && ceilingWell->mapToItem(
                        const_cast<QQuickItem*>(ceilingItem),
                        QPointF{}).y()>0.0
                    && driveWell->mapToItem(
                        const_cast<QQuickItem*>(driveItem),
                        QPointF{}).y()>0.0;
                std::fprintf(stderr,"P2_I2_NUMERIC_WELLS=%s\n",
                             p2NumericReady ? "PASS" : "FAIL");
                const bool valid = p2WheelReady && p2InputGainLayout
                    && p2NumericReady
                    && p2InViewMenu && window->width() == 1184
                    && window->height() == 688
                    && selected
                    && selected->type_id()
                        == QStringLiteral("rgsml.dsp.streaming-true-peak-limiter")
                    && panel && panel->property("visible").toBool()
                    && !selected->state_text().startsWith(QStringLiteral("ACTIVE"));
                std::fprintf(stdout, "P2_I2_REAL_QT_GUI_BOOTSTRAP=%s\n",
                             valid ? "PASS" : "FAIL");
                std::fflush(stdout);
                if (!valid) {
                    application.exit(EXIT_FAILURE);
                    return;
                }
                // Guard all three pre-existing read-only analysis editors
                // against loss/reordering when opt-in P2 adds MANUAL index 4.
                // This proves actual Main.qml visibility at the minimum size,
                // not that analysis metrics have completed or are certified.
                const QString screenshotPath = qEnvironmentVariable(
                    "RGSML_P2_I2_SCREENSHOT_PATH");
                const auto verifyAnalysis = [&](int milestone,
                                                const char* objectName) {
                    // Select the existing authority-owned Product adapter,
                    // never a fragile hard-coded visual index: M16/M17 and
                    // service rows are independent of the MANUAL DSP count.
                    const auto wantedInstance =
                        QStringLiteral("analysis:rgsml.m%1").arg(milestone);
                    const auto wantedKey =
                        QStringLiteral("M%1_ANALYSIS").arg(milestone);
                    dspChainAdapterModel.selectModuleByInstanceId(
                        wantedInstance);
                    QCoreApplication::processEvents();
                    const auto* active = dspChainAdapterModel.selected_module();
                    const auto* editor = window->findChild<QObject*>(
                        QString::fromLatin1(objectName));
                    const bool correctSelection = active
                        && active->instance_id() == wantedInstance
                        && active->editor_content_key() == wantedKey;
                    const bool exists = editor != nullptr;
                    const bool visible = exists
                        && editor->property("visible").toBool();
                    // All three editor instances remain live; resolving
                    // from the window always finds hidden M19 first.
                    // Scope to the selected analysis editor instead.
                    const auto* sourceHeading = editor ? editor->findChild<QObject*>(
                        QStringLiteral("analysisSourceHeading")) : nullptr;
                    const auto* redundantFootnote = editor ? editor->findChild<QObject*>(
                        QStringLiteral("analysisEvidenceState")) : nullptr;
                    // Read the selected editor's actual scope, not the
                    // previous pre-compaction fixed heading. M19/M20
                    // show the current role; M21 has no redundant source
                    // selector and labels its simultaneous measurements.
                    const QString expectedHeading = milestone == 21
                        ? QStringLiteral("Δ = REFERENCE − CURRENT")
                        : QStringLiteral("CURRENT SCOPE · ")
                            + (editor
                                ? editor->property("selectedRole").toString()
                                : QString{});
                    const bool compact = sourceHeading
                        && sourceHeading->property("visible").toBool()
                        && sourceHeading->property("text").toString()
                            == expectedHeading
                        && redundantFootnote
                        && !redundantFootnote->property("visible").toBool();
                    bool captureReady = true;
                    if (correctSelection && visible && compact
                        && !screenshotPath.isEmpty()) {
                        // Authentic Main Qt window captured after selecting
                        // each analysis panel; never a synthetic rendering.
                        const auto suffix = QStringLiteral("-M%1.png").arg(milestone);
                        const auto destination = screenshotPath.endsWith(".png")
                            ? screenshotPath.left(screenshotPath.size() - 4) + suffix
                            : screenshotPath + suffix;
                        const auto shot = window->grabWindow();
                        captureReady = !shot.isNull()
                            && shot.save(destination, "PNG");
                    }
                    const bool shown = correctSelection && visible
                        && compact && captureReady;
                    std::fprintf(stderr,
                        "P2_I2_ANALYSIS_M%d index=%d selected=%s key=%s editor=%d visible=%d result=%s\n",
                        milestone, dspChainAdapterModel.selected_index(),
                        active ? active->instance_id().toUtf8().constData() : "(null)",
                        active ? active->editor_content_key().toUtf8().constData() : "(null)",
                        exists ? 1 : 0, visible ? 1 : 0,
                        shown ? "PASS" : "FAIL");
                    return shown;
                };
                const bool m19 = verifyAnalysis(
                    19, "m19LevelProductAnalysisEditor");
                const bool m20 = verifyAnalysis(
                    20, "m20TonalStereoProductAnalysisEditor");
                const bool m21 = verifyAnalysis(
                    21, "m21MetricsDeltaProductAnalysisEditor");
                const bool all = m19 && m20 && m21;
                std::fflush(stdout);
                if (!all || screenshotPath.isEmpty()) {
                    application.exit(all ? EXIT_SUCCESS : EXIT_FAILURE);
                    return;
                }
                // Actual Windows Qt Main screenshots, not QML mockups.
                // GitHub's HyperVMonitor limits the real window to 1184x~749.
                // Keep the qualified 1184x688 size and capture the selector
                // twice at real scroll positions (top and bottom). Publish
                // original screenshots AND a transparent side-by-side montage.
                dspChainAdapterModel.setSelectedIndex(4);
                QTimer::singleShot(650, &application,
                    [window, &application, screenshotPath] {
                        auto* scroll = window->findChild<QObject*>(
                            QStringLiteral("dspChainUnifiedScroll"));
                        auto* flick = scroll
                            ? scroll->property("contentItem").value<QQuickItem*>()
                            : nullptr;
                        const double total = flick
                            ? flick->property("contentHeight").toDouble() : 0.0;
                        const double viewport = flick ? flick->height() : 0.0;
                        const double bottom = std::max(0.0, total - viewport);
                        if (!flick || bottom < 2.0) {
                            std::fprintf(stderr,
                                "P2_I2_REAL_QT_CHAIN_SCROLL_NOT_AVAILABLE content=%.1f viewport=%.1f\n",
                                total, viewport);
                            application.exit(EXIT_FAILURE);
                            return;
                        }
                        flick->setProperty("contentY", 0.0);
                        QCoreApplication::processEvents();
                        auto top = window->grabWindow();
                        flick->setProperty("contentY", bottom);
                        QCoreApplication::processEvents();
                        auto lower = window->grabWindow();
                        // Composite is mechanically stitched from two
                        // genuine Qt framebuffer captures, never synthesized.
                        top.setDevicePixelRatio(1.0);
                        lower.setDevicePixelRatio(1.0);
                        const QString prefix = screenshotPath.endsWith(".png")
                            ? screenshotPath.left(screenshotPath.size() - 4)
                            : screenshotPath;
                        QImage sheet(top.width() + lower.width(),
                            std::max(top.height(), lower.height()),
                            QImage::Format_ARGB32_Premultiplied);
                        sheet.fill(Qt::black);
                        {
                            QPainter painter(&sheet);
                            painter.drawImage(0, 0, top);
                            painter.drawImage(top.width(), 0, lower);
                        }
                        const bool saved = window->width() == 1184
                            && window->height() == 688
                            && !top.isNull() && !lower.isNull()
                            && top != lower
                            && top.save(prefix + "-top.png", "PNG")
                            && lower.save(prefix + "-bottom.png", "PNG")
                            && sheet.save(screenshotPath, "PNG");
                        std::fprintf(stderr,
                            "P2_I2_REAL_QT_CHAIN_SCROLL_TOP_BOTTOM=%s total=%.1f viewport=%.1f bottom=%.1f w=%d h=%d\n",
                            saved ? "PASS" : "FAIL", total, viewport,
                            bottom, window->width(), window->height());
                        std::fflush(stderr);
                        application.exit(saved ? EXIT_SUCCESS : EXIT_FAILURE);
                    });
            });
    }
    if (m17MainEvidence && !engine.rootObjects().isEmpty()) {
        auto* mainWindow=qobject_cast<QQuickWindow*>(engine.rootObjects().first());
        if (!mainWindow) return EXIT_FAILURE;
        // Open ACTUAL Main.qml at the PO logical geometry, not a QML mockup.
        mainWindow->setWidth(1184);
        mainWindow->setHeight(688);
        const auto findEditor=[&dspChainAdapterModel](const char* key) {
            const auto modules=dspChainAdapterModel.modules();
            for(qsizetype i=0;i<modules.size();++i) {
                const auto* m=qobject_cast<rgsml::app::DspModuleAdapter*>(modules.at(i).value<QObject*>());
                if(m&&m->editor_content_key()==QString::fromLatin1(key))
                    return static_cast<int>(i);
            }
            return -1;
        };
        const int limiterIndex=findEditor("TRUE_PEAK_LIMITER");
        if(limiterIndex<0)return EXIT_FAILURE;
        dspChainAdapterModel.setSelectedIndex(limiterIndex);
        mainWindow->show();
        QTimer::singleShot(900, &application, [mainWindow,&application,
                                                  &dspChainAdapterModel,findEditor,limiterIndex] {
            // PO 2026-11-15: compare REAL undock/title/context scene
            // coordinates against Parametric EQ, for EVERY active DSP
            // editor including M16/M17/M19-M21, at two real window sizes.
            // Unlike checking just the host's size, this detects smooth
            // vertical misalignment and hard jumps in shared QML geometry.
            const auto visualPoint=[mainWindow](const char* name) {
                const auto* item=mainWindow->findChild<QQuickItem*>(
                    QString::fromLatin1(name));
                return item && item->isVisible()
                    ? item->mapToScene(QPointF(0.0,0.0))
                    : QPointF(-9999.0,-9999.0);
            };
            const auto nearPoint=[](const QPointF& a, const QPointF& b) {
                return std::abs(a.x()-b.x())<=0.55
                    && std::abs(a.y()-b.y())<=0.55;
            };
            bool allHeaderAlign=true;
            for(const int windowHeight:{688,735}) {
                mainWindow->setHeight(windowHeight);
                QCoreApplication::processEvents();
                dspChainAdapterModel.setSelectedIndex(1); // Parametric EQ
                QCoreApplication::processEvents();
                const QPointF baselineGrip=visualPoint("dspHostTearOffGrip");
                const QPointF baselineTitle=visualPoint("dspHostModuleTitle");
                const QPointF baselineContext=visualPoint("dspHostWorkflowContext");
                const auto* heading=mainWindow->findChild<QQuickItem*>(
                    QStringLiteral("dspHostHeaderRegion"));
                const auto* utility=mainWindow->findChild<QQuickItem*>(
                    QStringLiteral("dspHostTearOffGrip"));
                // All module titles start after the SAME 44x40 two-row
                // utility square, even when only Dock is meaningful
                // (read-only Levels) or the name is longer (M17).
                const bool footprint=utility
                    && std::abs(utility->width()-44.0)<=0.55
                    && std::abs(utility->height()-40.0)<=0.55;
                const bool baselineValid=baselineGrip.x()>0.0
                    && baselineTitle.x()>0.0 && baselineContext.x()>0.0
                    && footprint
                    && heading && std::abs(heading->height()-40.0)<=0.55;
                bool sizeAll=baselineValid;
                for(int i=0;i<dspChainAdapterModel.modules().size();++i) {
                    dspChainAdapterModel.setSelectedIndex(i);
                    QCoreApplication::processEvents();
                    const auto* module=dspChainAdapterModel.selected_module();
                    const bool equal=module && baselineValid
                        && nearPoint(visualPoint("dspHostTearOffGrip"),
                                     baselineGrip)
                        && nearPoint(visualPoint("dspHostModuleTitle"),
                                     baselineTitle)
                        && nearPoint(visualPoint("dspHostWorkflowContext"),
                                     baselineContext)
                        && heading && std::abs(heading->height()-40.0)<=0.55;
                    std::fprintf(stdout,
                        "RGS_GUI_HEADER_EQ_PARITY window=%d module=%d key=%s aligned=%d title_y=%.2f grip_y=%.2f\n",
                        windowHeight,i,module
                            ? module->editor_content_key().toUtf8().constData()
                            : "(null)",
                        equal?1:0,visualPoint("dspHostModuleTitle").y(),
                        visualPoint("dspHostTearOffGrip").y());
                    sizeAll=sizeAll && equal;
                }
                allHeaderAlign=allHeaderAlign && sizeAll;
            }
            // The PO additionally requires every RESIZABLE PRIMARY well
            // to retain its minimum-window (top,left) pixel origin while
            // it expands to the right/bottom. Title geometry checks alone
            // did not catch Stereo/M-S header-gap and P2 margin drift.
            // Measure actual Qt child geometry RELATIVE TO ITS OWN EDITOR:
            // unrelated Main resizing/centering must not hide a drift.
            struct TopLeftSpec {
                int moduleIndex;
                const char* editorName;
                const char* wellName;
            };
            std::vector<TopLeftSpec> wellSpecs;
            const auto stereoIndex=findEditor("STEREO_MS");
            const auto p2Index=findEditor("STREAMING_TRUE_PEAK_LIMITER");
            if(stereoIndex<0){application.exit(EXIT_FAILURE);return;}
            wellSpecs.push_back({stereoIndex,"stereoMsEditor","stereoMsActiveSurface"});
            if(p2Index>=0)wellSpecs.push_back({p2Index,"streamingTruePeakLimiterEditor","streamingP2MainPanel"});
            const auto wellPoint=[mainWindow,&dspChainAdapterModel](
                const TopLeftSpec& spec) ->std::optional<QPointF> {
                dspChainAdapterModel.setSelectedIndex(spec.moduleIndex);
                // An editor selected for the first time can be created by
                // a QML Loader only after an event-loop turn. Do not
                // classify its not-yet-instantiated well as anchor drift:
                // wait for genuine visible nonzero Qt geometry, then test
                // the exact same top-left coordinates at every size.
                const auto sample=[&]() -> std::optional<QPointF> {
                    auto* editor=mainWindow->findChild<QQuickItem*>(
                        QString::fromLatin1(spec.editorName));
                    auto* well=mainWindow->findChild<QQuickItem*>(
                        QString::fromLatin1(spec.wellName));
                    if(!editor || !well || !editor->isVisible()
                        || !well->isVisible() || well->width()<=0
                        || well->height()<=0) return std::nullopt;
                    return well->mapToItem(editor,QPointF(0,0));
                };
                for(int attempt=0;attempt<12;++attempt) {
                    QCoreApplication::processEvents();
                    if(const auto point=sample()) return point;
                    QEventLoop settle;
                    QTimer::singleShot(25,&settle,&QEventLoop::quit);
                    settle.exec();
                }
                return std::nullopt;
            };
            mainWindow->setWidth(1184);
            mainWindow->setHeight(688);
            QCoreApplication::processEvents();
            std::vector<std::optional<QPointF>> baselineWell;
            for(const auto& spec:wellSpecs)baselineWell.push_back(wellPoint(spec));
            bool allTopLeftAnchors=true;
            // Windows CI's HyperVMonitor exposes just 1200 physical
            // screen pixels: a 1350-wide QWindow request is CLAMPED and
            // Qt emits a warning, which the strict startup contract
            // correctly treats as failure. Never manufacture a horizontal
            // PASS from an unsupported requested size. Exercise 1350
            // ONLY on a real display with sufficient available width.
            const auto* screen=mainWindow->screen();
            const bool canTestWide=screen
                && screen->availableGeometry().width()>=1400;
            std::fprintf(stdout,
                "RGS_GUI_REAL_HORIZONTAL_RESIZE=%s available_screen_width=%d\n",
                canTestWide?"RUN":"NOT_TESTABLE_ON_RUNNER",
                screen?screen->availableGeometry().width():-1);
            const std::array<QSize,4> testedSizes{{
                QSize{1184,688},QSize{1184,735},
                QSize{canTestWide?1350:1184,688},
                QSize{canTestWide?1350:1184,735}
            }};
            for(const auto& size:testedSizes) {
                mainWindow->setWidth(size.width());
                mainWindow->setHeight(size.height());
                QCoreApplication::processEvents();
                for(std::size_t i=0;i<wellSpecs.size();++i) {
                    const auto pos=wellPoint(wellSpecs[i]);
                    const bool stable=pos && baselineWell[i]
                        && nearPoint(*pos,*baselineWell[i]);
                    allTopLeftAnchors=allTopLeftAnchors && stable;
                    std::fprintf(stdout,
                        "RGS_GUI_MIN_TOP_LEFT_ANCHOR w=%d h=%d module=%s well=%s x=%.2f y=%.2f stable=%d\n",
                        size.width(),size.height(),
                        wellSpecs[i].editorName,wellSpecs[i].wellName,
                        pos ? pos->x() : -9999.0,
                        pos ? pos->y() : -9999.0,stable?1:0);
                }
            }
            mainWindow->setWidth(1184);
            mainWindow->setHeight(688);
            dspChainAdapterModel.setSelectedIndex(limiterIndex);
            QCoreApplication::processEvents();
            std::fprintf(stdout,
                "RGS_GUI_ALL_PRIMARY_WELLS_KEEP_MIN_TOP_LEFT=%s\n",
                allTopLeftAnchors?"PASS":"FAIL");
            if(!allTopLeftAnchors) {
                application.exit(EXIT_FAILURE);
                return;
            }
            std::fprintf(stdout,
                "RGS_GUI_ALL_DSP_HEADERS_MATCH_PARAMETRIC_EQ=%s\n",
                allHeaderAlign?"PASS":"FAIL");
            std::fflush(stdout);
            if(!allHeaderAlign) {
                application.exit(EXIT_FAILURE);
                return;
            }
            auto* popup=mainWindow->findChild<QObject*>(
                QStringLiteral("m17RateTimePopup"));
            if (!popup || !QMetaObject::invokeMethod(popup,"open")) {
                std::fprintf(stderr,"M17_REAL_MAIN_POPUP_NOT_FOUND\n");
                application.exit(EXIT_FAILURE);
                return;
            }
            QTimer::singleShot(450, &application, [mainWindow,&application] {
                const auto file=qEnvironmentVariable("RGSML_M17_MAIN_EVIDENCE_PATH");
                const double ratio=mainWindow->devicePixelRatio();
                const auto image=mainWindow->grabWindow();
                const bool geometry=mainWindow->width()==1184
                    && mainWindow->height()==688;
                // Existing M17 evidence still requires 150% DPI. This
                // separately marked M18 minimum-window fit gate checks
                // logical 1184x688 at unscaled 100%, avoiding CI display
                // cropping while preserving the older 150% proof.
                const bool m18MinimumOnly=qEnvironmentVariable(
                    "RGSML_M18_MINIMUM_GUI_ONLY")=="1";
                const bool dpi=std::abs(
                    ratio-(m18MinimumOnly ? 1.0 : 1.5))<0.051;
                // M18 PO 2026-11-15: prove the TWO real WAV actions, all
                // six rate choices, CALIBRATE and the popup frame fit at the
                // Product MINIMUM. Do not use visual mockups or scrollbars.
                auto* panel=qobject_cast<QQuickItem*>(
                    mainWindow->findChild<QObject*>(
                        QStringLiteral("m17RateTimePanel")));
                // A Qt Quick Repeater owns the *QObject* tree of its
                // delegates separately from their visual parent. QObject
                // findChild(panel, name) therefore misses six real radio
                // controls even when they are fully rendered and visible.
                // Walk the actual QQuickItem scene/parentItem tree, not a
                // guessed QObject ownership model. No assertion is relaxed.
                std::function<QQuickItem*(QQuickItem*,const QString&)>
                    findVisual=[&findVisual](QQuickItem* item,
                                             const QString& wanted)
                        ->QQuickItem* {
                    if (!item) return nullptr;
                    if (item->objectName()==wanted) return item;
                    for(auto* child:item->childItems()) {
                        if(auto* found=findVisual(child,wanted))return found;
                    }
                    return nullptr;
                };
                const auto inside=[panel,&findVisual](const QString& name) {
                    auto* child=findVisual(panel,name);
                    if (!child || !child->isVisible() || !panel) return false;
                    const auto pos=child->mapToItem(panel,QPointF(0,0));
                    return child->width()>0.0 && child->height()>0.0
                        && pos.x() >= -1.0 && pos.y() >= -1.0
                        && pos.x()+child->width() <= panel->width()+1.0
                        && pos.y()+child->height() <= panel->height()+1.0;
                };
                const bool noScroll=panel
                    && !panel->property("contentY").isValid()
                    && !panel->property("contentHeight").isValid();
                bool allRates=true;
                for(int i=0;i<6;++i) {
                    const auto name=QStringLiteral("m17MasterRateOption_%1").arg(i);
                    const auto* child=findVisual(panel,name);
                    const auto p=child&&panel
                        ? child->mapToItem(panel,QPointF(0,0)):QPointF{-1,-1};
                    const bool ok=inside(name);
                    allRates=allRates && ok;
                    std::fprintf(stdout,
                        "M18_MINIMUM_RATE_%d=%s found=%d visible=%d x=%.1f y=%.1f w=%.1f h=%.1f\n",
                        i,ok?"PASS":"FAIL",child?1:0,
                        child&&child->isVisible()?1:0,p.x(),p.y(),
                        child?child->width():-1.0,child?child->height():-1.0);
                }
                const auto rightEdge=[panel,&findVisual](const QString& name) {
                    const auto* child=findVisual(panel,name);
                    return child && panel
                        ? child->mapToItem(panel,QPointF(0,0)).x()
                            + child->width()
                        : -9999.0;
                };
                const double wavRightDelta=std::abs(
                    rightEdge(QStringLiteral("m17ExportFloat32"))
                    -rightEdge(QStringLiteral("m17RateCalibrationButton")));
                const auto* headerRegion=qobject_cast<QQuickItem*>(
                    mainWindow->findChild<QObject*>(
                        QStringLiteral("dspHostHeaderRegion")));
                const bool headerHeightStable=headerRegion
                    && std::abs(headerRegion->height()-40.0) <= 1.0;
                const bool wavUiFits=noScroll && allRates
                    && inside(QStringLiteral("m17ExportPcm24"))
                    && inside(QStringLiteral("m17ExportFloat32"))
                    && inside(QStringLiteral("m17RateCalibrationButton"))
                    && wavRightDelta <= 2.0 && headerHeightStable;
                std::fprintf(stdout,
                    "M18_WAV_RATE_TIME_MINIMUM_1184x688=%s popup_panel_w=%.1f h=%.1f no_scroll=%d rates=%d\n",
                    wavUiFits ? "PASS" : "FAIL",
                    panel ? panel->width() : -1.0,
                    panel ? panel->height() : -1.0,
                    noScroll?1:0,allRates?1:0);
                std::fprintf(stdout,
                    "M18_MINIMUM_FOOTER pcm=%d float=%d calibrate=%d right_delta=%.2f header_h=%.2f\n",
                    inside(QStringLiteral("m17ExportPcm24"))?1:0,
                    inside(QStringLiteral("m17ExportFloat32"))?1:0,
                    inside(QStringLiteral("m17RateCalibrationButton"))?1:0,
                    wavRightDelta,
                    headerRegion?headerRegion->height():-1.0);
                const bool captured=geometry && dpi && !file.isEmpty()
                    && !image.isNull() && image.save(file,"PNG");
                const bool saved=captured && wavUiFits;
                std::fprintf(stdout,
                    "M17_REAL_MAIN_QT_LOGICAL=%dx%d DPR=%.3f PHYSICAL=%dx%d SAVED=%d\n",
                    mainWindow->width(),mainWindow->height(),ratio,
                    image.width(),image.height(),saved?1:0);
                std::fflush(stdout);
                application.exit(saved?EXIT_SUCCESS:EXIT_FAILURE);
            });
        });
    }

    // Grab genuine Product framebuffers of a selected extra MBEQ,
    // including the native floating window and the live chain row.
    if(!mbeqShotDir.isEmpty()){
        if(engine.rootObjects().isEmpty())return EXIT_FAILURE;
        auto* win=qobject_cast<QQuickWindow*>(engine.rootObjects().first());
        if(!win)return EXIT_FAILURE;
        win->setWidth(1184);win->setHeight(688);win->show();
        QTimer::singleShot(900,&application,[win,&application,&dspChainAdapterModel,mbeqShotDir,mbeqShotCount]{
            int selected=-1;
            for(int i=0;i<dspChainAdapterModel.modules().size();++i){
                dspChainAdapterModel.setSelectedIndex(i);
                const auto* m=dspChainAdapterModel.selected_module();
                if(m&&m->type_id()==QStringLiteral("rgsml.dsp.multiband-eq")){selected=i;break;}
            }
            const auto settle=[](){QEventLoop loop;QTimer::singleShot(450,&loop,&QEventLoop::quit);loop.exec();};
            settle();
            const auto* module=dspChainAdapterModel.selected_module();
            auto* eq=module?module->eq_view_model():nullptr;
            const auto findVisual=[](auto&& self,QQuickItem* item,const QString& name)->QQuickItem*{
                if(!item)return nullptr;
                if(item->objectName()==name&&item->isVisible())return item;
                for(auto* child:item->childItems())if(auto* found=self(self,child,name))return found;
                return nullptr;
            };
            auto* editor=findVisual(findVisual,win->contentItem(),QStringLiteral("mbEqBandSelector"));
            bool ok=selected>=0&&module&&eq&&eq->is_multiband()&&eq->band_count()==mbeqShotCount&&editor;
            std::fprintf(stdout,"MBEQ_CAPTURE selection=%d module=%d eq=%d bands=%d selector=%d\n",
                selected,module?1:0,eq?1:0,eq?eq->band_count():0,editor?1:0);
            if(ok){
                eq->selectBand(mbeqShotCount-1);
                settle();
                ok=eq->selected_index()==mbeqShotCount-1;
            }
            const auto save=[&](QQuickWindow* window,const QString& name){
                const auto image=window->grabWindow();
                return !image.isNull()&&image.save(mbeqShotDir+"/"+name+".png","PNG");
            };
            if(ok)ok=save(win,QStringLiteral("mbeq-%1-bands").arg(mbeqShotCount));
            if(ok&&mbeqShotCount==32){
                // Keep selection; make the real row visible in its scroll
                // viewport and record actual visible state + trash control.
                auto* row=findVisual(findVisual,win->contentItem(),QStringLiteral("dspChainRow_%1").arg(selected));
                auto* scroll=findVisual(findVisual,win->contentItem(),QStringLiteral("dspChainUnifiedScroll"));
                if(row&&scroll){
                    auto* flick=qvariant_cast<QObject*>(scroll->property("contentItem"));
                    if(flick&&flick->property("contentY").isValid())
                        flick->setProperty("contentY",(std::max)(0.0,row->y()-60.0));
                }
                settle();
                auto* trash=findVisual(findVisual,win->contentItem(),QStringLiteral("dspChainRemoveButton_%1").arg(selected));
                auto* state=findVisual(findVisual,win->contentItem(),QStringLiteral("dspChainStateText_%1").arg(selected));
                // The screenshot-only bootstrap has no loaded source or
                // current project. Its real mutation authority must refuse
                // removal, while retaining the visible extra-module affordance.
                const bool removalTarget=dspChainAdapterModel.isOrdinaryRemovalTarget(module->instance_id());
                const bool removalAllowed=dspChainAdapterModel.canRemoveOrdinaryModule(module->instance_id());
                std::fprintf(stdout,"MBEQ_CAPTURE chain row=%d trash=%d state=%d enabled=%d target=%d authority=%d\n",
                    row?1:0,trash?1:0,state?1:0,trash&&trash->isEnabled()?1:0,
                    removalTarget?1:0,removalAllowed?1:0);
                auto* glyph=findVisual(findVisual,win->contentItem(),QStringLiteral("dspChainModuleIcon_%1").arg(selected));
                const bool distinctGlyph=glyph&&glyph->property("kind").toString()==QStringLiteral("module-multiband-eq");
                std::fprintf(stdout,"MBEQ_CAPTURE dedicated_glyph=%d\n",distinctGlyph?1:0);
                ok=row&&trash&&state&&removalTarget&&!removalAllowed&&!trash->isEnabled()&&distinctGlyph&&
                    save(win,QStringLiteral("mbeq-chain"));
                if(ok){
                    const auto instance=module->instance_id();
                    ok=QMetaObject::invokeMethod(win,"detachSelectedModule");
                    settle();
                    QQuickWindow* floating=nullptr;
                    for(auto* window:QGuiApplication::allWindows()){
                        auto* quick=qobject_cast<QQuickWindow*>(window);
                        if(quick&&quick!=win&&quick->isVisible()&&
                           quick->property("moduleInstanceId").toString()==instance){floating=quick;break;}
                    }
                    auto* floatingSelector=floating?findVisual(findVisual,floating->contentItem(),QStringLiteral("mbEqBandSelector")):nullptr;
                    std::fprintf(stdout,"MBEQ_CAPTURE floating invoked=%d window=%d selector=%d\n",
                        ok?1:0,floating?1:0,floatingSelector?1:0);
                    ok=ok&&floating&&floatingSelector&&save(floating,QStringLiteral("mbeq-undocked"));
                }
            }
            std::fprintf(stdout,"MBEQ_REAL_PRODUCT_SCREENSHOT bands=%d result=%s\n",mbeqShotCount,ok?"PASS":"FAIL");
            application.exit(ok?EXIT_SUCCESS:EXIT_FAILURE);
        });
    }
    // Explicit CI-only capture of the actual Product, not a recreated mockup.
    const auto contextShotDir=qEnvironmentVariable("RGSML_CONTEXT_SCREENSHOT_DIR");
    if(!contextShotDir.isEmpty() && !engine.rootObjects().isEmpty()) {
        auto* win=qobject_cast<QQuickWindow*>(engine.rootObjects().first());
        if(!win)return EXIT_FAILURE;
        QTimer::singleShot(900,&application,[win,&application,&engine,&dspChainAdapterModel,&autoMatchViewModel,contextShotDir] {
            auto* panel=win->findChild<QQuickItem*>(QStringLiteral("adaptiveContextWorkspace"));
            QFile manifest(contextShotDir+QStringLiteral("/capture-geometry.txt"));
            if(!panel || !manifest.open(QIODevice::WriteOnly | QIODevice::Text)){
                application.exit(EXIT_FAILURE);return;
            }
            win->setWidth(1184);
            win->setHeight(688);
            const auto invokeCheck=[&](const char* method) {
                QVariant result;
                return QMetaObject::invokeMethod(panel,method,Q_RETURN_ARG(QVariant,result))
                    && result.toBool();
            };
            const bool editorOk=invokeCheck("verifyAmountEditorContract");
            const QByteArray editorRecord=editorOk
                ? QByteArrayLiteral("amount-editor-contract=PASS\n")
                : QByteArrayLiteral("amount-editor-contract=FAIL\n");
            bool ok=manifest.write(editorRecord)==editorRecord.size() && editorOk;
            // Exercise the idle selector on its synchronous changed notification:
            // a transient owner reentrancy guard must not freeze the QML binding.
            if(autoMatchViewModel.engine_menu_available() &&
               autoMatchViewModel.engine_choice()==QStringLiteral("V2")){
                bool editableOnNotification=false;
                const auto probe=QObject::connect(&autoMatchViewModel,
                    &rgsml::app::AutoMatchViewModel::changed,&application,[&]{
                        editableOnNotification=autoMatchViewModel.engine_menu_editable();
                    });
                autoMatchViewModel.refresh();
                QObject::disconnect(probe);
                const bool engineOk=editableOnNotification
                    && autoMatchViewModel.selectEngine(QStringLiteral("V1"))
                    && autoMatchViewModel.engine_choice()==QStringLiteral("V1")
                    && autoMatchViewModel.selectEngine(QStringLiteral("V2"))
                    && autoMatchViewModel.engine_choice()==QStringLiteral("V2");
                const QByteArray record=engineOk?QByteArrayLiteral("engine-idle-selector=PASS\n"):
                    QByteArrayLiteral("engine-idle-selector=FAIL\n");
                ok=(manifest.write(record)==record.size())&&engineOk&&ok;
            }
            // Exercise the actual Product Edit popup, not a surrogate menu.
            auto* editMenu=win->findChild<QObject*>(QStringLiteral("desktopEditMenu"));
            auto* copyMenu=win->findChild<QObject*>(QStringLiteral("menuCopyAutoMatchVerification"));
            auto* copyButton=win->findChild<QQuickItem*>(QStringLiteral("autoMatchCopyVerificationDiagnostics"));
            const bool openedRequest=editMenu && QMetaObject::invokeMethod(editMenu,"open");
            {
                QEventLoop settle;
                QTimer::singleShot(350,&settle,&QEventLoop::quit);
                settle.exec();
            }
            const bool editPopupOk=openedRequest && editMenu->property("opened").toBool()
                && copyMenu && !copyMenu->property("enabled").toBool()
                && copyButton && !copyButton->isVisible();
            if(editMenu)QMetaObject::invokeMethod(editMenu,"close");
            const QByteArray editRecord=editPopupOk
                ? QByteArrayLiteral("edit-popup-unverified-gate=PASS\n")
                : QByteArrayLiteral("edit-popup-unverified-gate=FAIL\n");
            ok=(manifest.write(editRecord)==editRecord.size())&&editPopupOk&&ok;
            const auto capture=[&](const QString& name) {
                QEventLoop settle;
                QTimer::singleShot(350,&settle,&QEventLoop::quit);
                settle.exec();
                const auto image=win->grabWindow();
                const auto geometry=QStringLiteral(
                    "%1 logical=%2x%3 image=%4x%5 panel=%6x%7 maximized=%8\n")
                    .arg(name).arg(win->width()).arg(win->height())
                    .arg(image.width()).arg(image.height())
                    .arg(panel->width()).arg(panel->height())
                    .arg(win->windowState()==Qt::WindowMaximized ? 1 : 0).toUtf8();
                const bool logged=manifest.write(geometry)==geometry.size();
                const bool minimumOk=!name.startsWith(QStringLiteral("minimum-"))
                    || (win->width()==1184 && win->height()==688);
                const bool panelOk=std::abs(panel->height()-290.0)<=0.5
                    && std::abs(panel->width()-245.0)<=0.5;
                const bool shellOk=invokeCheck("verifyWorkspaceShellGeometry");
                const bool enlargedOk=!name.startsWith(QStringLiteral("enlarged-"))
                    || (win->width()==1440 && win->height()==900);
                const auto shellRecord=QStringLiteral("%1 workspace-shell=%2\n")
                    .arg(name).arg(shellOk ? QStringLiteral("PASS") : QStringLiteral("FAIL")).toUtf8();
                const bool shellLogged=manifest.write(shellRecord)==shellRecord.size();
                const bool amountLayoutOk=invokeCheck("verifyAmountLayout");
                const auto layoutRecord=QStringLiteral("%1 amount-layout=%2\n")
                    .arg(name).arg(amountLayoutOk ? QStringLiteral("PASS") : QStringLiteral("FAIL")).toUtf8();
                const bool layoutLogged=manifest.write(layoutRecord)==layoutRecord.size();
                // Cosmetic alignment is deliberately advisory in the NON-FQ
                // capture, but missing/unwritable diagnostics still fail.
                QVariant alignmentValue;
                const bool alignmentInvoked=QMetaObject::invokeMethod(panel,"verifyDirectDomainAlignment",
                    Q_RETURN_ARG(QVariant,alignmentValue));
                const auto alignmentRecord=QStringLiteral("%1 direct-domain-alignment=%2\n")
                    .arg(name).arg(!alignmentInvoked ? QStringLiteral("UNAVAILABLE")
                        : alignmentValue.toBool() ? QStringLiteral("PASS") : QStringLiteral("WARN_PO_VISUAL_REVIEW")).toUtf8();
                const bool alignmentLogged=manifest.write(alignmentRecord)==alignmentRecord.size();

                QVariant detailValue;
                const bool detailsInvoked=QMetaObject::invokeMethod(panel,"workspaceShellDiagnostics",Q_RETURN_ARG(QVariant,detailValue));
                const auto details=QStringLiteral("%1 details=%2 minimum=%3 enlarged=%4 panel=%5\n")
                    .arg(name,detailsInvoked?detailValue.toString():QStringLiteral("UNAVAILABLE"))
                    .arg(minimumOk).arg(enlargedOk).arg(panelOk).toUtf8();
                const bool detailsLogged=manifest.write(details)==details.size();
                // Preserve genuine framebuffer evidence even on failed assertions.
                const bool imageSaved=!image.isNull() && image.save(contextShotDir+"/"+name+".png","PNG");
                const bool saved=logged && layoutLogged && shellLogged && detailsLogged && detailsInvoked
                    && alignmentInvoked && alignmentLogged
                    && minimumOk && enlargedOk && panelOk && shellOk && amountLayoutOk && imageSaved;
                if(!imageSaved)return false;
                if(name==QStringLiteral("minimum-automatch-direct") || name==QStringLiteral("minimum-prepare")) {
                    // Exact framebuffer detail of the two actual header controls.
                    auto* selector=win->findChild<QQuickItem*>(QStringLiteral("permanentWorkspaceSelector"));
                    if(!selector)return false;
                    const auto logical=selector->mapRectToScene(selector->boundingRect()).adjusted(-2,-2,2,2);
                    const double sx=static_cast<double>(image.width())/win->width();
                    const double sy=static_cast<double>(image.height())/win->height();
                    const QRect pixels=QRectF(logical.x()*sx,logical.y()*sy,logical.width()*sx,logical.height()*sy).toAlignedRect();
                    if(pixels.isEmpty()||!image.rect().contains(pixels))return false;
                    const auto file=contextShotDir+QStringLiteral("/")+name+QStringLiteral("-workspace-detail.png");
                    if(!image.copy(pixels).save(file,"PNG"))return false;
                    auto* separator=win->findChild<QQuickItem*>(QStringLiteral("functionalPanelSeparator"));
                    auto* targets=win->findChild<QQuickItem*>(QStringLiteral("headerAuditionTargetSelector"));
                    if(!separator||!targets)return false;
                    const auto completePanel=selector->mapRectToScene(selector->boundingRect())
                        .united(separator->mapRectToScene(separator->boundingRect()))
                        .united(targets->mapRectToScene(targets->boundingRect())).adjusted(-2,-2,2,2);
                    const QRect panelPixels=QRectF(completePanel.x()*sx,completePanel.y()*sy,
                        completePanel.width()*sx,completePanel.height()*sy).toAlignedRect();
                    if(panelPixels.isEmpty()||!image.rect().contains(panelPixels)||
                        !image.copy(panelPixels).save(contextShotDir+"/"+name+"-functional-panel.png","PNG"))
                        return false;
                }
                if(name==QStringLiteral("minimum-automatch-direct")) {
                    // Crop the exact same captured framebuffer, never redraw
                    // or substitute a mockup. Map logical scene coordinates
                    // into image pixels independently of Windows DPI scale.
                    const auto logical=panel->mapRectToScene(panel->boundingRect());
                    const double sx=static_cast<double>(image.width())/win->width();
                    const double sy=static_cast<double>(image.height())/win->height();
                    const QRect pixels=QRectF(logical.x()*sx,logical.y()*sy,
                        logical.width()*sx,logical.height()*sy).toAlignedRect();
                    if(pixels.isEmpty()||!image.rect().contains(pixels))return false;
                    const auto crop=image.copy(pixels);
                    if(crop.isNull()||!crop.save(contextShotDir+"/minimum-automatch-direct-detail.png","PNG"))
                        return false;
                    const auto detail=QStringLiteral("direct-detail exact-framebuffer crop=%1,%2,%3,%4\n")
                        .arg(pixels.x()).arg(pixels.y()).arg(pixels.width()).arg(pixels.height()).toUtf8();
                    const bool cropLogged=manifest.write(detail)==detail.size();
                    return cropLogged&&saved;
                }
                return saved;
            };
            // Qualify the candidate direct composition and every ordinary
            // Product context in the SAME real window. The screenshot gate
            // can then be reused unchanged after the default is promoted.
            if(autoMatchViewModel.endpoint_direct_mode()){
                const bool directOk=invokeCheck("verifyDirectPushLayout");
                const QByteArray directRecord=directOk
                    ? QByteArrayLiteral("five-direct-3d-push-buttons-pointerless=PASS\n")
                    : QByteArrayLiteral("five-direct-3d-push-buttons-pointerless=FAIL\n");
                ok=manifest.write(directRecord)==directRecord.size() && directOk && ok;
                ok=capture(QStringLiteral("minimum-automatch-direct"))&&ok;
            }
            const QStringList ordinaryKeys{QStringLiteral("INPUT_GAIN"),
                QStringLiteral("PARAMETRIC_EQ"),QStringLiteral("DYNAMIC_EQ"),
                QStringLiteral("TRANSIENT_SHAPER"),QStringLiteral("COMPRESSOR"),
                QStringLiteral("STEREO_MS")};
            for(int i=0;i<ordinaryKeys.size();++i) {
                dspChainAdapterModel.setSelectedIndex(i);
                const auto* module=dspChainAdapterModel.selected_module();
                if(!module||module->editor_content_key()!=ordinaryKeys.at(i)) {
                    ok=false;continue;
                }
                ok=capture(QStringLiteral("minimum-dsp-%1").arg(i))&&ok;
                if(i==1){
                    // The initial PEQ Overall state is ON. Do not toggle it
                    // to force a paint; require the actual canvas witness.
                    const auto findVisible=[](auto&& self,QQuickItem* item)->QQuickItem*{
                        if(!item||!item->isVisible())return nullptr;
                        if(item->objectName()==QStringLiteral("eqResponseCurveCanvas"))return item;
                        for(auto* child:item->childItems())
                            if(auto* found=self(self,child))return found;
                        return nullptr;
                    };
                    auto* canvas=findVisible(findVisible,win->contentItem());
                    const bool overallOk=canvas&&canvas->property("overallStrokePainted").toBool()
                        && canvas->property("paintedResponseModel").value<QObject*>()==module->eq_view_model();
                    const auto overallRecord=QStringLiteral("peq-initial-overall-paint=%1\n")
                        .arg(overallOk?QStringLiteral("PASS"):QStringLiteral("FAIL")).toUtf8();
                    ok=(manifest.write(overallRecord)==overallRecord.size())&&overallOk&&ok;
                }
            }
            // Compare the same selected module/geometry and a presentation-only
            // round trip. This is a no-source witness, not physical audio proof.
            dspChainAdapterModel.setSelectedIndex(0);
            ok=capture(QStringLiteral("minimum-mastering-pair"))&&ok;
            const auto readWorkspace=[&]() {
                QVariant value;
                if(!QMetaObject::invokeMethod(win,"workspacePresentationWitness",Q_RETURN_ARG(QVariant,value)))
                    return QString{};
                return value.toString();
            };
            const auto beforeWorkspace=readWorkspace();
            panel->setProperty("activeContextMode",QStringLiteral("PREPARE_RESTORATION"));
            ok=capture(QStringLiteral("minimum-prepare"))&&ok;
            const auto duringWorkspace=readWorkspace();
            panel->setProperty("activeContextMode",QStringLiteral("GOLD_AUTOMATCH"));
            ok=capture(QStringLiteral("minimum-mastering-return"))&&ok;
            const auto afterWorkspace=readWorkspace();
            const bool roundTrip=!beforeWorkspace.isEmpty()&&beforeWorkspace==duringWorkspace&&beforeWorkspace==afterWorkspace;
            const auto workspaceRecord=QStringLiteral("workspace-presentation-roundtrip=%1\n")
                .arg(roundTrip?QStringLiteral("PASS"):QStringLiteral("FAIL")).toUtf8();
            ok=(manifest.write(workspaceRecord)==workspaceRecord.size())&&roundTrip&&ok;
            // Exercise the real primary and secondary floating hosts. A
            // workspace switch must suspend their presentation, not redock,
            // recreate, mutate DSP, or lose the currently selected module.
            const auto settleWorkspace=[](){
                QEventLoop settle; QTimer::singleShot(350,&settle,&QEventLoop::quit); settle.exec();
            };
            // Single editor: real window transfer, suspension, close-to-dock.
            panel->setProperty("activeContextMode",QStringLiteral("PREPARE_RESTORATION"));
            settleWorkspace();
            QPointer<QQuickItem> unified=win->findChild<QQuickItem*>(QStringLiteral("autoHealUnifiedEditor"));
            auto* dockHost=win->findChild<QQuickItem*>(QStringLiteral("rpEditorSurface"));
            const bool initialDock=unified&&dockHost&&unified->parentItem()==dockHost&&unified->window()==win;
            const auto logInsightViewport=[&](const QString& mode) {
                QVariant value;
                if(!unified || !QMetaObject::invokeMethod(unified.data(),"insightViewportMetrics",Q_RETURN_ARG(QVariant,value)))
                    return false;
                const auto metrics=value.toString();
                if(metrics.isEmpty())return false;
                const auto line=QStringLiteral("autoheal-ribbon-%1=%2\n").arg(mode,metrics).toUtf8();
                return manifest.write(line)==line.size();
            };
            ok=logInsightViewport(QStringLiteral("docked"))&&ok;
            const auto beforeHeal=readWorkspace();
            const bool detachHeal=QMetaObject::invokeMethod(win,"detachAutoHealEditor");
            settleWorkspace();
            QPointer<QQuickWindow> healWindow=unified?unified->window():nullptr;
            auto* healFloatingSurface=healWindow
                ?healWindow->findChild<QQuickItem*>(QStringLiteral("directFloatingEditorSurface")):nullptr;
            const bool floatingHeal=initialDock&&detachHeal&&healWindow&&healWindow.data()!=win&&
                healWindow->objectName()==QStringLiteral("autoHealFloatingWindow")&&healWindow->isVisible()&&
                healFloatingSurface&&unified->parentItem()==healFloatingSurface&&
                healFloatingSurface->window()==healWindow.data()&&healWindow->transientParent()==nullptr&&
                healWindow->minimumWidth()>=static_cast<int>(win->property("autoHealDockReferenceWidth").toDouble())+20&&
                healWindow->minimumHeight()>=static_cast<int>(win->property("autoHealDockReferenceHeight").toDouble())+20&&
                invokeCheck("verifyAmountLayout");
            if(floatingHeal)ok=logInsightViewport(QStringLiteral("undocked"))&&ok;
            bool healShot=false;
            if(floatingHeal){
                const auto shot=healWindow->grabWindow();
                healShot=!shot.isNull()&&shot.save(contextShotDir+QStringLiteral("/minimum-autoheal-undocked.png"),"PNG");
            }
            panel->setProperty("activeContextMode",QStringLiteral("GOLD_AUTOMATCH"));
            settleWorkspace();
            const bool healSuspended=healWindow&&!healWindow->isVisible()&&win->property("autoHealDetached").toBool();
            panel->setProperty("activeContextMode",QStringLiteral("PREPARE_RESTORATION"));
            settleWorkspace();
            const bool healResumed=unified&&healWindow&&unified->window()==healWindow.data()&&healWindow->isVisible();
            if(healWindow&&healWindow.data()!=win)healWindow->close();
            settleWorkspace();
            const bool healDocked=unified&&unified->window()==win&&unified->parentItem()==dockHost&&
                !win->property("autoHealDetached").toBool()&&healWindow&&!healWindow->isVisible()&&
                !beforeHeal.isEmpty()&&readWorkspace()==beforeHeal&&invokeCheck("verifyAmountLayout");
            const bool healRoundTrip=floatingHeal&&healShot&&healSuspended&&healResumed&&healDocked;
            const auto healRecord=QStringLiteral("autoheal-dock-roundtrip=%1\n")
                .arg(healRoundTrip?QStringLiteral("PASS"):QStringLiteral("FAIL")).toUtf8();
            ok=(manifest.write(healRecord)==healRecord.size())&&healRoundTrip&&ok;
            ok=capture(QStringLiteral("minimum-autoheal-redocked"))&&ok;
            // Presentation-only fixture in the existing no-source Product
            // screenshot qualification. It cannot install or operate audio.
            QQmlComponent privateFixtureComponent{&engine};
            privateFixtureComponent.setData(R"qml(
import QtQml
QtObject {
    property bool attached: true
    property bool available: true
    property string bindingKey: "9007199254740995"
    property string revisionKey: available ? "9007199254740993" : ""
    property string familyText: "Declip"
    property string stateText: "Stopped"
    property bool qualificationOnly: true
    property bool protectedLoop: false
    property bool automatic: false
    property bool policyPending: false
    property string selectedArm: "A"
    property string consumedArm: ""
    property real sourceFrames: 1000
    property real cropBegin: 100
    property real cropEnd: 400
    property real cursorFrame: 100
    property real sampleRate: 48000
    property bool canPlay: available
    property bool canPause: false
    property bool canStop: available
    property bool canSelectA: false
    property bool canSelectB: available
    property bool canChangeAutomatic: false
    property bool canSeek: false
    property int commands: 0
    property int closes: 0
    function submitKey(intent,key,frame,automatic,explicitChoice) { commands++; return false }
    function closeKey(key,explicitChoice) { closes++; return false }
}
)qml",QUrl{QStringLiteral("qrc:/rgsml/tests/main-private-review-fixture.qml")});
            std::unique_ptr<QObject> privateFixture{privateFixtureComponent.create()};
            const auto injectPrivate=[&](QObject* model){
                QVariant result;
                return QMetaObject::invokeMethod(win,"setPrivateAutoHealReview",Q_RETURN_ARG(QVariant,result),
                    Q_ARG(QVariant,QVariant::fromValue(model)))&&result.toBool();
            };
            const auto requestWorkspace=[&](const QString& mode){
                QVariant result;
                return QMetaObject::invokeMethod(win,"requestWorkspaceMode",Q_RETURN_ARG(QVariant,result),
                    Q_ARG(QVariant,QVariant{mode}))&&result.toBool();
            };
            const auto logPrivate=[&](const char* key,bool pass){
                const auto row=QStringLiteral("%1=%2\n").arg(QString::fromLatin1(key),
                    pass?QStringLiteral("PASS"):QStringLiteral("FAIL")).toUtf8();
                ok=(manifest.write(row)==row.size())&&pass&&ok;
            };
            QPointer<QQuickItem> privatePanel=unified?
                unified->findChild<QQuickItem*>(QStringLiteral("autoHealPrivateReview")):nullptr;
            const bool dormantPort=win->property("privateAutoHealReviewBlocked").isValid()&&
                !win->property("privateAutoHealReviewBlocked").toBool();
            logPrivate("autoheal-private-main-port-dormant",dormantPort);
            const bool privateDefault=dormantPort&&privateFixture&&privatePanel&&!privatePanel->isVisible()&&
                !win->property("privateAutoHealReviewAttached").toBool();
            // The typed Product handoff is deliberately non-issuing: a
            // real but unadmitted C++ binding must not populate Main.
            rgsml::app::internal::RpPrivateReviewGuiBinding unadmittedReview;
            using PrivateMainHost=rgsml::app::internal::RpPrivateReviewMainHost;
            const bool nativeDenied=privateDefault&&
                !PrivateMainHost::present(*win,unadmittedReview,false)&&
                !PrivateMainHost::present(*win,unadmittedReview,true)&&
                !PrivateMainHost::release(*win,unadmittedReview,true)&&
                PrivateMainHost::current(*win)==nullptr&&
                !win->property("privateAutoHealReviewAttached").toBool();
            logPrivate("autoheal-private-main-native-denied",nativeDenied);
            const bool privateOpen=privateDefault&&nativeDenied&&injectPrivate(privateFixture.get());
            settleWorkspace();
            logPrivate("autoheal-private-main-attach",privateOpen&&privatePanel&&privatePanel->isVisible()&&
                privatePanel->property("available").toBool()&&
                win->property("privateAutoHealReviewAttached").toBool()&&
                unified->property("privateReviewModel").value<QObject*>()==privateFixture.get());
            const auto privateBinding=privateFixture?privateFixture->property("bindingKey").toString():QString{};
            const bool privateDetached=privateOpen&&QMetaObject::invokeMethod(win,"detachAutoHealEditor");
            settleWorkspace();
            QPointer<QQuickWindow> privateWindow=unified?unified->window():nullptr;
            const bool privateFloating=privateDetached&&privateWindow&&privateWindow.data()!=win&&
                privateWindow->isVisible()&&privatePanel&&privatePanel->isVisible()&&
                privatePanel->window()==privateWindow.data();
            if(privateFloating)privateWindow->close();
            settleWorkspace();
            logPrivate("autoheal-private-main-dock",privateFloating&&privatePanel&&privatePanel->isVisible()&&
                unified&&unified->window()==win&&privatePanel->window()==win&&
                unified->property("privateReviewModel").value<QObject*>()==privateFixture.get()&&
                privateFixture->property("bindingKey").toString()==privateBinding&&
                privateFixture->property("commands").toInt()==0&&privateFixture->property("closes").toInt()==0);
            const auto privateTarget=[&]{
                QVariant result;
                return QMetaObject::invokeMethod(win,"requestAuditionTarget",Q_RETURN_ARG(QVariant,result),
                    Q_ARG(QVariant,QVariant{QStringLiteral("PREPARED")}))&&result.toBool();
            };
            const auto* privateMasterButton=win->findChild<QQuickItem*>(QStringLiteral("adaptiveModeToggle_Gold"));
            const auto* privateSourceButton=win->findChild<QQuickItem*>(QStringLiteral("sourceOpenButton"));
            const auto* privatePlayButton=win->findChild<QQuickItem*>(QStringLiteral("playPauseButton"));
            const auto* privateStopButton=win->findChild<QQuickItem*>(QStringLiteral("stopButton"));
            const bool privateRefused=privateOpen&&!requestWorkspace(QStringLiteral("GOLD_AUTOMATCH"))&&
                !privateTarget()&&!injectPrivate(nullptr)&&
                privateMasterButton&&!privateMasterButton->isEnabled()&&
                privateSourceButton&&!privateSourceButton->isEnabled()&&
                privatePlayButton&&!privatePlayButton->isEnabled()&&
                privateStopButton&&!privateStopButton->isEnabled();
            panel->setProperty("activeContextMode",QStringLiteral("GOLD_AUTOMATCH"));
            settleWorkspace();
            logPrivate("autoheal-private-main-exclusion",privateRefused&&privatePanel&&privatePanel->isVisible()&&
                !win->property("masteringWorkspace").toBool()&&
                panel->property("activeContextMode").toString()==QStringLiteral("PREPARE_RESTORATION"));
            bool privateRetained=false;
            if(privateOpen){
                privateFixture->setProperty("available",false);
                settleWorkspace();
                privateRetained=privatePanel&&privatePanel->isVisible()&&
                    !privatePanel->property("available").toBool()&&
                    !requestWorkspace(QStringLiteral("GOLD_AUTOMATCH"))&&!injectPrivate(nullptr)&&
                    !win->close()&&win->isVisible()&&
                    privateFixture->property("commands").toInt()==0&&privateFixture->property("closes").toInt()==0;
            }
            logPrivate("autoheal-private-main-retained",privateRetained);
            if(privateFixture)privateFixture->setProperty("attached",false);
            settleWorkspace();
            const bool privateReleased=injectPrivate(nullptr)&&privatePanel&&!privatePanel->isVisible()&&
                !win->property("privateAutoHealReviewAttached").toBool()&&
                !win->property("privateAutoHealReviewBlocked").toBool()&&
                requestWorkspace(QStringLiteral("GOLD_AUTOMATCH"));
            settleWorkspace();
            if(privateFixture){
                privateFixture->setProperty("attached",true);
                privateFixture->setProperty("available",true);
            }
            logPrivate("autoheal-private-main-release",privateReleased&&win->property("masteringWorkspace").toBool()&&
                privateFixture&&!injectPrivate(privateFixture.get())&&
                !win->property("privateAutoHealReviewAttached").toBool());
            // Exercise the real Main presentation route with a metadata-only
            // fixture. Actual native decisions are witnessed separately.
            QQmlComponent offlineFixtureComponent{&engine};
            offlineFixtureComponent.setData(R"qml(
import QtQml
QtObject {
    property bool available: true
    property string revisionKey: "9007199254740997"
    property var rows: []
    property var families: []
    property bool canUndo: false
    property bool canRedo: false
    property int commands: 0
    function submitKey(intent,revision,target,explicitChoice) { commands++; return false }
}
)qml",QUrl{QStringLiteral("qrc:/rgsml/tests/main-offline-roster-fixture.qml")});
            std::unique_ptr<QObject> offlineFixture{offlineFixtureComponent.create()};
            const auto injectOffline=[&](QObject* model){
                QVariant result;
                return QMetaObject::invokeMethod(win,"setPrivateAutoHealOfflineRoster",Q_RETURN_ARG(QVariant,result),
                    Q_ARG(QVariant,QVariant::fromValue(model)))&&result.toBool();
            };
            using OfflineMainHost=rgsml::app::internal::RpPrivateOfflineMainHost;
            QPointer<QQuickItem> offlinePanel=unified?
                unified->findChild<QQuickItem*>(QStringLiteral("autoHealPrivateOfflineRoster")):nullptr;
            const bool offlineDormant=offlineFixture&&offlinePanel&&!offlinePanel->isVisible()&&
                OfflineMainHost::current(*win)==nullptr&&!injectOffline(offlineFixture.get())&&
                requestWorkspace(QStringLiteral("PREPARE_RESTORATION"));
            settleWorkspace();
            const bool offlineOpen=offlineDormant&&injectOffline(offlineFixture.get());
            settleWorkspace();
            logPrivate("autoheal-offline-main-attach",offlineOpen&&offlinePanel&&offlinePanel->isVisible()&&
                OfflineMainHost::current(*win)==offlineFixture.get()&&
                unified->property("privateOfflineRosterModel").value<QObject*>()==offlineFixture.get()&&
                !win->property("privateAutoHealReviewBlocked").toBool());
            const bool offlineDetached=offlineOpen&&QMetaObject::invokeMethod(win,"detachAutoHealEditor");
            settleWorkspace();
            QPointer<QQuickWindow> offlineWindow=unified?unified->window():nullptr;
            const bool offlineFloating=offlineDetached&&offlineWindow&&offlineWindow.data()!=win&&
                offlineWindow->isVisible()&&offlinePanel&&offlinePanel->isVisible()&&
                offlinePanel->window()==offlineWindow.data();
            if(offlineFloating)offlineWindow->close();
            settleWorkspace();
            logPrivate("autoheal-offline-main-dock",offlineFloating&&offlinePanel&&offlinePanel->isVisible()&&
                unified&&unified->window()==win&&OfflineMainHost::current(*win)==offlineFixture.get());
            const bool offlineConflict=offlineOpen&&requestWorkspace(QStringLiteral("GOLD_AUTOMATCH"));
            settleWorkspace();
            const bool offlineRetired=offlineConflict&&OfflineMainHost::current(*win)==nullptr&&
                offlinePanel&&!offlinePanel->isVisible()&&!injectOffline(offlineFixture.get())&&
                requestWorkspace(QStringLiteral("PREPARE_RESTORATION"));
            settleWorkspace();
            const bool offlineNotRevived=offlineRetired&&OfflineMainHost::current(*win)==nullptr&&
                offlinePanel&&!offlinePanel->isVisible()&&injectOffline(offlineFixture.get());
            if(offlineNotRevived)offlineFixture->setProperty("available",false);
            settleWorkspace();
            logPrivate("autoheal-offline-main-retirement",offlineNotRevived&&
                OfflineMainHost::current(*win)==nullptr&&offlinePanel&&!offlinePanel->isVisible()&&
                offlineFixture->property("commands").toInt()==0&&injectOffline(nullptr));
            panel->setProperty("activeContextMode",QStringLiteral("GOLD_AUTOMATCH"));
            settleWorkspace();
            const auto findFloating=[&](const QString& id)->QQuickWindow*{
                for(auto* candidate:QGuiApplication::allWindows()){
                    auto* quick=qobject_cast<QQuickWindow*>(candidate);
                    if(quick && quick!=win && quick->property("moduleInstanceId").toString()==id
                        && quick->property("detached").toBool())return quick;
                }
                return nullptr;
            };
            dspChainAdapterModel.setSelectedIndex(0);
            const auto firstId=dspChainAdapterModel.selected_module()
                ?dspChainAdapterModel.selected_module()->instance_id():QString{};
            const bool firstRequested=QMetaObject::invokeMethod(win,"detachSelectedModule");
            settleWorkspace();
            QPointer<QQuickWindow> firstFloating=findFloating(firstId);
            dspChainAdapterModel.setSelectedIndex(1);
            const auto secondId=dspChainAdapterModel.selected_module()
                ?dspChainAdapterModel.selected_module()->instance_id():QString{};
            const bool secondRequested=QMetaObject::invokeMethod(win,"detachSelectedModule");
            settleWorkspace();
            QPointer<QQuickWindow> secondFloating=findFloating(secondId);
            const auto floatingBefore=readWorkspace();
            const bool bothVisible=firstRequested && secondRequested && !firstId.isEmpty()
                && firstId!=secondId && firstFloating && secondFloating
                && firstFloating.data()!=secondFloating.data() && firstFloating->isVisible() && secondFloating->isVisible();
            panel->setProperty("activeContextMode",QStringLiteral("PREPARE_RESTORATION"));
            settleWorkspace();
            const bool suspended=firstFloating && secondFloating
                && !firstFloating->isVisible() && !secondFloating->isVisible()
                && firstFloating->property("detached").toBool() && secondFloating->property("detached").toBool()
                && readWorkspace()==floatingBefore;
            panel->setProperty("activeContextMode",QStringLiteral("GOLD_AUTOMATCH"));
            settleWorkspace();
            const bool resumed=firstFloating && secondFloating
                && firstFloating.data()==findFloating(firstId) && secondFloating.data()==findFloating(secondId)
                && firstFloating->isVisible() && secondFloating->isVisible()
                && !floatingBefore.isEmpty() && readWorkspace()==floatingBefore;
            // Close through real native onClosing/redock, then verify the
            // selected ordinary editor returns to the existing main slot.
            if(secondFloating)secondFloating->close();
            settleWorkspace();
            if(firstFloating)firstFloating->close();
            settleWorkspace();
            dspChainAdapterModel.setSelectedIndex(0);
            settleWorkspace();
            const bool redocked=!findFloating(firstId) && !findFloating(secondId)
                && invokeCheck("verifyWorkspaceShellGeometry");
            const bool floatingOk=bothVisible&&suspended&&resumed&&redocked;
            const auto floatingRecord=QStringLiteral("workspace-floating-roundtrip=%1\nworkspace-floating-detail visible=%2 suspended=%3 resumed=%4 redocked=%5\n")
                .arg(floatingOk?QStringLiteral("PASS"):QStringLiteral("FAIL"))
                .arg(bothVisible).arg(suspended).arg(resumed).arg(redocked).toUtf8();
            ok=(manifest.write(floatingRecord)==floatingRecord.size())&&floatingOk&&ok;
            const auto available=win->screen()?win->screen()->availableGeometry():QRect{};
            const auto screenRecord=QStringLiteral("screen-available=%1x%2 dpr=%3\n")
                .arg(available.width()).arg(available.height()).arg(win->devicePixelRatio()).toUtf8();
            ok=(manifest.write(screenRecord)==screenRecord.size())&&ok;
            if(available.width()>=1440 && available.height()>=900) {
                win->resize(1440,900);
                ok=capture(QStringLiteral("enlarged-mastering"))&&ok;
                panel->setProperty("activeContextMode",QStringLiteral("PREPARE_RESTORATION"));
                ok=capture(QStringLiteral("enlarged-prepare"))&&ok;
                panel->setProperty("activeContextMode",QStringLiteral("GOLD_AUTOMATCH"));
            } else {
                const auto skipped=QByteArrayLiteral("enlarged=SKIPPED_INSUFFICIENT_SCREEN_GEOMETRY\n");
                ok=(manifest.write(skipped)==skipped.size())&&ok;
            }
            if(available.width()>=1440 && available.height()>=900) {
                win->showMaximized();
                ok=capture(autoMatchViewModel.endpoint_direct_mode()
                    ?QStringLiteral("maximized-automatch-direct")
                    :QStringLiteral("maximized-automatch"))&&ok;
                panel->setProperty("activeContextMode",QStringLiteral("PREPARE_RESTORATION"));
                ok=capture(QStringLiteral("maximized-prepare"))&&ok;
            } else {
                const auto skipped=QByteArrayLiteral("maximized=SKIPPED_INSUFFICIENT_SCREEN_GEOMETRY\n");
                ok=(manifest.write(skipped)==skipped.size())&&ok;
            }
            // The profile proof uses the actual StudioIcon Canvas painter.
            // It is instantiated only in this explicit capture harness.
            QVariant iconProofCreated;
            const bool iconProofRequested=QMetaObject::invokeMethod(
                win,"createProcessingProfileIconProof",Q_RETURN_ARG(QVariant,iconProofCreated))
                && iconProofCreated.toBool();
            {
                QEventLoop settle;
                QTimer::singleShot(500,&settle,&QEventLoop::quit);
                settle.exec();
            }
            auto* iconProof=win->findChild<QQuickItem*>(QStringLiteral("processingProfileIconProof"));
            // Dynamic QML visual parenting may not set QObject ancestry.
            if(!iconProof && win->contentItem())
                iconProof=win->contentItem()->findChild<QQuickItem*>(QStringLiteral("processingProfileIconProof"));
            const auto proofImage=win->grabWindow();
            const bool iconProofOk=iconProofRequested && iconProof && iconProof->isVisible()
                && !proofImage.isNull()
                && proofImage.save(contextShotDir+"/processing-profile-icons-native.png","PNG");
            const QByteArray proofRecord=iconProofOk
                ? QByteArrayLiteral("processing-profile-icon-proof=PASS\n")
                : QByteArrayLiteral("processing-profile-icon-proof=FAIL\n");
            ok=(manifest.write(proofRecord)==proofRecord.size())&&iconProofOk&&ok;
            ok=manifest.flush()&&ok;
            application.exit(ok?EXIT_SUCCESS:EXIT_FAILURE);
        });
    }

    const int result = application.exec();
    return smokeWarningObserved ? EXIT_FAILURE : result;
}
