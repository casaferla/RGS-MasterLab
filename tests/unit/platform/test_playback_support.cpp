#include "playback_support.hpp"
#include "c2_consumed_prefix_projection.hpp"
#include "internal/true_peak_chronological_buckets.hpp"

#include "../../audio_golden/wav/golden_vectors.hpp"
#include "../audio/wav_test_support.hpp"

#include <rgsml/audio/audio_buffer.hpp>
#include <rgsml/audio/monitoring_pcm_candidate.hpp>
#include <rgsml/audio/monitoring_frame_map.hpp>

#include <QTest>

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace rgsml::tests {
namespace {

using namespace wav_support;
using platform::windows::internal::DeviceSampleFormat;
using platform::windows::internal::IPlaybackOutput;
using platform::windows::internal::OutputState;
using platform::windows::internal::PlaybackEngine;

[[nodiscard]] audio::AudioBuffer make_buffer(
    std::int64_t rateValue,
    audio::ChannelLayout layout,
    std::int64_t frames)
{
    auto rate = core::SampleRate::create(rateValue);
    Q_ASSERT(rate);
    auto format = audio::AudioFormat::create(*rate.value(), layout);
    Q_ASSERT(format);
    auto count = core::FrameCount::create(frames);
    Q_ASSERT(count);
    auto buffer = audio::AudioBuffer::create(
        *format.value(),
        audio::FrameDomainId::SOURCE_PROCESSING_RATE,
        core::FrameIndex{0},
        *count.value());
    Q_ASSERT(buffer);
    return std::move(*buffer.value());
}

[[nodiscard]] std::uint16_t read_u16(
    const std::vector<std::byte>& bytes,
    std::size_t offset)
{
    return static_cast<std::uint16_t>(std::to_integer<std::uint8_t>(bytes[offset]))
        | static_cast<std::uint16_t>(
            static_cast<std::uint16_t>(
                std::to_integer<std::uint8_t>(bytes[offset + 1U]))
            << 8U);
}

[[nodiscard]] std::int16_t read_i16(
    const std::vector<std::byte>& bytes,
    std::size_t offset)
{
    return std::bit_cast<std::int16_t>(read_u16(bytes, offset));
}

[[nodiscard]] std::vector<std::int64_t> indexed_stereo_codes(
    std::int64_t frames)
{
    std::vector<std::int64_t> codes;
    codes.reserve(static_cast<std::size_t>(frames) * 2U);
    for (std::int64_t frame = 0; frame < frames; ++frame) {
        codes.push_back(frame);
        codes.push_back(-frame);
    }
    return codes;
}

class FakeOutput final : public IPlaybackOutput {
public:
    explicit FakeOutput(
        std::size_t capacity,
        std::size_t bytesPerFrame,
        std::size_t maximumWrite = std::numeric_limits<std::size_t>::max())
        : capacity_(capacity)
        , bytesPerFrame_(bytesPerFrame)
        , maximumWrite_(maximumWrite)
    {
    }

    [[nodiscard]] std::size_t writable_bytes() const noexcept override
    {
        return capacity_ - queue_.size();
    }

    [[nodiscard]] std::size_t queued_bytes() const noexcept override
    {
        return queue_.size();
    }

    [[nodiscard]] core::Result<std::size_t> enqueue(
        std::span<const std::byte> bytes) override
    {
        if (failNextEnqueue) {
            failNextEnqueue = false;
            return core::Result<std::size_t>::failure(core::Error{
                core::ErrorCode::IoFailure,
                "TEST_WINDOWS_PREFILL_QUEUE_REFUSED_AFTER_STOP"});
        }
        if (injectedError_) {
            return core::Result<std::size_t>::failure(*injectedError_);
        }
        const auto accepted = std::min(
            {bytes.size(), writable_bytes(), maximumWrite_});
        queue_.insert(queue_.end(), bytes.begin(), bytes.begin() + accepted);
        history_.insert(history_.end(), bytes.begin(), bytes.begin() + accepted);
        maximumObserved_ = std::max(maximumObserved_, queue_.size());
        return core::Result<std::size_t>::success(accepted);
    }

    void clear_queue() noexcept override
    {
        queue_.clear();
    }

    [[nodiscard]] core::Status start() override
    {
        ++startCalls;
        if (failNextStart) {
            failNextStart = false;
            // Exactly models a Windows sink that refuses to START after
            // the old output has been positively stopped and its queue
            // discarded. There is no running backend or active clock.
            return core::Status::failure(core::Error{
                core::ErrorCode::IoFailure,
                "TEST_WINDOWS_START_REFUSED_AFTER_SUCCESSFUL_STOP"});
        }
        state_ = OutputState::ACTIVE;
        processedFrames_ = 0;
        if (failNextStartAfterActivation) {
            failNextStartAfterActivation=false;
            return core::Status::failure(core::Error{
                core::ErrorCode::IoFailure,
                "TEST_QT_START_FAILED_AFTER_BACKEND_ACTIVE"});
        }
        return core::Status::success();
    }

    [[nodiscard]] core::Status suspend() override
    {
        ++suspendCalls;
        if(failNextSuspend) {
            failNextSuspend=false;
            state_=OutputState::ERROR;
            return core::Status::failure(core::Error{
                core::ErrorCode::IoFailure,
                "TEST_DEVICE_SUSPEND_BACKEND_REFUSED"});
        }
        state_ = OutputState::SUSPENDED;
        return core::Status::success();
    }

    [[nodiscard]] core::Status resume() override
    {
        ++resumeCalls;
        if(failNextResume) {
            failNextResume=false;
            state_=OutputState::ERROR;
            return core::Status::failure(core::Error{
                core::ErrorCode::IoFailure,
                "TEST_DEVICE_RESUME_BACKEND_REFUSED"});
        }
        state_ = OutputState::ACTIVE;
        return core::Status::success();
    }

    [[nodiscard]] core::Status stop() override
    {
        ++stopCalls;
        if(refusedStopCalls>0) {
            --refusedStopCalls;
            // Simulate a Windows backend that refuses STOP while still
            // ACTIVE: no controller may claim the device was retired.
            return core::Status::failure(core::Error{
                core::ErrorCode::IoFailure,
                "TEST_WINDOWS_STOP_REFUSED_DEVICE_STILL_ACTIVE"});
        }
        state_ = OutputState::STOPPED;
        queue_.clear();
        processedFrames_ = 0;
        return core::Status::success();
    }

    [[nodiscard]] std::int64_t processed_frames() const noexcept override
    {
        return processedFrames_;
    }

    [[nodiscard]] OutputState state() const noexcept override
    {
        return state_;
    }

    [[nodiscard]] std::optional<core::Error> error() const override
    {
        return injectedError_;
    }

    void consume_all()
    {
        processedFrames_ += static_cast<std::int64_t>(
            queue_.size() / bytesPerFrame_);
        queue_.clear();
        state_ = OutputState::IDLE;
    }

    void set_processed_frames(std::int64_t frames)
    {
        processedFrames_ = frames;
    }

    void inject_error(core::Error error)
    {
        injectedError_ = std::move(error);
        state_ = OutputState::ERROR;
    }

    void clear_injected_error() noexcept
    {
        injectedError_.reset();
        state_ = OutputState::STOPPED;
    }

    const std::vector<std::byte>& history() const noexcept
    {
        return history_;
    }

    const std::vector<std::byte>& queue() const noexcept
    {
        return queue_;
    }

    std::size_t maximum_observed() const noexcept
    {
        return maximumObserved_;
    }

    bool failNextStart{false};
    bool failNextStartAfterActivation{false};
    bool failNextEnqueue{false};
    bool failNextSuspend{false};
    bool failNextResume{false};
    int refusedStopCalls{0};
    int startCalls{0};
    int suspendCalls{0};
    int resumeCalls{0};
    int stopCalls{0};

private:
    std::size_t capacity_;
    std::size_t bytesPerFrame_;
    std::size_t maximumWrite_;
    std::vector<std::byte> queue_;
    std::vector<std::byte> history_;
    std::size_t maximumObserved_{0U};
    std::int64_t processedFrames_{0};
    OutputState state_{OutputState::STOPPED};
    std::optional<core::Error> injectedError_;
};

[[nodiscard]] std::unique_ptr<audio::WavReader> open_pcm16_stereo(
    const std::vector<std::int64_t>& codes,
    std::shared_ptr<ReaderControl> control = std::make_shared<ReaderControl>(),
    std::uint32_t sampleRate = 48'000U)
{
    auto bytes = make_wav(
        1U, 16U, 2U, sampleRate, pcm_payload(codes, 16U));
    auto reader = audio::WavReader::open(memory_reader(std::move(bytes), control));
    Q_ASSERT(reader);
    return std::move(*reader.value());
}

}  // namespace

class PlaybackSupportTest final : public QObject {
    Q_OBJECT

private slots:
    void formatSelectionIsDeterministic();
    void sourceSixRateDeviceMatrixRequiresProbedFormats();
    void terminalFormatRejectsDeviceRateFallback();
    void monitoringFormatDoesNotRetargetMaster();
    void monitoringEndpointStartResumeRequiresSameDeviceAndRate();
    void monitoringExactOwnerRetirementNeverClearsAlienSink();
    void monitoringCommandAuthorizesOnlyExactOwnerAndState();
    void isolatedMonitoringPcmPumpNeverClaimsM17OrLive();
    void monitoringTransportPauseSeekLoopStopKeepsDeviceClockIsolated();
    void monitoringDeviceRateSwitchIsIsolatedAndFailsClosed();
    void preferredTerminalRateIsExplicitAndFailClosed();
    void floatAndPcm16GoldenConversion();
    void deviceEncodingAllSixRatesMonoStereoAndFormats();
    void conversionFailuresAndChunkInvariance();
    void stateMachineAndBoundedPump();
    void interventionPairAlternatesActualQueuedBytes();
    void interventionPolicyPreservesQueuedBytesAndAudibleArm();
    void interventionSemanticPolicyWaitsForConsumedBoundary();
    void interventionRetirementFailureKeepsBothOwnersAndExclusion();
    void interventionPairSrcMatchesIndependentArmPlayback();
    void interventionLoopEditPreservesQueuedAudio();
    void interventionProtectedLoopProjection();
    void interventionProtectedLoopGainRefusal();
    void interventionProtectedLoopSrcMatchesScaledOracle();
    void interventionFiniteFullTapCommonGainAndEof();
    void interventionFiniteSwitchAndMonitorRefusal();
    void playbackRestartFailureNeverReportsPhantomPlaying();
    void partialDeviceStartFailureNeverLeavesAudioActive();
    void stopRefusalNeverPublishesAudiblePlaybackState();
    void pauseResumeBackendErrorsInvalidateAudibleClock();
    void adaptedTimelineUsesAbsoluteRateMapping();
    void terminalOutputCandidateNoSecondSrcAndLiveWitnessFailClosed();
    void c2D20TerminalSinkConsumedExactOwnerAndNegativeEpochs();
    void explicitSeekLoopStateMatrix();
    void explicitSeekLoopTraversalEofAndSrcIdentity();
    void loopCommandIsPositionNeutralAcrossStates();
    void hotTogglePreservesQueuedPcmAndSink();
    void hotTogglePreservesPendingHandoffProvenance();
    void partialWritesNaturalEofAndRuntimeError();
    void seamlessPcmHandoffCrossfadeAndStateMatrix();
    void controlPlaneTraversalSeekAndLoopSerials();
    void c2D1ProcessedWatermarkFailClosedAndGeneration();
    void c2D1UnknownTargetHandoffAndLoopAreNotCoverage();
    void c2D2AcceptedRunLedgerPartialWriteAndClock();
    void c2D2AcceptedRunLedgerOldOwnerResetAndFailClosed();
    void c2D2AcceptedRunLedgerOverflowIsSticky();
    void c2D2SrcAcceptedRunsAreNotExactSourceCoverage();
    void c2D3CrossfadeAppendedToOldPendingCannotInheritSource();
    void c2D3FreshCrossfadePendingCannotInheritStaleSource();
    void c2D4ConsumedPrefixNoFuturePartialWritesAndSeek();
    void c2D4ConsumedPrefixSrcAndHandoffExposeGaps();
    void c2D4ConsumedPrefixLongLoopGapIsConserved();
    void c2D4QueryIsObservationalAcrossLoopAndSeek();
    void c2D4PauseDoesNotAdvanceConsumedPrefix();
    void c2D5SinkWatermarkFeedsRealNumericalRecentOnlyAfterFullBucket();
    void c2D6WorkerProjectionPreservesConsumedWatermarkAndGap();
    void c2D6WorkerProjectionNeverCertifiesProcessedTarget();
    void c2D9RealSinkSeekMaintainsRelativeOutputAndAbsoluteSource();
    void c2D10LoopOffRecoversFreshSourceWithoutRestart();
    void c2D10Native44100IsNotInherentlyUnavailable();
    void c2D12HandoffRecoversConsumedPureNewSuffixWithoutRestart();
    void c2D21SrcHandoffReproducesPersistentUnprovenObservation();
    void c2D22Native44100ProcessedPreparedProcessedRoundTripProven();
    void c2D23ResearchOnlySrcRoundTripRecoversConsumedNewOwner();
    void c2D14LoopInternalConsumedSourceMappingAndWrapBoundary();
    void c2D14ShortLoopRemainsUnproven();
    void c2D14LongLoopPrunesOnlyConsumedHistory();
    void c2D14HandoffDuringLoopRecoversPureNewPostWrap();
    void c2D15SrcRetirementObserverIsNegativeOnlyAndFailsClosed();
    void c2D15SrcPartialAcceptedWritesRetainOnlyDiagnosticOwner();
    void c2D16SrcRetirementTracksRealConsumedSinkClock();
    void c2D17SrcSeekRebasesOnlyActuallyConsumedOutput();
    void c2D18SrcLoopRecoversAtEachActuallyConsumedWrap();
    void c2D19ArmedLoopSeekBeforeInsideAfterRetainsConsumedProof();
};


void PlaybackSupportTest::interventionProtectedLoopProjection()
{
    using Arm=core::AlternatingLoopClock::Arm;
    const auto crop=*core::FrameRange::create(core::FrameIndex{2},core::FrameIndex{6}).value();
    for(const int rate:{44100,48000,88200,96000,176400,192000}){
        for(const auto layout:{audio::ChannelLayout::MONO_C,audio::ChannelLayout::STEREO_LR}){
            const auto channels=layout==audio::ChannelLayout::MONO_C?1U:2U;
            auto with=std::make_shared<audio::AudioBuffer>(make_buffer(rate,layout,12));
            auto without=std::make_shared<audio::AudioBuffer>(make_buffer(rate,layout,12));
            for(std::size_t channel=0;channel<channels;++channel){
                for(std::size_t i=0;i<12;++i){
                    const double value=4.0*static_cast<double>(100+40*channel+i)/32768.0;
                    (*with->mutable_view().channel(channel).value())[i]=value;
                    (*without->mutable_view().channel(channel).value())[i]=-value;
                }
            }
            for(const auto encoding:{DeviceSampleFormat::PCM_S16,DeviceSampleFormat::IEEE_F32}){
                const auto sampleBytes=encoding==DeviceSampleFormat::PCM_S16?2U:4U;
                const auto frameBytes=sampleBytes*channels;
                for(const double gain:{0.5,0.25}){
                    for(const std::size_t fragment:{1U,3U,64U}){
                        PlaybackEngine engine;
                        auto output=std::make_unique<FakeOutput>(24U*frameBytes,frameBytes,fragment);
                        auto* sink=output.get();
                        QVERIFY(engine.install_intervention_pair(with->view(),without->view(),with,without,
                            std::move(output),encoding,with->view().format().sample_rate(),crop,
                            Arm::with_intervention,true,gain,true));
                        QCOMPARE(sink->startCalls,0U);
                        QVERIFY(!engine.intervention_consumed_arm());
                        QVERIFY(engine.play());
                        const auto starts=sink->startCalls,stops=sink->stopCalls;
                        for(int i=0;i<500&&sink->history().size()<24U*frameBytes;++i)engine.tick();
                        QCOMPARE(sink->history().size(),std::size_t{24}*frameBytes);
                        for(std::size_t frame=0;frame<24;++frame){
                            for(std::size_t channel=0;channel<channels;++channel){
                                const int sign=(frame/4)%2==0?1:-1;
                                const int code=sign*static_cast<int>(4*gain*static_cast<double>(102+40*channel+frame%4));
                                const auto offset=frame*frameBytes+channel*sampleBytes;
                                if(encoding==DeviceSampleFormat::PCM_S16){
                                    QCOMPARE(static_cast<int>(read_i16(sink->history(),offset)),code);
                                }else{
                                    const auto bits=static_cast<std::uint32_t>(read_u16(sink->history(),offset))|
                                        (static_cast<std::uint32_t>(read_u16(sink->history(),offset+2U))<<16U);
                                    QCOMPARE(std::bit_cast<float>(bits),static_cast<float>(code)/32768.0F);
                                }
                            }
                        }
                        QCOMPARE(sink->startCalls,starts);
                        QCOMPARE(sink->stopCalls,stops);
                        sink->set_processed_frames(4);
                        QVERIFY(engine.intervention_consumed_arm()==Arm::with_intervention);
                        sink->set_processed_frames(5);
                        QVERIFY(engine.intervention_consumed_arm()==Arm::without_intervention);
                        const auto queued=sink->queue(),accepted=sink->history();
                        QVERIFY(engine.set_intervention_automatic(false));
                        QVERIFY(sink->queue()==queued&&sink->history()==accepted);
                        QVERIFY(engine.snapshot());
                        QVERIFY(!engine.snapshot().value()->audibleRealization.realizationId);
                        QVERIFY(!engine.c2_consumed_prefix().certifiedForLiveTruePeak);
                        QVERIFY(engine.stop());
                        QVERIFY(engine.clear());
                        for(std::size_t channel=0;channel<channels;++channel){
                            for(std::size_t i=0;i<12;++i){
                                const double value=4.0*static_cast<double>(100+40*channel+i)/32768.0;
                                QCOMPARE((*with->view().channel(channel).value())[i],value);
                                QCOMPARE((*without->view().channel(channel).value())[i],-value);
                            }
                        }
                    }
                }
            }
        }
    }
}

void PlaybackSupportTest::interventionProtectedLoopGainRefusal()
{
    using Arm=core::AlternatingLoopClock::Arm;
    using platform::windows::internal::intervention_common_gain_admitted;
    auto with=std::make_shared<audio::AudioBuffer>(make_buffer(48000,audio::ChannelLayout::MONO_C,2048));
    auto without=std::make_shared<audio::AudioBuffer>(make_buffer(48000,audio::ChannelLayout::MONO_C,2048));
    const auto crop=*core::FrameRange::create(core::FrameIndex{0},core::FrameIndex{1024}).value();
    const auto other=*core::FrameRange::create(core::FrameIndex{1},core::FrameIndex{1024}).value();
    for(const double invalid:{0.0,-0.5,1.01,std::numeric_limits<double>::infinity(),
            std::numeric_limits<double>::quiet_NaN()}){
        QVERIFY(!intervention_common_gain_admitted(invalid,false,false));
        QVERIFY(!intervention_common_gain_admitted(invalid,true,true));
    }
    QVERIFY(!intervention_common_gain_admitted(0.5,true,false));
    QVERIFY(!intervention_common_gain_admitted(0.5,false,true));
    QVERIFY(intervention_common_gain_admitted(1.0,true,false));
    QVERIFY(intervention_common_gain_admitted(0.5,true,true));
    PlaybackEngine engine;
    auto install=[&](std::unique_ptr<FakeOutput> sink,Arm arm,bool protectedLoop){
        return engine.install_intervention_pair(with->view(),without->view(),with,without,
            std::move(sink),DeviceSampleFormat::PCM_S16,with->view().format().sample_rate(),
            crop,arm,true,0.5,protectedLoop);
    };
    QVERIFY(!install(std::make_unique<FakeOutput>(512,2),Arm::with_intervention,false));
    QVERIFY(engine.snapshot().value()->state==core::PlaybackState::NO_SOURCE);
    for(std::size_t i=0;i<2048;++i){
        (*with->mutable_view().channel(0).value())[i]=0.25;
        (*without->mutable_view().channel(0).value())[i]=-0.25;
    }
    (*with->mutable_view().channel(0).value())[0]=1.25;
    auto early=std::make_unique<FakeOutput>(512,2);
    auto* earlySink=early.get();
    QVERIFY(install(std::move(early),Arm::with_intervention,true));
    QVERIFY(!engine.set_loop(other));
    QVERIFY(!engine.set_loop(std::nullopt));
    QVERIFY(!engine.play());
    QCOMPARE(earlySink->startCalls,0U);
    QVERIFY(earlySink->history().empty());
    QVERIFY(!engine.snapshot());
    QVERIFY(engine.stop());
    QVERIFY(!engine.snapshot());
    QVERIFY(!engine.seek(core::FrameIndex{1}));
    QVERIFY(!engine.play());
    QVERIFY(engine.clear());
    // Later arm fails after one valid traversal; no offending block may
    // enter the queue, and the same installation cannot recover by seek.
    (*with->mutable_view().channel(0).value())[0]=0.25;
    (*without->mutable_view().channel(0).value())[0]=1.25;
    auto late=std::make_unique<FakeOutput>(512,2);
    auto* lateSink=late.get();
    QVERIFY(install(std::move(late),Arm::with_intervention,true));
    QVERIFY(engine.play());
    for(int i=0;i<30&&engine.snapshot();++i){lateSink->consume_all();engine.tick();}
    QVERIFY(!engine.snapshot());
    QCOMPARE(lateSink->history().size(),std::size_t{2048});
    QVERIFY(lateSink->queue().empty());
    for(std::size_t i=0;i<1024;++i)
        QCOMPARE(static_cast<int>(read_i16(lateSink->history(),2U*i)),4096);
    QVERIFY(!engine.intervention_consumed_arm());
    QVERIFY(!engine.toggle_intervention_arm(Arm::without_intervention));
    QVERIFY(engine.stop());
    QVERIFY(!engine.snapshot());
    QVERIFY(!engine.seek(core::FrameIndex{1}));
    QVERIFY(!engine.play());
    QCOMPARE(lateSink->startCalls,1U);
    QVERIFY(engine.clear());
    // New exact pair, and only that pair, recovers.
    (*without->mutable_view().channel(0).value())[0]=-0.25;
    auto recovered=std::make_unique<FakeOutput>(512,2);
    auto* recoveredSink=recovered.get();
    QVERIFY(install(std::move(recovered),Arm::with_intervention,true));
    QVERIFY(engine.play());
    QCOMPARE(recoveredSink->startCalls,1U);
    QVERIFY(engine.clear());
}

void PlaybackSupportTest::interventionProtectedLoopSrcMatchesScaledOracle()
{
    using Arm=core::AlternatingLoopClock::Arm;
    // Every native source rate, plus reverse historic direction. The
    // oracle uses ordinary independent playback of each entire arm.
    const std::array<std::pair<int,int>,7> rates{{
        {44100,48000},{48000,44100},{88200,48000},{96000,48000},
        {176400,48000},{192000,48000},{48000,48000}}};
    for(const auto& [inputHz,outputHz]:rates){
        auto with=std::make_shared<audio::AudioBuffer>(make_buffer(inputHz,audio::ChannelLayout::STEREO_LR,512));
        auto without=std::make_shared<audio::AudioBuffer>(make_buffer(inputHz,audio::ChannelLayout::STEREO_LR,512));
        for(std::size_t channel=0;channel<2;++channel){
            auto a=with->mutable_view().channel(channel);
            auto b=without->mutable_view().channel(channel);
            QVERIFY(a&&b);
            for(std::size_t i=0;i<512;++i){
                (*a.value())[i]=static_cast<double>(static_cast<int>((i*13+channel*31)%257)-128)/512.0;
                (*b.value())[i]=static_cast<double>(static_cast<int>((i*7+channel*17)%193)-96)/384.0;
            }
        }
        const auto outputRate=*core::SampleRate::create(outputHz).value();
        const auto loop=*core::FrameRange::create(core::FrameIndex{97},core::FrameIndex{173}).value();
        std::optional<audio::PlaybackSampleRateAdapter> adapter;
        auto length=loop.end().value()-loop.begin().value();
        if(inputHz!=outputHz){
            const auto created=audio::PlaybackSampleRateAdapter::create(audio::PlaybackRateSpec{
                with->view().format().sample_rate(),outputRate,audio::ChannelLayout::STEREO_LR,
                with->view().frame_count()});
            QVERIFY2(created,created ? "" : qPrintable(
                QStringLiteral("SRC %1 -> %2: %3").arg(inputHz).arg(outputHz)
                    .arg(QString::fromStdString(created.error()->message()))));
            adapter=*created.value();
            const auto mapped=adapter->map_input_range_to_output(loop);
            QVERIFY(mapped);
            length=mapped.value()->end().value()-mapped.value()->begin().value();
        }
        QVERIFY(length>1);
        std::array<std::vector<std::byte>,2> expected;
        for(std::size_t arm=0;arm<2;++arm){
            PlaybackEngine independent;
            const auto native=arm==0?with:without;
            // Independent, test-only oracle: scale the full native arm by
            // the binary-exact factor before its ordinary SRC playback.
            auto source=std::make_shared<audio::AudioBuffer>(make_buffer(inputHz,audio::ChannelLayout::STEREO_LR,512));
            for(std::size_t channel=0;channel<2;++channel){
                const auto src=native->view().channel(channel);
                auto dst=source->mutable_view().channel(channel);
                QVERIFY(src&&dst);
                for(std::size_t i=0;i<512;++i)(*dst.value())[i]=(*src.value())[i]*0.5;
            }
            auto output=std::make_unique<FakeOutput>(16384,4);
            auto* sink=output.get();
            QVERIFY(independent.install_pcm_candidate(source->view(),std::move(output),
                DeviceSampleFormat::PCM_S16,adapter,source));
            QVERIFY(independent.seek(loop.begin()));
            QVERIFY(independent.play());
            const auto bytes=static_cast<std::size_t>(length*4);
            QVERIFY(sink->history().size()>=bytes);
            expected[arm].assign(sink->history().begin(),sink->history().begin()+bytes);
            QVERIFY(independent.clear());
        }
        QVERIFY(expected[0]!=expected[1]);
        PlaybackEngine paired;
        auto output=std::make_unique<FakeOutput>(static_cast<std::size_t>(length*4*4),4,37);
        auto* sink=output.get();
        QVERIFY(paired.install_intervention_pair(with->view(),without->view(),with,without,
            std::move(output),DeviceSampleFormat::PCM_S16,outputRate,loop,Arm::with_intervention,true,0.5,true));
        QVERIFY(paired.play());
        const auto required=static_cast<std::size_t>(length*4*4);
        for(int i=0;i<500&&sink->history().size()<required;++i)paired.tick();
        QCOMPARE(sink->history().size(),required);
        for(std::size_t traversal=0;traversal<4;++traversal){
            const auto& arm=expected[traversal%2];
            QVERIFY(std::equal(arm.begin(),arm.end(),sink->history().begin()+traversal*arm.size()));
        }
        sink->set_processed_frames(length);
        QVERIFY(paired.intervention_consumed_arm()==Arm::with_intervention);
        sink->set_processed_frames(length+1);
        QVERIFY(paired.intervention_consumed_arm()==Arm::without_intervention);
        const auto snap=paired.snapshot();
        QVERIFY(snap);
        QVERIFY(!snap.value()->audibleRealization.realizationId);
        QVERIFY(!paired.c2_consumed_prefix().certifiedForLiveTruePeak);
        QVERIFY(paired.set_intervention_policy(false,Arm::without_intervention));
        QVERIFY(paired.stop());
        QVERIFY(!paired.intervention_consumed_arm());
        QVERIFY(paired.clear());
    }
    // Downsampling can collapse a legal SOURCE interval onto zero device
    // frames. Reject before installing any owner; no empty infinite loop.
    auto hi=std::make_shared<audio::AudioBuffer>(make_buffer(192000,audio::ChannelLayout::MONO_C,16));
    const auto collapsed=*core::FrameRange::create(core::FrameIndex{1},core::FrameIndex{2}).value();
    PlaybackEngine empty;
    QVERIFY(!empty.install_intervention_pair(hi->view(),hi->view(),hi,hi,
        std::make_unique<FakeOutput>(64,2),DeviceSampleFormat::PCM_S16,
        *core::SampleRate::create(48000).value(),collapsed,Arm::with_intervention,true,0.5,true));
    QVERIFY(empty.snapshot().value()->state==core::PlaybackState::NO_SOURCE);
}

void PlaybackSupportTest::interventionFiniteFullTapCommonGainAndEof()
{
    using Arm=core::AlternatingLoopClock::Arm;
    auto with=std::make_shared<audio::AudioBuffer>(make_buffer(48000,audio::ChannelLayout::MONO_C,12));
    auto without=std::make_shared<audio::AudioBuffer>(make_buffer(48000,audio::ChannelLayout::MONO_C,12));
    for(std::size_t i=0;i<12;++i){
        (*with->mutable_view().channel(0).value())[i]=double(200+2*i)/32768.0;
        (*without->mutable_view().channel(0).value())[i]=-double(200+2*i)/32768.0;
    }
    PlaybackEngine engine;
    auto output=std::make_unique<FakeOutput>(64,2);
    auto* sink=output.get();
    QVERIFY(engine.install_intervention_pair(with->view(),without->view(),with,without,
        std::move(output),DeviceSampleFormat::PCM_S16,with->view().format().sample_rate(),
        std::nullopt,Arm::without_intervention,false,0.5));
    const auto stopped=engine.snapshot();
    QVERIFY(stopped&&stopped.value()->state==core::PlaybackState::STOPPED&&!stopped.value()->loop);
    QCOMPARE(sink->startCalls,0U);
    QVERIFY(!engine.intervention_policy_readback().consumedArm);
    QVERIFY(engine.intervention_policy_readback().selectedFiniteArm==Arm::without_intervention);
    QVERIFY(!engine.set_intervention_automatic(true));
    QVERIFY(engine.play());
    QCOMPARE(sink->history().size(),std::size_t{24});
    for(std::size_t i=0;i<12;++i)
        QCOMPARE(static_cast<int>(read_i16(sink->history(),2*i)),-static_cast<int>(100+i));
    // There is no ungenerated suffix in this short finite tap. A click
    // while the first arm is audible must not rewrite its generated bytes.
    sink->set_processed_frames(1);
    const auto queued=sink->queue(),accepted=sink->history();
    QVERIFY(!engine.toggle_intervention_arm(Arm::with_intervention));
    QVERIFY(sink->queue()==queued&&sink->history()==accepted);
    QVERIFY(engine.intervention_policy_readback().consumedArm==Arm::without_intervention);
    sink->set_processed_frames(0);
    sink->consume_all();engine.tick();
    const auto eof=engine.snapshot();
    QVERIFY(eof&&eof.value()->state==core::PlaybackState::STOPPED&&!eof.value()->loop);
    QCOMPARE(eof.value()->position.value(),std::int64_t{12});
    auto evidence=engine.intervention_policy_readback();
    QVERIFY(evidence.withoutConsumed&&!evidence.withConsumed&&!evidence.consumedArm);
    const auto starts=sink->startCalls;
    QVERIFY(engine.toggle_intervention_arm(Arm::with_intervention));
    QCOMPARE(sink->startCalls,starts);
    QVERIFY(!engine.intervention_policy_readback().consumedArm);
    QVERIFY(engine.intervention_policy_readback().selectedFiniteArm==Arm::with_intervention);
    QVERIFY(engine.play());
    QCOMPARE(sink->history().size(),std::size_t{48});
    for(std::size_t i=0;i<12;++i)
        QCOMPARE(static_cast<int>(read_i16(sink->history(),24+2*i)),static_cast<int>(100+i));
    sink->consume_all();engine.tick();
    evidence=engine.intervention_policy_readback();
    QVERIFY(evidence.withoutConsumed&&evidence.withConsumed&&!evidence.consumedArm);
    // A real backend fault must invalidate even an already completed
    // comparison on this exact installation, not merely the current arm.
    QVERIFY(engine.play());
    sink->inject_error(core::Error{core::ErrorCode::IoFailure,"Qualification device lost"});
    engine.tick();
    QVERIFY(!engine.snapshot());
    evidence=engine.intervention_policy_readback();
    QVERIFY(!evidence.withoutConsumed&&!evidence.withConsumed&&!evidence.consumedArm);
    QVERIFY(engine.stop());
    QVERIFY(!engine.snapshot());
    QVERIFY(!engine.play());
    QCOMPARE((*with->view().channel(0).value())[0],200.0/32768.0);
    QCOMPARE((*without->view().channel(0).value())[0],-200.0/32768.0);
    QVERIFY(engine.clear());
    evidence=engine.intervention_policy_readback();
    QVERIFY(!evidence.withoutConsumed&&!evidence.withConsumed);
}

void PlaybackSupportTest::interventionFiniteSwitchAndMonitorRefusal()
{
    using Arm=core::AlternatingLoopClock::Arm;
    // Longer than one native decode block: keep a genuinely ungenerated suffix.
    constexpr std::int64_t frames=2048;
    constexpr std::size_t queueBytes=512;
    auto with=std::make_shared<audio::AudioBuffer>(make_buffer(48000,audio::ChannelLayout::MONO_C,frames));
    auto without=std::make_shared<audio::AudioBuffer>(make_buffer(48000,audio::ChannelLayout::MONO_C,frames));
    for(std::size_t i=0;i<static_cast<std::size_t>(frames);++i){
        (*with->mutable_view().channel(0).value())[i]=double(200+2*i)/32768.0;
        (*without->mutable_view().channel(0).value())[i]=-double(200+2*i)/32768.0;
    }
    PlaybackEngine engine;
    auto output=std::make_unique<FakeOutput>(queueBytes,2);
    auto* sink=output.get();
    QVERIFY(engine.install_intervention_pair(with->view(),without->view(),with,without,
        std::move(output),DeviceSampleFormat::PCM_S16,with->view().format().sample_rate(),
        std::nullopt,Arm::without_intervention,false,0.5));
    QVERIFY(engine.play());
    sink->set_processed_frames(1);
    const auto oldQueue=sink->queue(),oldHistory=sink->history();
    const auto boundary=engine.c2_processed_coverage_probe().generatedOutputFrames;
    QCOMPARE(oldQueue.size(),queueBytes);
    QCOMPARE(oldHistory.size(),queueBytes);
    // The generation boundary must include pending bytes, not just accepted bytes.
    QVERIFY(boundary>static_cast<std::int64_t>(queueBytes/2)&&boundary<frames);
    QVERIFY(engine.toggle_intervention_arm(Arm::with_intervention));
    QVERIFY(sink->queue()==oldQueue&&sink->history()==oldHistory);
    QVERIFY(engine.intervention_policy_readback().consumedArm==Arm::without_intervention);
    sink->set_processed_frames(0);
    const auto expectedBytes=static_cast<std::size_t>(frames)*2U;
    for(int i=0;i<30&&sink->history().size()<expectedBytes;++i){sink->consume_all();engine.tick();}
    QCOMPARE(sink->history().size(),expectedBytes);
    for(std::int64_t i=0;i<frames;++i)
        QCOMPARE(static_cast<int>(read_i16(sink->history(),static_cast<std::size_t>(2*i))),
            i<boundary?-static_cast<int>(100+i):static_cast<int>(100+i));
    sink->consume_all();engine.tick();
    const auto evidence=engine.intervention_policy_readback();
    QVERIFY(evidence.withConsumed&&evidence.withoutConsumed);
    QVERIFY(engine.clear());

    // Actual DEVICE block cap: refuse, never clip or silently attenuate.
    (*with->mutable_view().channel(0).value())[0]=1.25;
    auto refusing=std::make_unique<FakeOutput>(64,2);
    auto* refusedSink=refusing.get();
    QVERIFY(engine.install_intervention_pair(with->view(),without->view(),with,without,
        std::move(refusing),DeviceSampleFormat::PCM_S16,with->view().format().sample_rate(),
        std::nullopt,Arm::with_intervention,false,0.5));
    QVERIFY(!engine.play());
    QCOMPARE(refusedSink->startCalls,0U);
    QVERIFY(refusedSink->history().empty());
    QVERIFY(!engine.snapshot());
    QVERIFY(!engine.seek(core::FrameIndex{1}));
    QVERIFY(!engine.play());
    QVERIFY(engine.stop());
    QVERIFY(!engine.snapshot());
    QCOMPARE(refusedSink->startCalls,0U);
    QVERIFY(engine.clear());

    // A later DEVICE block may violate the cap after valid playback
    // already started. Do not enqueue ANY byte of that block.
    (*with->mutable_view().channel(0).value())[0]=200.0/32768.0;
    constexpr std::size_t firstBlock=1024;
    (*with->mutable_view().channel(0).value())[firstBlock]=1.25;
    auto late=std::make_unique<FakeOutput>(queueBytes,2);
    auto* lateSink=late.get();
    QVERIFY(engine.install_intervention_pair(with->view(),without->view(),with,without,
        std::move(late),DeviceSampleFormat::PCM_S16,with->view().format().sample_rate(),
        std::nullopt,Arm::with_intervention,false,0.5));
    QVERIFY(engine.play());
    for(int i=0;i<30&&engine.snapshot();++i){lateSink->consume_all();engine.tick();}
    const auto failed=engine.snapshot();
    QVERIFY(!failed);
    QCOMPARE(failed.error()->code(),core::ErrorCode::InvalidArgument);
    QCOMPARE(lateSink->history().size(),firstBlock*2U);
    QVERIFY(lateSink->queue().empty());
    QCOMPARE(lateSink->startCalls,1U);
    for(std::size_t i=0;i<firstBlock;++i)
        QCOMPARE(static_cast<int>(read_i16(lateSink->history(),2*i)),static_cast<int>(100+i));
    const auto revoked=engine.intervention_policy_readback();
    QVERIFY(!revoked.withConsumed&&!revoked.withoutConsumed&&!revoked.consumedArm);
    // Seeking around a rejected block or stopping must not recover this
    // installation or preserve previous comparative evidence.
    QVERIFY(!engine.seek(core::FrameIndex{1025}));
    QVERIFY(!engine.toggle_intervention_arm(Arm::without_intervention));
    QVERIFY(engine.stop());
    QVERIFY(!engine.snapshot());
    QVERIFY(!engine.seek(core::FrameIndex{0}));
    QVERIFY(!engine.play());
    QCOMPARE(lateSink->startCalls,1U);
    QCOMPARE(lateSink->history().size(),firstBlock*2U);
    QVERIFY(engine.clear());
    // Only a newly installed exact pair can recover the transport.
    (*with->mutable_view().channel(0).value())[firstBlock]=double(200+2*firstBlock)/32768.0;
    auto recovered=std::make_unique<FakeOutput>(queueBytes,2);
    auto* recoveredSink=recovered.get();
    QVERIFY(engine.install_intervention_pair(with->view(),without->view(),with,without,
        std::move(recovered),DeviceSampleFormat::PCM_S16,with->view().format().sample_rate(),
        std::nullopt,Arm::without_intervention,false,0.5));
    const auto fresh=engine.intervention_policy_readback();
    QVERIFY(!fresh.withConsumed&&!fresh.withoutConsumed&&!fresh.consumedArm);
    QCOMPARE(recoveredSink->startCalls,0U);
    QVERIFY(engine.play());
    QCOMPARE(recoveredSink->startCalls,1U);
    QVERIFY(engine.clear());
}

void PlaybackSupportTest::interventionPairAlternatesActualQueuedBytes()
{
    using Arm=core::AlternatingLoopClock::Arm;
    auto with=std::make_shared<audio::AudioBuffer>(make_buffer(48000,audio::ChannelLayout::MONO_C,12));
    auto without=std::make_shared<audio::AudioBuffer>(make_buffer(48000,audio::ChannelLayout::MONO_C,12));
    for(std::size_t i=0;i<12;++i){
        (*with->mutable_view().channel(0).value())[i]=static_cast<double>(100+i)/32768.0;
        (*without->mutable_view().channel(0).value())[i]=-static_cast<double>(100+i)/32768.0;
    }
    const auto loop=*core::FrameRange::create(core::FrameIndex{2},core::FrameIndex{6}).value();
    for(const std::size_t fragment:{1U,3U,64U}){
        PlaybackEngine engine;
        auto output=std::make_unique<FakeOutput>(64,2,fragment);
        auto* sink=output.get();
        QVERIFY(engine.install_intervention_pair(with->view(),without->view(),with,without,
            std::move(output),DeviceSampleFormat::PCM_S16,with->view().format().sample_rate(),loop,
            Arm::with_intervention));
        QVERIFY(!engine.intervention_consumed_arm());
        QVERIFY(engine.play());
        const auto startCalls=sink->startCalls;
        const auto stopCalls=sink->stopCalls;
        for(int i=0;i<300&&sink->history().size()<48;++i)engine.tick();
        QVERIFY(sink->history().size()>=48);
        for(std::size_t frame=0;frame<24;++frame){
            const auto code=static_cast<int>(102+frame%4);
            QCOMPARE(static_cast<int>(read_i16(sink->history(),frame*2)),
                (frame/4)%2==0?code:-code);
        }
        QCOMPARE(sink->startCalls,startCalls);
        QCOMPARE(sink->stopCalls,stopCalls);
        sink->set_processed_frames(0);
        QVERIFY(!engine.intervention_consumed_arm());
        sink->set_processed_frames(4);
        QVERIFY(engine.intervention_consumed_arm()==Arm::with_intervention);
        sink->set_processed_frames(5);
        QVERIFY(engine.intervention_consumed_arm()==Arm::without_intervention);
        sink->set_processed_frames(9);
        QVERIFY(engine.intervention_consumed_arm()==Arm::with_intervention);
        sink->set_processed_frames(100000);
        QVERIFY(!engine.intervention_consumed_arm());
        sink->set_processed_frames(9);
        QVERIFY(!engine.set_loop(std::nullopt));
        QVERIFY(!engine.seek(core::FrameIndex{7}));
        QVERIFY(!engine.handoff_pcm(with->view(),with));
        QVERIFY(engine.stop());
        QVERIFY(!engine.intervention_consumed_arm());
        QCOMPARE(engine.snapshot().value()->position.value(),std::int64_t(2));
        QVERIFY(engine.clear());
        QVERIFY(!engine.intervention_consumed_arm());
    }
}

void PlaybackSupportTest::interventionPolicyPreservesQueuedBytesAndAudibleArm()
{
    using Arm=core::AlternatingLoopClock::Arm;
    auto with=std::make_shared<audio::AudioBuffer>(make_buffer(48000,audio::ChannelLayout::MONO_C,12));
    auto without=std::make_shared<audio::AudioBuffer>(make_buffer(48000,audio::ChannelLayout::MONO_C,12));
    for(std::size_t i=0;i<12;++i){
        (*with->mutable_view().channel(0).value())[i]=static_cast<double>(100+i)/32768.0;
        (*without->mutable_view().channel(0).value())[i]=-static_cast<double>(100+i)/32768.0;
    }
    const auto loop=*core::FrameRange::create(core::FrameIndex{2},core::FrameIndex{6}).value();
    PlaybackEngine engine;
    auto output=std::make_unique<FakeOutput>(16,2,3);
    auto* sink=output.get();
    QVERIFY(engine.install_intervention_pair(with->view(),without->view(),with,without,
        std::move(output),DeviceSampleFormat::PCM_S16,with->view().format().sample_rate(),loop,
        Arm::with_intervention));
    QVERIFY(!engine.set_intervention_policy(false,Arm::without_intervention));
    QVERIFY(engine.play());
    for(int i=0;i<50&&sink->queue().size()<16;++i)engine.tick();
    QCOMPARE(sink->queue().size(),std::size_t(16));
    sink->set_processed_frames(1);
    QVERIFY(engine.intervention_consumed_arm()==Arm::with_intervention);
    const auto starts=sink->startCalls;
    const auto stops=sink->stopCalls;
    const auto boundary=engine.c2_processed_coverage_probe().generatedOutputFrames;
    QVERIFY(boundary>=8);
    const auto oldQueue=sink->queue();
    const auto oldHistory=sink->history();
    QVERIFY(engine.set_intervention_policy(false,Arm::with_intervention));
    // Replace ungenerated policy, not the queued PCM or audible arm.
    QVERIFY(engine.set_intervention_policy(false,Arm::without_intervention));
    QVERIFY(sink->queue()==oldQueue);
    QVERIFY(sink->history()==oldHistory);
    QVERIFY(engine.intervention_consumed_arm()==Arm::with_intervention);
    sink->set_processed_frames(0);
    const auto fillThrough=[&](std::int64_t frame){
        for(int i=0;i<100&&static_cast<std::int64_t>(sink->history().size()/2)<frame;++i){
            if(sink->queue().size()==16)sink->consume_all();
            engine.tick();
        }
        return static_cast<std::int64_t>(sink->history().size()/2)>=frame;
    };
    QVERIFY(fillThrough(boundary+8));
    for(std::int64_t i=0;i<boundary+8;++i){
        const auto code=static_cast<int>(102+i%4);
        const auto expected=i<boundary&&((i/4)%2==0)?code:-code;
        QCOMPARE(static_cast<int>(read_i16(sink->history(),static_cast<std::size_t>(i*2))),expected);
    }
    sink->set_processed_frames(boundary+1);
    QVERIFY(engine.intervention_consumed_arm()==Arm::without_intervention);
    const auto autoBoundary=engine.c2_processed_coverage_probe().generatedOutputFrames;
    QVERIFY(engine.set_intervention_policy(true,Arm::without_intervention));
    const auto initialRemaining=4-autoBoundary%4;
    QVERIFY(fillThrough(autoBoundary+initialRemaining+8));
    for(std::int64_t i=autoBoundary;i<autoBoundary+initialRemaining+8;++i){
        const auto code=static_cast<int>(102+i%4);
        const auto relative=i-autoBoundary;
        const auto traversal=relative<initialRemaining?0:1+(relative-initialRemaining)/4;
        QCOMPARE(static_cast<int>(read_i16(sink->history(),static_cast<std::size_t>(i*2))),
            traversal%2==0?-code:code);
    }
    sink->set_processed_frames(autoBoundary+initialRemaining);
    QVERIFY(engine.intervention_consumed_arm()==Arm::without_intervention);
    sink->set_processed_frames(autoBoundary+initialRemaining+1);
    QVERIFY(engine.intervention_consumed_arm()==Arm::with_intervention);
    QCOMPARE(sink->startCalls,starts);
    QCOMPARE(sink->stopCalls,stops);
    QVERIFY(engine.stop());
    QVERIFY(!engine.intervention_consumed_arm());
    QVERIFY(engine.clear());
}

void PlaybackSupportTest::interventionSemanticPolicyWaitsForConsumedBoundary()
{
    using Arm=core::AlternatingLoopClock::Arm;
    auto with=std::make_shared<audio::AudioBuffer>(make_buffer(48000,audio::ChannelLayout::MONO_C,12));
    auto without=std::make_shared<audio::AudioBuffer>(make_buffer(48000,audio::ChannelLayout::MONO_C,12));
    for(std::size_t i=0;i<12;++i){
        (*with->mutable_view().channel(0).value())[i]=static_cast<double>(100+i)/32768.0;
        (*without->mutable_view().channel(0).value())[i]=-static_cast<double>(100+i)/32768.0;
    }
    const auto loop=*core::FrameRange::create(core::FrameIndex{2},core::FrameIndex{6}).value();
    PlaybackEngine engine;
    auto output=std::make_unique<FakeOutput>(16,2,3);
    auto* sink=output.get();
    QVERIFY(engine.install_intervention_pair(with->view(),without->view(),with,without,
        std::move(output),DeviceSampleFormat::PCM_S16,with->view().format().sample_rate(),loop,
        Arm::with_intervention));
    QVERIFY(engine.intervention_policy_readback().automatic);
    QVERIFY(!engine.intervention_policy_readback().consumedArm);
    QVERIFY(!engine.set_intervention_automatic(false));
    QVERIFY(engine.play());
    for(int i=0;i<50&&sink->queue().size()<16;++i)engine.tick();
    QCOMPARE(sink->queue().size(),std::size_t(16));
    sink->set_processed_frames(1);
    auto readback=engine.intervention_policy_readback();
    QVERIFY(readback.automatic&&!readback.pending&&readback.consumedArm==Arm::with_intervention);
    QVERIFY(!engine.toggle_intervention_arm(Arm::without_intervention));
    const auto starts=sink->startCalls;
    const auto stops=sink->stopCalls;
    const auto boundary=engine.c2_processed_coverage_probe().generatedOutputFrames;
    const auto queue=sink->queue();
    QVERIFY(engine.set_intervention_automatic(false));
    readback=engine.intervention_policy_readback();
    QVERIFY(!readback.automatic&&readback.pending&&readback.consumedArm==Arm::with_intervention);
    QVERIFY(!engine.set_intervention_automatic(true));
    QVERIFY(!engine.toggle_intervention_arm(Arm::without_intervention));
    QVERIFY(sink->queue()==queue);
    const auto fillThrough=[&](std::int64_t frame){
        for(int i=0;i<100&&static_cast<std::int64_t>(sink->history().size()/2)<frame;++i){
            if(sink->queue().size()==16)sink->consume_all();
            engine.tick();
        }
        return static_cast<std::int64_t>(sink->history().size()/2)>=frame;
    };
    QVERIFY(fillThrough(boundary+8));
    sink->set_processed_frames(boundary);
    QVERIFY(engine.intervention_policy_readback().pending);
    sink->set_processed_frames(boundary+1);
    readback=engine.intervention_policy_readback();
    QVERIFY(!readback.automatic&&!readback.pending&&readback.consumedArm==Arm::with_intervention);
    QVERIFY(!engine.toggle_intervention_arm(Arm::with_intervention));
    const auto manualBoundary=engine.c2_processed_coverage_probe().generatedOutputFrames;
    QVERIFY(engine.toggle_intervention_arm(Arm::without_intervention));
    QVERIFY(!engine.toggle_intervention_arm(Arm::without_intervention));
    QVERIFY(engine.intervention_policy_readback().pending);
    QVERIFY(fillThrough(manualBoundary+4));
    sink->set_processed_frames(manualBoundary);
    QVERIFY(engine.intervention_policy_readback().pending);
    sink->set_processed_frames(manualBoundary+1);
    readback=engine.intervention_policy_readback();
    QVERIFY(!readback.automatic&&!readback.pending&&readback.consumedArm==Arm::without_intervention);
    QCOMPARE(static_cast<int>(read_i16(sink->history(),static_cast<std::size_t>(manualBoundary*2))),
        -static_cast<int>(102+manualBoundary%4));
    QVERIFY(engine.set_intervention_automatic(true));
    QVERIFY(engine.intervention_policy_readback().automatic&&engine.intervention_policy_readback().pending);
    QCOMPARE(sink->startCalls,starts);
    QCOMPARE(sink->stopCalls,stops);
    QVERIFY(engine.stop());
    QVERIFY(!engine.intervention_policy_readback().consumedArm);
    QVERIFY(!engine.intervention_policy_readback().pending);
    QVERIFY(engine.clear());
}

void PlaybackSupportTest::interventionRetirementFailureKeepsBothOwnersAndExclusion()
{
    using Arm=core::AlternatingLoopClock::Arm;
    struct Held final {
        std::shared_ptr<audio::AudioBuffer> pcm;
        std::shared_ptr<const int> exclusion;
    };
    auto with=std::make_shared<audio::AudioBuffer>(make_buffer(48000,audio::ChannelLayout::MONO_C,12));
    auto without=std::make_shared<audio::AudioBuffer>(make_buffer(48000,audio::ChannelLayout::MONO_C,12));
    auto exclusion=std::make_shared<const int>(1);
    std::weak_ptr<audio::AudioBuffer> withWeak=with,withoutWeak=without;
    std::weak_ptr<const int> exclusionWeak=exclusion;
    auto first=std::make_shared<const Held>(Held{with,exclusion});
    auto second=std::make_shared<const Held>(Held{without,exclusion});
    const auto loop=*core::FrameRange::create(core::FrameIndex{2},core::FrameIndex{6}).value();
    PlaybackEngine engine;
    auto output=std::make_unique<FakeOutput>(16,2);
    auto* sink=output.get();
    QVERIFY(engine.install_intervention_pair(with->view(),without->view(),first,second,
        std::move(output),DeviceSampleFormat::PCM_S16,with->view().format().sample_rate(),loop,
        Arm::with_intervention));
    with.reset();without.reset();exclusion.reset();first.reset();second.reset();
    QVERIFY(engine.play());
    QVERIFY(!withWeak.expired()&&!withoutWeak.expired()&&!exclusionWeak.expired());
    sink->refusedStopCalls=1;
    const auto queue=sink->queue();
    QVERIFY(!engine.clear());
    QVERIFY(sink->state()==OutputState::ACTIVE);
    QVERIFY(sink->queue()==queue);
    QVERIFY(!withWeak.expired()&&!withoutWeak.expired()&&!exclusionWeak.expired());
    // Exact retry can retire; release only after successful device stop.
    QVERIFY(engine.clear());
    QVERIFY(withWeak.expired()&&withoutWeak.expired()&&exclusionWeak.expired());
    const auto empty=engine.snapshot();
    QVERIFY(empty&&empty.value()->state==core::PlaybackState::NO_SOURCE);
    QVERIFY(!engine.intervention_policy_readback().consumedArm);
}

void PlaybackSupportTest::interventionPairSrcMatchesIndependentArmPlayback()
{
    using Arm=core::AlternatingLoopClock::Arm;
    // Every native source rate, plus reverse historic direction. The
    // oracle uses ordinary independent playback of each entire arm.
    const std::array<std::pair<int,int>,7> rates{{
        {44100,48000},{48000,44100},{88200,48000},{96000,48000},
        {176400,48000},{192000,48000},{48000,48000}}};
    for(const auto& [inputHz,outputHz]:rates){
        auto with=std::make_shared<audio::AudioBuffer>(make_buffer(inputHz,audio::ChannelLayout::STEREO_LR,512));
        auto without=std::make_shared<audio::AudioBuffer>(make_buffer(inputHz,audio::ChannelLayout::STEREO_LR,512));
        for(std::size_t channel=0;channel<2;++channel){
            auto a=with->mutable_view().channel(channel);
            auto b=without->mutable_view().channel(channel);
            QVERIFY(a&&b);
            for(std::size_t i=0;i<512;++i){
                (*a.value())[i]=static_cast<double>(static_cast<int>((i*13+channel*31)%257)-128)/512.0;
                (*b.value())[i]=static_cast<double>(static_cast<int>((i*7+channel*17)%193)-96)/384.0;
            }
        }
        const auto outputRate=*core::SampleRate::create(outputHz).value();
        const auto loop=*core::FrameRange::create(core::FrameIndex{97},core::FrameIndex{173}).value();
        std::optional<audio::PlaybackSampleRateAdapter> adapter;
        auto length=loop.end().value()-loop.begin().value();
        if(inputHz!=outputHz){
            const auto created=audio::PlaybackSampleRateAdapter::create(audio::PlaybackRateSpec{
                with->view().format().sample_rate(),outputRate,audio::ChannelLayout::STEREO_LR,
                with->view().frame_count()});
            QVERIFY2(created,created ? "" : qPrintable(
                QStringLiteral("SRC %1 -> %2: %3").arg(inputHz).arg(outputHz)
                    .arg(QString::fromStdString(created.error()->message()))));
            adapter=*created.value();
            const auto mapped=adapter->map_input_range_to_output(loop);
            QVERIFY(mapped);
            length=mapped.value()->end().value()-mapped.value()->begin().value();
        }
        QVERIFY(length>1);
        std::array<std::vector<std::byte>,2> expected;
        for(std::size_t arm=0;arm<2;++arm){
            PlaybackEngine independent;
            const auto source=arm==0?with:without;
            auto output=std::make_unique<FakeOutput>(16384,4);
            auto* sink=output.get();
            QVERIFY(independent.install_pcm_candidate(source->view(),std::move(output),
                DeviceSampleFormat::PCM_S16,adapter,source));
            QVERIFY(independent.seek(loop.begin()));
            QVERIFY(independent.play());
            const auto bytes=static_cast<std::size_t>(length*4);
            QVERIFY(sink->history().size()>=bytes);
            expected[arm].assign(sink->history().begin(),sink->history().begin()+bytes);
            QVERIFY(independent.clear());
        }
        QVERIFY(expected[0]!=expected[1]);
        PlaybackEngine paired;
        auto output=std::make_unique<FakeOutput>(static_cast<std::size_t>(length*4*4),4,37);
        auto* sink=output.get();
        QVERIFY(paired.install_intervention_pair(with->view(),without->view(),with,without,
            std::move(output),DeviceSampleFormat::PCM_S16,outputRate,loop,Arm::with_intervention));
        QVERIFY(paired.play());
        const auto required=static_cast<std::size_t>(length*4*4);
        for(int i=0;i<500&&sink->history().size()<required;++i)paired.tick();
        QCOMPARE(sink->history().size(),required);
        for(std::size_t traversal=0;traversal<4;++traversal){
            const auto& arm=expected[traversal%2];
            QVERIFY(std::equal(arm.begin(),arm.end(),sink->history().begin()+traversal*arm.size()));
        }
        sink->set_processed_frames(length);
        QVERIFY(paired.intervention_consumed_arm()==Arm::with_intervention);
        sink->set_processed_frames(length+1);
        QVERIFY(paired.intervention_consumed_arm()==Arm::without_intervention);
        const auto snap=paired.snapshot();
        QVERIFY(snap);
        QVERIFY(!snap.value()->audibleRealization.realizationId);
        QVERIFY(!paired.c2_consumed_prefix().certifiedForLiveTruePeak);
        QVERIFY(paired.set_intervention_policy(false,Arm::without_intervention));
        QVERIFY(paired.stop());
        QVERIFY(!paired.intervention_consumed_arm());
        QVERIFY(paired.clear());
    }
    // Downsampling can collapse a legal SOURCE interval onto zero device
    // frames. Reject before installing any owner; no empty infinite loop.
    auto hi=std::make_shared<audio::AudioBuffer>(make_buffer(192000,audio::ChannelLayout::MONO_C,16));
    const auto collapsed=*core::FrameRange::create(core::FrameIndex{1},core::FrameIndex{2}).value();
    PlaybackEngine empty;
    QVERIFY(!empty.install_intervention_pair(hi->view(),hi->view(),hi,hi,
        std::make_unique<FakeOutput>(64,2),DeviceSampleFormat::PCM_S16,
        *core::SampleRate::create(48000).value(),collapsed,Arm::with_intervention));
    QVERIFY(empty.snapshot().value()->state==core::PlaybackState::NO_SOURCE);
}

void PlaybackSupportTest::interventionLoopEditPreservesQueuedAudio()
{
    using Arm=core::AlternatingLoopClock::Arm;
    auto with=std::make_shared<audio::AudioBuffer>(make_buffer(48000,audio::ChannelLayout::MONO_C,16));
    auto without=std::make_shared<audio::AudioBuffer>(make_buffer(48000,audio::ChannelLayout::MONO_C,16));
    for(std::size_t i=0;i<16;++i){
        (*with->mutable_view().channel(0).value())[i]=static_cast<double>(100+i)/32768.0;
        (*without->mutable_view().channel(0).value())[i]=-static_cast<double>(100+i)/32768.0;
    }
    const auto range=[](std::int64_t a,std::int64_t b){
        return *core::FrameRange::create(core::FrameIndex{a},core::FrameIndex{b}).value();
    };
    PlaybackEngine engine;
    auto output=std::make_unique<FakeOutput>(16,2,3);
    auto* sink=output.get();
    QVERIFY(engine.install_intervention_pair(with->view(),without->view(),with,without,
        std::move(output),DeviceSampleFormat::PCM_S16,with->view().format().sample_rate(),
        range(2,6),Arm::with_intervention));
    QVERIFY(engine.play());
    for(int i=0;i<50&&sink->queue().size()<16;++i)engine.tick();
    QCOMPARE(sink->queue().size(),std::size_t(16));
    const auto boundary=engine.c2_processed_coverage_probe().generatedOutputFrames;
    QVERIFY(boundary>=8);
    const auto starts=sink->startCalls;
    const auto stops=sink->stopCalls;
    const auto queue=sink->queue();
    const auto history=sink->history();
    sink->set_processed_frames(1);
    QVERIFY(engine.intervention_consumed_arm()==Arm::with_intervention);
    // New region disjoint from the previous future cursor. Two edits
    // before generation collapse into the latest future region.
    QVERIFY(engine.set_loop(range(7,11)));
    QVERIFY(engine.set_loop(range(9,12)));
    QVERIFY(!engine.set_loop(std::nullopt));
    QVERIFY(sink->queue()==queue);
    QVERIFY(sink->history()==history);
    QVERIFY(engine.intervention_consumed_arm()==Arm::with_intervention);
    QVERIFY(engine.snapshot().value()->loop==range(9,12));
    sink->set_processed_frames(0);
    for(int i=0;i<200&&static_cast<std::int64_t>(sink->history().size()/2)<boundary+12;++i){
        if(sink->queue().size()==16)sink->consume_all();
        engine.tick();
    }
    QVERIFY(static_cast<std::int64_t>(sink->history().size()/2)>=boundary+12);
    for(std::int64_t i=0;i<boundary+12;++i){
        const auto relative=i-boundary;
        const auto code=static_cast<int>(i<boundary?102+i%4:109+relative%3);
        const bool positive=i<boundary?(i/4)%2==0:
            ((boundary/4)+(relative/3))%2==0;
        QCOMPARE(static_cast<int>(read_i16(sink->history(),static_cast<std::size_t>(i*2))),
            positive?code:-code);
    }
    sink->set_processed_frames(boundary+1);
    QVERIFY(engine.intervention_consumed_arm()==((boundary/4)%2==0?Arm::with_intervention:Arm::without_intervention));
    sink->set_processed_frames(boundary+4);
    QVERIFY(engine.intervention_consumed_arm()==((boundary/4)%2==0?Arm::without_intervention:Arm::with_intervention));
    QCOMPARE(sink->startCalls,starts);
    QCOMPARE(sink->stopCalls,stops);
    QVERIFY(engine.stop());
    QVERIFY(engine.set_loop(range(4,8)));
    QCOMPARE(engine.snapshot().value()->position.value(),std::int64_t(4));
    QVERIFY(engine.play());
    QVERIFY(engine.stop());
    QVERIFY(engine.clear());
}

void PlaybackSupportTest::terminalFormatRejectsDeviceRateFallback()
{
    const auto rate=*core::SampleRate::create(48000).value();
    auto fmt=audio::AudioFormat::create(rate,audio::ChannelLayout::STEREO_LR);
    QVERIFY(fmt);
    auto nativeFloat=platform::windows::internal::select_terminal_output_device_format(
        *fmt.value(),true,true);
    QVERIFY(nativeFloat);
    QCOMPARE(nativeFloat.value()->sampleRateHz,48000);
    QCOMPARE(nativeFloat.value()->sampleFormat,DeviceSampleFormat::IEEE_F32);
    QVERIFY(!nativeFloat.value()->srcApplied);
    auto nativePcm=platform::windows::internal::select_terminal_output_device_format(
        *fmt.value(),false,true);
    QVERIFY(nativePcm);
    QCOMPARE(nativePcm.value()->sampleFormat,DeviceSampleFormat::PCM_S16);
    QVERIFY(!nativePcm.value()->srcApplied);
    auto pairedOnly=platform::windows::internal::select_terminal_output_device_format(
        *fmt.value(),false,false);
    QVERIFY(!pairedOnly);
    QCOMPARE(pairedOnly.error()->code(),
             core::ErrorCode::UnsupportedOperation);
    // The normal SOURCE transport STILL has its separate paired-rate SRC.
    auto ordinary=platform::windows::internal::select_device_format(
        *fmt.value(),false,false,true,true);
    QVERIFY(ordinary);
    QVERIFY(ordinary.value()->srcApplied);
    QCOMPARE(ordinary.value()->sampleRateHz,44100);
}

void PlaybackSupportTest::monitoringFormatDoesNotRetargetMaster()
{
    using platform::windows::internal::select_monitoring_device_format;
    constexpr std::array<int,6> rates{
        44100,48000,88200,96000,176400,192000};
    for(const auto masterHz:rates) {
        auto masterRate=core::SampleRate::create(masterHz);
        QVERIFY(masterRate);
        auto master=audio::AudioFormat::create(
            *masterRate.value(),audio::ChannelLayout::STEREO_LR);
        QVERIFY(master);
        for(const auto observedPreferred:rates) {
            auto preferred=select_monitoring_device_format(
                *master.value(),observedPreferred,true,true);
            QVERIFY2(preferred,preferred?"":preferred.error()->message().c_str());
            QCOMPARE(preferred.value()->sampleRateHz,observedPreferred);
            QCOMPARE(preferred.value()->channelCount,std::size_t{2});
            QCOMPARE(preferred.value()->sampleFormat,DeviceSampleFormat::IEEE_F32);
            QCOMPARE(preferred.value()->srcApplied,masterHz!=observedPreferred);
            QCOMPARE(master.value()->sample_rate().value(),std::int64_t{masterHz});
            auto pcmOnly=select_monitoring_device_format(
                *master.value(),observedPreferred,false,true);
            QVERIFY(pcmOnly);
            QCOMPARE(pcmOnly.value()->sampleFormat,DeviceSampleFormat::PCM_S16);
            QCOMPARE(pcmOnly.value()->srcApplied,masterHz!=observedPreferred);
            QVERIFY(!select_monitoring_device_format(
                *master.value(),observedPreferred,false,false));
        }
        for(const auto unsupported:{0,-1,32000,384000}) {
            QVERIFY(!select_monitoring_device_format(
                *master.value(),unsupported,true,true));
        }
    }
    // Not the terminal selector: it MUST remain exact and reject 192 -> 48.
    const auto hz=core::SampleRate::create(192000);
    QVERIFY(hz);
    auto format=audio::AudioFormat::create(
        *hz.value(),audio::ChannelLayout::STEREO_LR);
    QVERIFY(format);
    auto observed=select_monitoring_device_format(
        *format.value(),48000,true,false);
    QVERIFY(observed && observed.value()->srcApplied);
    QVERIFY(!platform::windows::internal::select_terminal_output_device_format(
        *format.value(),false,false));
}

void PlaybackSupportTest::monitoringEndpointStartResumeRequiresSameDeviceAndRate()
{
    using platform::windows::internal::monitoring_endpoint_is_current;
    constexpr std::string_view oldDevice{"Qt endpoint A"};
    constexpr std::string_view otherDevice{"Qt endpoint B"};
    constexpr std::string_view binaryDevice{"A\0B",3};
    for(const int hz : {44100,48000,88200,96000,176400,192000}) {
        QVERIFY(monitoring_endpoint_is_current(
            oldDevice,hz,oldDevice,hz,true));
        QVERIFY(!monitoring_endpoint_is_current(
            oldDevice,hz,otherDevice,hz,true));
        QVERIFY(!monitoring_endpoint_is_current(
            oldDevice,hz,oldDevice,hz,false));
        QVERIFY(!monitoring_endpoint_is_current(
            {},hz,oldDevice,hz,true));
        QVERIFY(!monitoring_endpoint_is_current(
            oldDevice,hz,{},hz,true));
        const int changed=hz==48000?96000:48000;
        QVERIFY(!monitoring_endpoint_is_current(
            oldDevice,hz,oldDevice,changed,true));
        QVERIFY(!monitoring_endpoint_is_current(
            oldDevice,hz,oldDevice,0,true));
        QVERIFY(!monitoring_endpoint_is_current(
            oldDevice,hz,oldDevice,-1,true));
        QVERIFY(monitoring_endpoint_is_current(
            binaryDevice,hz,std::string_view{"A\0B",3},hz,true));
        QVERIFY(!monitoring_endpoint_is_current(
            binaryDevice,hz,std::string_view{"A\0C",3},hz,true));
    }
    QVERIFY(!monitoring_endpoint_is_current(oldDevice,0,oldDevice,0,true));
}


void PlaybackSupportTest::monitoringExactOwnerRetirementNeverClearsAlienSink()
{
    using platform::windows::internal::monitoring_prepared_owner_is_current;
    const auto masterHz=*core::SampleRate::create(192000).value();
    const auto deviceHz=*core::SampleRate::create(48000).value();
    auto fmt=audio::AudioFormat::create(
        masterHz,audio::ChannelLayout::STEREO_LR);
    QVERIFY(fmt);
    auto master=audio::AudioBuffer::create(
        *fmt.value(),audio::FrameDomainId::OUTPUT_RATE,
        core::FrameIndex{0},frame_count(192));
    QVERIFY(master);
    for(std::size_t ch=0;ch<2;++ch) {
        auto lane=master.value()->mutable_view().channel(ch);
        QVERIFY(lane);
        std::fill(lane.value()->begin(),lane.value()->end(),0.125);
    }
    auto first=audio::materialize_monitoring_pcm_candidate(
        master.value()->view(),deviceHz,frame_count(64));
    auto second=audio::materialize_monitoring_pcm_candidate(
        master.value()->view(),deviceHz,frame_count(64));
    QVERIFY(first&&second);
    auto owned=std::make_shared<const audio::MonitoringPcmCandidate>(
        std::move(*first.value()));
    auto alien=std::make_shared<const audio::MonitoringPcmCandidate>(
        std::move(*second.value()));
    QVERIFY(owned!=alien);
    PlaybackEngine engine;
    auto vacant=engine.snapshot();
    QVERIFY(vacant);
    QVERIFY(!monitoring_prepared_owner_is_current(
        owned,owned,*vacant.value()));
    QVERIFY(engine.install_monitoring_output_pcm_candidate(
        owned->device_pcm.view(),std::make_unique<FakeOutput>(4096U,4U),
        DeviceSampleFormat::PCM_S16,std::shared_ptr<const void>(owned),
        deviceHz));
    auto prepared=engine.snapshot();
    QVERIFY(prepared);
    QCOMPARE(prepared.value()->state,core::PlaybackState::STOPPED);
    QVERIFY(monitoring_prepared_owner_is_current(
        owned,owned,*prepared.value()));
    QVERIFY(!monitoring_prepared_owner_is_current(
        alien,owned,*prepared.value()));
    QVERIFY(!monitoring_prepared_owner_is_current(
        owned,alien,*prepared.value()));
    const std::shared_ptr<const audio::MonitoringPcmCandidate> none{};
    QVERIFY(!monitoring_prepared_owner_is_current(
        none,owned,*prepared.value()));
    auto falsified=*prepared.value();
    falsified.audibleRealization={
        core::AudibleHandoffPhase::NEW,core::RealizationId{123},std::nullopt};
    QVERIFY(!monitoring_prepared_owner_is_current(
        owned,owned,falsified));
    falsified=*prepared.value();
    falsified.duration=frame_count(47);
    QVERIFY(!monitoring_prepared_owner_is_current(
        owned,owned,falsified));
    QVERIFY(engine.play());
    auto playing=engine.snapshot();
    QVERIFY(playing);
    QVERIFY(monitoring_prepared_owner_is_current(
        owned,owned,*playing.value()));
    QVERIFY(engine.stop());
    QVERIFY(engine.clear());
    auto retired=engine.snapshot();
    QVERIFY(retired);
    QVERIFY(!monitoring_prepared_owner_is_current(
        owned,owned,*retired.value()));
    QCOMPARE(retired.value()->state,core::PlaybackState::NO_SOURCE);
}


void PlaybackSupportTest::monitoringCommandAuthorizesOnlyExactOwnerAndState()
{
    using namespace rgsml;
    using platform::windows::MonitoringTransportAction;
    using platform::windows::internal::
        monitoring_transport_command_is_authorized;
    const auto masterHz=*core::SampleRate::create(192000).value();
    const auto deviceHz=*core::SampleRate::create(48000).value();
    auto fmt=audio::AudioFormat::create(
        masterHz,audio::ChannelLayout::STEREO_LR);
    QVERIFY(fmt);
    auto master=audio::AudioBuffer::create(
        *fmt.value(),audio::FrameDomainId::OUTPUT_RATE,
        core::FrameIndex{0},frame_count(1920));
    QVERIFY(master);
    auto monitor=audio::materialize_monitoring_pcm_candidate(
        master.value()->view(),deviceHz,frame_count(64));
    auto unrelated=audio::materialize_monitoring_pcm_candidate(
        master.value()->view(),deviceHz,frame_count(64));
    QVERIFY(monitor&&unrelated);
    auto owned=std::make_shared<const audio::MonitoringPcmCandidate>(
        std::move(*monitor.value()));
    auto alien=std::make_shared<const audio::MonitoringPcmCandidate>(
        std::move(*unrelated.value()));
    PlaybackEngine engine;
    auto fake=std::make_unique<FakeOutput>(1024U,4U);
    QVERIFY(engine.install_monitoring_output_pcm_candidate(
        owned->device_pcm.view(),std::move(fake),
        DeviceSampleFormat::PCM_S16,std::shared_ptr<const void>(owned),
        deviceHz));
    const auto permitted=[&](MonitoringTransportAction operation) {
        auto snap=engine.snapshot();
        Q_ASSERT(snap);
        return monitoring_transport_command_is_authorized(
            owned,owned,*snap.value(),operation);
    };
    const auto denied=[&](MonitoringTransportAction operation) {
        auto snap=engine.snapshot();
        Q_ASSERT(snap);
        return monitoring_transport_command_is_authorized(
            alien,owned,*snap.value(),operation);
    };
    for(const auto op:{
            MonitoringTransportAction::PLAY,
            MonitoringTransportAction::PAUSE,
            MonitoringTransportAction::STOP,
            MonitoringTransportAction::SEEK_MASTER,
            MonitoringTransportAction::SET_MASTER_LOOP})
        QVERIFY(!denied(op));
    QVERIFY(permitted(MonitoringTransportAction::PLAY));
    QVERIFY(!permitted(MonitoringTransportAction::PAUSE));
    QVERIFY(permitted(MonitoringTransportAction::SEEK_MASTER));
    QVERIFY(permitted(MonitoringTransportAction::SET_MASTER_LOOP));
    // Real device-frame mapping is already tested separately. Here verify
    // rejection occurs BEFORE dispatch, even if both sources are anonymous.
    auto map=audio::MonitoringFrameMap::create(*owned);
    QVERIFY(map);
    auto target=map.value()->master_to_device(core::FrameIndex{800});
    QVERIFY(target);
    if(permitted(MonitoringTransportAction::SEEK_MASTER))
        QVERIFY(engine.seek(*target.value()));
    QCOMPARE(engine.snapshot().value()->position.value(),std::int64_t{200});
    QVERIFY(engine.play());
    QVERIFY(!permitted(MonitoringTransportAction::PLAY));
    QVERIFY(permitted(MonitoringTransportAction::PAUSE));
    QVERIFY(permitted(MonitoringTransportAction::STOP));
    QVERIFY(engine.pause());
    QVERIFY(permitted(MonitoringTransportAction::PLAY));
    QVERIFY(!permitted(MonitoringTransportAction::PAUSE));
    QVERIFY(engine.stop());
    QVERIFY(engine.clear());
    for(const auto op:{
            MonitoringTransportAction::PLAY,
            MonitoringTransportAction::PAUSE,
            MonitoringTransportAction::STOP,
            MonitoringTransportAction::SEEK_MASTER,
            MonitoringTransportAction::SET_MASTER_LOOP}) {
        auto snap=engine.snapshot();
        QVERIFY(snap);
        QVERIFY(!monitoring_transport_command_is_authorized(
            owned,owned,*snap.value(),op));
    }
}

void PlaybackSupportTest::isolatedMonitoringPcmPumpNeverClaimsM17OrLive()
{
    using Reason=platform::windows::internal::C2CoverageProbeReason;
    const auto masterRate=*core::SampleRate::create(192000).value();
    const auto deviceRate=*core::SampleRate::create(48000).value();
    auto format=audio::AudioFormat::create(
        masterRate,audio::ChannelLayout::STEREO_LR);
    QVERIFY(format);
    auto master=audio::AudioBuffer::create(
        *format.value(),audio::FrameDomainId::OUTPUT_RATE,
        core::FrameIndex{0},frame_count(192));
    QVERIFY(master);
    for(std::size_t ch=0;ch<2;++ch) {
        auto lane=master.value()->mutable_view().channel(ch);
        QVERIFY(lane);
        for(double& value:*lane.value())
            value=(ch==0?0.125:-0.0625);
    }
    auto candidate=audio::materialize_monitoring_pcm_candidate(
        master.value()->view(),deviceRate,frame_count(64));
    QVERIFY2(candidate,candidate?"":candidate.error()->message().c_str());
    auto held=std::make_shared<audio::MonitoringPcmCandidate>(
        std::move(*candidate.value()));
    // A raw offline monitoring candidate has no Windows endpoint ticket.
    // Installation through the actual Windows wrapper must reject it.
    using platform::windows::internal::monitoring_candidate_matches_endpoint;
    constexpr std::string_view endpoint{"WASAPI-A"};
    constexpr std::string_view changedEndpoint{"WASAPI-B"};
    QVERIFY(held->windows_prepared_endpoint_id.empty());
    QVERIFY(!monitoring_candidate_matches_endpoint(
        *held,endpoint,48000,true));
    // Simulate Windows' successful OS preflight + exact-device binding.
    held->windows_prepared_endpoint_id=std::string(endpoint);
    QVERIFY(monitoring_candidate_matches_endpoint(
        *held,endpoint,48000,true));
    QVERIFY(!monitoring_candidate_matches_endpoint(
        *held,changedEndpoint,48000,true)); // SAME RATE, DIFFERENT DEVICE
    QVERIFY(!monitoring_candidate_matches_endpoint(
        *held,endpoint,44100,true));
    QVERIFY(!monitoring_candidate_matches_endpoint(
        *held,endpoint,48000,false));
    // Preserve full binary identities rather than truncating at embedded NUL.
    held->windows_prepared_endpoint_id=std::string{"A\0B",3};
    QVERIFY(monitoring_candidate_matches_endpoint(
        *held,std::string_view{"A\0B",3},48000,true));
    QVERIFY(!monitoring_candidate_matches_endpoint(
        *held,std::string_view{"A\0C",3},48000,true));
    held->windows_prepared_endpoint_id=std::string(endpoint);
    QCOMPARE(held->immutable_master_rate,masterRate);
    QCOMPARE(held->device_rate,deviceRate);
    QCOMPARE(held->device_pcm.view().frame_count().value(),std::int64_t{48});
    auto masterMap=audio::MonitoringFrameMap::create(*held);
    QVERIFY(masterMap);
    auto masterSeek=masterMap.value()->master_to_device(core::FrameIndex{80});
    QVERIFY(masterSeek);
    QCOMPARE(masterSeek.value()->value(),std::int64_t{20});
    auto masterLoop=core::FrameRange::create(
        core::FrameIndex{24},core::FrameIndex{120});
    QVERIFY(masterLoop);
    auto deviceLoop=masterMap.value()->master_loop_to_device(*masterLoop.value());
    QVERIFY(deviceLoop);
    QCOMPARE(deviceLoop.value()->begin().value(),std::int64_t{6});
    QCOMPARE(deviceLoop.value()->end().value(),std::int64_t{30});
    auto owner=std::shared_ptr<const void>(held);
    {
        PlaybackEngine failed;
        auto wrongDevice=std::make_unique<FakeOutput>(4096U,4U);
        QVERIFY(!failed.install_monitoring_output_pcm_candidate(
            held->device_pcm.view(),std::move(wrongDevice),
            DeviceSampleFormat::PCM_S16,owner,masterRate));
        auto noOwner=std::make_unique<FakeOutput>(4096U,4U);
        QVERIFY(!failed.install_monitoring_output_pcm_candidate(
            held->device_pcm.view(),std::move(noOwner),
            DeviceSampleFormat::PCM_S16,{},deviceRate));
        QVERIFY(!failed.install_monitoring_output_pcm_candidate(
            master.value()->view(),std::make_unique<FakeOutput>(4096U,4U),
            DeviceSampleFormat::PCM_S16,owner,deviceRate));
        QCOMPARE(failed.snapshot().value()->state,
            core::PlaybackState::NO_SOURCE);
    }
    PlaybackEngine engine;
    auto sink=std::make_unique<FakeOutput>(4096U,4U);
    auto* observed=sink.get();
    QVERIFY(engine.install_monitoring_output_pcm_candidate(
        held->device_pcm.view(),std::move(sink),
        DeviceSampleFormat::PCM_S16,owner,deviceRate));
    const auto snap=engine.snapshot();
    QVERIFY(snap);
    QCOMPARE(snap.value()->duration->value(),std::int64_t{48});
    QVERIFY(!snap.value()->audibleRealization.realizationId.has_value());
    QVERIFY(engine.seek(*masterSeek.value()));
    QCOMPARE(engine.snapshot().value()->position.value(),std::int64_t{20});
    QVERIFY(engine.set_loop(*deviceLoop.value()));
    QCOMPARE(engine.snapshot().value()->loop->begin().value(),
        std::int64_t{6});
    QCOMPARE(engine.snapshot().value()->loop->end().value(),
        std::int64_t{30});
    QVERIFY(engine.play());
    QVERIFY(observed->queue().size()>=4U);
    QCOMPARE(read_i16(observed->queue(),0U),std::int16_t{4096});
    QCOMPARE(read_i16(observed->queue(),2U),std::int16_t{-2048});
    QCOMPARE(engine.c2_processed_coverage_probe().reason,
        Reason::NOT_MONITORED);
    const auto coverage=engine.c2_consumed_prefix();
    QVERIFY(!coverage.certifiedForLiveTruePeak);
    QVERIFY(engine.stop());
    QVERIFY(engine.seek(core::FrameIndex{12}));
    QVERIFY(engine.play());
    QVERIFY(observed->queue().size()>=4U);
    QCOMPARE(engine.c2_processed_coverage_probe().reason,
        Reason::NOT_MONITORED);
    QCOMPARE(master.value()->view().format().sample_rate(),masterRate);
}

void PlaybackSupportTest::monitoringTransportPauseSeekLoopStopKeepsDeviceClockIsolated()
{
    using Reason=platform::windows::internal::C2CoverageProbeReason;
    constexpr std::int64_t masterFrames=4800;
    const auto masterHz=*core::SampleRate::create(192000).value();
    const auto deviceHz=*core::SampleRate::create(48000).value();
    auto format=audio::AudioFormat::create(masterHz,audio::ChannelLayout::STEREO_LR);
    QVERIFY(format);
    auto master=audio::AudioBuffer::create(*format.value(),
        audio::FrameDomainId::OUTPUT_RATE,core::FrameIndex{0},
        frame_count(masterFrames));
    QVERIFY(master);
    auto monitor=audio::materialize_monitoring_pcm_candidate(
        master.value()->view(),deviceHz,frame_count(256));
    QVERIFY(monitor);
    auto owned=std::make_shared<audio::MonitoringPcmCandidate>(
        std::move(*monitor.value()));
    auto map=audio::MonitoringFrameMap::create(*owned);
    QVERIFY(map);
    QCOMPARE(map.value()->device_frames().value(),std::int64_t{1200});
    PlaybackEngine engine;
    auto sink=std::make_unique<FakeOutput>(1024U,4U);
    auto* output=sink.get();
    QVERIFY(engine.install_monitoring_output_pcm_candidate(
        owned->device_pcm.view(),std::move(sink),
        DeviceSampleFormat::PCM_S16,
        std::shared_ptr<const void>(owned),deviceHz));
    auto target=map.value()->master_to_device(core::FrameIndex{800});
    QVERIFY(target);
    QCOMPARE(target.value()->value(),std::int64_t{200});
    QVERIFY(engine.seek(*target.value()));
    auto masterLoop=core::FrameRange::create(
        core::FrameIndex{512},core::FrameIndex{4096});
    QVERIFY(masterLoop);
    auto deviceLoop=map.value()->master_loop_to_device(*masterLoop.value());
    QVERIFY(deviceLoop);
    QVERIFY(engine.set_loop(*deviceLoop.value()));
    auto display=map.value()->project_display_snapshot(
        *engine.snapshot().value(),*masterLoop.value());
    QVERIFY(display);
    QCOMPARE(display.value()->master_display_position.value(),
        std::int64_t{800});
    QVERIFY(display.value()->requested_master_loop.has_value());
    QCOMPARE(*display.value()->requested_master_loop,*masterLoop.value());
    QVERIFY(engine.play());
    QCOMPARE(engine.snapshot().value()->state,core::PlaybackState::PLAYING);
    QCOMPARE(engine.c2_processed_coverage_probe().reason,Reason::NOT_MONITORED);
    QVERIFY(engine.pause());
    QCOMPARE(engine.snapshot().value()->state,core::PlaybackState::PAUSED);
    QVERIFY(engine.set_loop(std::nullopt));
    QVERIFY(engine.set_loop(*deviceLoop.value()));
    QVERIFY(engine.play());
    QCOMPARE(engine.snapshot().value()->state,core::PlaybackState::PLAYING);
    auto later=map.value()->master_to_device(core::FrameIndex{1200});
    QVERIFY(later);
    QVERIFY(engine.seek(*later.value()));
    QCOMPARE(engine.snapshot().value()->position.value(),std::int64_t{300});
    QCOMPARE(engine.c2_processed_coverage_probe().reason,Reason::NOT_MONITORED);
    QVERIFY(!engine.c2_consumed_prefix().certifiedForLiveTruePeak);
    QVERIFY(engine.stop());
    QCOMPARE(engine.snapshot().value()->state,core::PlaybackState::STOPPED);
    QCOMPARE(engine.snapshot().value()->position.value(),std::int64_t{0});
    QCOMPARE(master.value()->view().format().sample_rate(),masterHz);
    QCOMPARE(owned->device_pcm.view().format().sample_rate(),deviceHz);
    QVERIFY(output->stopCalls>0);
}

void PlaybackSupportTest::monitoringDeviceRateSwitchIsIsolatedAndFailsClosed()
{
    // Fake sinks emulate 48 kHz -> 96 kHz hardware switching without
    // pretending a real Windows device or certifying M16 LIVE true peak.
    const auto masterHz=*core::SampleRate::create(192000).value();
    const auto rate48=*core::SampleRate::create(48000).value();
    const auto rate96=*core::SampleRate::create(96000).value();
    auto fmt=audio::AudioFormat::create(masterHz,audio::ChannelLayout::STEREO_LR);
    QVERIFY(fmt);
    auto master=audio::AudioBuffer::create(*fmt.value(),
        audio::FrameDomainId::OUTPUT_RATE,core::FrameIndex{0},
        frame_count(768));
    QVERIFY(master);
    for(std::size_t ch=0;ch<2;++ch) {
        auto lane=master.value()->mutable_view().channel(ch);
        QVERIFY(lane);
        for(auto& sample:*lane.value())sample=ch==0?0.125:-0.0625;
    }
    auto a=audio::materialize_monitoring_pcm_candidate(
        master.value()->view(),rate48,frame_count(128));
    auto b=audio::materialize_monitoring_pcm_candidate(
        master.value()->view(),rate96,frame_count(128));
    QVERIFY(a && b);
    auto ownerA=std::make_shared<audio::MonitoringPcmCandidate>(
        std::move(*a.value()));
    auto ownerB=std::make_shared<audio::MonitoringPcmCandidate>(
        std::move(*b.value()));
    PlaybackEngine player;
    auto sinkA=std::make_unique<FakeOutput>(1024U,4U);
    auto* observedA=sinkA.get();
    QVERIFY(player.install_monitoring_output_pcm_candidate(
        ownerA->device_pcm.view(),std::move(sinkA),
        DeviceSampleFormat::PCM_S16,
        std::shared_ptr<const void>(ownerA),rate48));
    QCOMPARE(player.snapshot().value()->duration->value(),std::int64_t{192});
    QVERIFY(player.play());
    QCOMPARE(player.snapshot().value()->state,core::PlaybackState::PLAYING);
    QVERIFY(!player.snapshot().value()->audibleRealization.realizationId);
    auto snapshotBeforeRejectedSwap=player.snapshot();
    QVERIFY(snapshotBeforeRejectedSwap);
    QVERIFY(!player.install_monitoring_output_pcm_candidate(
        ownerB->device_pcm.view(),std::make_unique<FakeOutput>(2048U,4U),
        DeviceSampleFormat::PCM_S16,
        std::shared_ptr<const void>(ownerB),rate48));
    QVERIFY(*player.snapshot().value()==*snapshotBeforeRejectedSwap.value());
    QVERIFY(!player.install_monitoring_output_pcm_candidate(
        ownerB->device_pcm.view(),std::make_unique<FakeOutput>(2048U,4U),
        DeviceSampleFormat::PCM_S16,{},rate96));
    QVERIFY(*player.snapshot().value()==*snapshotBeforeRejectedSwap.value());
    // A simulated in-flight endpoint loss is reported by the sink as a
    // runtime error; the owner-thread tick stops/clears the old output and
    // must NOT certify a new M17 realization or any M16 LIVE samples.
    observedA->inject_error(core::Error{
        core::ErrorCode::UnsupportedOperation,
        "MONITOR_ENDPOINT_CHANGED_WHILE_PLAYING"});
    player.tick();
    // An output runtime fault intentionally invalidates snapshot(): its
    // Result is an error, NOT a successful STOPPED snapshot. The former
    // assertion dereferenced a failed Result and crashed on both runners.
    auto stoppedAfterFault=player.snapshot();
    QVERIFY(!stoppedAfterFault);
    QCOMPARE(stoppedAfterFault.error()->code(),
        core::ErrorCode::UnsupportedOperation);
    QVERIFY(observedA->queue().empty());
    QVERIFY(observedA->stopCalls>0);
    QVERIFY(!player.play());
    QVERIFY(!player.c2_consumed_prefix().certifiedForLiveTruePeak);
    QCOMPARE(player.c2_processed_coverage_probe().reason,
        platform::windows::internal::C2CoverageProbeReason::NOT_MONITORED);
    // Deliberately abandon old DEVICE PCM; retain independent MASTER.
    auto sinkB=std::make_unique<FakeOutput>(2048U,4U);
    auto* observedB=sinkB.get();
    QVERIFY(player.install_monitoring_output_pcm_candidate(
        ownerB->device_pcm.view(),std::move(sinkB),
        DeviceSampleFormat::PCM_S16,
        std::shared_ptr<const void>(ownerB),rate96));
    QCOMPARE(player.snapshot().value()->state,core::PlaybackState::STOPPED);
    QCOMPARE(player.snapshot().value()->duration->value(),std::int64_t{384});
    QCOMPARE(player.snapshot().value()->position.value(),std::int64_t{0});
    QVERIFY(!player.snapshot().value()->audibleRealization.realizationId);
    auto newMap=audio::MonitoringFrameMap::create(*ownerB);
    QVERIFY(newMap);
    auto projected=newMap.value()->project_display_snapshot(
        *player.snapshot().value(),std::nullopt);
    QVERIFY(projected);
    QCOMPARE(projected.value()->master_duration.value(),std::int64_t{768});
    QCOMPARE(projected.value()->master_display_position.value(),std::int64_t{0});
    QVERIFY(player.play());
    QVERIFY(!observedB->queue().empty());
    QCOMPARE(player.c2_processed_coverage_probe().reason,
        platform::windows::internal::C2CoverageProbeReason::NOT_MONITORED);
    QVERIFY(!player.c2_consumed_prefix().certifiedForLiveTruePeak);
    QCOMPARE(master.value()->view().format().sample_rate(),masterHz);
    QCOMPARE(ownerA->immutable_master_rate,masterHz);
    QCOMPARE(ownerB->immutable_master_rate,masterHz);
}

void PlaybackSupportTest::preferredTerminalRateIsExplicitAndFailClosed()
{
    using platform::windows::internal::select_preferred_terminal_output_rate;
    for(const int preferred: {44100,48000,88200,96000,176400,192000}) {
        auto chosen=select_preferred_terminal_output_rate(
            preferred,audio::ChannelLayout::STEREO_LR,true,true);
        QVERIFY(chosen);
        QCOMPARE(chosen.value()->value(),std::int64_t{preferred});
    }
    auto mono=select_preferred_terminal_output_rate(
        48000,audio::ChannelLayout::MONO_C,false,true);
    QVERIFY(mono);
    QCOMPARE(mono.value()->value(),std::int64_t{48000});
    for(const int unsupported: {0,-1,32000,384000}) {
        auto invalid=select_preferred_terminal_output_rate(
            unsupported,audio::ChannelLayout::STEREO_LR,true,true);
        QVERIFY(!invalid);
    }
    QVERIFY(!select_preferred_terminal_output_rate(
        48000,audio::ChannelLayout::STEREO_LR,false,false));
    QVERIFY(!select_preferred_terminal_output_rate(
        44100,audio::ChannelLayout::STEREO_LR,false,false));
}

void PlaybackSupportTest::sourceSixRateDeviceMatrixRequiresProbedFormats()
{
    using Probe=platform::windows::internal::ObservedSixRateDeviceFormat;
    using platform::windows::internal::select_source_device_format_six_rate;
    constexpr std::array<int,6> rates{
        44'100,48'000,88'200,96'000,176'400,192'000};
    const auto blank=[&] {
        std::array<Probe,6> available{};
        for(std::size_t i=0;i<rates.size();++i)
            available[i]={rates[i],false,false};
        return available;
    };
    // 6 source rates x 6 physical output rates x two encodings x mono/stereo
    // = 144 proofs of actual observed DEVICE selection. There is no
    // arbitrary default rate and absolutely no MASTER mutation.
    std::size_t cases=0;
    for(const auto layout:{audio::ChannelLayout::MONO_C,
                           audio::ChannelLayout::STEREO_LR}) {
        for(const int sourceHz:rates) {
            const auto sourceRate=core::SampleRate::create(sourceHz);
            QVERIFY(sourceRate);
            const auto format=audio::AudioFormat::create(
                *sourceRate.value(),layout);
            QVERIFY(format);
            for(const int sinkHz:rates) {
                for(const bool floatAvailable:{true,false}) {
                    auto probes=blank();
                    for(auto& probe:probes) {
                        if(probe.sampleRateHz==sinkHz) {
                            probe.ieeeFloat32Supported=floatAvailable;
                            probe.pcm16Supported=!floatAvailable;
                        }
                    }
                    const auto output=select_source_device_format_six_rate(
                        *format.value(),sinkHz,probes);
                    QVERIFY2(output,
                        output?"" :output.error()->message().c_str());
                    QCOMPARE(output.value()->sampleRateHz,sinkHz);
                    QCOMPARE(output.value()->channelCount,
                        layout==audio::ChannelLayout::MONO_C
                            ?std::size_t{1}:std::size_t{2});
                    QCOMPARE(output.value()->srcApplied,sourceHz!=sinkHz);
                    QCOMPARE(output.value()->sampleFormat,
                        floatAvailable?DeviceSampleFormat::IEEE_F32
                                      :DeviceSampleFormat::PCM_S16);
                    // Windows may swap default endpoints AFTER SRC
                    // selection and BEFORE QAudioSink::start()/resume().
                    // The start-time witness must revalidate BOTH the
                    // endpoint ID and preferred rate, not just a format
                    // match which a different speaker might also accept.
                    using platform::windows::internal::
                        monitoring_endpoint_is_current;
                    constexpr std::string_view expectedEndpoint{"speaker-A"};
                    constexpr std::string_view swappedEndpoint{"speaker-B"};
                    const int otherPreferred=sinkHz==48000?44100:48000;
                    QVERIFY(monitoring_endpoint_is_current(
                        expectedEndpoint,sinkHz,expectedEndpoint,sinkHz,true));
                    QVERIFY(!monitoring_endpoint_is_current(
                        expectedEndpoint,sinkHz,swappedEndpoint,sinkHz,true));
                    QVERIFY(!monitoring_endpoint_is_current(
                        expectedEndpoint,sinkHz,expectedEndpoint,
                        otherPreferred,true));
                    QVERIFY(!monitoring_endpoint_is_current(
                        expectedEndpoint,sinkHz,expectedEndpoint,sinkHz,false));
                    ++cases;
                }
            }
            // When exact SOURCE is supported it always wins, even if
            // Windows advertises another preferred, six-rate output.
            auto both=blank();
            for(auto& probe:both) {
                if(probe.sampleRateHz==sourceHz
                   ||probe.sampleRateHz==(sourceHz==48000?44100:48000))
                    probe.pcm16Supported=true;
            }
            const int alternative=sourceHz==48000?44100:48000;
            const auto exact=select_source_device_format_six_rate(
                *format.value(),alternative,both);
            QVERIFY(exact);
            QCOMPARE(exact.value()->sampleRateHz,sourceHz);
            QVERIFY(!exact.value()->srcApplied);
            // Fail closed for an endpoint that advertises a rate but
            // actually supports neither of our explicit sample encodings.
            const auto refused=select_source_device_format_six_rate(
                *format.value(),48000,blank());
            QVERIFY(!refused);
            QCOMPARE(refused.error()->code(),
                core::ErrorCode::UnsupportedOperation);
        }
    }
    QCOMPARE(cases,std::size_t{144});
    const auto s192=*core::SampleRate::create(192000).value();
    const auto hi=audio::AudioFormat::create(s192,audio::ChannelLayout::STEREO_LR);
    QVERIFY(hi);
    auto fallback=blank();
    fallback[3].pcm16Supported=true; // Only 96k, preferred 44.1 unsupported.
    const auto chosen=select_source_device_format_six_rate(
        *hi.value(),44100,fallback);
    QVERIFY(chosen);
    QCOMPARE(chosen.value()->sampleRateHz,96000);
    QVERIFY(chosen.value()->srcApplied);
    auto swapped=fallback;
    std::swap(swapped[0],swapped[1]);
    const auto invalid=select_source_device_format_six_rate(
        *hi.value(),44100,swapped);
    QVERIFY(!invalid);
    QCOMPARE(invalid.error()->code(),core::ErrorCode::InvalidArgument);
    // An unadvertised preferred rate is NOT permission to invent hardware.
    const auto chosenDespiteUnknownPreference=select_source_device_format_six_rate(
        *hi.value(),384000,fallback);
    QVERIFY(chosenDespiteUnknownPreference);
    QCOMPARE(chosenDespiteUnknownPreference.value()->sampleRateHz,96000);
}

void PlaybackSupportTest::formatSelectionIsDeterministic()
{
    auto rate = core::SampleRate::create(48000);
    QVERIFY(rate);
    auto format = audio::AudioFormat::create(
        *rate.value(), audio::ChannelLayout::STEREO_LR);
    QVERIFY(format);

    auto both = platform::windows::internal::select_device_format(
        *format.value(), true, true, true, true);
    QVERIFY(both);
    QCOMPARE(both.value()->sampleFormat, DeviceSampleFormat::IEEE_F32);
    QCOMPARE(both.value()->sampleRateHz, 48000);
    QCOMPARE(both.value()->channelCount, std::size_t{2});
    QVERIFY(!both.value()->srcApplied);

    auto fallback = platform::windows::internal::select_device_format(
        *format.value(), false, true, true, true);
    QVERIFY(fallback);
    QCOMPARE(fallback.value()->sampleFormat, DeviceSampleFormat::PCM_S16);
    QVERIFY(!fallback.value()->srcApplied);

    auto pairedFloat = platform::windows::internal::select_device_format(
        *format.value(), false, false, true, true);
    QVERIFY(pairedFloat);
    QCOMPARE(pairedFloat.value()->sampleFormat, DeviceSampleFormat::IEEE_F32);
    QCOMPARE(pairedFloat.value()->sampleRateHz, 44'100);
    QVERIFY(pairedFloat.value()->srcApplied);

    auto pairedPcm = platform::windows::internal::select_device_format(
        *format.value(), false, false, false, true);
    QVERIFY(pairedPcm);
    QCOMPARE(pairedPcm.value()->sampleFormat, DeviceSampleFormat::PCM_S16);
    QVERIFY(pairedPcm.value()->srcApplied);

    // New six-rate preferred-device capability is SOURCE audition only:
    // an exact 48 kHz sink still wins; 192 kHz MASTER is never retargeted.
    auto hiPreferred=platform::windows::internal::select_device_format(
        *format.value(),false,false,true,true,192000);
    QVERIFY(hiPreferred);
    QCOMPARE(hiPreferred.value()->sampleRateHz,192000);
    QVERIFY(hiPreferred.value()->srcApplied);
    auto exactPreferred=platform::windows::internal::select_device_format(
        *format.value(),true,true,true,true,192000);
    QVERIFY(exactPreferred);
    QCOMPARE(exactPreferred.value()->sampleRateHz,48000);
    QVERIFY(!exactPreferred.value()->srcApplied);
    for(const int invalid:{32000,384000}) {
        auto refused=platform::windows::internal::select_device_format(
            *format.value(),false,false,true,true,invalid);
        QVERIFY(!refused);
    }
    auto unsupported = platform::windows::internal::select_device_format(
        *format.value(), false, false, false, false);
    QVERIFY(!unsupported);
    QCOMPARE(unsupported.error()->code(), core::ErrorCode::UnsupportedOperation);
}


void PlaybackSupportTest::terminalOutputCandidateNoSecondSrcAndLiveWitnessFailClosed()
{
    // Internal ONLY: output already materialized at device rate.
    // Its numeric control coordinates are OUTPUT frames until an external
    // verified source↔output frame-map is explicitly supplied.
    const auto rate=*core::SampleRate::create(48000).value();
    auto format=audio::AudioFormat::create(
        rate,audio::ChannelLayout::STEREO_LR);
    QVERIFY(format);
    auto pcm=audio::AudioBuffer::create(
        *format.value(),audio::FrameDomainId::OUTPUT_RATE,
        core::FrameIndex{0},frame_count(480));
    QVERIFY(pcm);
    for(std::size_t ch=0;ch<2;++ch) {
        auto lane=pcm.value()->mutable_view().channel(ch);
        QVERIFY(lane);
        for(std::int64_t i=0;i<480;++i)
            (*lane.value())[static_cast<std::size_t>(i)]
                =(ch==0?1.0:-1.0)*static_cast<double>(i)/32768.0;
    }
    auto owner=std::make_shared<int>(17);
    {
        PlaybackEngine engine;
        auto sink=std::make_unique<FakeOutput>(64U,4U);
        QVERIFY(!engine.install_pcm_candidate(
            pcm.value()->view(),std::move(sink),
            DeviceSampleFormat::PCM_S16,std::nullopt,owner,
            core::RealizationId{17}));
        QCOMPARE(engine.snapshot().value()->state,
                 core::PlaybackState::NO_SOURCE);
    }
    {
        PlaybackEngine engine;
        auto sink=std::make_unique<FakeOutput>(64U,4U);
        QVERIFY(!engine.install_terminal_output_pcm_candidate(
            pcm.value()->view(),std::move(sink),
            DeviceSampleFormat::PCM_S16,owner,
            core::RealizationId{17},
            *core::SampleRate::create(44100).value()));
    }
    {
        PlaybackEngine engine;
        auto sink=std::make_unique<FakeOutput>(64U,4U);
        QVERIFY(!engine.install_terminal_output_pcm_candidate(
            pcm.value()->view(),std::move(sink),
            DeviceSampleFormat::PCM_S16,
            std::shared_ptr<const void>{},core::RealizationId{17},rate));
    }
    PlaybackEngine engine;
    auto sink=std::make_unique<FakeOutput>(64U,4U);
    auto* observed=sink.get();
    QVERIFY(engine.install_terminal_output_pcm_candidate(
        pcm.value()->view(),std::move(sink),DeviceSampleFormat::PCM_S16,
        owner,core::RealizationId{901},rate));
    QCOMPARE(engine.snapshot().value()->duration->value(),
             std::int64_t{480});
    QCOMPARE(engine.snapshot().value()->audibleRealization.realizationId,
             std::optional{core::RealizationId{901}});
    auto historicSource=make_buffer(
        48000,audio::ChannelLayout::STEREO_LR,480);
    QVERIFY(!engine.handoff_pcm(
        historicSource.view(),owner,core::RealizationId{902}));
    QCOMPARE(engine.snapshot().value()->audibleRealization.realizationId,
             std::optional{core::RealizationId{901}});

    const auto loop=*core::FrameRange::create(
        core::FrameIndex{11},core::FrameIndex{22}).value();
    QVERIFY(engine.set_loop(loop));
    for(const auto seekFrame:{5,11,17,22,30}) {
        QVERIFY(engine.seek(core::FrameIndex{seekFrame}));
        QCOMPARE(engine.snapshot().value()->position.value(),
                 std::int64_t{seekFrame});
        QVERIFY(engine.play());
        QVERIFY(observed->queue().size()>=4U);
        QCOMPARE(read_i16(observed->queue(),0U),
                 static_cast<std::int16_t>(seekFrame));
        // A loop remains explicitly unproven even though the terminal
        // now retains a real output-consumed ledger. No LIVE TP is granted.
        QCOMPARE(engine.c2_processed_coverage_probe().reason,
                 platform::windows::internal::C2CoverageProbeReason
                     ::UNPROVEN_LOOP);
        QVERIFY(engine.stop());
    }
    QVERIFY(engine.clear());
    QCOMPARE(engine.snapshot().value()->state,core::PlaybackState::NO_SOURCE);
}


void PlaybackSupportTest::c2D20TerminalSinkConsumedExactOwnerAndNegativeEpochs()
{
    using Reason = platform::windows::internal::C2CoverageProbeReason;
    using Kind = platform::windows::internal::C2ConsumedSliceKind;
    const auto rate = *core::SampleRate::create(48'000).value();
    auto format = audio::AudioFormat::create(
        rate, audio::ChannelLayout::STEREO_LR);
    QVERIFY(format);
    auto pcm = audio::AudioBuffer::create(
        *format.value(), audio::FrameDomainId::OUTPUT_RATE,
        core::FrameIndex{0}, frame_count(480));
    QVERIFY(pcm);
    PlaybackEngine engine;
    auto output = std::make_unique<FakeOutput>(480U * 4U, 4U);
    auto* sink = output.get();
    const auto owner = std::make_shared<int>(20);
    QVERIFY(engine.install_terminal_output_pcm_candidate(
        pcm.value()->view(), std::move(output), DeviceSampleFormat::PCM_S16,
        owner, core::RealizationId{9020}, rate));
    // Installation and enqueuing are NOT evidence of consumption.
    QVERIFY(engine.play());
    const auto before = engine.c2_consumed_prefix();
    QCOMPARE(before.processedWatermarkExclusive, std::int64_t{0});
    QVERIFY(!before.partitionRepresented);
    QVERIFY(!before.certifiedForLiveTruePeak);

    sink->set_processed_frames(100);
    const auto consumed = engine.c2_consumed_prefix();
    QCOMPARE(consumed.processedWatermarkExclusive, std::int64_t{100});
    QVERIFY(consumed.partitionRepresented);
    QCOMPARE(consumed.size, std::size_t{1});
    QCOMPARE(consumed.view().front().kind, Kind::SOURCE_CANDIDATE_NOT_QUALIFIED);
    QCOMPARE(consumed.view().front().sourceBegin, std::optional<std::int64_t>{0});
    QCOMPARE(consumed.view().front().sourceEnd, std::optional<std::int64_t>{100});
    QCOMPARE(consumed.view().front().realizationId,
             std::optional{core::RealizationId{9020}});
    QVERIFY(consumed.view().front().handoffPureNewProven);
    QVERIFY(!consumed.certifiedForLiveTruePeak);
    // The actual Windows worker projection must preserve the same
    // OUTPUT_RATE chronology. A prefix produced by this service is still
    // NOT a certified LIVE True Peak measurement.
    const auto projected=platform::windows::internal::project_c2_prefix(consumed);
    QCOMPARE(projected.generation,consumed.generation);
    QCOMPARE(projected.processedWatermarkExclusive,std::int64_t{100});
    QVERIFY(projected.partitionRepresented);
    QCOMPARE(projected.count,std::size_t{1});
    QCOMPARE(projected.slices[0].kind,
             platform::windows::WindowsConsumedSliceKind::SOURCE_CANDIDATE_NOT_QUALIFIED);
    QCOMPARE(projected.slices[0].realizationId,
             std::optional{core::RealizationId{9020}});
    QCOMPARE(projected.slices[0].sourceBegin,std::optional<std::int64_t>{0});
    QCOMPARE(projected.slices[0].sourceEnd,std::optional<std::int64_t>{100});
    QVERIFY(projected.slices[0].handoffPureNewProven);
    QVERIFY(!projected.certifiedForLiveTruePeak);
    QVERIFY(!projected.srcRealizationId);
    // A real suspended sink retains exactly the proven previously
    // consumed watermark, never advances from merely enqueued bytes.
    QVERIFY(engine.pause());
    const auto pausedPrefix=engine.c2_consumed_prefix();
    QCOMPARE(pausedPrefix.generation,consumed.generation);
    QCOMPARE(pausedPrefix.processedWatermarkExclusive,
             consumed.processedWatermarkExclusive);
    QVERIFY(pausedPrefix.partitionRepresented);
    QCOMPARE(pausedPrefix.size,consumed.size);
    QCOMPARE(pausedPrefix.view().front().realizationId,
             std::optional{core::RealizationId{9020}});
    QCOMPARE(pausedPrefix.view().front().sourceEnd,
             std::optional<std::int64_t>{100});
    QVERIFY(!pausedPrefix.certifiedForLiveTruePeak);
    QCOMPARE(engine.c2_processed_coverage_probe().reason,
             Reason::MISSING_CHRONOLOGICAL_LEDGER);
    QVERIFY(!engine.c2_processed_coverage_probe().completeThroughWatermark);

    // A fabricated sink clock beyond generated bytes may never inherit
    // the previous owner or a complete consumed interval.
    sink->set_processed_frames(5000);
    const auto ahead = engine.c2_consumed_prefix();
    QCOMPARE(ahead.reason, Reason::CLOCK_AHEAD_OF_GENERATED);
    QCOMPARE(ahead.size, std::size_t{0});
    QVERIFY(!ahead.partitionRepresented);

    // STOP / SEEK create a new generation. The old proof cannot be
    // resurrected even when this same immutable terminal owner is reused.
    const auto previousGeneration = consumed.generation;
    QVERIFY(engine.stop());
    QCOMPARE(engine.c2_consumed_prefix(previousGeneration).reason,
             Reason::STALE_GENERATION);
    QVERIFY(engine.seek(core::FrameIndex{50}));
    QVERIFY(engine.play());
    sink->set_processed_frames(16);
    const auto sought = engine.c2_consumed_prefix();
    QVERIFY(sought.generation != previousGeneration);
    QVERIFY(sought.partitionRepresented);
    QCOMPARE(sought.size, std::size_t{1});
    QCOMPARE(sought.view().front().sourceBegin,
             std::optional<std::int64_t>{50});
    QCOMPARE(sought.view().front().sourceEnd,
             std::optional<std::int64_t>{66});
    QCOMPARE(sought.view().front().realizationId,
             std::optional{core::RealizationId{9020}});
    QVERIFY(sought.view().front().handoffPureNewProven);

    // Tiny loops fail closed: no alleged contiguous TP/GR FIR history.
    QVERIFY(engine.stop());
    const auto shortLoop = *core::FrameRange::create(
        core::FrameIndex{11}, core::FrameIndex{22}).value();
    QVERIFY(engine.set_loop(shortLoop));
    QVERIFY(engine.seek(core::FrameIndex{11}));
    QVERIFY(engine.play());
    sink->set_processed_frames(4);
    const auto looping = engine.c2_consumed_prefix();
    QVERIFY(looping.partitionRepresented);
    QCOMPARE(looping.size, std::size_t{1});
    QCOMPARE(looping.view().front().kind, Kind::GAP_UNPROVEN);
    QCOMPARE(looping.view().front().reason, Reason::UNPROVEN_LOOP);
    QVERIFY(!looping.certifiedForLiveTruePeak);
    const auto loopProjection=
        platform::windows::internal::project_c2_prefix(looping);
    QCOMPARE(loopProjection.count,std::size_t{1});
    QCOMPARE(loopProjection.slices[0].kind,
             platform::windows::WindowsConsumedSliceKind::GAP_UNPROVEN);
    QCOMPARE(loopProjection.slices[0].reason,
             platform::windows::WindowsConsumedGapReason::UNPROVEN_LOOP);
    QVERIFY(!loopProjection.certifiedForLiveTruePeak);
}

void PlaybackSupportTest::adaptedTimelineUsesAbsoluteRateMapping()
{
    std::vector<std::int64_t> codes;
    codes.reserve(441U * 2U);
    for (std::int64_t frame = 0; frame < 441; ++frame) {
        codes.push_back(frame % 100);
        codes.push_back(-(frame % 100));
    }
    auto inputRate = core::SampleRate::create(44'100);
    auto outputRate = core::SampleRate::create(48'000);
    QVERIFY(inputRate);
    QVERIFY(outputRate);
    auto converter = audio::PlaybackSampleRateAdapter::create(
        audio::PlaybackRateSpec{
            *inputRate.value(),
            *outputRate.value(),
            audio::ChannelLayout::STEREO_LR,
            frame_count(441),
        });
    QVERIFY(converter);

    PlaybackEngine engine;
    auto output = std::make_unique<FakeOutput>(64U * 1024U, 4U);
    auto* observed = output.get();
    QVERIFY(engine.install_candidate(
        open_pcm16_stereo(codes, std::make_shared<ReaderControl>(), 44'100U),
        std::move(output),
        DeviceSampleFormat::PCM_S16,
        std::move(*converter.value())));
    QVERIFY(engine.play());
    observed->set_processed_frames(160);
    engine.tick();
    auto snapshot = engine.snapshot();
    QVERIFY(snapshot);
    QCOMPARE(snapshot.value()->position.value(), std::int64_t{147});
    QCOMPARE(snapshot.value()->duration->value(), std::int64_t{441});

    QVERIFY(engine.seek(core::FrameIndex{220}));
    QCOMPARE(engine.snapshot().value()->position.value(), std::int64_t{220});
    QVERIFY(engine.stop());
}

void PlaybackSupportTest::explicitSeekLoopStateMatrix()
{
    constexpr std::int64_t duration = 400;
    const auto loop = *core::FrameRange::create(
        core::FrameIndex{100}, core::FrameIndex{200}).value();
    const std::array targets{
        std::int64_t{50},
        std::int64_t{100},
        std::int64_t{150},
        std::int64_t{199},
        std::int64_t{200},
        std::int64_t{250},
        duration,
    };
    const std::array states{
        core::PlaybackState::STOPPED,
        core::PlaybackState::PAUSED,
        core::PlaybackState::PLAYING,
    };
    const std::array sampleRates{44'100U, 48'000U};

    for (const auto sampleRate : sampleRates) {
        for (const auto initialState : states) {
            for (const auto target : targets) {
                PlaybackEngine engine;
                auto output = std::make_unique<FakeOutput>(16U, 4U);
                auto* observed = output.get();
                QVERIFY(engine.install_candidate(
                    open_pcm16_stereo(
                        indexed_stereo_codes(duration),
                        std::make_shared<ReaderControl>(),
                        sampleRate),
                    std::move(output),
                    DeviceSampleFormat::PCM_S16));
                QVERIFY(engine.set_loop(loop));
                if (initialState == core::PlaybackState::PAUSED) {
                    QVERIFY(engine.play());
                    QVERIFY(engine.pause());
                } else if (initialState == core::PlaybackState::PLAYING) {
                    QVERIFY(engine.play());
                }

                const auto historyBefore = observed->history().size();
                QVERIFY(engine.seek(core::FrameIndex{target}));
                const auto immediate = engine.snapshot();
                QVERIFY(immediate);
                const auto expectedState =
                    initialState == core::PlaybackState::PLAYING
                        && target == duration
                    ? core::PlaybackState::STOPPED
                    : initialState;
                QCOMPARE(immediate.value()->state, expectedState);
                QCOMPARE(immediate.value()->position.value(), target);
                QCOMPARE(immediate.value()->loop, std::optional{loop});

                engine.tick();
                const auto withoutProgress = engine.snapshot();
                QVERIFY(withoutProgress);
                QCOMPARE(withoutProgress.value()->position.value(), target);
                QCOMPARE(withoutProgress.value()->loop, std::optional{loop});

                if (initialState == core::PlaybackState::PLAYING
                    && target < duration) {
                    QVERIFY(observed->history().size() >= historyBefore + 4U);
                    QCOMPARE(
                        read_i16(observed->history(), historyBefore),
                        static_cast<std::int16_t>(target));
                    QVERIFY(observed->queue().size() >= 4U);
                    QCOMPARE(
                        read_i16(observed->queue(), 0U),
                        static_cast<std::int16_t>(target));
                }
            }
        }
    }
}

void PlaybackSupportTest::explicitSeekLoopTraversalEofAndSrcIdentity()
{
    const auto smallLoop = *core::FrameRange::create(
        core::FrameIndex{4}, core::FrameIndex{8}).value();
    const auto codes = indexed_stereo_codes(16);

    const auto verifyStart = [&](std::int64_t target,
                                 const std::array<std::int16_t, 4>& expected) {
        PlaybackEngine engine;
        auto output = std::make_unique<FakeOutput>(16U, 4U);
        auto* observed = output.get();
        QVERIFY(engine.install_candidate(
            open_pcm16_stereo(codes),
            std::move(output),
            DeviceSampleFormat::PCM_S16));
        QVERIFY(engine.set_loop(smallLoop));
        QVERIFY(engine.seek(core::FrameIndex{target}));
        QVERIFY(engine.play());
        QCOMPARE(engine.snapshot().value()->position.value(), target);
        for (std::size_t index = 0; index < expected.size(); ++index) {
            QCOMPARE(
                read_i16(observed->history(), index * 4U),
                expected[index]);
        }
    };
    verifyStart(2, {2, 3, 4, 5});
    verifyStart(6, {6, 7, 4, 5});
    verifyStart(8, {8, 9, 10, 11});
    verifyStart(10, {10, 11, 12, 13});

    PlaybackEngine endBoundaryLoop;
    auto endBoundaryOutput = std::make_unique<FakeOutput>(16U, 4U);
    auto* observedEndBoundary = endBoundaryOutput.get();
    QVERIFY(endBoundaryLoop.install_candidate(
        open_pcm16_stereo(codes),
        std::move(endBoundaryOutput),
        DeviceSampleFormat::PCM_S16));
    const auto loopEndingAtEof = *core::FrameRange::create(
        core::FrameIndex{12}, core::FrameIndex{16}).value();
    QVERIFY(endBoundaryLoop.set_loop(loopEndingAtEof));
    QVERIFY(endBoundaryLoop.seek(core::FrameIndex{14}));
    QVERIFY(endBoundaryLoop.play());
    const std::array<std::int16_t, 4> endBoundaryFrames{14, 15, 12, 13};
    for (std::size_t index = 0; index < endBoundaryFrames.size(); ++index) {
        QCOMPARE(
            read_i16(observedEndBoundary->history(), index * 4U),
            endBoundaryFrames[index]);
    }
    observedEndBoundary->consume_all();
    endBoundaryLoop.tick();
    QCOMPARE(
        endBoundaryLoop.snapshot().value()->state,
        core::PlaybackState::PLAYING);
    QCOMPARE(
        endBoundaryLoop.snapshot().value()->position.value(),
        std::int64_t{14});
    QCOMPARE(
        endBoundaryLoop.snapshot().value()->loop,
        std::optional{loopEndingAtEof});

    PlaybackEngine traversal;
    auto traversalOutput = std::make_unique<FakeOutput>(16U, 4U);
    auto* observedTraversal = traversalOutput.get();
    QVERIFY(traversal.install_candidate(
        open_pcm16_stereo(codes),
        std::move(traversalOutput),
        DeviceSampleFormat::PCM_S16));
    QVERIFY(traversal.set_loop(smallLoop));
    QVERIFY(traversal.seek(core::FrameIndex{2}));
    QVERIFY(traversal.play());
    observedTraversal->consume_all();
    traversal.tick();
    QCOMPARE(traversal.snapshot().value()->position.value(), std::int64_t{6});
    const std::array<std::int16_t, 4> wrapped{6, 7, 4, 5};
    for (std::size_t index = 0; index < wrapped.size(); ++index) {
        QCOMPARE(
            read_i16(observedTraversal->history(), 16U + index * 4U),
            wrapped[index]);
    }
    QVERIFY(traversal.pause());
    const auto pausedPosition = traversal.snapshot().value()->position;
    QVERIFY(traversal.play());
    QCOMPARE(traversal.snapshot().value()->position, pausedPosition);

    PlaybackEngine eof;
    auto eofOutput = std::make_unique<FakeOutput>(64U, 4U);
    auto* observedEof = eofOutput.get();
    QVERIFY(eof.install_candidate(
        open_pcm16_stereo(codes),
        std::move(eofOutput),
        DeviceSampleFormat::PCM_S16));
    QVERIFY(eof.set_loop(smallLoop));
    QVERIFY(eof.seek(core::FrameIndex{10}));
    QVERIFY(eof.play());
    observedEof->consume_all();
    eof.tick();
    const auto ended = eof.snapshot();
    QVERIFY(ended);
    QCOMPARE(ended.value()->state, core::PlaybackState::STOPPED);
    QCOMPARE(ended.value()->position.value(), std::int64_t{16});
    QCOMPARE(ended.value()->loop, std::optional{smallLoop});
    QVERIFY(eof.play());
    QCOMPARE(eof.snapshot().value()->state, core::PlaybackState::PLAYING);
    QCOMPARE(eof.snapshot().value()->position.value(), std::int64_t{0});
    QCOMPARE(eof.snapshot().value()->loop, std::optional{smallLoop});
    QVERIFY(eof.stop());
    QCOMPARE(eof.snapshot().value()->position.value(), std::int64_t{0});
    QCOMPARE(eof.snapshot().value()->loop, std::optional{smallLoop});

    const auto verifyAdapted = [](std::uint32_t inputRateValue,
                                  std::uint32_t outputRateValue) {
        constexpr std::int64_t sourceFrames = 480;
        const auto runCase = [&](core::FrameRange loop,
                                 std::int64_t target,
                                 core::PlaybackState expectedState,
                                 std::int64_t expectedPosition) {
            const auto inputRate = core::SampleRate::create(inputRateValue);
            const auto outputRate = core::SampleRate::create(outputRateValue);
            QVERIFY(inputRate && outputRate);
            auto converter = audio::PlaybackSampleRateAdapter::create(
                audio::PlaybackRateSpec{
                    *inputRate.value(),
                    *outputRate.value(),
                    audio::ChannelLayout::STEREO_LR,
                    frame_count(sourceFrames),
                });
            QVERIFY(converter);
            const auto mappedStart = converter.value()->map_input_frame_to_output(
                core::FrameIndex{target});
            const auto sourceBoundary = target < loop.end().value()
                ? loop.end().value() : sourceFrames;
            const auto mappedBoundary = converter.value()->map_input_frame_to_output(
                core::FrameIndex{sourceBoundary});
            QVERIFY(mappedStart && mappedBoundary);
            const auto outputFrames = mappedBoundary.value()->value()
                - mappedStart.value()->value();
            QVERIFY(outputFrames > 0);

            PlaybackEngine engine;
            auto output = std::make_unique<FakeOutput>(
                static_cast<std::size_t>(outputFrames) * 4U, 4U);
            auto* observed = output.get();
            QVERIFY(engine.install_candidate(
                open_pcm16_stereo(
                    indexed_stereo_codes(sourceFrames),
                    std::make_shared<ReaderControl>(),
                    inputRateValue),
                std::move(output),
                DeviceSampleFormat::PCM_S16,
                std::move(*converter.value())));
            QVERIFY(engine.set_loop(loop));
            QVERIFY(engine.seek(core::FrameIndex{target}));
            QVERIFY(engine.play());
            QCOMPARE(engine.snapshot().value()->position.value(), target);
            QCOMPARE(engine.snapshot().value()->loop, std::optional{loop});
            observed->consume_all();
            engine.tick();
            QCOMPARE(engine.snapshot().value()->state, expectedState);
            QCOMPARE(
                engine.snapshot().value()->position.value(), expectedPosition);
            QCOMPARE(engine.snapshot().value()->loop, std::optional{loop});
        };

        const auto middleLoop = *core::FrameRange::create(
            core::FrameIndex{100}, core::FrameIndex{200}).value();
        runCase(middleLoop, 50, core::PlaybackState::PLAYING, 100);
        runCase(middleLoop, 150, core::PlaybackState::PLAYING, 100);
        runCase(middleLoop, 200, core::PlaybackState::STOPPED, sourceFrames);
        runCase(middleLoop, 250, core::PlaybackState::STOPPED, sourceFrames);

        const auto eofLoop = *core::FrameRange::create(
            core::FrameIndex{400}, core::FrameIndex{sourceFrames}).value();
        runCase(eofLoop, 450, core::PlaybackState::PLAYING, 400);
    };
    verifyAdapted(44'100U, 48'000U);
    verifyAdapted(48'000U, 44'100U);
}

void PlaybackSupportTest::loopCommandIsPositionNeutralAcrossStates()
{
    constexpr std::int64_t duration = 400;
    const auto loop = *core::FrameRange::create(
        core::FrameIndex{100}, core::FrameIndex{200}).value();
    const std::array states{
        core::PlaybackState::STOPPED,
        core::PlaybackState::PAUSED,
        core::PlaybackState::PLAYING,
    };
    const std::array positions{
        std::int64_t{50}, std::int64_t{150},
        std::int64_t{200}, std::int64_t{250}};

    for (const auto requestedState : states) {
        for (const auto position : positions) {
            PlaybackEngine engine;
            auto output = std::make_unique<FakeOutput>(16U, 4U);
            auto* observed = output.get();
            QVERIFY(engine.install_candidate(
                open_pcm16_stereo(indexed_stereo_codes(duration)),
                std::move(output),
                DeviceSampleFormat::PCM_S16));
            QVERIFY(engine.seek(core::FrameIndex{position}));
            if (requestedState == core::PlaybackState::PAUSED) {
                QVERIFY(engine.play());
                QVERIFY(engine.pause());
            } else if (requestedState == core::PlaybackState::PLAYING) {
                QVERIFY(engine.play());
            }
            QVERIFY(engine.set_loop(loop));
            const auto armed = engine.snapshot();
            QVERIFY(armed);
            QCOMPARE(armed.value()->state, requestedState);
            QCOMPARE(armed.value()->position.value(), position);
            QCOMPARE(armed.value()->loop, std::optional{loop});
            QVERIFY(!engine.seek(core::FrameIndex{-1}));
            const auto afterInvalidSeek = engine.snapshot();
            QCOMPARE(afterInvalidSeek.value()->state, armed.value()->state);
            QCOMPARE(afterInvalidSeek.value()->position, armed.value()->position);
            QCOMPARE(afterInvalidSeek.value()->loop, armed.value()->loop);
            const auto invalidLoop = *core::FrameRange::create(
                core::FrameIndex{50}, core::FrameIndex{duration + 1}).value();
            QVERIFY(!engine.set_loop(invalidLoop));
            const auto afterInvalidLoop = engine.snapshot();
            QCOMPARE(afterInvalidLoop.value()->state, armed.value()->state);
            QCOMPARE(afterInvalidLoop.value()->position, armed.value()->position);
            QCOMPARE(afterInvalidLoop.value()->loop, armed.value()->loop);
            engine.tick();
            QCOMPARE(engine.snapshot().value()->position.value(), position);

            if (requestedState == core::PlaybackState::PLAYING) {
                QVERIFY(observed->queue().size() >= 4U);
                QCOMPARE(
                    read_i16(observed->queue(), 0U),
                    static_cast<std::int16_t>(position));
            } else if (requestedState == core::PlaybackState::PAUSED) {
                // PAUSED retains already queued PCM; restarting would drop
                // buffered samples and recreate the platform audio sink.
                QVERIFY(!observed->queue().empty());
                QCOMPARE(observed->startCalls, 1);
                QVERIFY(engine.play());
                QCOMPARE(observed->resumeCalls, 1);
                QCOMPARE(observed->startCalls, 1);
                QCOMPARE(engine.snapshot().value()->position.value(), position);
                QVERIFY(observed->queue().size() >= 4U);
                QCOMPARE(
                    read_i16(observed->queue(), 0U),
                    static_cast<std::int16_t>(position));
            }

            const auto beforeDisable = engine.snapshot().value()->position;
            QVERIFY(engine.set_loop(std::nullopt));
            QCOMPARE(engine.snapshot().value()->position, beforeDisable);
            QVERIFY(!engine.snapshot().value()->loop);
        }
    }
}

void PlaybackSupportTest::hotTogglePreservesQueuedPcmAndSink()
{
    // The scheduler may have generated PCM beyond the sink's bounded byte
    // queue. Toggle must preserve both enqueued and pending PCM, even after
    // those samples would have crossed the newly armed Loop boundary.
    constexpr std::int64_t duration = 240;
    constexpr std::size_t bytesPerFrame = 4U;
    PlaybackEngine engine;
    auto output = std::make_unique<FakeOutput>(16U * bytesPerFrame, bytesPerFrame);
    auto* observed = output.get();
    QVERIFY(engine.install_candidate(
        open_pcm16_stereo(indexed_stereo_codes(duration)),
        std::move(output), DeviceSampleFormat::PCM_S16));
    QVERIFY(engine.seek(core::FrameIndex{60}));
    QVERIFY(engine.play());
    const auto loop = *core::FrameRange::create(
        core::FrameIndex{40}, core::FrameIndex{80}).value();
    const int initialStarts = observed->startCalls;
    const int initialStops = observed->stopCalls;
    const auto originalHistory = observed->history();

    QVERIFY(engine.set_loop(loop));
    QCOMPARE(observed->startCalls, initialStarts);
    QCOMPARE(observed->stopCalls, initialStops);
    QCOMPARE(engine.snapshot().value()->state, core::PlaybackState::PLAYING);
    QCOMPARE(engine.snapshot().value()->position.value(), std::int64_t{60});
    QCOMPARE(observed->history(), originalHistory);
    // 180 pre-generated old frames remain first; only subsequent decoded
    // frames enter the new Loop. No PCM is flushed, skipped, or duplicated.
    constexpr std::size_t expectedFrames = 180U + 80U;
    for (int i = 0;
         i < 150 && observed->history().size() < expectedFrames * bytesPerFrame;
         ++i) {
        observed->consume_all();
        engine.tick();
    }
    QVERIFY(observed->history().size() >= expectedFrames * bytesPerFrame);
    const auto& history = observed->history();
    for (std::size_t frame = 0; frame < expectedFrames; ++frame) {
        const auto expected = frame < 180U
            ? static_cast<std::int16_t>(60 + frame)
            : static_cast<std::int16_t>(40 + ((frame - 180U) % 40U));
        QCOMPARE(read_i16(history, frame * bytesPerFrame), expected);
    }
    QCOMPARE(observed->startCalls, initialStarts);
    QCOMPARE(observed->stopCalls, initialStops);

    // Loop wrap telemetry reads the device counter directly, while the
    // snapshot's position_ is updated by the owner-thread tick. Simulate the
    // latter at each asserted audible instant (as the actual worker does).
    observed->set_processed_frames(179);
    engine.tick();
    QCOMPARE(engine.snapshot().value()->loopWrapCount, std::uint64_t{0});
    QCOMPARE(engine.snapshot().value()->position.value(), std::int64_t{239});
    observed->set_processed_frames(180);
    engine.tick();
    QCOMPARE(engine.snapshot().value()->loopWrapCount, std::uint64_t{0});
    QCOMPARE(engine.snapshot().value()->position.value(), std::int64_t{40});
    observed->set_processed_frames(220);
    engine.tick();
    QCOMPARE(engine.snapshot().value()->loopWrapCount, std::uint64_t{1});
    QCOMPARE(engine.snapshot().value()->position.value(), std::int64_t{40});

    // Already committed loop frames remain valid when disabling. Rapid
    // re-arming is allowed without any device restart or queue deletion.
    const auto queueBeforeDisable = observed->queue();
    QVERIFY(engine.set_loop(std::nullopt));
    QCOMPARE(observed->queue(), queueBeforeDisable);
    QCOMPARE(observed->startCalls, initialStarts);
    QCOMPARE(observed->stopCalls, initialStops);
    QVERIFY(engine.set_loop(loop));
    QVERIFY(engine.set_loop(std::nullopt));
    QCOMPARE(observed->startCalls, initialStarts);
    QCOMPARE(observed->stopCalls, initialStops);
    QCOMPARE(engine.snapshot().value()->traversalSerial, std::uint64_t{1});
    QCOMPARE(engine.snapshot().value()->seekSerial, std::uint64_t{1});

    // PAUSED toggles use the existing suspended sink and unchanged FIFO.
    QVERIFY(engine.pause());
    const auto pausedQueue = observed->queue();
    QVERIFY(engine.set_loop(loop));
    QCOMPARE(observed->queue(), pausedQueue);
    QCOMPARE(observed->startCalls, initialStarts);
    QCOMPARE(observed->stopCalls, initialStops);
    QVERIFY(engine.play());
    QCOMPARE(observed->resumeCalls, 1);
    QCOMPARE(observed->startCalls, initialStarts);
    QCOMPARE(observed->stopCalls, initialStops);

    // Reversing an uncommitted hot-toggle must also preserve the decoder
    // cursor, not just the sink. Otherwise ON/OFF can falsely jump to the
    // Loop start after an entirely prefetched Source.
    PlaybackEngine cancelled;
    auto cancelledOutput =
        std::make_unique<FakeOutput>(16U * bytesPerFrame, bytesPerFrame);
    auto* cancelledObserved = cancelledOutput.get();
    QVERIFY(cancelled.install_candidate(
        open_pcm16_stereo(indexed_stereo_codes(duration)),
        std::move(cancelledOutput), DeviceSampleFormat::PCM_S16));
    QVERIFY(cancelled.seek(core::FrameIndex{60}));
    QVERIFY(cancelled.play());
    const int cancelledStartBaseline = cancelledObserved->startCalls;
    const int cancelledStopBaseline = cancelledObserved->stopCalls;
    QVERIFY(cancelled.set_loop(loop));
    QVERIFY(cancelled.set_loop(std::nullopt));
    QCOMPARE(cancelledObserved->startCalls, cancelledStartBaseline);
    QCOMPARE(cancelledObserved->stopCalls, cancelledStopBaseline);
    for (int i = 0; i < 100
             && cancelled.snapshot().value()->state
                 == core::PlaybackState::PLAYING; ++i) {
        cancelledObserved->consume_all();
        cancelled.tick();
    }
    QCOMPARE(cancelled.snapshot().value()->state, core::PlaybackState::STOPPED);
    QCOMPARE(cancelledObserved->history().size(),
             static_cast<std::size_t>(duration - 60) * bytesPerFrame);
    QCOMPARE(read_i16(cancelledObserved->history(), 0U),
             static_cast<std::int16_t>(60));
}

void PlaybackSupportTest::hotTogglePreservesPendingHandoffProvenance()
{
    // A PCM handoff's earlier queued frames must retain their OLD identity
    // even when a subsequent Loop toggle changes the future decode policy.
    auto oldBuffer = make_buffer(48000, audio::ChannelLayout::STEREO_LR, 5000);
    auto newBuffer = make_buffer(48000, audio::ChannelLayout::STEREO_LR, 5000);
    constexpr core::RealizationId oldId{41};
    constexpr core::RealizationId newId{42};
    PlaybackEngine engine;
    auto output = std::make_unique<FakeOutput>(4096U, 4U);
    auto* observed = output.get();
    QVERIFY(engine.install_pcm_candidate(
        oldBuffer.view(), std::move(output),
        DeviceSampleFormat::PCM_S16, std::nullopt, nullptr, oldId));
    const auto loop = *core::FrameRange::create(
        core::FrameIndex{0}, core::FrameIndex{3000}).value();
    QVERIFY(engine.set_loop(loop));
    QVERIFY(engine.play());
    QVERIFY(engine.handoff_pcm(newBuffer.view(), nullptr, newId));
    const auto before = engine.snapshot().value()->audibleRealization;
    QCOMPARE(before.phase, core::AudibleHandoffPhase::OLD);
    QCOMPARE(before.realizationId, std::optional{oldId});
    const auto starts = observed->startCalls;
    const auto stops = observed->stopCalls;
    QVERIFY(engine.set_loop(std::nullopt));
    const auto after = engine.snapshot().value()->audibleRealization;
    QCOMPARE(after.phase, core::AudibleHandoffPhase::OLD);
    QCOMPARE(after.realizationId, std::optional{oldId});
    QCOMPARE(observed->startCalls, starts);
    QCOMPARE(observed->stopCalls, stops);
}

void PlaybackSupportTest::floatAndPcm16GoldenConversion()
{
    auto floatBuffer = make_buffer(
        48000, audio::ChannelLayout::STEREO_LR, 3);
    auto mutableFloat = floatBuffer.mutable_view();
    auto left = mutableFloat.channel(0);
    auto right = mutableFloat.channel(1);
    QVERIFY(left);
    QVERIFY(right);
    (*left.value())[0] = -0.0;
    (*left.value())[1] = 1.0;
    (*left.value())[2] = -1.0;
    (*right.value())[0] = 0.0;
    (*right.value())[1] = 0.5;
    (*right.value())[2] = -0.5;
    const std::array<std::uint64_t, 6> before{
        std::bit_cast<std::uint64_t>((*left.value())[0]),
        std::bit_cast<std::uint64_t>((*left.value())[1]),
        std::bit_cast<std::uint64_t>((*left.value())[2]),
        std::bit_cast<std::uint64_t>((*right.value())[0]),
        std::bit_cast<std::uint64_t>((*right.value())[1]),
        std::bit_cast<std::uint64_t>((*right.value())[2]),
    };

    auto floatBytes = platform::windows::internal::encode_device_block(
        floatBuffer.view(), DeviceSampleFormat::IEEE_F32);
    QVERIFY(floatBytes);
    const std::array<std::uint32_t, 6> expected{
        0x80000000U, 0x00000000U,
        0x3f800000U, 0x3f000000U,
        0xbf800000U, 0xbf000000U,
    };
    QCOMPARE(floatBytes.value()->size(), expected.size() * sizeof(std::uint32_t));
    for (std::size_t index = 0; index < expected.size(); ++index) {
        const auto offset = index * 4U;
        const std::uint32_t actual =
            static_cast<std::uint32_t>(
                std::to_integer<std::uint8_t>((*floatBytes.value())[offset]))
            | (static_cast<std::uint32_t>(
                   std::to_integer<std::uint8_t>((*floatBytes.value())[offset + 1U]))
                << 8U)
            | (static_cast<std::uint32_t>(
                   std::to_integer<std::uint8_t>((*floatBytes.value())[offset + 2U]))
                << 16U)
            | (static_cast<std::uint32_t>(
                   std::to_integer<std::uint8_t>((*floatBytes.value())[offset + 3U]))
                << 24U);
        QCOMPARE(actual, expected[index]);
    }
    QCOMPARE(
        std::bit_cast<std::uint64_t>((*left.value())[0]), before[0]);
    QCOMPARE(
        std::bit_cast<std::uint64_t>((*right.value())[0]), before[3]);

    auto pcmBuffer = make_buffer(48000, audio::ChannelLayout::MONO_C, 6);
    auto pcmPlane = pcmBuffer.mutable_view().channel(0);
    QVERIFY(pcmPlane);
    const std::array<double, 6> samples{
        -1.0,
        1.0,
        0.5 / 32768.0,
        1.5 / 32768.0,
        -0.5 / 32768.0,
        -1.5 / 32768.0,
    };
    std::copy(samples.begin(), samples.end(), pcmPlane.value()->begin());
    auto pcmBytes = platform::windows::internal::encode_device_block(
        pcmBuffer.view(), DeviceSampleFormat::PCM_S16);
    QVERIFY(pcmBytes);
    const std::array<std::int16_t, 6> expectedPcm{
        -32768, 32767, 0, 2, 0, -2};
    for (std::size_t index = 0; index < expectedPcm.size(); ++index) {
        QCOMPARE(
            std::bit_cast<std::int16_t>(read_u16(*pcmBytes.value(), index * 2U)),
            expectedPcm[index]);
    }
}

// Selective recovery of the device SRC budget branch: exact encoding
// witness only, no unqualified host throughput threshold or physical claim.
void PlaybackSupportTest::deviceEncodingAllSixRatesMonoStereoAndFormats()
{
    constexpr std::array<int,6> rates{44100,48000,88200,96000,176400,192000};
    constexpr std::array<std::array<double,4>,2> samples{{
        {{-1.0,-0.5,0.5,1.0}},{{1.0,0.5,-0.5,-1.0}}}};
    constexpr std::array<std::array<std::int16_t,4>,2> signed16{{
        {{-32768,-16384,16384,32767}},{{32767,16384,-16384,-32768}}}};
    std::size_t verified=0;
    for(const auto layout:{audio::ChannelLayout::MONO_C,audio::ChannelLayout::STEREO_LR}){
        const std::size_t channels=layout==audio::ChannelLayout::MONO_C?1U:2U;
        for(const int rate:rates){
            auto owner=make_buffer(rate,layout,4);
            for(std::size_t ch=0;ch<channels;++ch){
                auto lane=owner.mutable_view().channel(ch);QVERIFY(lane);
                for(std::size_t frame=0;frame<4U;++frame)(*lane.value())[frame]=samples[ch][frame];
            }
            const auto floating=platform::windows::internal::encode_device_block(owner.view(),DeviceSampleFormat::IEEE_F32);
            const auto pcm=platform::windows::internal::encode_device_block(owner.view(),DeviceSampleFormat::PCM_S16);
            QVERIFY(floating&&pcm);
            QCOMPARE(floating.value()->size(),4U*channels*sizeof(float));
            QCOMPARE(pcm.value()->size(),4U*channels*sizeof(std::int16_t));
            for(std::size_t frame=0;frame<4U;++frame)
                for(std::size_t ch=0;ch<channels;++ch){
                    const auto pos=frame*channels+ch,offset=pos*sizeof(float);
                    const auto bits=static_cast<std::uint32_t>(read_u16(*floating.value(),offset))|
                        (static_cast<std::uint32_t>(read_u16(*floating.value(),offset+2U))<<16U);
                    QCOMPARE(bits,std::bit_cast<std::uint32_t>(static_cast<float>(samples[ch][frame])));
                    QCOMPARE(read_i16(*pcm.value(),pos*sizeof(std::int16_t)),signed16[ch][frame]);
                    const auto lane=owner.view().channel(ch);QVERIFY(lane);
                    QCOMPARE(std::bit_cast<std::uint64_t>((*lane.value())[frame]),
                        std::bit_cast<std::uint64_t>(samples[ch][frame]));
                }
            verified+=2U;
        }
    }
    QCOMPARE(verified,std::size_t{24});
    qInfo("M17_DEVICE_ENCODING=24_SIX_RATE_MONO_STEREO_F32_PCM16");
}

void PlaybackSupportTest::conversionFailuresAndChunkInvariance()
{
    auto buffer = make_buffer(44100, audio::ChannelLayout::MONO_C, 3);
    auto plane = buffer.mutable_view().channel(0);
    QVERIFY(plane);
    (*plane.value())[0] = -0.0;
    (*plane.value())[1] = 0.25;
    (*plane.value())[2] = -0.75;

    auto full = platform::windows::internal::encode_device_block(
        buffer.view(), DeviceSampleFormat::IEEE_F32);
    QVERIFY(full);
    auto first = buffer.view().subview(
        core::FrameIndex{0}, *core::FrameCount::create(1).value());
    auto tail = buffer.view().subview(
        core::FrameIndex{1}, *core::FrameCount::create(2).value());
    QVERIFY(first);
    QVERIFY(tail);
    auto firstBytes = platform::windows::internal::encode_device_block(
        *first.value(), DeviceSampleFormat::IEEE_F32);
    auto tailBytes = platform::windows::internal::encode_device_block(
        *tail.value(), DeviceSampleFormat::IEEE_F32);
    QVERIFY(firstBytes);
    QVERIFY(tailBytes);
    std::vector<std::byte> partitioned = *firstBytes.value();
    partitioned.insert(
        partitioned.end(), tailBytes.value()->begin(), tailBytes.value()->end());
    QCOMPARE(partitioned, *full.value());

    (*plane.value())[0] = 1.0001;
    auto clipped = platform::windows::internal::encode_device_block(
        buffer.view(), DeviceSampleFormat::PCM_S16);
    QVERIFY(!clipped);
    QCOMPARE(clipped.error()->code(), core::ErrorCode::InvalidAudioSample);

    (*plane.value())[0] = std::numeric_limits<double>::infinity();
    auto nonFinite = platform::windows::internal::encode_device_block(
        buffer.view(), DeviceSampleFormat::IEEE_F32);
    QVERIFY(!nonFinite);
    QCOMPARE(nonFinite.error()->code(), core::ErrorCode::InvalidAudioSample);

    (*plane.value())[0] = std::numeric_limits<double>::max();
    auto floatOverflow = platform::windows::internal::encode_device_block(
        buffer.view(), DeviceSampleFormat::IEEE_F32);
    QVERIFY(!floatOverflow);
    QCOMPARE(floatOverflow.error()->code(), core::ErrorCode::InvalidAudioSample);
}

void PlaybackSupportTest::stateMachineAndBoundedPump()
{
    PlaybackEngine engine;
    auto initial = engine.snapshot();
    QVERIFY(initial);
    QCOMPARE(initial.value()->state, core::PlaybackState::NO_SOURCE);
    QCOMPARE(initial.value()->position.value(), std::int64_t{0});
    QVERIFY(!initial.value()->duration);
    QVERIFY(!engine.play());
    QVERIFY(!engine.pause());
    QVERIFY(!engine.stop());
    QVERIFY(engine.clear());

    std::vector<std::int64_t> codes;
    codes.reserve(8192U);
    for (std::int64_t frame = 0; frame < 4096; ++frame) {
        codes.push_back(frame % 32768);
        codes.push_back(-(frame % 32768));
    }
    auto control = std::make_shared<ReaderControl>();
    auto output = std::make_unique<FakeOutput>(4096U, 4U);
    auto* observed = output.get();
    QVERIFY(engine.install_candidate(
        open_pcm16_stereo(codes, control),
        std::move(output),
        DeviceSampleFormat::PCM_S16));
    auto prepared = engine.snapshot();
    QVERIFY(prepared);
    QCOMPARE(prepared.value()->state, core::PlaybackState::STOPPED);
    QCOMPARE(prepared.value()->duration->value(), std::int64_t{4096});
    QVERIFY(engine.play());
    QVERIFY(observed->queued_bytes() <= 4096U);
    QVERIFY(observed->maximum_observed() <= 4096U);
    QVERIFY(control->largestReadRequest <= 1024U);
    QCOMPARE(observed->startCalls, 1);

    observed->set_processed_frames(100);
    engine.tick();
    auto playing = engine.snapshot();
    QVERIFY(playing);
    QCOMPARE(playing.value()->position.value(), std::int64_t{100});
    QVERIFY(engine.pause());
    QCOMPARE(observed->suspendCalls, 1);
    auto paused = engine.snapshot();
    QCOMPARE(paused.value()->state, core::PlaybackState::PAUSED);
    QVERIFY(engine.play());
    QCOMPARE(observed->resumeCalls, 1);
    QVERIFY(engine.stop());
    auto stopped = engine.snapshot();
    QCOMPARE(stopped.value()->state, core::PlaybackState::STOPPED);
    QCOMPARE(stopped.value()->position.value(), std::int64_t{0});
    QVERIFY(engine.seek(core::FrameIndex{10}));
    QCOMPARE(engine.snapshot().value()->position.value(), std::int64_t{10});
    QVERIFY(!engine.seek(core::FrameIndex{-1}));
    QCOMPARE(engine.snapshot().value()->position.value(), std::int64_t{10});

    auto loop = core::FrameRange::create(
        core::FrameIndex{10}, core::FrameIndex{11});
    QVERIFY(loop);
    QVERIFY(engine.set_loop(*loop.value()));
    QCOMPARE(engine.snapshot().value()->loop, std::optional{*loop.value()});
    QVERIFY(engine.set_loop(std::nullopt));
    QVERIFY(!engine.snapshot().value()->loop);
    QVERIFY(engine.clear());
    QCOMPARE(engine.snapshot().value()->state, core::PlaybackState::NO_SOURCE);
}

void PlaybackSupportTest::playbackRestartFailureNeverReportsPhantomPlaying()
{
    // A retry of Play while already PLAYING first retires the old
    // QAudioSink. If the new sink refuses to start, the renderer must
    // NEVER publish PLAYING against a physically stopped output.
    for (const auto startPaused : {false, true}) {
        PlaybackEngine engine;
        auto output=std::make_unique<FakeOutput>(4096U,4U);
        auto* sink=output.get();
        QVERIFY(engine.install_candidate(
            open_pcm16_stereo(indexed_stereo_codes(1024)),
            std::move(output),DeviceSampleFormat::PCM_S16));
        QVERIFY(engine.play());
        const auto initial=engine.snapshot();
        QVERIFY(initial);
        QCOMPARE(initial.value()->state,core::PlaybackState::PLAYING);
        QCOMPARE(initial.value()->traversalSerial,std::uint64_t{1});
        if(startPaused) {
            QVERIFY(engine.pause());
            QCOMPARE(engine.snapshot().value()->state,
                core::PlaybackState::PAUSED);
            // Force the fallback stop/start branch of play(), as Qt can
            // move the underlying device out of SuspendedState on loss.
            sink->clear_injected_error();
            QCOMPARE(sink->state(),OutputState::STOPPED);
        }
        sink->failNextStart=true;
        const auto rejected=engine.play();
        QVERIFY(!rejected);
        QCOMPARE(rejected.error()->code(),core::ErrorCode::IoFailure);
        const auto after=engine.snapshot();
        QVERIFY(after);
        QCOMPARE(after.value()->state,core::PlaybackState::STOPPED);
        QCOMPARE(sink->state(),OutputState::STOPPED);
        QCOMPARE(sink->queued_bytes(),std::size_t{0});
        QCOMPARE(after.value()->traversalSerial,std::uint64_t{1});
        // Failures must be recoverable without SOURCE reimport, a new
        // M17 Prepare or any fabricated RealizationId/seek history.
        QVERIFY(engine.play());
        const auto recovered=engine.snapshot();
        QVERIFY(recovered);
        QCOMPARE(recovered.value()->state,core::PlaybackState::PLAYING);
        QCOMPARE(recovered.value()->traversalSerial,std::uint64_t{2});
        QCOMPARE(sink->startCalls,3);
        QVERIFY(engine.stop());
    }

    // The same safety property applies when the source decoder or the
    // destination byte queue refuses PREFILL before QAudioSink::start().
    // The old active sink has already been stopped successfully.
    PlaybackEngine prefillEngine;
    auto prefillOutput=std::make_unique<FakeOutput>(4096U,4U);
    auto* prefillSink=prefillOutput.get();
    QVERIFY(prefillEngine.install_candidate(
        open_pcm16_stereo(indexed_stereo_codes(1024)),
        std::move(prefillOutput),DeviceSampleFormat::PCM_S16));
    QVERIFY(prefillEngine.play());
    prefillSink->failNextEnqueue=true;
    const auto prefillRefused=prefillEngine.play();
    QVERIFY(!prefillRefused);
    QCOMPARE(prefillRefused.error()->code(),core::ErrorCode::IoFailure);
    const auto prefillAfter=prefillEngine.snapshot();
    QVERIFY(prefillAfter);
    QCOMPARE(prefillAfter.value()->state,core::PlaybackState::STOPPED);
    QCOMPARE(prefillSink->state(),OutputState::STOPPED);
    QCOMPARE(prefillSink->queued_bytes(),std::size_t{0});
    QCOMPARE(prefillSink->startCalls,1);
    QVERIFY(prefillEngine.play());
    QCOMPARE(prefillEngine.snapshot().value()->state,
        core::PlaybackState::PLAYING);
    QCOMPARE(prefillSink->startCalls,2);
}

void PlaybackSupportTest::partialDeviceStartFailureNeverLeavesAudioActive()
{
    // Windows may accept the first queued bytes and fail the backend
    // before start() returns. The engine must STOP that partial sink:
    // returning an error or clearing the producer ring is not enough.
    for(const bool oldAlreadyPlaying : {false,true}) {
        PlaybackEngine engine;
        auto output=std::make_unique<FakeOutput>(4096U,4U);
        auto* sink=output.get();
        QVERIFY(engine.install_candidate(
            open_pcm16_stereo(indexed_stereo_codes(1024)),
            std::move(output),DeviceSampleFormat::PCM_S16));
        if(oldAlreadyPlaying)QVERIFY(engine.play());
        const auto startsBefore=sink->startCalls;
        const auto stopsBefore=sink->stopCalls;
        sink->failNextStartAfterActivation=true;
        const auto refused=engine.play();
        QVERIFY(!refused);
        QCOMPARE(refused.error()->code(),core::ErrorCode::IoFailure);
        QCOMPARE(sink->startCalls,startsBefore+1);
        QVERIFY(sink->stopCalls>=stopsBefore+2);
        QCOMPARE(sink->state(),OutputState::STOPPED);
        QCOMPARE(sink->queued_bytes(),std::size_t{0});
        const auto safe=engine.snapshot();
        QVERIFY(safe);
        QCOMPARE(safe.value()->state,core::PlaybackState::STOPPED);
        QVERIFY(engine.play());
        QCOMPARE(engine.snapshot().value()->state,
            core::PlaybackState::PLAYING);
        QVERIFY(engine.stop());
    }
}

void PlaybackSupportTest::stopRefusalNeverPublishesAudiblePlaybackState()
{
    // A Qt backend can refuse to STOP even though the controller has
    // already decided to retire the old audible clock. Test both a new
    // Play (which first stops the old sink) and an explicit Stop request.
    // Also test a DEVICE that refuses TWO successive retire attempts,
    // including the safety retry. Neither may publish usable M16 LIVE.
    std::size_t cases=0;
    // Exact device stop/recovery behavior must not depend on source clock
    // or 16-bit versus Float32 output. This is a 6 x 2 x 2 x 2 matrix.
    for(const std::uint32_t rateHz:std::array<std::uint32_t,6>{
            44100,48000,88200,96000,176400,192000}) {
      for(const auto deviceFormat:std::array<DeviceSampleFormat,2>{
              DeviceSampleFormat::PCM_S16,DeviceSampleFormat::IEEE_F32}) {
        for(const bool restart : {false,true}) {
          for(const int stopRefusals : {1,2}) {
            PlaybackEngine engine;
            const std::size_t bytesPerFrame=deviceFormat
                ==DeviceSampleFormat::IEEE_F32?8U:4U;
            auto output=std::make_unique<FakeOutput>(8192U,bytesPerFrame);
            auto* sink=output.get();
            QVERIFY(engine.install_candidate(
                open_pcm16_stereo(indexed_stereo_codes(1024),
                    std::make_shared<ReaderControl>(),rateHz),
                std::move(output),deviceFormat));
            QVERIFY(engine.play());
            QCOMPARE(sink->state(),OutputState::ACTIVE);
            const auto originalStartCalls=sink->startCalls;
            const auto stopCallsBefore=sink->stopCalls;
            sink->refusedStopCalls=stopRefusals;
            const auto rejected=restart?engine.play():engine.stop();
            QVERIFY(!rejected);
            QCOMPARE(rejected.error()->code(),core::ErrorCode::IoFailure);
            QVERIFY(sink->stopCalls>=stopCallsBefore+2);
            QCOMPARE(sink->refusedStopCalls,0);
            if(stopRefusals==1) {
                QCOMPARE(sink->state(),OutputState::STOPPED);
            } else {
                // Physical sink remains ACTIVE; even a later UI refresh
                // must not claim Play/PAUSED or a certified audible clock.
                QCOMPARE(sink->state(),OutputState::ACTIVE);
            }
            QCOMPARE(sink->queued_bytes(),std::size_t{0});
            const auto unsafe=engine.snapshot();
            QVERIFY(!unsafe);
            QCOMPARE(unsafe.error()->code(),core::ErrorCode::IoFailure);
            const auto forbidden=engine.play();
            QVERIFY(!forbidden);
            QCOMPARE(forbidden.error()->code(),core::ErrorCode::IoFailure);
            QCOMPARE(sink->startCalls,originalStartCalls);
            const auto coverage=engine.c2_processed_coverage_probe();
            QCOMPARE(coverage.reason,
                platform::windows::internal::
                    C2CoverageProbeReason::NOT_MONITORED);
            // After a new user-authorized Stop succeeds, the SOURCE is
            // still intact and another Play is allowed with a new clock.
            QVERIFY(engine.stop());
            QCOMPARE(sink->state(),OutputState::STOPPED);
            const auto reset=engine.snapshot();
            QVERIFY(reset);
            QCOMPARE(reset.value()->state,core::PlaybackState::STOPPED);
            QVERIFY(engine.play());
            QCOMPARE(engine.snapshot().value()->state,
                core::PlaybackState::PLAYING);
            QCOMPARE(sink->startCalls,originalStartCalls+1);
            QVERIFY(engine.stop());
            ++cases;
          }
        }
      }
    }
    QCOMPARE(cases,std::size_t{48});
}

void PlaybackSupportTest::pauseResumeBackendErrorsInvalidateAudibleClock()
{
    // A real Qt backend may mutate its sink state and THEN report a
    // failure from suspend()/resume(). The product must not advertise
    // a plausible PLAYING/PAUSED M16 LIVE state after such a fault.
    for(const bool onResume : {false,true}) {
        PlaybackEngine engine;
        auto output=std::make_unique<FakeOutput>(4096U,4U);
        auto* sink=output.get();
        QVERIFY(engine.install_candidate(
            open_pcm16_stereo(indexed_stereo_codes(1024)),
            std::move(output),DeviceSampleFormat::PCM_S16));
        QVERIFY(engine.play());
        if(onResume) {
            QVERIFY(engine.pause());
            sink->failNextResume=true;
        } else {
            sink->failNextSuspend=true;
        }
        const auto refused=onResume?engine.play():engine.pause();
        QVERIFY(!refused);
        QCOMPARE(refused.error()->code(),core::ErrorCode::IoFailure);
        QCOMPARE(sink->state(),OutputState::STOPPED);
        QCOMPARE(sink->queued_bytes(),std::size_t{0});
        // RuntimeError is sticky until a user-authorized Stop; even
        // a second Play click cannot revive an unproved backend owner.
        const auto unsafeSnapshot=engine.snapshot();
        QVERIFY(!unsafeSnapshot);
        QCOMPARE(unsafeSnapshot.error()->code(),core::ErrorCode::IoFailure);
        const auto coverage=engine.c2_processed_coverage_probe();
        QCOMPARE(coverage.reason,
            platform::windows::internal::C2CoverageProbeReason::NOT_MONITORED);
        QVERIFY(!engine.play());
        QVERIFY(engine.stop());
        const auto stopped=engine.snapshot();
        QVERIFY(stopped);
        QCOMPARE(stopped.value()->state,core::PlaybackState::STOPPED);
        QVERIFY(engine.play());
        QCOMPARE(engine.snapshot().value()->state,
            core::PlaybackState::PLAYING);
        QVERIFY(engine.stop());
    }
}

void PlaybackSupportTest::seamlessPcmHandoffCrossfadeAndStateMatrix()
{
    // Test 1: PLAYING replacement uses the deterministic future queued boundary,
    // not the stale/current cue, then emits a 15 ms complementary linear crossfade.
    constexpr std::int64_t totalFrames = 5000;
    constexpr std::size_t bytesPerFrame = 4U;
    constexpr std::size_t queuedCapacityFrames = 512U;
    constexpr std::size_t handoffBoundaryFrames = 1024U;
    constexpr std::size_t xfadeFrames48k = 720U;

    auto oldBuf = make_buffer(
        48000, audio::ChannelLayout::STEREO_LR, totalFrames);
    auto newBuf = make_buffer(
        48000, audio::ChannelLayout::STEREO_LR, totalFrames);

    auto mutableOld = oldBuf.mutable_view();
    auto mutableNew = newBuf.mutable_view();
    for (std::size_t ch = 0; ch < 2; ++ch) {
        auto oldCh = mutableOld.channel(ch);
        auto newCh = mutableNew.channel(ch);
        std::fill(oldCh.value()->begin(), oldCh.value()->end(), 1.0);
        std::fill(newCh.value()->begin(), newCh.value()->end(), 0.0);
    }

    PlaybackEngine engine;
    auto output = std::make_unique<FakeOutput>(
        queuedCapacityFrames * bytesPerFrame, bytesPerFrame);
    auto* observed = output.get();

    auto lifetime1 = std::make_shared<int>(42);
    const core::RealizationId oldRealizationId{1};
    const core::RealizationId newRealizationId{2};
    QVERIFY(engine.install_pcm_candidate(
        oldBuf.view(),
        std::move(output),
        DeviceSampleFormat::PCM_S16,
        std::nullopt,
        lifetime1,
        oldRealizationId));
    auto initialRealization = engine.snapshot().value()->audibleRealization;
    QCOMPARE(initialRealization.phase, core::AudibleHandoffPhase::NEW);
    QCOMPARE(initialRealization.realizationId, std::optional{oldRealizationId});
    QVERIFY(engine.play());
    QCOMPARE(
        engine.snapshot().value()->state,
        core::PlaybackState::PLAYING);
    QCOMPARE(
        observed->history().size(),
        queuedCapacityFrames * bytesPerFrame);

    const int stopCallsBeforeHandoff = observed->stopCalls;
    auto lifetime2 = std::make_shared<int>(84);
    QVERIFY(engine.handoff_pcm(newBuf.view(), lifetime2, newRealizationId));
    QCOMPARE(
        engine.snapshot().value()->state,
        core::PlaybackState::PLAYING);
    auto beforeBoundary = engine.snapshot().value()->audibleRealization;
    QCOMPARE(beforeBoundary.phase, core::AudibleHandoffPhase::OLD);
    QCOMPARE(beforeBoundary.realizationId, std::optional{oldRealizationId});
    observed->set_processed_frames(
        static_cast<std::int64_t>(handoffBoundaryFrames));
    auto atBoundary = engine.snapshot().value()->audibleRealization;
    QCOMPARE(atBoundary.phase, core::AudibleHandoffPhase::TRANSITION);
    QVERIFY(!atBoundary.realizationId.has_value());
    observed->set_processed_frames(
        static_cast<std::int64_t>(
            handoffBoundaryFrames + xfadeFrames48k - 1U));
    auto lastTransition = engine.snapshot().value()->audibleRealization;
    QCOMPARE(lastTransition.phase, core::AudibleHandoffPhase::TRANSITION);
    observed->set_processed_frames(
        static_cast<std::int64_t>(
            handoffBoundaryFrames + xfadeFrames48k));
    auto afterBoundary = engine.snapshot().value()->audibleRealization;
    QCOMPARE(afterBoundary.phase, core::AudibleHandoffPhase::NEW);
    QCOMPARE(afterBoundary.realizationId, std::optional{newRealizationId});
    observed->set_processed_frames(0);
    QCOMPARE(observed->stopCalls, stopCallsBeforeHandoff);

    const auto requiredHistoryBytes =
        (handoffBoundaryFrames + xfadeFrames48k + 1U) * bytesPerFrame;
    for (int iteration = 0;
         iteration < 8
             && observed->history().size() < requiredHistoryBytes;
         ++iteration) {
        observed->consume_all();
        engine.tick();
    }

    const auto& history = observed->history();
    QVERIFY(history.size() >= requiredHistoryBytes);

    // All material before the future boundary remains old realization audio.
    QCOMPARE(
        read_i16(history, (handoffBoundaryFrames - 1U) * bytesPerFrame),
        static_cast<std::int16_t>(32767));

    // Crossfade starts exactly at the queued future boundary.
    QCOMPARE(
        read_i16(history, handoffBoundaryFrames * bytesPerFrame),
        static_cast<std::int16_t>(32767));
    QCOMPARE(
        read_i16(
            history,
            (handoffBoundaryFrames + 360U) * bytesPerFrame),
        static_cast<std::int16_t>(16384));
    QCOMPARE(
        read_i16(
            history,
            (handoffBoundaryFrames + 719U) * bytesPerFrame),
        static_cast<std::int16_t>(46));

    // The first post-crossfade frame is new-only.
    QCOMPARE(
        read_i16(
            history,
            (handoffBoundaryFrames + xfadeFrames48k) * bytesPerFrame),
        static_cast<std::int16_t>(0));

    // Test 2: PAUSED replacement remains PAUSED without auto-start.
    QVERIFY(engine.pause());
    QCOMPARE(
        engine.snapshot().value()->state,
        core::PlaybackState::PAUSED);
    const auto pausedPos = engine.snapshot().value()->position;
    QVERIFY(engine.handoff_pcm(oldBuf.view(), lifetime1));
    QCOMPARE(
        engine.snapshot().value()->state,
        core::PlaybackState::PAUSED);
    QCOMPARE(engine.snapshot().value()->position, pausedPos);

    // Test 2A: a PAUSED replacement must discard queued old audio before
    // the new realization is published. Resume/replay must therefore begin
    // with new-only audio, never old queued material under a NEW identity.
    {
        PlaybackEngine pausedReplacement;
        auto pausedOutput = std::make_unique<FakeOutput>(
            queuedCapacityFrames * bytesPerFrame, bytesPerFrame);
        auto* observedPaused = pausedOutput.get();
        QVERIFY(pausedReplacement.install_pcm_candidate(
            oldBuf.view(),
            std::move(pausedOutput),
            DeviceSampleFormat::PCM_S16,
            std::nullopt,
            lifetime1,
            oldRealizationId));
        QVERIFY(pausedReplacement.play());
        QVERIFY(observedPaused->queued_bytes() > 0U);
        QVERIFY(pausedReplacement.pause());

        const auto historyBeforeReplacement =
            observedPaused->history().size();
        QVERIFY(pausedReplacement.handoff_pcm(
            newBuf.view(), lifetime2, newRealizationId));
        QCOMPARE(
            pausedReplacement.snapshot().value()->state,
            core::PlaybackState::PAUSED);
        QCOMPARE(observedPaused->queued_bytes(), std::size_t{0});
        const auto pausedReplacementIdentity =
            pausedReplacement.snapshot().value()->audibleRealization;
        QCOMPARE(
            pausedReplacementIdentity.phase,
            core::AudibleHandoffPhase::NEW);
        QCOMPARE(
            pausedReplacementIdentity.realizationId,
            std::optional{newRealizationId});

        QVERIFY(pausedReplacement.play());
        QVERIFY(observedPaused->history().size() > historyBeforeReplacement);
        QCOMPARE(
            read_i16(
                observedPaused->history(),
                historyBeforeReplacement),
            static_cast<std::int16_t>(0));
        const auto resumedIdentity =
            pausedReplacement.snapshot().value()->audibleRealization;
        QCOMPARE(resumedIdentity.phase, core::AudibleHandoffPhase::NEW);
        QCOMPARE(
            resumedIdentity.realizationId,
            std::optional{newRealizationId});
    }

    // Test 2B: a late output enqueue failure during PLAYING handoff must fail
    // closed. No candidate identity or candidate audio may survive the failed
    // handoff; replay resumes from the previously accepted realization.
    {
        PlaybackEngine atomicFailure;
        auto atomicOutput = std::make_unique<FakeOutput>(
            queuedCapacityFrames * bytesPerFrame, bytesPerFrame);
        auto* observedAtomic = atomicOutput.get();
        QVERIFY(atomicFailure.install_pcm_candidate(
            oldBuf.view(),
            std::move(atomicOutput),
            DeviceSampleFormat::PCM_S16,
            std::nullopt,
            lifetime1,
            oldRealizationId));
        QVERIFY(atomicFailure.play());

        observedAtomic->consume_all();
        observedAtomic->inject_error(core::Error{
            core::ErrorCode::IoFailure,
            "Injected late handoff enqueue failure."});

        QVERIFY(!atomicFailure.handoff_pcm(
            newBuf.view(), lifetime2, newRealizationId));
        const auto failedSnapshot = atomicFailure.snapshot();
        QVERIFY(failedSnapshot);
        QCOMPARE(
            failedSnapshot.value()->state,
            core::PlaybackState::STOPPED);
        QCOMPARE(
            failedSnapshot.value()->audibleRealization.phase,
            core::AudibleHandoffPhase::NEW);
        QCOMPARE(
            failedSnapshot.value()->audibleRealization.realizationId,
            std::optional{oldRealizationId});
        QCOMPARE(observedAtomic->queued_bytes(), std::size_t{0});

        observedAtomic->clear_injected_error();
        const auto historyBeforeReplay = observedAtomic->history().size();
        QVERIFY(atomicFailure.play());
        QVERIFY(observedAtomic->history().size() > historyBeforeReplay);
        QCOMPARE(
            read_i16(
                observedAtomic->history(),
                historyBeforeReplay),
            static_cast<std::int16_t>(32767));
        const auto replayIdentity =
            atomicFailure.snapshot().value()->audibleRealization;
        QCOMPARE(replayIdentity.phase, core::AudibleHandoffPhase::NEW);
        QCOMPARE(
            replayIdentity.realizationId,
            std::optional{oldRealizationId});
    }

    // Test 2C: pausing during an already-pending handoff freezes the
    // audible OLD/TRANSITION phase; resume continues the same progression.
    {
        PlaybackEngine pendingPause;
        auto pendingOutput = std::make_unique<FakeOutput>(
            queuedCapacityFrames * bytesPerFrame, bytesPerFrame);
        auto* observedPending = pendingOutput.get();
        QVERIFY(pendingPause.install_pcm_candidate(
            oldBuf.view(),
            std::move(pendingOutput),
            DeviceSampleFormat::PCM_S16,
            std::nullopt,
            lifetime1,
            oldRealizationId));
        QVERIFY(pendingPause.play());
        QVERIFY(pendingPause.handoff_pcm(
            newBuf.view(), lifetime2, newRealizationId));

        observedPending->set_processed_frames(500);
        QVERIFY(pendingPause.pause());
        const auto pausedOld =
            pendingPause.snapshot().value()->audibleRealization;
        QCOMPARE(pausedOld.phase, core::AudibleHandoffPhase::OLD);
        QCOMPARE(
            pausedOld.realizationId,
            std::optional{oldRealizationId});
        QCOMPARE(
            pendingPause.snapshot().value()->audibleRealization,
            pausedOld);

        QVERIFY(pendingPause.play());
        observedPending->set_processed_frames(
            static_cast<std::int64_t>(handoffBoundaryFrames + 100U));
        QVERIFY(pendingPause.pause());
        const auto pausedTransition =
            pendingPause.snapshot().value()->audibleRealization;
        QCOMPARE(
            pausedTransition.phase,
            core::AudibleHandoffPhase::TRANSITION);
        QVERIFY(!pausedTransition.realizationId.has_value());
        QCOMPARE(
            pendingPause.snapshot().value()->audibleRealization,
            pausedTransition);

        QVERIFY(pendingPause.play());
        observedPending->set_processed_frames(
            static_cast<std::int64_t>(
                handoffBoundaryFrames + xfadeFrames48k));
        const auto resumedNew =
            pendingPause.snapshot().value()->audibleRealization;
        QCOMPARE(resumedNew.phase, core::AudibleHandoffPhase::NEW);
        QCOMPARE(
            resumedNew.realizationId,
            std::optional{newRealizationId});
    }

    // Test 2D: seeking while a handoff is pending discards the old queued
    // chronology. Playback restarts from the accepted new realization.
    {
        PlaybackEngine pendingSeek;
        auto seekOutput = std::make_unique<FakeOutput>(
            queuedCapacityFrames * bytesPerFrame, bytesPerFrame);
        auto* observedSeek = seekOutput.get();
        QVERIFY(pendingSeek.install_pcm_candidate(
            oldBuf.view(),
            std::move(seekOutput),
            DeviceSampleFormat::PCM_S16,
            std::nullopt,
            lifetime1,
            oldRealizationId));
        QVERIFY(pendingSeek.play());
        QVERIFY(pendingSeek.handoff_pcm(
            newBuf.view(), lifetime2, newRealizationId));
        QCOMPARE(
            pendingSeek.snapshot().value()->audibleRealization.phase,
            core::AudibleHandoffPhase::OLD);

        const auto historyBeforeSeek = observedSeek->history().size();
        QVERIFY(pendingSeek.seek(core::FrameIndex{1500}));
        QCOMPARE(
            pendingSeek.snapshot().value()->state,
            core::PlaybackState::PLAYING);
        const auto afterSeek =
            pendingSeek.snapshot().value()->audibleRealization;
        QCOMPARE(afterSeek.phase, core::AudibleHandoffPhase::NEW);
        QCOMPARE(
            afterSeek.realizationId,
            std::optional{newRealizationId});
        QVERIFY(observedSeek->history().size() > historyBeforeSeek);
        QCOMPARE(
            read_i16(observedSeek->history(), historyBeforeSeek),
            static_cast<std::int16_t>(0));
    }

    // Test 2E: zero- and short-crossfade boundaries have deterministic
    // identity semantics: zero skips TRANSITION, short remains TRANSITION
    // for exactly the bounded output-frame interval.
    const auto verifyShortCrossfadeIdentity = [&](
        std::int64_t loopEndFrame,
        std::int64_t expectedTransitionFrames) {
        PlaybackEngine shortEngine;
        auto shortOutput = std::make_unique<FakeOutput>(
            queuedCapacityFrames * bytesPerFrame, bytesPerFrame);
        auto* observedShort = shortOutput.get();
        QVERIFY(shortEngine.install_pcm_candidate(
            oldBuf.view(),
            std::move(shortOutput),
            DeviceSampleFormat::PCM_S16,
            std::nullopt,
            lifetime1,
            oldRealizationId));
        auto shortLoop = core::FrameRange::create(
            core::FrameIndex{0},
            core::FrameIndex{loopEndFrame});
        QVERIFY(shortLoop);
        QVERIFY(shortEngine.set_loop(*shortLoop.value()));
        QVERIFY(shortEngine.play());
        // FakeOutput::start() resets the backend processed-frame counter.
        // Capture the actual post-start epoch for the audible boundary.
        const auto deviceProcessedBaseline =
            observedShort->processed_frames();
        QVERIFY(shortEngine.handoff_pcm(
            newBuf.view(), lifetime2, newRealizationId));

        observedShort->set_processed_frames(
            deviceProcessedBaseline
            + static_cast<std::int64_t>(handoffBoundaryFrames - 1U));
        const auto beforeShort =
            shortEngine.snapshot().value()->audibleRealization;
        QCOMPARE(beforeShort.phase, core::AudibleHandoffPhase::OLD);
        QCOMPARE(
            beforeShort.realizationId,
            std::optional{oldRealizationId});

        observedShort->set_processed_frames(
            deviceProcessedBaseline
            + static_cast<std::int64_t>(handoffBoundaryFrames));
        const auto atShortBoundary =
            shortEngine.snapshot().value()->audibleRealization;
        if (expectedTransitionFrames == 0) {
            QCOMPARE(
                atShortBoundary.phase,
                core::AudibleHandoffPhase::NEW);
            QCOMPARE(
                atShortBoundary.realizationId,
                std::optional{newRealizationId});
            QCOMPARE(
                atShortBoundary.handoffEndFrame,
                std::optional<std::int64_t>{0});
            return;
        }

        QCOMPARE(
            atShortBoundary.phase,
            core::AudibleHandoffPhase::TRANSITION);
        QVERIFY(!atShortBoundary.realizationId.has_value());

        observedShort->set_processed_frames(
            deviceProcessedBaseline
            + static_cast<std::int64_t>(
                handoffBoundaryFrames
                + static_cast<std::size_t>(expectedTransitionFrames - 1)));
        QCOMPARE(
            shortEngine.snapshot().value()->audibleRealization.phase,
            core::AudibleHandoffPhase::TRANSITION);

        observedShort->set_processed_frames(
            deviceProcessedBaseline
            + static_cast<std::int64_t>(
                handoffBoundaryFrames
                + static_cast<std::size_t>(expectedTransitionFrames)));
        const auto afterShort =
            shortEngine.snapshot().value()->audibleRealization;
        QCOMPARE(afterShort.phase, core::AudibleHandoffPhase::NEW);
        QCOMPARE(
            afterShort.realizationId,
            std::optional{newRealizationId});
        QCOMPARE(
            afterShort.handoffEndFrame,
            std::optional<std::int64_t>{0});
    };

    verifyShortCrossfadeIdentity(
        static_cast<std::int64_t>(handoffBoundaryFrames), 0);
    verifyShortCrossfadeIdentity(
        static_cast<std::int64_t>(handoffBoundaryFrames + 6U), 6);

    // Test 3: STOPPED replacement remains STOPPED without auto-start.
    QVERIFY(engine.stop());
    QCOMPARE(
        engine.snapshot().value()->state,
        core::PlaybackState::STOPPED);
    QVERIFY(engine.handoff_pcm(newBuf.view(), lifetime2));
    QCOMPARE(
        engine.snapshot().value()->state,
        core::PlaybackState::STOPPED);

    // Test 4: Atomic failure on incompatible candidate preserves old state.
    QVERIFY(engine.play());
    auto diffRateBuf =
        make_buffer(44100, audio::ChannelLayout::STEREO_LR, totalFrames);
    const auto realizationBeforeFailedHandoff =
        engine.snapshot().value()->audibleRealization;
    QVERIFY(!engine.handoff_pcm(
        diffRateBuf.view(), nullptr, core::RealizationId{99}));
    QCOMPARE(
        engine.snapshot().value()->state,
        core::PlaybackState::PLAYING);
    QCOMPARE(
        engine.snapshot().value()->audibleRealization,
        realizationBeforeFailedHandoff);

    // Test 5: A non-playing EOF cue canonicalizes to range.begin() without autoplay.
    QVERIFY(engine.seek(core::FrameIndex{totalFrames}));
    QCOMPARE(
        engine.snapshot().value()->position.value(),
        totalFrames);
    QCOMPARE(
        engine.snapshot().value()->state,
        core::PlaybackState::STOPPED);
    QVERIFY(engine.handoff_pcm(newBuf.view(), lifetime2));
    QCOMPARE(
        engine.snapshot().value()->position.value(),
        std::int64_t{0});
    QCOMPARE(
        engine.snapshot().value()->state,
        core::PlaybackState::STOPPED);

    // Test 6: Cumulative backend processed frames remain rebased correctly.
    PlaybackEngine engineRebase;
    auto rebaseOutput =
        std::make_unique<FakeOutput>(64U * 1024U, bytesPerFrame);
    auto* observedRebase = rebaseOutput.get();
    QVERIFY(engineRebase.install_pcm_candidate(
        oldBuf.view(),
        std::move(rebaseOutput),
        DeviceSampleFormat::PCM_S16,
        std::nullopt,
        lifetime1));
    QVERIFY(engineRebase.play());
    observedRebase->set_processed_frames(100);
    engineRebase.tick();
    QCOMPARE(
        engineRebase.snapshot().value()->position.value(),
        std::int64_t{100});

    QVERIFY(engineRebase.handoff_pcm(newBuf.view(), lifetime2));
    QCOMPARE(
        engineRebase.snapshot().value()->position.value(),
        std::int64_t{100});

    observedRebase->set_processed_frames(150);
    engineRebase.tick();
    QCOMPARE(
        engineRebase.snapshot().value()->position.value(),
        std::int64_t{150});

    // Test 7: paired-rate SRC crossfades are generated in OUTPUT_RATE frames
    // in both supported directions and do not stop/restart the output.
    const auto verifySrcCrossfade = [&](
        std::uint32_t inputRateValue,
        std::uint32_t outputRateValue,
        std::size_t expectedXfadeFrames) {
        auto srcInputRate = core::SampleRate::create(inputRateValue);
        auto srcOutputRate = core::SampleRate::create(outputRateValue);
        QVERIFY(srcInputRate && srcOutputRate);
        auto srcAdapter = audio::PlaybackSampleRateAdapter::create(
            audio::PlaybackRateSpec{
                *srcInputRate.value(),
                *srcOutputRate.value(),
                audio::ChannelLayout::STEREO_LR,
                frame_count(totalFrames),
            });
        QVERIFY(srcAdapter);

        PlaybackEngine srcEngine;
        auto srcOutput = std::make_unique<FakeOutput>(
            queuedCapacityFrames * bytesPerFrame, bytesPerFrame);
        auto* observedSrc = srcOutput.get();
        auto srcOld = make_buffer(
            inputRateValue,
            audio::ChannelLayout::STEREO_LR,
            totalFrames);
        auto srcNew = make_buffer(
            inputRateValue,
            audio::ChannelLayout::STEREO_LR,
            totalFrames);

        auto srcMutableOld = srcOld.mutable_view();
        auto srcMutableNew = srcNew.mutable_view();
        for (std::size_t ch = 0; ch < 2; ++ch) {
            auto oldCh = srcMutableOld.channel(ch);
            auto newCh = srcMutableNew.channel(ch);
            // Keep SRC qualification below full scale: FIR passband ripple can
            // cross unity by a sub-LSB amount, while PCM16 audition correctly
            // rejects canonical samples outside [-1.0, +1.0].
            std::fill(oldCh.value()->begin(), oldCh.value()->end(), 0.5);
            std::fill(newCh.value()->begin(), newCh.value()->end(), 0.0);
        }

        QVERIFY(srcEngine.install_pcm_candidate(
            srcOld.view(),
            std::move(srcOutput),
            DeviceSampleFormat::PCM_S16,
            std::move(*srcAdapter.value()),
            lifetime1,
            oldRealizationId));
        QVERIFY(srcEngine.play());
        QCOMPARE(
            srcEngine.snapshot().value()->state,
            core::PlaybackState::PLAYING);
        const int stopCallsBeforeSrcHandoff = observedSrc->stopCalls;
        QVERIFY(srcEngine.handoff_pcm(
            srcNew.view(), lifetime2, newRealizationId));
        QCOMPARE(
            srcEngine.snapshot().value()->state,
            core::PlaybackState::PLAYING);
        QCOMPARE(
            observedSrc->stopCalls,
            stopCallsBeforeSrcHandoff);

        const auto srcBeforeBoundary =
            srcEngine.snapshot().value()->audibleRealization;
        QCOMPARE(srcBeforeBoundary.phase, core::AudibleHandoffPhase::OLD);
        QCOMPARE(
            srcBeforeBoundary.realizationId,
            std::optional{oldRealizationId});
        observedSrc->set_processed_frames(
            static_cast<std::int64_t>(handoffBoundaryFrames));
        QCOMPARE(
            srcEngine.snapshot().value()->audibleRealization.phase,
            core::AudibleHandoffPhase::TRANSITION);
        observedSrc->set_processed_frames(
            static_cast<std::int64_t>(
                handoffBoundaryFrames + expectedXfadeFrames));
        const auto srcAfterBoundary =
            srcEngine.snapshot().value()->audibleRealization;
        QCOMPARE(srcAfterBoundary.phase, core::AudibleHandoffPhase::NEW);
        QCOMPARE(
            srcAfterBoundary.realizationId,
            std::optional{newRealizationId});
        observedSrc->set_processed_frames(0);

        const auto requiredBytes =
            (handoffBoundaryFrames + expectedXfadeFrames + 1U)
            * bytesPerFrame;
        for (int iteration = 0;
             iteration < 8
                 && observedSrc->history().size() < requiredBytes;
             ++iteration) {
            observedSrc->consume_all();
            srcEngine.tick();
        }
        const auto& srcHistory = observedSrc->history();
        QVERIFY(srcHistory.size() >= requiredBytes);
        const auto oldBeforeBoundary = read_i16(
            srcHistory,
            (handoffBoundaryFrames - 1U) * bytesPerFrame);
        const auto oldAtBoundary = read_i16(
            srcHistory,
            handoffBoundaryFrames * bytesPerFrame);
        const auto midpoint = read_i16(
            srcHistory,
            (handoffBoundaryFrames + expectedXfadeFrames / 2U)
                * bytesPerFrame);
        QVERIFY(std::abs(static_cast<int>(oldBeforeBoundary) - 16384) <= 1);
        QVERIFY(std::abs(static_cast<int>(oldAtBoundary) - 16384) <= 1);
        QVERIFY(std::abs(static_cast<int>(midpoint) - 8192) <= 1);
        const auto lastCrossfadeSample = read_i16(
            srcHistory,
            (handoffBoundaryFrames + expectedXfadeFrames - 1U)
                * bytesPerFrame);
        QVERIFY(lastCrossfadeSample > 0);
        QVERIFY(lastCrossfadeSample < 100);
        QCOMPARE(
            read_i16(
                srcHistory,
                (handoffBoundaryFrames + expectedXfadeFrames)
                    * bytesPerFrame),
            static_cast<std::int16_t>(0));
    };

    verifySrcCrossfade(44'100U, 48'000U, 720U);
    verifySrcCrossfade(48'000U, 44'100U, 662U);

    // Identity-less PCM remains explicitly unavailable.
    {
        PlaybackEngine unavailableEngine;
        auto unavailableOutput = std::make_unique<FakeOutput>(
            queuedCapacityFrames * bytesPerFrame, bytesPerFrame);
        QVERIFY(unavailableEngine.install_pcm_candidate(
            oldBuf.view(),
            std::move(unavailableOutput),
            DeviceSampleFormat::PCM_S16,
            std::nullopt,
            lifetime1));
        const auto unavailable =
            unavailableEngine.snapshot().value()->audibleRealization;
        QCOMPARE(
            unavailable.phase,
            core::AudibleHandoffPhase::UNAVAILABLE);
        QVERIFY(!unavailable.realizationId.has_value());
    }

    // Test 9: an active Loop Region survives a PLAYING handoff. The
    // future-boundary crossfade occurs before the loop end, then playback
    // traverses the armed loop using only the new realization without a stop.
    {
        constexpr std::int64_t loopEndFrame = 3000;
        PlaybackEngine loopEngine;
        auto loopOutput = std::make_unique<FakeOutput>(
            queuedCapacityFrames * bytesPerFrame, bytesPerFrame);
        auto* observedLoop = loopOutput.get();

        auto loopOld = make_buffer(
            48000, audio::ChannelLayout::STEREO_LR, totalFrames);
        auto loopNew = make_buffer(
            48000, audio::ChannelLayout::STEREO_LR, totalFrames);
        auto loopMutableOld = loopOld.mutable_view();
        auto loopMutableNew = loopNew.mutable_view();
        for (std::size_t ch = 0; ch < 2; ++ch) {
            auto oldCh = loopMutableOld.channel(ch);
            auto newCh = loopMutableNew.channel(ch);
            std::fill(oldCh.value()->begin(), oldCh.value()->end(), 0.5);
            std::fill(newCh.value()->begin(), newCh.value()->end(), -0.5);
        }

        QVERIFY(loopEngine.install_pcm_candidate(
            loopOld.view(),
            std::move(loopOutput),
            DeviceSampleFormat::PCM_S16,
            std::nullopt,
            lifetime1,
            oldRealizationId));
        auto loopRange = core::FrameRange::create(
            core::FrameIndex{0},
            core::FrameIndex{loopEndFrame});
        QVERIFY(loopRange);
        QVERIFY(loopEngine.set_loop(*loopRange.value()));
        QVERIFY(loopEngine.play());

        const int stopCallsBeforeLoopHandoff = observedLoop->stopCalls;
        QVERIFY(loopEngine.handoff_pcm(
            loopNew.view(), lifetime2, newRealizationId));
        const auto loopBeforeBoundary =
            loopEngine.snapshot().value()->audibleRealization;
        QCOMPARE(loopBeforeBoundary.phase, core::AudibleHandoffPhase::OLD);
        QCOMPARE(
            loopBeforeBoundary.realizationId,
            std::optional{oldRealizationId});
        observedLoop->set_processed_frames(
            static_cast<std::int64_t>(handoffBoundaryFrames));
        QCOMPARE(
            loopEngine.snapshot().value()->audibleRealization.phase,
            core::AudibleHandoffPhase::TRANSITION);
        observedLoop->set_processed_frames(
            static_cast<std::int64_t>(
                handoffBoundaryFrames + xfadeFrames48k));
        const auto loopAfterBoundary =
            loopEngine.snapshot().value()->audibleRealization;
        QCOMPARE(loopAfterBoundary.phase, core::AudibleHandoffPhase::NEW);
        QCOMPARE(
            loopAfterBoundary.realizationId,
            std::optional{newRealizationId});
        observedLoop->set_processed_frames(0);

        auto loopSnapshot = loopEngine.snapshot();
        QVERIFY(loopSnapshot);
        QCOMPARE(
            loopSnapshot.value()->state,
            core::PlaybackState::PLAYING);
        QVERIFY(loopSnapshot.value()->loop.has_value());
        QCOMPARE(
            loopSnapshot.value()->loop->begin().value(),
            std::int64_t{0});
        QCOMPARE(
            loopSnapshot.value()->loop->end().value(),
            loopEndFrame);
        QCOMPARE(
            observedLoop->stopCalls,
            stopCallsBeforeLoopHandoff);

        const auto requiredLoopHistoryBytes =
            (static_cast<std::size_t>(loopEndFrame) + 1U)
            * bytesPerFrame;
        for (int iteration = 0;
             iteration < 12
                 && observedLoop->history().size()
                     < requiredLoopHistoryBytes;
             ++iteration) {
            observedLoop->consume_all();
            loopEngine.tick();
        }

        const auto& loopHistory = observedLoop->history();
        QVERIFY(loopHistory.size() >= requiredLoopHistoryBytes);
        QVERIFY(
            std::abs(
                static_cast<int>(
                    read_i16(
                        loopHistory,
                        (handoffBoundaryFrames - 1U)
                            * bytesPerFrame))
                - 16384)
            <= 1);
        QVERIFY(
            std::abs(
                static_cast<int>(
                    read_i16(
                        loopHistory,
                        handoffBoundaryFrames * bytesPerFrame))
                - 16384)
            <= 1);
        QVERIFY(
            std::abs(
                static_cast<int>(
                    read_i16(
                        loopHistory,
                        (handoffBoundaryFrames + xfadeFrames48k)
                            * bytesPerFrame))
                + 16384)
            <= 1);

        // Linear output frame loopEndFrame is the first frame after the
        // traversal boundary, so it must be the new realization at loop begin.
        QVERIFY(
            std::abs(
                static_cast<int>(
                    read_i16(
                        loopHistory,
                        static_cast<std::size_t>(loopEndFrame)
                            * bytesPerFrame))
                + 16384)
            <= 1);
        QCOMPARE(
            observedLoop->stopCalls,
            stopCallsBeforeLoopHandoff);
        QCOMPARE(
            loopEngine.snapshot().value()->state,
            core::PlaybackState::PLAYING);
        const auto loopPostTraversal =
            loopEngine.snapshot().value()->audibleRealization;
        QCOMPARE(loopPostTraversal.phase, core::AudibleHandoffPhase::NEW);
        QCOMPARE(
            loopPostTraversal.realizationId,
            std::optional{newRealizationId});
    }

    // Test 8: if all remaining old audio is already committed through natural
    // EOF, replacement must not append a frame-zero crossfade or replay.
    {
        constexpr std::int64_t shortFrames = 1000;
        PlaybackEngine engineQueued;
        auto outputQueued =
            std::make_unique<FakeOutput>(64U * 1024U, bytesPerFrame);
        auto* observedQueued = outputQueued.get();

        auto oldPcm = make_buffer(
            48000, audio::ChannelLayout::STEREO_LR, shortFrames);
        auto newPcm = make_buffer(
            48000, audio::ChannelLayout::STEREO_LR, shortFrames);

        auto queuedMutableOld = oldPcm.mutable_view();
        auto queuedMutableNew = newPcm.mutable_view();
        for (std::size_t ch = 0; ch < 2; ++ch) {
            auto oldCh = queuedMutableOld.channel(ch);
            auto newCh = queuedMutableNew.channel(ch);
            std::fill(oldCh.value()->begin(), oldCh.value()->end(), 1.0);
            std::fill(newCh.value()->begin(), newCh.value()->end(), -1.0);
        }

        QVERIFY(engineQueued.install_pcm_candidate(
            oldPcm.view(),
            std::move(outputQueued),
            DeviceSampleFormat::PCM_S16,
            std::nullopt,
            lifetime1,
            oldRealizationId));
        QVERIFY(engineQueued.play());
        const int stopCallsBeforeQueuedHandoff =
            observedQueued->stopCalls;

        const std::size_t initialQueueSize =
            observedQueued->queue().size();
        const std::size_t initialHistorySize =
            observedQueued->history().size();
        QCOMPARE(
            initialQueueSize,
            static_cast<std::size_t>(shortFrames) * bytesPerFrame);

        QVERIFY(engineQueued.handoff_pcm(
            newPcm.view(), lifetime2, newRealizationId));
        QCOMPARE(
            engineQueued.snapshot().value()->state,
            core::PlaybackState::PLAYING);
        QCOMPARE(
            engineQueued.snapshot().value()->audibleRealization.phase,
            core::AudibleHandoffPhase::OLD);
        QCOMPARE(
            engineQueued.snapshot().value()->audibleRealization.realizationId,
            std::optional{oldRealizationId});
        QCOMPARE(observedQueued->queue().size(), initialQueueSize);
        QCOMPARE(observedQueued->history().size(), initialHistorySize);
        QCOMPARE(
            observedQueued->stopCalls,
            stopCallsBeforeQueuedHandoff);

        observedQueued->consume_all();
        engineQueued.tick();
        QCOMPARE(
            engineQueued.snapshot().value()->state,
            core::PlaybackState::STOPPED);
        QCOMPARE(
            engineQueued.snapshot().value()->position.value(),
            shortFrames);
        QCOMPARE(observedQueued->history().size(), initialHistorySize);
        QCOMPARE(
            engineQueued.snapshot().value()->audibleRealization.phase,
            core::AudibleHandoffPhase::OLD);

        // The new realization is authoritative only for the next explicit play.
        QVERIFY(engineQueued.play());
        QCOMPARE(
            engineQueued.snapshot().value()->audibleRealization.phase,
            core::AudibleHandoffPhase::NEW);
        QCOMPARE(
            engineQueued.snapshot().value()->audibleRealization.realizationId,
            std::optional{newRealizationId});
        QVERIFY(
            observedQueued->history().size()
            >= initialHistorySize + bytesPerFrame);
        QCOMPARE(
            read_i16(observedQueued->history(), initialHistorySize),
            static_cast<std::int16_t>(-32768));
    }
}

void PlaybackSupportTest::partialWritesNaturalEofAndRuntimeError()
{
    const std::vector<std::int64_t> codes{
        -32768, 32767,
        -16384, 16384,
        -8192, 8192,
        0, 1,
    };
    auto readerForExpected = open_pcm16_stereo(codes);
    auto decoded = make_destination(readerForExpected->info(), 0, 4);
    QVERIFY(decoded);
    QVERIFY(readerForExpected->read_frames(
        core::FrameIndex{0}, decoded.value()->mutable_view()));
    auto expected = platform::windows::internal::encode_device_block(
        decoded.value()->view(), DeviceSampleFormat::PCM_S16);
    QVERIFY(expected);

    PlaybackEngine engine;
    auto output = std::make_unique<FakeOutput>(8U, 4U, 3U);
    auto* observed = output.get();
    QVERIFY(engine.install_candidate(
        open_pcm16_stereo(codes),
        std::move(output),
        DeviceSampleFormat::PCM_S16));
    QVERIFY(engine.play());
    for (int iteration = 0; iteration < 16; ++iteration) {
        observed->consume_all();
        engine.tick();
        auto state = engine.snapshot();
        if (state && state.value()->state == core::PlaybackState::STOPPED) {
            break;
        }
    }
    QCOMPARE(observed->history(), *expected.value());
    auto ended = engine.snapshot();
    QVERIFY(ended);
    QCOMPARE(ended.value()->state, core::PlaybackState::STOPPED);
    QCOMPARE(ended.value()->position.value(), std::int64_t{4});
    QVERIFY(engine.play());
    QCOMPARE(observed->startCalls, 2);

    observed->inject_error(core::Error{
        core::ErrorCode::IoFailure,
        "Injected device loss."});
    engine.tick();
    auto failed = engine.snapshot();
    QVERIFY(!failed);
    QCOMPARE(failed.error()->code(), core::ErrorCode::IoFailure);
    QVERIFY(engine.clear());
}

void PlaybackSupportTest::controlPlaneTraversalSeekAndLoopSerials()
{
    PlaybackEngine engine;
    auto initialSnap = engine.snapshot();
    QVERIFY(initialSnap);
    QCOMPARE(initialSnap.value()->traversalSerial, std::uint64_t{0});
    QCOMPARE(initialSnap.value()->seekSerial, std::uint64_t{0});
    QCOMPARE(initialSnap.value()->loopWrapCount, std::uint64_t{0});

    const auto codes = indexed_stereo_codes(400);
    auto output = std::make_unique<FakeOutput>(64U * 1024U, 4U);
    auto* observedOutput = output.get();

    QVERIFY(engine.install_candidate(
        open_pcm16_stereo(codes),
        std::move(output),
        DeviceSampleFormat::PCM_S16));

    // Prepare / install alone MUST NOT start traversal or change seek/loop serials
    auto preparedSnap = engine.snapshot();
    QVERIFY(preparedSnap);
    QCOMPARE(preparedSnap.value()->traversalSerial, std::uint64_t{0});
    QCOMPARE(preparedSnap.value()->seekSerial, std::uint64_t{0});
    QCOMPARE(preparedSnap.value()->loopWrapCount, std::uint64_t{0});

    // 1st PLAY starts first traversal (traversalSerial = 1)
    QVERIFY(engine.play());
    auto play1Snap = engine.snapshot();
    QVERIFY(play1Snap);
    QCOMPARE(play1Snap.value()->traversalSerial, std::uint64_t{1});
    QCOMPARE(play1Snap.value()->seekSerial, std::uint64_t{0});

    // PAUSE -> RESUME MUST NOT increment traversalSerial
    QVERIFY(engine.pause());
    QCOMPARE(engine.snapshot().value()->traversalSerial, std::uint64_t{1});
    QVERIFY(engine.play());
    QCOMPARE(engine.snapshot().value()->traversalSerial, std::uint64_t{1});

    // STOP -> PLAY establishes a new traversal (traversalSerial = 2)
    QVERIFY(engine.stop());
    QCOMPARE(engine.snapshot().value()->traversalSerial, std::uint64_t{1});
    QVERIFY(engine.play());
    QCOMPARE(engine.snapshot().value()->traversalSerial, std::uint64_t{2});

    // Active realization handoff MUST NOT increment traversalSerial
    const auto buf2 = make_buffer(48000, audio::ChannelLayout::STEREO_LR, 400);
    const core::RealizationId rid2{99};
    QVERIFY(engine.handoff_pcm(buf2.view(), nullptr, rid2));
    QCOMPARE(engine.snapshot().value()->traversalSerial, std::uint64_t{2});

    // Successful SEEK increments seekSerial exactly once without falsely creating a traversal event
    QVERIFY(engine.seek(core::FrameIndex{100}));
    auto seekSnap = engine.snapshot();
    QVERIFY(seekSnap);
    QCOMPARE(seekSnap.value()->seekSerial, std::uint64_t{1});
    QCOMPARE(seekSnap.value()->traversalSerial, std::uint64_t{2});

    // Failed SEEK changes no serial
    QVERIFY(!engine.seek(core::FrameIndex{-50}));
    auto failSeekSnap = engine.snapshot();
    QCOMPARE(failSeekSnap.value()->seekSerial, std::uint64_t{1});
    QCOMPARE(failSeekSnap.value()->traversalSerial, std::uint64_t{2});

    // A Loop hot-toggle neither restarts output nor creates a new traversal
    const auto loop = *core::FrameRange::create(
        core::FrameIndex{50}, core::FrameIndex{150}).value();
    QVERIFY(engine.set_loop(loop));
    auto loopSnap = engine.snapshot();
    QCOMPARE(loopSnap.value()->traversalSerial, std::uint64_t{2});
    QCOMPARE(loopSnap.value()->seekSerial, std::uint64_t{1});

    // loopWrapCount changes only when actual processed output crosses a loop boundary
    QCOMPARE(engine.snapshot().value()->loopWrapCount, std::uint64_t{0});

    // The seek at 100 prefills 300 old source frames before the toggle.
    // Hardware processing those frames must not count speculative Loop wraps.
    observedOutput->set_processed_frames(200);
    QCOMPARE(engine.snapshot().value()->loopWrapCount, std::uint64_t{0});
    observedOutput->set_processed_frames(300);
    QCOMPARE(engine.snapshot().value()->loopWrapCount, std::uint64_t{0});
    // A subsequent 200 processed frames in the new [50,150) region wrap twice.
    observedOutput->set_processed_frames(500);
    auto wrapSnap = engine.snapshot();
    QCOMPARE(wrapSnap.value()->loopWrapCount, std::uint64_t{2});
}

void PlaybackSupportTest::c2D1ProcessedWatermarkFailClosedAndGeneration()
{
    using Reason = platform::windows::internal::C2CoverageProbeReason;
    PlaybackEngine engine;
    const auto empty = engine.c2_processed_coverage_probe();
    QCOMPARE(empty.generation, std::uint64_t{0});
    QCOMPARE(empty.reason, Reason::NOT_MONITORED);
    QVERIFY(!empty.completeThroughWatermark);

    auto pcm = make_buffer(48'000, audio::ChannelLayout::STEREO_LR, 16);
    auto output = std::make_unique<FakeOutput>(128U, 4U);
    auto* sink = output.get();
    QVERIFY(engine.install_pcm_candidate(
        pcm.view(), std::move(output), DeviceSampleFormat::PCM_S16,
        std::nullopt, nullptr, core::RealizationId{401}));
    const auto ready = engine.c2_processed_coverage_probe();
    QCOMPARE(ready.reason, Reason::NOT_MONITORED);
    QVERIFY(ready.generation > empty.generation);

    QVERIFY(engine.play());
    const auto active = engine.c2_processed_coverage_probe();
    QCOMPARE(active.reason, Reason::MISSING_CHRONOLOGICAL_LEDGER);
    QCOMPARE(active.processedWatermarkExclusive, std::int64_t{0});
    QVERIFY(active.generatedOutputFrames >= 16);
    QVERIFY(!active.completeThroughWatermark);

    sink->consume_all();
    const auto consumed = engine.c2_processed_coverage_probe(active.generation);
    QCOMPARE(consumed.processedWatermarkExclusive, std::int64_t{16});
    QCOMPARE(consumed.reason, Reason::MISSING_CHRONOLOGICAL_LEDGER);
    QVERIFY(!consumed.completeThroughWatermark);

    sink->set_processed_frames(1000);
    const auto ahead = engine.c2_processed_coverage_probe();
    QCOMPARE(ahead.reason, Reason::CLOCK_AHEAD_OF_GENERATED);
    QVERIFY(!ahead.completeThroughWatermark);

    QVERIFY(engine.seek(core::FrameIndex{3}));
    const auto afterSeek = engine.c2_processed_coverage_probe();
    QVERIFY(afterSeek.generation > consumed.generation);
    const auto stale = engine.c2_processed_coverage_probe(consumed.generation);
    QCOMPARE(stale.reason, Reason::STALE_GENERATION);
    QVERIFY(!stale.completeThroughWatermark);
}

void PlaybackSupportTest::c2D1UnknownTargetHandoffAndLoopAreNotCoverage()
{
    using Reason = platform::windows::internal::C2CoverageProbeReason;
    auto pcm = make_buffer(48'000, audio::ChannelLayout::STEREO_LR, 2000);
    auto another = make_buffer(48'000, audio::ChannelLayout::STEREO_LR, 2000);
    PlaybackEngine engine;
    auto output = std::make_unique<FakeOutput>(512U, 4U);
    QVERIFY(engine.install_pcm_candidate(
        pcm.view(), std::move(output), DeviceSampleFormat::PCM_S16,
        std::nullopt, nullptr, core::RealizationId{402}));
    QVERIFY(engine.play());
    QVERIFY(engine.handoff_pcm(another.view(), nullptr, core::RealizationId{403}));
    const auto handoff = engine.c2_processed_coverage_probe();
    QCOMPARE(handoff.reason, Reason::UNPROVEN_HANDOFF);
    QVERIFY(!handoff.completeThroughWatermark);

    QVERIFY(engine.stop());
    const auto afterStop = engine.c2_processed_coverage_probe();
    QCOMPARE(afterStop.reason, Reason::NOT_MONITORED);
    QVERIFY(afterStop.generation > handoff.generation);

    const auto loop = *core::FrameRange::create(
        core::FrameIndex{100}, core::FrameIndex{300}).value();
    QVERIFY(engine.set_loop(loop));
    QVERIFY(engine.seek(core::FrameIndex{100}));
    QVERIFY(engine.play());
    const auto looping = engine.c2_processed_coverage_probe();
    QCOMPARE(looping.reason, Reason::UNPROVEN_LOOP);
    QVERIFY(!looping.completeThroughWatermark);
}

void PlaybackSupportTest::c2D2AcceptedRunLedgerPartialWriteAndClock()
{
    using Reason = platform::windows::internal::C2CoverageProbeReason;
    // A two-byte device write may complete only half a stereo PCM16 frame.
    // The observer must materialize only wholly accepted output frames.
    auto pcm = make_buffer(48'000, audio::ChannelLayout::STEREO_LR, 16);
    PlaybackEngine engine;
    auto out = std::make_unique<FakeOutput>(12U, 4U, 2U);
    auto* sink = out.get();
    QVERIFY(engine.install_pcm_candidate(pcm.view(), std::move(out),
        DeviceSampleFormat::PCM_S16, std::nullopt, nullptr,
        core::RealizationId{501}));
    QVERIFY(engine.play());
    const auto initial = engine.c2_processed_coverage_probe();
    QCOMPARE(initial.acceptedOutputFrames, std::int64_t{3});
    QCOMPARE(initial.acceptedRunCount, std::size_t{1});
    QVERIFY(!initial.acceptedLedgerOverflow);
    QVERIFY(!initial.completeThroughWatermark);
    QCOMPARE(engine.c2_accepted_output_runs().size(), std::size_t{1});
    const auto first = engine.c2_accepted_output_runs().front();
    QCOMPARE(first.generation, initial.generation);
    QCOMPARE(first.outputBegin, std::int64_t{0});
    QCOMPARE(first.outputEnd, std::int64_t{3});
    QCOMPARE(first.sourceBegin, std::optional<std::int64_t>{0});
    QCOMPARE(first.sourceEnd, std::optional<std::int64_t>{3});
    QCOMPARE(first.realizationId, std::optional{core::RealizationId{501}});
    QVERIFY(first.exactOneToOne);

    sink->set_processed_frames(2);
    const auto partial = engine.c2_processed_coverage_probe();
    QCOMPARE(partial.processedWatermarkExclusive, std::int64_t{2});
    QCOMPARE(partial.reason, Reason::MISSING_CHRONOLOGICAL_LEDGER);
    QVERIFY(!partial.completeThroughWatermark);

    sink->set_processed_frames(4); // fabricated sink clock beyond 3 accepted
    const auto impossible = engine.c2_processed_coverage_probe();
    QCOMPARE(impossible.reason, Reason::CLOCK_AHEAD_OF_ACCEPTED);
    QVERIFY(!impossible.completeThroughWatermark);

    sink->set_processed_frames(0);
    sink->consume_all();
    engine.tick();
    const auto afterTick = engine.c2_processed_coverage_probe();
    QVERIFY(afterTick.acceptedOutputFrames > initial.acceptedOutputFrames);
    QVERIFY(!afterTick.completeThroughWatermark);
    const auto runs = engine.c2_accepted_output_runs();
    QCOMPARE(runs.size(), std::size_t{1}); // coalesced consecutive source runs
    QCOMPARE(runs.front().outputBegin, std::int64_t{0});
    QCOMPARE(runs.front().outputEnd, afterTick.acceptedOutputFrames);
}

void PlaybackSupportTest::c2D2AcceptedRunLedgerOldOwnerResetAndFailClosed()
{
    auto oldPcm = make_buffer(48'000, audio::ChannelLayout::STEREO_LR, 2500);
    auto newPcm = make_buffer(48'000, audio::ChannelLayout::STEREO_LR, 2500);
    PlaybackEngine engine;
    auto out = std::make_unique<FakeOutput>(128U, 4U);
    QVERIFY(engine.install_pcm_candidate(oldPcm.view(), std::move(out),
        DeviceSampleFormat::PCM_S16, std::nullopt, nullptr,
        core::RealizationId{601}));
    QVERIFY(engine.play());
    const auto oldRun = engine.c2_accepted_output_runs().front();
    QCOMPARE(oldRun.realizationId, std::optional{core::RealizationId{601}});
    QVERIFY(oldRun.exactOneToOne);
    const auto oldGeneration = oldRun.generation;

    QVERIFY(engine.handoff_pcm(newPcm.view(), nullptr, core::RealizationId{602}));
    const auto probe = engine.c2_processed_coverage_probe();
    QVERIFY(!probe.completeThroughWatermark);
    // Queued OLD PCM retains its owner stamp even after candidate NEW is set.
    QCOMPARE(engine.c2_accepted_output_runs().front().realizationId,
        std::optional{core::RealizationId{601}});
    QVERIFY(engine.stop());
    QCOMPARE(engine.c2_accepted_output_runs().size(), std::size_t{0});
    const auto afterReset = engine.c2_processed_coverage_probe(oldGeneration);
    QCOMPARE(afterReset.reason,
        platform::windows::internal::C2CoverageProbeReason::STALE_GENERATION);
}

void PlaybackSupportTest::c2D2AcceptedRunLedgerOverflowIsSticky()
{
    using Reason = platform::windows::internal::C2CoverageProbeReason;
    // Deliberately keep all enqueued output UNCONSUMED. Pruning must
    // be forbidden even if old accepted run count reaches its 128 cap.
    // This preserves the original sticky-overflow fail-closed oracle.
    auto pcm = make_buffer(48'000, audio::ChannelLayout::STEREO_LR, 500'000);
    PlaybackEngine engine;
    auto out = std::make_unique<FakeOutput>(16U * 1024U * 1024U, 4U);
    QVERIFY(engine.install_pcm_candidate(pcm.view(), std::move(out),
        DeviceSampleFormat::PCM_S16, std::nullopt, nullptr,
        core::RealizationId{701}));
    const auto loop = *core::FrameRange::create(
        core::FrameIndex{100}, core::FrameIndex{400}).value();
    QVERIFY(engine.set_loop(loop));
    QVERIFY(engine.play());
    for (int i = 0; i < 320; ++i) {
        QVERIFY(engine.set_loop(i % 2 == 0
            ? std::optional{loop} : std::nullopt));
        engine.tick(); // no sink consumption: must NOT prune
        if (engine.c2_processed_coverage_probe().acceptedLedgerOverflow) break;
    }
    const auto probe = engine.c2_processed_coverage_probe();
    QVERIFY(probe.acceptedLedgerOverflow);
    QCOMPARE(probe.reason, Reason::ACCEPTED_LEDGER_OVERFLOW);
    QCOMPARE(probe.acceptedRunCount, std::size_t{128});
    QVERIFY(probe.acceptedOutputFrames > 128);
    QVERIFY(!probe.completeThroughWatermark);
    for (const auto& run : engine.c2_accepted_output_runs()) {
        QCOMPARE(run.generation, probe.generation);
    }
    QVERIFY(engine.stop());
    const auto cleared = engine.c2_processed_coverage_probe();
    QVERIFY(!cleared.acceptedLedgerOverflow);
    QCOMPARE(cleared.acceptedRunCount, std::size_t{0});
}

void PlaybackSupportTest::c2D2SrcAcceptedRunsAreNotExactSourceCoverage()
{
    using Reason = platform::windows::internal::C2CoverageProbeReason;
    auto inputRate = core::SampleRate::create(44'100);
    auto outputRate = core::SampleRate::create(48'000);
    QVERIFY(inputRate && outputRate);
    auto converter = audio::PlaybackSampleRateAdapter::create(
        audio::PlaybackRateSpec{*inputRate.value(), *outputRate.value(),
            audio::ChannelLayout::STEREO_LR, frame_count(441)});
    QVERIFY(converter);
    auto pcm = make_buffer(44'100, audio::ChannelLayout::STEREO_LR, 441);
    PlaybackEngine engine;
    auto output = std::make_unique<FakeOutput>(128U, 4U);
    QVERIFY(engine.install_pcm_candidate(pcm.view(), std::move(output),
        DeviceSampleFormat::PCM_S16, std::move(*converter.value()),
        nullptr, core::RealizationId{702}));
    QVERIFY(engine.play());
    const auto probe = engine.c2_processed_coverage_probe();
    QCOMPARE(probe.reason, Reason::UNPROVEN_SRC);
    QVERIFY(!probe.completeThroughWatermark);
    QVERIFY(probe.acceptedRunCount > 0U);
    for (const auto& run : engine.c2_accepted_output_runs()) {
        QVERIFY(!run.exactOneToOne);
        QVERIFY(!run.sourceBegin.has_value());
        QVERIFY(!run.sourceEnd.has_value());
    }
}

void PlaybackSupportTest::c2D3CrossfadeAppendedToOldPendingCannotInheritSource()
{
    using Reason = platform::windows::internal::C2CoverageProbeReason;
    constexpr auto oldId = core::RealizationId{801};
    auto oldPcm = make_buffer(48'000, audio::ChannelLayout::STEREO_LR, 2500);
    auto newPcm = make_buffer(48'000, audio::ChannelLayout::STEREO_LR, 2500);
    PlaybackEngine engine;
    auto output = std::make_unique<FakeOutput>(128U, 4U);
    auto* sink = output.get();
    QVERIFY(engine.install_pcm_candidate(oldPcm.view(), std::move(output),
        DeviceSampleFormat::PCM_S16, std::nullopt, nullptr, oldId));
    QVERIFY(engine.play());
    const auto before = engine.c2_accepted_output_runs();
    QVERIFY(!before.empty());
    const auto provedOld = before.front();
    QVERIFY(provedOld.exactOneToOne);
    QCOMPARE(provedOld.realizationId, std::optional{oldId});

    // A 128-byte sink leaves unaccepted OLD bytes in pendingBytes_ when the
    // crossfade is appended. Only the *already accepted* prefix stays exact.
    QVERIFY(engine.handoff_pcm(newPcm.view(), nullptr, core::RealizationId{802}));
    for (int i = 0; i < 4; ++i) {
        sink->consume_all();
        engine.tick();
    }
    const auto runs = engine.c2_accepted_output_runs();
    QVERIFY(runs.size() > before.size());
    QCOMPARE(runs.front().sourceBegin, provedOld.sourceBegin);
    QCOMPARE(runs.front().sourceEnd, provedOld.sourceEnd);
    for (std::size_t i = before.size(); i < runs.size(); ++i) {
        QVERIFY(!runs[i].exactOneToOne);
        QVERIFY(!runs[i].sourceBegin.has_value());
        QVERIFY(!runs[i].sourceEnd.has_value());
        QVERIFY(!runs[i].realizationId.has_value());
    }
    const auto probe = engine.c2_processed_coverage_probe();
    QCOMPARE(probe.reason, Reason::UNPROVEN_HANDOFF);
    QVERIFY(!probe.completeThroughWatermark);
}

void PlaybackSupportTest::c2D3FreshCrossfadePendingCannotInheritStaleSource()
{
    using Reason = platform::windows::internal::C2CoverageProbeReason;
    auto oldPcm = make_buffer(48'000, audio::ChannelLayout::STEREO_LR, 3500);
    auto newPcm = make_buffer(48'000, audio::ChannelLayout::STEREO_LR, 3500);
    PlaybackEngine engine;
    // Exactly one 1024-frame decode block: OLD pendingBytes_ is empty after
    // prefill, but its last c2PendingOwner_ stamp still names OLD.
    auto output = std::make_unique<FakeOutput>(4096U, 4U);
    auto* sink = output.get();
    QVERIFY(engine.install_pcm_candidate(oldPcm.view(), std::move(output),
        DeviceSampleFormat::PCM_S16, std::nullopt, nullptr,
        core::RealizationId{811}));
    QVERIFY(engine.play());
    const auto first = engine.c2_accepted_output_runs();
    QCOMPARE(first.size(), std::size_t{1});
    QVERIFY(first.front().exactOneToOne);
    QCOMPARE(first.front().outputEnd, std::int64_t{1024});
    QVERIFY(engine.handoff_pcm(newPcm.view(), nullptr,
        core::RealizationId{812}));
    sink->consume_all();
    engine.tick();
    const auto after = engine.c2_accepted_output_runs();
    QVERIFY(after.size() >= std::size_t{2});
    // A freshly encoded mixed block may not inherit the stale OLD stamp.
    const auto& mixed = after[1];
    QCOMPARE(mixed.outputBegin, std::int64_t{1024});
    QVERIFY(!mixed.exactOneToOne);
    QVERIFY(!mixed.realizationId.has_value());
    QVERIFY(!mixed.sourceBegin.has_value());
    QVERIFY(!mixed.sourceEnd.has_value());
    const auto p = engine.c2_processed_coverage_probe();
    QCOMPARE(p.reason, Reason::UNPROVEN_HANDOFF);
    QVERIFY(!p.completeThroughWatermark);

    QVERIFY(engine.stop());
    const auto reset = engine.c2_processed_coverage_probe();
    QVERIFY(!reset.completeThroughWatermark);
    QCOMPARE(reset.reason, Reason::NOT_MONITORED);
    QCOMPARE(reset.acceptedRunCount, std::size_t{0});
}

void PlaybackSupportTest::c2D4ConsumedPrefixNoFuturePartialWritesAndSeek()
{
    using Kind = platform::windows::internal::C2ConsumedSliceKind;
    using Reason = platform::windows::internal::C2CoverageProbeReason;
    auto pcm = make_buffer(48'000, audio::ChannelLayout::STEREO_LR, 40);
    PlaybackEngine engine;
    auto output = std::make_unique<FakeOutput>(16U, 4U, 2U);
    auto* sink = output.get();
    QVERIFY(engine.install_pcm_candidate(pcm.view(), std::move(output),
        DeviceSampleFormat::PCM_S16, std::nullopt, nullptr,
        core::RealizationId{901}));
    QVERIFY(engine.play());
    auto empty = engine.c2_consumed_prefix();
    QCOMPARE(empty.processedWatermarkExclusive, std::int64_t{0});
    QCOMPARE(empty.size, std::size_t{0});
    QVERIFY(!empty.partitionRepresented);
    QVERIFY(!empty.certifiedForLiveTruePeak);

    // The device accepted four whole frames. Do not report frame #3 as
    // consumed merely because it was generated or is already queued.
    sink->set_processed_frames(3);
    const auto partial = engine.c2_consumed_prefix();
    QCOMPARE(partial.processedWatermarkExclusive, std::int64_t{3});
    QCOMPARE(partial.size, std::size_t{1});
    QVERIFY(partial.partitionRepresented);
    QCOMPARE(partial.slices[0].kind, Kind::SOURCE_CANDIDATE_NOT_QUALIFIED);
    QCOMPARE(partial.slices[0].outputBegin, std::int64_t{0});
    QCOMPARE(partial.slices[0].outputEnd, std::int64_t{3});
    QCOMPARE(partial.slices[0].sourceBegin, std::optional<std::int64_t>{0});
    QCOMPARE(partial.slices[0].sourceEnd, std::optional<std::int64_t>{3});
    QVERIFY(!partial.certifiedForLiveTruePeak);

    sink->set_processed_frames(5); // deliberately fabricated future clock
    const auto impossible = engine.c2_consumed_prefix();
    QCOMPARE(impossible.reason, Reason::CLOCK_AHEAD_OF_ACCEPTED);
    QCOMPARE(impossible.size, std::size_t{0});
    QVERIFY(!impossible.partitionRepresented);

    QVERIFY(engine.seek(core::FrameIndex{10}));
    const auto stale = engine.c2_consumed_prefix(partial.generation);
    QCOMPARE(stale.reason, Reason::STALE_GENERATION);
    QCOMPARE(stale.size, std::size_t{0});
    const auto newEpoch = engine.c2_consumed_prefix();
    QVERIFY(newEpoch.generation > partial.generation);
    QVERIFY(!newEpoch.certifiedForLiveTruePeak);
}

void PlaybackSupportTest::c2D4ConsumedPrefixSrcAndHandoffExposeGaps()
{
    using Kind = platform::windows::internal::C2ConsumedSliceKind;
    using Reason = platform::windows::internal::C2CoverageProbeReason;
    auto inputRate = core::SampleRate::create(44'100);
    auto deviceRate = core::SampleRate::create(48'000);
    QVERIFY(inputRate && deviceRate);
    auto src = audio::PlaybackSampleRateAdapter::create(
        audio::PlaybackRateSpec{*inputRate.value(), *deviceRate.value(),
            audio::ChannelLayout::STEREO_LR, frame_count(600)});
    QVERIFY(src);
    auto pcm = make_buffer(44'100, audio::ChannelLayout::STEREO_LR, 600);
    PlaybackEngine engine;
    auto output = std::make_unique<FakeOutput>(256U, 4U);
    auto* sink = output.get();
    QVERIFY(engine.install_pcm_candidate(pcm.view(), std::move(output),
        DeviceSampleFormat::PCM_S16, std::move(*src.value()),
        nullptr, core::RealizationId{902}));
    QVERIFY(engine.play());
    sink->set_processed_frames(15);
    const auto q = engine.c2_consumed_prefix();
    QVERIFY(q.partitionRepresented);
    QCOMPARE(q.processedWatermarkExclusive, std::int64_t{15});
    QCOMPARE(q.size, std::size_t{1});
    QCOMPARE(q.slices[0].kind, Kind::GAP_UNPROVEN);
    QCOMPARE(q.slices[0].reason, Reason::UNPROVEN_SRC);
    QVERIFY(!q.slices[0].sourceBegin.has_value());
    QVERIFY(!q.certifiedForLiveTruePeak);

    PlaybackEngine handoff;
    auto oldBuffer = make_buffer(48'000, audio::ChannelLayout::STEREO_LR, 2600);
    auto newBuffer = make_buffer(48'000, audio::ChannelLayout::STEREO_LR, 2600);
    auto out = std::make_unique<FakeOutput>(128U, 4U);
    auto* watch = out.get();
    QVERIFY(handoff.install_pcm_candidate(oldBuffer.view(), std::move(out),
        DeviceSampleFormat::PCM_S16, std::nullopt, nullptr,
        core::RealizationId{903}));
    QVERIFY(handoff.play());
    QVERIFY(handoff.handoff_pcm(newBuffer.view(), nullptr,
        core::RealizationId{904}));
    watch->consume_all();
    handoff.tick();
    watch->set_processed_frames(64);
    const auto transition = handoff.c2_consumed_prefix();
    QVERIFY(transition.partitionRepresented);
    QVERIFY(transition.size >= std::size_t{2});
    QCOMPARE(transition.slices[0].kind, Kind::SOURCE_CANDIDATE_NOT_QUALIFIED);
    QCOMPARE(transition.slices[1].kind, Kind::GAP_UNPROVEN);
    QCOMPARE(transition.slices[1].reason, Reason::UNPROVEN_HANDOFF);
    QVERIFY(!transition.certifiedForLiveTruePeak);
}

void PlaybackSupportTest::c2D4ConsumedPrefixLongLoopGapIsConserved()
{
    using Kind = platform::windows::internal::C2ConsumedSliceKind;
    auto pcm = make_buffer(48'000, audio::ChannelLayout::STEREO_LR, 32);
    PlaybackEngine engine;
    auto output = std::make_unique<FakeOutput>(4U, 4U);
    auto* sink = output.get();
    QVERIFY(engine.install_pcm_candidate(pcm.view(), std::move(output),
        DeviceSampleFormat::PCM_S16, std::nullopt, nullptr,
        core::RealizationId{905}));
    const auto loop = *core::FrameRange::create(
        core::FrameIndex{0}, core::FrameIndex{1}).value();
    QVERIFY(engine.set_loop(loop));
    QVERIFY(engine.play());
    for (int i = 0; i < 133; ++i) {
        sink->consume_all();
        engine.tick();
    }
    const auto probe = engine.c2_processed_coverage_probe();
    QVERIFY(!probe.acceptedLedgerOverflow);
    QCOMPARE(probe.acceptedRunCount, std::size_t{1});
    const auto partition = engine.c2_consumed_prefix();
    QVERIFY(partition.partitionRepresented);
    QCOMPARE(partition.processedWatermarkExclusive, probe.processedWatermarkExclusive);
    QCOMPARE(partition.size, std::size_t{1});
    QCOMPARE(partition.slices[0].kind, Kind::GAP_UNPROVEN);
    QCOMPARE(partition.slices[0].outputEnd, probe.processedWatermarkExclusive);
    QVERIFY(partition.slices[0].outputEnd > partition.slices[0].outputBegin);
    QVERIFY(!partition.certifiedForLiveTruePeak);
    auto expected = std::int64_t{0};
    for (const auto& slice : partition.view()) {
        QCOMPARE(slice.outputBegin, expected);
        QVERIFY(slice.outputEnd > slice.outputBegin);
        expected = slice.outputEnd;
    }
    QCOMPARE(expected, probe.processedWatermarkExclusive);
}

void PlaybackSupportTest::c2D4QueryIsObservationalAcrossLoopAndSeek()
{
    // Independent replay oracle: querying C2 metadata does not alter PCM
    // bytes, queue scheduling, hot loop toggles, seek, or sink consumption.
    auto audioSource = make_buffer(48'000, audio::ChannelLayout::STEREO_LR, 3000);
    auto view = audioSource.mutable_view();
    for (std::size_t ch = 0; ch < 2; ++ch) {
        const auto values = view.channel(ch);
        QVERIFY(values);
        for (std::size_t n = 0; n < values.value()->size(); ++n) {
            (*values.value())[n] = (ch == 0 ? 1.0 : -1.0)
                * static_cast<double>(n % 31U) / 64.0;
        }
    }
    const auto exercise = [&](bool observe) {
        PlaybackEngine engine;
        auto output = std::make_unique<FakeOutput>(64U, 4U, 7U);
        auto* sink = output.get();
        auto ok = engine.install_pcm_candidate(audioSource.view(),
            std::move(output), DeviceSampleFormat::PCM_S16,
            std::nullopt, nullptr, core::RealizationId{1001});
        if (!ok) return std::vector<std::byte>{};
        ok = engine.play();
        if (!ok) return std::vector<std::byte>{};
        const auto loop = core::FrameRange::create(
            core::FrameIndex{100}, core::FrameIndex{140});
        for (int i = 0; i < 52; ++i) {
            if (i == 5 && loop) {
                ok = engine.set_loop(*loop.value());
                if (!ok) return std::vector<std::byte>{};
            }
            if (i == 17) {
                ok = engine.set_loop(std::nullopt);
                if (!ok) return std::vector<std::byte>{};
            }
            if (i == 31) {
                ok = engine.seek(core::FrameIndex{300});
                if (!ok) return std::vector<std::byte>{};
            }
            sink->consume_all();
            engine.tick();
            if (observe) {
                const auto prefix = engine.c2_consumed_prefix();
                if (prefix.certifiedForLiveTruePeak) {
                    return std::vector<std::byte>{}; // fail the outer parity oracle
                }
            }
        }
        return sink->history();
    };
    const auto noObservation = exercise(false);
    const auto withObservation = exercise(true);
    QVERIFY(!noObservation.empty());
    QCOMPARE(withObservation, noObservation);
}

void PlaybackSupportTest::c2D4PauseDoesNotAdvanceConsumedPrefix()
{
    auto pcm = make_buffer(48'000, audio::ChannelLayout::STEREO_LR, 1000);
    PlaybackEngine engine;
    auto output = std::make_unique<FakeOutput>(256U, 4U);
    auto* sink = output.get();
    QVERIFY(engine.install_pcm_candidate(pcm.view(), std::move(output),
        DeviceSampleFormat::PCM_S16, std::nullopt, nullptr,
        core::RealizationId{1002}));
    QVERIFY(engine.play());
    sink->set_processed_frames(20);
    const auto before = engine.c2_consumed_prefix();
    QVERIFY(before.partitionRepresented);
    QCOMPARE(before.processedWatermarkExclusive, std::int64_t{20});
    QVERIFY(engine.pause());
    engine.tick();
    const auto frozen = engine.c2_consumed_prefix(before.generation);
    QCOMPARE(frozen.processedWatermarkExclusive, before.processedWatermarkExclusive);
    QCOMPARE(frozen.size, before.size);
    QCOMPARE(frozen.slices[0].sourceEnd, before.slices[0].sourceEnd);
    QVERIFY(!frozen.certifiedForLiveTruePeak);
    QVERIFY(engine.play());
    const auto resumed = engine.c2_consumed_prefix(before.generation);
    QCOMPARE(resumed.processedWatermarkExclusive, std::int64_t{20});
    QVERIFY(!resumed.certifiedForLiveTruePeak);
}

void PlaybackSupportTest::c2D5SinkWatermarkFeedsRealNumericalRecentOnlyAfterFullBucket()
{
    using Kind = platform::windows::internal::C2ConsumedSliceKind;
    using analysis::internal::ChronologicalTruePeakBuckets;
    auto pcm = make_buffer(48'000, audio::ChannelLayout::STEREO_LR, 5500);
    auto writable = pcm.mutable_view();
    const auto l = writable.channel(0);
    const auto r = writable.channel(1);
    QVERIFY(l && r);
    std::fill(l.value()->begin(), l.value()->end(), 0.0);
    std::fill(r.value()->begin(), r.value()->end(), 0.0);
    // A 1-frame spike between timer polls is never skipped when consumption
    // is replayed from the owner-stamped, sink-capped prefix.
    (*l.value())[4 * 480 + 29] = 0.9;
    (*r.value())[4 * 480 + 29] = -0.45;
    PlaybackEngine engine;
    auto out = std::make_unique<FakeOutput>(384U, 4U);
    auto* sink = out.get();
    QVERIFY(engine.install_pcm_candidate(pcm.view(), std::move(out),
        DeviceSampleFormat::PCM_S16, std::nullopt, nullptr,
        core::RealizationId{1101}));
    auto numeric = ChronologicalTruePeakBuckets::create(48'000, 2);
    QVERIFY(numeric);
    auto accumulator = std::move(*numeric.value());
    QVERIFY(engine.play());
    std::int64_t fed = 0;
    int iteration = 0;
    // Device processes just 96 frames per iteration; coarse UI polls could
    // miss the spike if we relied on cursor differences or rendered values.
    for (; iteration < 80 && fed < 4800; ++iteration) {
        sink->consume_all();
        engine.tick();
        const auto prefix = engine.c2_consumed_prefix();
        QVERIFY(prefix.partitionRepresented);
        QVERIFY(!prefix.certifiedForLiveTruePeak);
        QVERIFY(prefix.processedWatermarkExclusive >= fed);
        const auto parts = prefix.view();
        QCOMPARE(parts.size(), std::size_t{1});
        QCOMPARE(parts.front().kind, Kind::SOURCE_CANDIDATE_NOT_QUALIFIED);
        QCOMPARE(parts.front().realizationId,
            std::optional{core::RealizationId{1101}});
        QVERIFY(parts.front().sourceBegin && parts.front().sourceEnd);
        // This TEST knows the immutable buffer owner and source identity.
        // Production must NOT use a mere candidate without separate proof.
        const auto end = *parts.front().sourceEnd;
        for (; fed < end; ++fed) {
            const std::array<double, 2> sample{
                (*l.value())[static_cast<std::size_t>(fed)],
                (*r.value())[static_cast<std::size_t>(fed)]};
            QVERIFY(accumulator.consume_frame(sample, true));
        }
        const auto evidence = accumulator.snapshot();
        if (fed < 4800) {
            QVERIFY(!evidence.recent100msComplete);
        }
    }
    QCOMPARE(fed, std::int64_t{4800});
    const auto observed = accumulator.snapshot();
    QVERIFY(observed.recent100msComplete);
    QVERIFY(!observed.shortHold1sComplete);
    QCOMPARE(observed.consumedSourceFrames, std::int64_t{4800});
    QCOMPARE(observed.lastCompleteBucketEnd, std::int64_t{4800});
    QVERIFY(observed.recentLinearPeak[0] > 0.85);
    QVERIFY(observed.recentLinearPeak[1] > 0.42);
    // The observer intentionally does not publish LIVE: the required
    // provenance/target/chain revision is *not* bound by this test adapter.
    QCOMPARE(engine.c2_consumed_prefix().certifiedForLiveTruePeak, false);
}

void PlaybackSupportTest::c2D6WorkerProjectionPreservesConsumedWatermarkAndGap()
{
    using platform::windows::internal::project_c2_prefix;
    using platform::windows::WindowsConsumedSliceKind;
    using platform::windows::WindowsConsumedGapReason;

    auto pcm = make_buffer(48'000, audio::ChannelLayout::STEREO_LR, 2600);
    auto replacement = make_buffer(48'000, audio::ChannelLayout::STEREO_LR, 2600);
    PlaybackEngine engine;
    auto output = std::make_unique<FakeOutput>(128U, 4U);
    auto* sink = output.get();
    QVERIFY(engine.install_pcm_candidate(pcm.view(), std::move(output),
        DeviceSampleFormat::PCM_S16, std::nullopt, nullptr,
        core::RealizationId{1201}));
    QVERIFY(engine.play());
    auto initial = project_c2_prefix(engine.c2_consumed_prefix());
    QVERIFY(!initial.certifiedForLiveTruePeak);
    QCOMPARE(initial.count, std::size_t{0});
    QVERIFY(!initial.partitionRepresented);
    const auto gen = initial.generation;
    QVERIFY(engine.handoff_pcm(replacement.view(), nullptr,
        core::RealizationId{1202}));
    sink->consume_all();
    engine.tick();
    sink->set_processed_frames(64);
    const auto actual = project_c2_prefix(engine.c2_consumed_prefix(gen));
    QVERIFY(actual.partitionRepresented);
    QCOMPARE(actual.processedWatermarkExclusive, std::int64_t{64});
    QCOMPARE(actual.count, std::size_t{2});
    QCOMPARE(actual.slices[0].kind,
        WindowsConsumedSliceKind::SOURCE_CANDIDATE_NOT_QUALIFIED);
    QCOMPARE(actual.slices[0].realizationId,
        std::optional{core::RealizationId{1201}});
    QCOMPARE(actual.slices[1].kind,
        WindowsConsumedSliceKind::GAP_UNPROVEN);
    QCOMPARE(actual.slices[1].reason,
        WindowsConsumedGapReason::UNPROVEN_HANDOFF);
    QVERIFY(!actual.slices[1].realizationId);
    QVERIFY(!actual.slices[1].sourceBegin);
    QVERIFY(!actual.slices[1].sourceEnd);
    QVERIFY(!actual.certifiedForLiveTruePeak);
}

void PlaybackSupportTest::c2D6WorkerProjectionNeverCertifiesProcessedTarget()
{
    using platform::windows::internal::project_c2_prefix;
    using platform::windows::WindowsConsumedGapReason;
    using platform::windows::WindowsConsumedSliceKind;
    auto pcm = make_buffer(48'000, audio::ChannelLayout::MONO_C, 1000);
    PlaybackEngine engine;
    auto output = std::make_unique<FakeOutput>(128U, 2U);
    auto* sink = output.get();
    QVERIFY(engine.install_pcm_candidate(pcm.view(), std::move(output),
        DeviceSampleFormat::PCM_S16, std::nullopt, nullptr,
        core::RealizationId{1301}));
    QVERIFY(engine.play());
    sink->set_processed_frames(5);
    auto valid = project_c2_prefix(engine.c2_consumed_prefix());
    QVERIFY(valid.partitionRepresented);
    QCOMPARE(valid.count, std::size_t{1});
    QCOMPARE(valid.slices[0].kind,
        WindowsConsumedSliceKind::SOURCE_CANDIDATE_NOT_QUALIFIED);
    QCOMPARE(valid.slices[0].sourceEnd, std::optional<std::int64_t>{5});
    QVERIFY(!valid.certifiedForLiveTruePeak);
    sink->set_processed_frames(500);
    const auto invalidClock = project_c2_prefix(engine.c2_consumed_prefix());
    QCOMPARE(invalidClock.reason,
        WindowsConsumedGapReason::CLOCK_AHEAD_OF_ACCEPTED);
    QVERIFY(!invalidClock.partitionRepresented);
    QVERIFY(!invalidClock.certifiedForLiveTruePeak);
    QVERIFY(engine.seek(core::FrameIndex{50}));
    const auto stale = project_c2_prefix(
        engine.c2_consumed_prefix(valid.generation));
    QCOMPARE(stale.reason, WindowsConsumedGapReason::STALE_GENERATION);
    QVERIFY(!stale.partitionRepresented);
    QVERIFY(!stale.certifiedForLiveTruePeak);
}


void PlaybackSupportTest::c2D9RealSinkSeekMaintainsRelativeOutputAndAbsoluteSource()
{
    using Kind = platform::windows::internal::C2ConsumedSliceKind;
    using Reason = platform::windows::internal::C2CoverageProbeReason;
    auto pcm = make_buffer(48'000, audio::ChannelLayout::STEREO_LR, 30'000);
    PlaybackEngine engine;
    auto output = std::make_unique<FakeOutput>(384U, 4U);
    auto* sink = output.get();
    QVERIFY(engine.install_pcm_candidate(pcm.view(), std::move(output),
        DeviceSampleFormat::PCM_S16, std::nullopt, nullptr,
        core::RealizationId{1601}));
    QVERIFY(engine.play());
    sink->set_processed_frames(40);
    const auto first = engine.c2_consumed_prefix();
    QVERIFY(first.partitionRepresented);
    QCOMPARE(first.size, std::size_t{1});
    QCOMPARE(first.slices[0].sourceBegin, std::optional<std::int64_t>{0});
    QCOMPARE(first.slices[0].sourceEnd, std::optional<std::int64_t>{40});
    const auto initialGeneration = first.generation;

    // A real seek restarts the backend's processed clock at zero, but the
    // accepted PCM now starts at its ABSOLUTE SOURCE frame 4801.
    QVERIFY(engine.seek(core::FrameIndex{4801}));
    auto zero = engine.c2_consumed_prefix();
    QVERIFY(zero.generation > initialGeneration);
    QCOMPARE(zero.processedWatermarkExclusive, std::int64_t{0});
    QVERIFY(!zero.partitionRepresented);
    QVERIFY(!zero.certifiedForLiveTruePeak);
    sink->set_processed_frames(31);
    const auto afterSeek = engine.c2_consumed_prefix();
    QCOMPARE(afterSeek.reason, Reason::MISSING_CHRONOLOGICAL_LEDGER);
    QVERIFY(afterSeek.partitionRepresented);
    QCOMPARE(afterSeek.processedWatermarkExclusive, std::int64_t{31});
    QCOMPARE(afterSeek.size, std::size_t{1});
    QCOMPARE(afterSeek.slices[0].kind, Kind::SOURCE_CANDIDATE_NOT_QUALIFIED);
    QCOMPARE(afterSeek.slices[0].outputBegin, std::int64_t{0});
    QCOMPARE(afterSeek.slices[0].outputEnd, std::int64_t{31});
    QCOMPARE(afterSeek.slices[0].sourceBegin, std::optional<std::int64_t>{4801});
    QCOMPARE(afterSeek.slices[0].sourceEnd, std::optional<std::int64_t>{4832});
    QCOMPARE(afterSeek.slices[0].realizationId,
        std::optional{core::RealizationId{1601}});
    QVERIFY(!afterSeek.certifiedForLiveTruePeak);
    QVERIFY(engine.seek(core::FrameIndex{9603}));
    const auto stale = engine.c2_consumed_prefix(afterSeek.generation);
    QCOMPARE(stale.reason, Reason::STALE_GENERATION);
    sink->set_processed_frames(23);
    const auto second = engine.c2_consumed_prefix();
    QVERIFY(second.generation > afterSeek.generation);
    QCOMPARE(second.processedWatermarkExclusive, std::int64_t{23});
    QVERIFY(second.partitionRepresented);
    QCOMPARE(second.size, std::size_t{1});
    QCOMPARE(second.slices[0].sourceBegin, std::optional<std::int64_t>{9603});
    QCOMPARE(second.slices[0].sourceEnd, std::optional<std::int64_t>{9626});
    QVERIFY(!second.certifiedForLiveTruePeak);
}


void PlaybackSupportTest::c2D10LoopOffRecoversFreshSourceWithoutRestart()
{
    using Kind = platform::windows::internal::C2ConsumedSliceKind;
    using Reason = platform::windows::internal::C2CoverageProbeReason;
    auto pcm = make_buffer(48'000, audio::ChannelLayout::STEREO_LR, 12'000);
    PlaybackEngine engine;
    auto output = std::make_unique<FakeOutput>(256U, 4U);
    auto* sink = output.get();
    QVERIFY(engine.install_pcm_candidate(pcm.view(), std::move(output),
        DeviceSampleFormat::PCM_S16, std::nullopt, nullptr,
        core::RealizationId{1801}));
    QVERIFY(engine.play());
    const auto starts = sink->startCalls;
    const auto stops = sink->stopCalls;
    const auto loop = core::FrameRange::create(
        core::FrameIndex{100}, core::FrameIndex{400});
    QVERIFY(loop);
    QVERIFY(engine.set_loop(*loop.value()));
    bool sawLoopGap = false;
    for (int i = 0; i < 17; ++i) {
        sink->consume_all();
        engine.tick();
        const auto prefix = engine.c2_consumed_prefix();
        for (const auto& slice : prefix.view()) {
            if (slice.kind == Kind::GAP_UNPROVEN) sawLoopGap = true;
        }
    }
    QVERIFY(sawLoopGap);
    QCOMPARE(sink->startCalls, starts);
    QCOMPARE(sink->stopCalls, stops);
    QVERIFY(engine.set_loop(std::nullopt));
    QCOMPARE(sink->startCalls, starts);
    QCOMPARE(sink->stopCalls, stops);
    bool sawFreshDirectTail = false;
    std::int64_t previousWatermark = 0;
    for (int i = 0; i < 160 && !sawFreshDirectTail; ++i) {
        sink->consume_all();
        engine.tick();
        const auto p = engine.c2_consumed_prefix();
        QVERIFY(!p.certifiedForLiveTruePeak);
        QVERIFY(p.processedWatermarkExclusive >= previousWatermark);
        previousWatermark = p.processedWatermarkExclusive;
        if (!p.partitionRepresented || p.size < 2U) continue;
        const auto& last = p.slices[p.size - 1U];
        if (last.kind != Kind::SOURCE_CANDIDATE_NOT_QUALIFIED
            || last.outputEnd != p.processedWatermarkExclusive) continue;
        bool precedingGap = false;
        for (std::size_t k = 0; k + 1U < p.size; ++k)
            precedingGap |= p.slices[k].kind == Kind::GAP_UNPROVEN;
        if (!precedingGap) continue;
        QVERIFY(p.reason == Reason::UNPROVEN_LOOP);
        QVERIFY(last.sourceBegin);
        QVERIFY(last.sourceEnd);
        QCOMPARE(*last.sourceEnd - *last.sourceBegin,
            last.outputEnd - last.outputBegin);
        QCOMPARE(last.realizationId,
            std::optional{core::RealizationId{1801}});
        sawFreshDirectTail = true;
    }
    QVERIFY2(sawFreshDirectTail,
        "Loop OFF must eventually yield new owner-stamped contiguous PROCESSED coverage.");
    QCOMPARE(sink->startCalls, starts);
    QCOMPARE(sink->stopCalls, stops);
}

void PlaybackSupportTest::c2D12HandoffRecoversConsumedPureNewSuffixWithoutRestart()
{
    using Kind = platform::windows::internal::C2ConsumedSliceKind;
    using Reason = platform::windows::internal::C2CoverageProbeReason;
    auto oldPcm = make_buffer(48'000, audio::ChannelLayout::STEREO_LR, 48'000);
    auto newPcm = make_buffer(48'000, audio::ChannelLayout::STEREO_LR, 48'000);
    PlaybackEngine engine;
    auto output = std::make_unique<FakeOutput>(4096U, 4U);
    auto* sink = output.get();
    QVERIFY(engine.install_pcm_candidate(oldPcm.view(), std::move(output),
        DeviceSampleFormat::PCM_S16, std::nullopt, nullptr,
        core::RealizationId{1901}));
    QVERIFY(engine.play());
    const int starts = sink->startCalls;
    const int stops = sink->stopCalls;
    QVERIFY(engine.handoff_pcm(newPcm.view(), nullptr,
        core::RealizationId{1902}));
    bool sawGap = false;
    bool sawNew = false;
    for (int i = 0; i < 45 && !sawNew; ++i) {
        sink->consume_all();
        engine.tick();
        const auto p = engine.c2_consumed_prefix();
        QVERIFY(!p.certifiedForLiveTruePeak);
        if (!p.partitionRepresented) continue;
        for (const auto& slice : p.view())
            sawGap |= slice.kind == Kind::GAP_UNPROVEN;
        if (p.size < 2U) continue;
        const auto& last = p.slices[p.size - 1U];
        if (last.kind != Kind::SOURCE_CANDIDATE_NOT_QUALIFIED
            || last.realizationId != std::optional{core::RealizationId{1902}}
            || last.outputEnd != p.processedWatermarkExclusive) continue;
        QVERIFY(sawGap);
        QCOMPARE(p.reason, Reason::UNPROVEN_HANDOFF);
        QVERIFY(last.sourceBegin && last.sourceEnd);
        QCOMPARE(*last.sourceEnd - *last.sourceBegin,
                 last.outputEnd - last.outputBegin);
        sawNew = true;
    }
    QVERIFY2(sawNew, "Pure NEW post-crossfade source must recover without Stop.");
    QCOMPARE(sink->startCalls, starts);
    QCOMPARE(sink->stopCalls, stops);
}


void PlaybackSupportTest::c2D21SrcHandoffReproducesPersistentUnprovenObservation()
{
    // PO hardware reproducer (2026-11-12): 44.1-kHz stereo PROCESSED
    // through 48-kHz device SRC, then a new PROCESSED owner while playing.
    // This is a NEGATIVE oracle documenting M16's current fail-closed
    // behavior. Do not falsely certify an owner after the mixed handoff.
    using Reason = platform::windows::internal::C2CoverageProbeReason;
    using Kind = platform::windows::internal::C2ConsumedSliceKind;
    constexpr std::int64_t sourceHz = 44'100;
    constexpr std::int64_t deviceHz = 48'000;
    constexpr std::int64_t sourceFrames = 3 * sourceHz;
    auto oldPcm = make_buffer(
        sourceHz, audio::ChannelLayout::STEREO_LR, sourceFrames);
    auto newPcm = make_buffer(
        sourceHz, audio::ChannelLayout::STEREO_LR, sourceFrames);
    const auto input = core::SampleRate::create(sourceHz);
    const auto outputRate = core::SampleRate::create(deviceHz);
    QVERIFY(input && outputRate);
    auto adapter = audio::PlaybackSampleRateAdapter::create(
        audio::PlaybackRateSpec{
            *input.value(), *outputRate.value(),
            audio::ChannelLayout::STEREO_LR,
            frame_count(sourceFrames)});
    QVERIFY(adapter);

    PlaybackEngine engine;
    auto output = std::make_unique<FakeOutput>(4'096U, 4U);
    auto* sink = output.get();
    QVERIFY(engine.install_pcm_candidate(
        oldPcm.view(), std::move(output),
        DeviceSampleFormat::PCM_S16, std::move(*adapter.value()),
        nullptr, core::RealizationId{21'001}));
    QVERIFY(engine.play());
    const auto initial = engine.c2_src_retirement_observation();
    QCOMPARE(initial.reason, Reason::UNPROVEN_SRC);
    sink->consume_all();
    engine.tick();
    const auto oldWitness = engine.c2_src_retirement_observation();
    QVERIFY(oldWitness.noFutureSourcePrefixExclusive);
    QCOMPARE(oldWitness.realizationId,
        std::optional{core::RealizationId{21'001}});

    const int starts = sink->startCalls;
    const int stops = sink->stopCalls;
    QVERIFY(engine.handoff_pcm(
        newPcm.view(), nullptr, core::RealizationId{21'002}));
    bool sawAudibleNew = false;
    int newOwnerConsumedTicks = 0;
    bool sawHandoffGap = false;
    for (int step = 0; step < 120; ++step) {
        sink->consume_all();
        engine.tick();
        const auto state = engine.snapshot();
        QVERIFY(state);
        if (state.value()->audibleRealization.phase
                != core::AudibleHandoffPhase::NEW
            || state.value()->audibleRealization.realizationId
                != std::optional{core::RealizationId{21'002}})
            continue;
        sawAudibleNew = true;
        ++newOwnerConsumedTicks;
        const auto probe = engine.c2_processed_coverage_probe();
        QCOMPARE(probe.reason, Reason::UNPROVEN_HANDOFF);
        const auto current = engine.c2_src_retirement_observation();
        // This is the precise reason M16 cannot resume at 44.1 -> 48.
        QVERIFY(!current.noFutureSourcePrefixExclusive);
        const auto ledger = engine.c2_consumed_prefix();
        QVERIFY(ledger.partitionRepresented);
        QVERIFY(!ledger.certifiedForLiveTruePeak);
        for (const auto& slice : ledger.view())
            sawHandoffGap |= slice.kind == Kind::GAP_UNPROVEN
                && slice.reason == Reason::UNPROVEN_HANDOFF;
        if (newOwnerConsumedTicks >= 25) break;
    }
    QVERIFY2(sawAudibleNew, "P2 new PROCESSED must become audible.");
    QVERIFY2(newOwnerConsumedTicks >= 25,
        "Reproduce unavailable SRC witness for >=25 consumed new-owner blocks.");
    QVERIFY(sawHandoffGap);
    QCOMPARE(sink->startCalls, starts);
    QCOMPARE(sink->stopCalls, stops);
}


void PlaybackSupportTest::c2D22Native44100ProcessedPreparedProcessedRoundTripProven()
{
    // Physical #21 failure reproducer: initial PROCESSED (M16 is LIVE),
    // continuous handoff to anonymous PREPARED, then back to PROCESSED.
    // The sink never stops; M16 may resume ONLY from the consumed, pure-NEW
    // source-mapped suffix of the final PROCESSED owner.
    using Kind = platform::windows::internal::C2ConsumedSliceKind;
    using Reason = platform::windows::internal::C2CoverageProbeReason;
    constexpr auto hz = 44'100;
    constexpr auto frames = 4 * hz;
    auto processedPcm = make_buffer(hz, audio::ChannelLayout::STEREO_LR, frames);
    auto preparedPcm = make_buffer(hz, audio::ChannelLayout::STEREO_LR, frames);
    auto restoredPcm = make_buffer(hz, audio::ChannelLayout::STEREO_LR, frames);
    PlaybackEngine engine;
    auto output = std::make_unique<FakeOutput>(4'096U, 4U);
    auto* sink = output.get();
    QVERIFY(engine.install_pcm_candidate(
        processedPcm.view(), std::move(output),
        DeviceSampleFormat::PCM_S16, std::nullopt, nullptr,
        core::RealizationId{22'001}));
    QVERIFY(engine.play());
    const auto initial = engine.c2_consumed_prefix();
    QVERIFY(!initial.certifiedForLiveTruePeak);
    sink->consume_all();
    engine.tick();
    const int starts = sink->startCalls;
    const int stops = sink->stopCalls;
    const auto initialTarget = engine.snapshot();
    QVERIFY(initialTarget);
    QCOMPARE(initialTarget.value()->audibleRealization.realizationId,
        std::optional{core::RealizationId{22'001}});

    // Undo monitoring: anonymous PREPARED should not inherit PROCESSED ID.
    QVERIFY(engine.handoff_pcm(preparedPcm.view(), nullptr, std::nullopt));
    bool heardPrepared = false;
    for (int i = 0; i < 40; ++i) {
        sink->consume_all();
        engine.tick();
        const auto state = engine.snapshot();
        QVERIFY(state);
        if (state.value()->audibleRealization.phase
            == core::AudibleHandoffPhase::UNAVAILABLE) {
            heardPrepared = true;
            break;
        }
    }
    QVERIFY2(heardPrepared, "Anonymous PREPARED must become audible.");
    QVERIFY(!engine.c2_src_retirement_observation()
        .noFutureSourcePrefixExclusive);

    // The returned PROCESSED is a new immutable render identity even if
    // the user selected the same visual target.
    QVERIFY(engine.handoff_pcm(restoredPcm.view(), nullptr,
        core::RealizationId{22'002}));
    bool sawRestoredAudible = false;
    bool sawRestoredProvenSuffix = false;
    bool sawGap = false;
    for (int i = 0; i < 80; ++i) {
        sink->consume_all();
        engine.tick();
        const auto snap = engine.snapshot();
        QVERIFY(snap);
        if (snap.value()->audibleRealization.phase
                != core::AudibleHandoffPhase::NEW
            || snap.value()->audibleRealization.realizationId
                != std::optional{core::RealizationId{22'002}})
            continue;
        sawRestoredAudible = true;
        const auto coverage = engine.c2_consumed_prefix();
        QVERIFY(!coverage.certifiedForLiveTruePeak);
        if (!coverage.partitionRepresented) continue;
        for (const auto& slice : coverage.view()) {
            sawGap |= slice.kind == Kind::GAP_UNPROVEN;
        }
        if (!coverage.size) continue;
        const auto& last = coverage.slices[coverage.size - 1U];
        if (coverage.reason != Reason::UNPROVEN_HANDOFF
            || last.kind != Kind::SOURCE_CANDIDATE_NOT_QUALIFIED
            || last.realizationId
                != std::optional{core::RealizationId{22'002}}
            || last.outputEnd != coverage.processedWatermarkExclusive
            || !last.sourceBegin || !last.sourceEnd
            || !last.handoffPureNewProven)
            continue;
        sawRestoredProvenSuffix = true;
        break;
    }
    QVERIFY2(sawRestoredAudible,
        "Round-trip PROCESSED after PREPARED must become audible.");
    QVERIFY2(sawGap,
        "Round-trip must retain its old/new mixed interval as GAP.");
    QVERIFY2(sawRestoredProvenSuffix,
        "M16 must recover a sink-consumed pure NEW PROCESSED suffix.");
    QCOMPARE(sink->startCalls, starts);
    QCOMPARE(sink->stopCalls, stops);
}


void PlaybackSupportTest::c2D23ResearchOnlySrcRoundTripRecoversConsumedNewOwner()
{
    // PO physical R1d-P2 #22: device SRC 44.1 -> 48, PLAYING,
    // PROCESSED -> anonymous PREPARED -> PROCESSED, no sink reset.
    // The default C2 path MUST keep UNPROVEN_HANDOFF; only the optional
    // research observation may isolate a pure NEW, sink-consumed suffix.
    using Reason = platform::windows::internal::C2CoverageProbeReason;
    constexpr std::int64_t inHz = 44'100;
    constexpr std::int64_t outHz = 48'000;
    constexpr std::int64_t length = 5 * inHz;
    auto processed = make_buffer(
        inHz, audio::ChannelLayout::STEREO_LR, length);
    auto prepared = make_buffer(
        inHz, audio::ChannelLayout::STEREO_LR, length);
    auto restored = make_buffer(
        inHz, audio::ChannelLayout::STEREO_LR, length);
    auto inputRate = core::SampleRate::create(inHz);
    auto outputRate = core::SampleRate::create(outHz);
    QVERIFY(inputRate && outputRate);
    auto adapter = audio::PlaybackSampleRateAdapter::create(
        audio::PlaybackRateSpec{
            *inputRate.value(), *outputRate.value(),
            audio::ChannelLayout::STEREO_LR,
            frame_count(length)});
    QVERIFY(adapter);
    PlaybackEngine engine;
    engine.set_research_p2_src_handoff_recovery(true);
    auto sinkOwner = std::make_unique<FakeOutput>(4'096U, 4U);
    auto* sink = sinkOwner.get();
    QVERIFY(engine.install_pcm_candidate(
        processed.view(), std::move(sinkOwner),
        DeviceSampleFormat::PCM_S16, std::move(*adapter.value()),
        nullptr, core::RealizationId{23'001}));
    QVERIFY(engine.play());
    sink->consume_all();
    engine.tick();
    const auto old = engine.c2_src_retirement_observation();
    QVERIFY(old.noFutureSourcePrefixExclusive);
    const auto generation = engine.c2_processed_coverage_probe().generation;
    const int startCalls = sink->startCalls;
    const int stopCalls = sink->stopCalls;

    QVERIFY(engine.handoff_pcm(prepared.view(), nullptr, std::nullopt));
    bool preparedAudible = false;
    for (int i=0; i<50; ++i) {
        sink->consume_all();
        engine.tick();
        const auto snap = engine.snapshot();
        QVERIFY(snap);
        if (snap.value()->audibleRealization.phase
                == core::AudibleHandoffPhase::UNAVAILABLE) {
            preparedAudible = true;
            break;
        }
    }
    QVERIFY(preparedAudible);
    QVERIFY(!engine.c2_research_p2_src_handoff_suffix());

    QVERIFY(engine.handoff_pcm(restored.view(), nullptr,
        core::RealizationId{23'002}));
    bool recovered = false;
    bool sawUnprovenBeforeNewConsumed = false;
    std::int64_t firstOutput = -1;
    std::int64_t latestSourceEnd = -1;
    for (int i=0; i<130; ++i) {
        const auto before = engine.c2_research_p2_src_handoff_suffix();
        if (!before) sawUnprovenBeforeNewConsumed = true;
        sink->consume_all();
        engine.tick();
        const auto snap = engine.snapshot();
        QVERIFY(snap);
        if (snap.value()->audibleRealization.phase
                != core::AudibleHandoffPhase::NEW
            || snap.value()->audibleRealization.realizationId
                != std::optional{core::RealizationId{23'002}})
            continue;
        const auto standard = engine.c2_consumed_prefix();
        QCOMPARE(standard.reason, Reason::UNPROVEN_HANDOFF);
        QVERIFY(!standard.certifiedForLiveTruePeak);
        const auto witness = engine.c2_research_p2_src_handoff_suffix();
        if (!witness) continue;
        QCOMPARE(witness->first.reason, Reason::UNPROVEN_SRC);
        QCOMPARE(witness->second.reason, Reason::UNPROVEN_SRC);
        QVERIFY(witness->first.partitionRepresented);
        QVERIFY(!witness->first.certifiedForLiveTruePeak);
        QCOMPARE(witness->first.size, std::size_t{1});
        QVERIFY(witness->first.slices[0].kind ==
            platform::windows::internal::C2ConsumedSliceKind::GAP_UNPROVEN);
        const auto projected =
            platform::windows::internal::project_c2_prefix(
                witness->first, &witness->second);
        QVERIFY(!projected.certifiedForLiveTruePeak);
        QCOMPARE(projected.srcRealizationId,
            std::optional{core::RealizationId{23'002}});
        QCOMPARE(projected.srcInputRateHz, inHz);
        QCOMPARE(projected.srcOutputRateHz, outHz);
        QVERIFY(projected.srcRetiredSourceBegin
            && projected.srcRetiredSourceEnd);
        QVERIFY(*projected.srcRetiredSourceEnd
            > *projected.srcRetiredSourceBegin);
        if (firstOutput < 0)
            firstOutput = projected.srcConsumedOutputBegin;
        QCOMPARE(projected.srcConsumedOutputBegin, firstOutput);
        QVERIFY(*projected.srcRetiredSourceEnd >= latestSourceEnd);
        latestSourceEnd = *projected.srcRetiredSourceEnd;
        recovered = true;
        break;
    }
    QVERIFY2(sawUnprovenBeforeNewConsumed,
        "Mixed handoff must remain unproven before consumed pure-NEW.");
    QVERIFY2(recovered,
        "Research observer must recover verified SRC suffix after round-trip.");
    QCOMPARE(engine.c2_processed_coverage_probe().generation, generation);
    QCOMPARE(sink->startCalls, startCalls);
    QCOMPARE(sink->stopCalls, stopCalls);
    // Product path remains OFF and the frozen observer remains fail-closed.
    engine.set_research_p2_src_handoff_recovery(false);
    QVERIFY(!engine.c2_research_p2_src_handoff_suffix());
    QCOMPARE(engine.c2_processed_coverage_probe().reason,
        Reason::UNPROVEN_HANDOFF);
}


void PlaybackSupportTest::c2D14LoopInternalConsumedSourceMappingAndWrapBoundary()
{
    using Kind = platform::windows::internal::C2ConsumedSliceKind;
    using Reason = platform::windows::internal::C2CoverageProbeReason;
    auto pcm = make_buffer(48'000, audio::ChannelLayout::STEREO_LR, 48'000);
    PlaybackEngine engine;
    auto output = std::make_unique<FakeOutput>(4096U, 4U);
    auto* sink = output.get();
    QVERIFY(engine.install_pcm_candidate(pcm.view(), std::move(output),
        DeviceSampleFormat::PCM_S16, std::nullopt, nullptr,
        core::RealizationId{2301}));
    const auto loop = *core::FrameRange::create(
        core::FrameIndex{4800}, core::FrameIndex{14400}).value();
    QVERIFY(engine.set_loop(loop));
    QVERIFY(engine.play());
    const auto starts = sink->startCalls;
    const auto stops = sink->stopCalls;
    bool sawCandidateBeforeWrap = false;
    bool sawCandidateAfterWrap = false;
    bool caughtWrapBoundary = false;
    for (int i = 0; i < 100 && !sawCandidateAfterWrap; ++i) {
        sink->consume_all();
        engine.tick();
        const auto snap = engine.snapshot();
        QVERIFY(snap);
        const auto prefix = engine.c2_consumed_prefix();
        QVERIFY(!prefix.certifiedForLiveTruePeak);
        QVERIFY(!engine.c2_processed_coverage_probe().completeThroughWatermark);
        if (!prefix.partitionRepresented || prefix.size == 0U)
            continue;
        const auto& last = prefix.slices[prefix.size - 1U];
        if (last.kind != Kind::SOURCE_CANDIDATE_NOT_QUALIFIED
            || last.outputEnd != prefix.processedWatermarkExclusive
            || last.loopWrapCount != snap.value()->loopWrapCount)
            continue;
        QVERIFY(last.loopTraversalProven);
        QCOMPARE(last.realizationId, std::optional{core::RealizationId{2301}});
        QVERIFY(last.sourceBegin && last.sourceEnd);
        QCOMPARE(*last.sourceEnd - *last.sourceBegin,
                 last.outputEnd - last.outputBegin);
        QVERIFY(*last.sourceBegin >= 0);
        QVERIFY(*last.sourceEnd <= 14400);
        QCOMPARE(prefix.reason, Reason::UNPROVEN_LOOP);
        if (last.loopWrapCount == 0) sawCandidateBeforeWrap = true;
        if (last.loopWrapCount >= 1) {
            sawCandidateAfterWrap = true;
            for (std::size_t n = 1; n < prefix.size; ++n) {
                if (prefix.slices[n].loopWrapCount
                    != prefix.slices[n - 1U].loopWrapCount) {
                    QVERIFY(prefix.slices[n].sourceBegin);
                    QVERIFY(prefix.slices[n - 1U].sourceEnd);
                    // The adjacent OUTPUT timeline may wrap Source. Such
                    // two traversals MUST never be fused as one FIR history.
                    QVERIFY(*prefix.slices[n].sourceBegin
                        != *prefix.slices[n - 1U].sourceEnd);
                    caughtWrapBoundary = true;
                }
            }
        }
    }
    QVERIFY(sawCandidateBeforeWrap);
    QVERIFY(sawCandidateAfterWrap);
    QVERIFY(caughtWrapBoundary);
    QCOMPARE(sink->startCalls, starts);
    QCOMPARE(sink->stopCalls, stops);
}

void PlaybackSupportTest::c2D14ShortLoopRemainsUnproven()
{
    using Kind = platform::windows::internal::C2ConsumedSliceKind;
    auto pcm = make_buffer(48'000, audio::ChannelLayout::STEREO_LR, 48'000);
    PlaybackEngine engine;
    auto output = std::make_unique<FakeOutput>(4096U, 4U);
    auto* sink = output.get();
    QVERIFY(engine.install_pcm_candidate(pcm.view(), std::move(output),
        DeviceSampleFormat::PCM_S16, std::nullopt, nullptr,
        core::RealizationId{2302}));
    const auto shortLoop = *core::FrameRange::create(
        core::FrameIndex{0}, core::FrameIndex{100}).value();
    QVERIFY(engine.set_loop(shortLoop));
    QVERIFY(engine.play());
    for (int i = 0; i < 10; ++i) {
        sink->consume_all();
        engine.tick();
        const auto prefix = engine.c2_consumed_prefix();
        for (const auto& s : prefix.view()) {
            QVERIFY(s.kind != Kind::SOURCE_CANDIDATE_NOT_QUALIFIED);
            QVERIFY(!s.loopTraversalProven);
        }
    }
    QVERIFY(!engine.c2_processed_coverage_probe().acceptedLedgerOverflow);
}


void PlaybackSupportTest::c2D14LongLoopPrunesOnlyConsumedHistory()
{
    using Kind = platform::windows::internal::C2ConsumedSliceKind;
    auto pcm = make_buffer(48'000, audio::ChannelLayout::STEREO_LR, 48'000);
    PlaybackEngine engine;
    auto output = std::make_unique<FakeOutput>(4096U, 4U);
    auto* sink = output.get();
    QVERIFY(engine.install_pcm_candidate(pcm.view(), std::move(output),
        DeviceSampleFormat::PCM_S16, std::nullopt, nullptr,
        core::RealizationId{2303}));
    const auto loop = *core::FrameRange::create(
        core::FrameIndex{0}, core::FrameIndex{6000}).value();
    QVERIFY(engine.set_loop(loop));
    QVERIFY(engine.play());
    bool pruned = false;
    std::uint64_t lastWrap = 0;
    for (int i = 0; i < 1500; ++i) {
        sink->consume_all();
        engine.tick();
        const auto snap = engine.snapshot();
        QVERIFY(snap);
        const auto p = engine.c2_consumed_prefix();
        const auto probe = engine.c2_processed_coverage_probe();
        QVERIFY(!probe.acceptedLedgerOverflow);
        QVERIFY(probe.acceptedRunCount <= 128U);
        if (p.processedWatermarkExclusive == 0) continue;
        QVERIFY(p.partitionRepresented);
        QVERIFY(p.retainedOutputBegin >= 0);
        QVERIFY(p.retainedOutputBegin <= p.processedWatermarkExclusive);
        auto cursor = p.retainedOutputBegin;
        for (const auto& slice : p.view()) {
            QCOMPARE(slice.outputBegin, cursor);
            QVERIFY(slice.outputEnd > slice.outputBegin);
            cursor = slice.outputEnd;
            QCOMPARE(slice.kind, Kind::SOURCE_CANDIDATE_NOT_QUALIFIED);
        }
        QCOMPARE(cursor, p.processedWatermarkExclusive);
        pruned |= p.retainedOutputBegin > 0;
        lastWrap = snap.value()->loopWrapCount;
        if (lastWrap >= 135 && pruned && p.size > 0U
            && p.slices[p.size - 1U].loopWrapCount >= 135) break;
    }
    QVERIFY2(lastWrap >= 135, "Loop monitoring must survive >128 crossings.");
    QVERIFY(pruned);
    const auto tail = engine.c2_consumed_prefix();
    QVERIFY(tail.partitionRepresented);
    QVERIFY(tail.retainedOutputBegin > 0);
    QVERIFY(tail.size > 0U);
    const auto& last = tail.slices[tail.size - 1U];
    QCOMPARE(last.outputEnd, tail.processedWatermarkExclusive);
    QVERIFY(last.loopTraversalProven);
    QVERIFY(last.loopWrapCount >= std::uint64_t{135});
    QCOMPARE(last.realizationId, std::optional{core::RealizationId{2303}});
    QVERIFY(!tail.certifiedForLiveTruePeak);
}


void PlaybackSupportTest::c2D14HandoffDuringLoopRecoversPureNewPostWrap()
{
    using Kind = platform::windows::internal::C2ConsumedSliceKind;
    using Reason = platform::windows::internal::C2CoverageProbeReason;
    auto oldPcm = make_buffer(48'000, audio::ChannelLayout::STEREO_LR, 48'000);
    auto newPcm = make_buffer(48'000, audio::ChannelLayout::STEREO_LR, 48'000);
    PlaybackEngine engine;
    auto output = std::make_unique<FakeOutput>(4096U, 4U);
    auto* sink = output.get();
    QVERIFY(engine.install_pcm_candidate(oldPcm.view(), std::move(output),
        DeviceSampleFormat::PCM_S16, std::nullopt, nullptr,
        core::RealizationId{2401}));
    const auto loop = *core::FrameRange::create(
        core::FrameIndex{4800}, core::FrameIndex{14400}).value();
    QVERIFY(engine.set_loop(loop));
    QVERIFY(engine.play());
    for (int i = 0; i < 8; ++i) {
        sink->consume_all();
        engine.tick();
    }
    const int starts = sink->startCalls;
    const int stops = sink->stopCalls;
    QVERIFY(engine.handoff_pcm(newPcm.view(), nullptr,
        core::RealizationId{2402}));
    bool sawUnprovenHandoff = false;
    bool recoveredAfterWrap = false;
    for (int i = 0; i < 150 && !recoveredAfterWrap; ++i) {
        sink->consume_all();
        engine.tick();
        const auto prefix = engine.c2_consumed_prefix();
        QVERIFY(!prefix.certifiedForLiveTruePeak);
        for (const auto& slice : prefix.view()) {
            sawUnprovenHandoff |= slice.kind == Kind::GAP_UNPROVEN
                && slice.reason == Reason::UNPROVEN_HANDOFF;
        }
        if (!prefix.partitionRepresented || prefix.size == 0U)
            continue;
        const auto& last = prefix.slices[prefix.size - 1U];
        if (last.kind != Kind::SOURCE_CANDIDATE_NOT_QUALIFIED
            || !last.handoffPureNewProven
            || !last.loopTraversalProven
            || last.loopWrapCount < 2
            || last.outputEnd != prefix.processedWatermarkExclusive)
            continue;
        QCOMPARE(prefix.reason, Reason::UNPROVEN_HANDOFF);
        QCOMPARE(last.realizationId,
                 std::optional{core::RealizationId{2402}});
        QVERIFY(last.sourceBegin && last.sourceEnd);
        QVERIFY(*last.sourceBegin >= 4800);
        QVERIFY(*last.sourceEnd <= 14400);
        QCOMPARE(*last.sourceEnd - *last.sourceBegin,
                 last.outputEnd - last.outputBegin);
        recoveredAfterWrap = true;
    }
    QVERIFY(sawUnprovenHandoff); // actual mixed bytes were not promoted
    QVERIFY2(recoveredAfterWrap,
        "Output-time handoff proof must survive Source-frame wrap to loop begin.");
    QCOMPARE(sink->startCalls, starts);
    QCOMPARE(sink->stopCalls, stops);
}

void PlaybackSupportTest::c2D10Native44100IsNotInherentlyUnavailable()
{
    using Kind = platform::windows::internal::C2ConsumedSliceKind;
    using Reason = platform::windows::internal::C2CoverageProbeReason;
    auto pcm = make_buffer(44'100, audio::ChannelLayout::STEREO_LR, 3000);
    PlaybackEngine engine;
    auto output = std::make_unique<FakeOutput>(256U, 4U);
    auto* sink = output.get();
    QVERIFY(engine.install_pcm_candidate(pcm.view(), std::move(output),
        DeviceSampleFormat::PCM_S16, std::nullopt, nullptr,
        core::RealizationId{1802}));
    QVERIFY(engine.play());
    sink->set_processed_frames(20);
    const auto p = engine.c2_consumed_prefix();
    QCOMPARE(p.reason, Reason::MISSING_CHRONOLOGICAL_LEDGER);
    QVERIFY(p.partitionRepresented);
    QCOMPARE(p.size, std::size_t{1});
    QCOMPARE(p.slices[0].kind, Kind::SOURCE_CANDIDATE_NOT_QUALIFIED);
    QCOMPARE(p.slices[0].sourceBegin, std::optional<std::int64_t>{0});
    QCOMPARE(p.slices[0].sourceEnd, std::optional<std::int64_t>{20});
    QVERIFY(!p.certifiedForLiveTruePeak);
}

void PlaybackSupportTest::c2D15SrcRetirementObserverIsNegativeOnlyAndFailsClosed()
{
    using Reason = platform::windows::internal::C2CoverageProbeReason;
    using Kind = platform::windows::internal::C2ConsumedSliceKind;
    // A genuine FakeOutput sink clock, immutable generation-time owner, and
    // complete output accepted ledger are all required even for a NEGATIVE
    // no-future-FIR-dependency witness. No actual SRC LIVE claim is emitted.
    for (const auto& pair : std::array<std::pair<std::int64_t,
                                                std::int64_t>, 2>{{
             {44'100, 48'000}, {48'000, 44'100}}}) {
        const auto inputHz = pair.first;
        const auto outputHz = pair.second;
        auto inputRate = core::SampleRate::create(inputHz);
        auto outputRate = core::SampleRate::create(outputHz);
        QVERIFY(inputRate && outputRate);
        auto adapter = audio::PlaybackSampleRateAdapter::create(
            audio::PlaybackRateSpec{*inputRate.value(),
                *outputRate.value(), audio::ChannelLayout::STEREO_LR,
                frame_count(1'200)});
        QVERIFY(adapter);
        auto pcm = make_buffer(inputHz, audio::ChannelLayout::STEREO_LR, 1'200);
        PlaybackEngine engine;
        auto output = std::make_unique<FakeOutput>(8'192U, 4U);
        auto* sink = output.get();
        QVERIFY(engine.install_pcm_candidate(
            pcm.view(), std::move(output), DeviceSampleFormat::PCM_S16,
            std::move(*adapter.value()), nullptr, core::RealizationId{9'021}));
        QVERIFY(engine.play());
        // Nothing generated/queued is presumed actually consumed.
        const auto before = engine.c2_src_retirement_observation();
        QVERIFY(!before.noFutureSourcePrefixExclusive);
        // Multiple separately encoded/accepted SRC blocks are still one
        // immutable owner. Their merged GAP remains non-exact and source-free.
        const auto acceptedRuns = engine.c2_accepted_output_runs();
        QCOMPARE(acceptedRuns.size(), std::size_t{1});
        QCOMPARE(acceptedRuns[0].realizationId,
                 std::optional{core::RealizationId{9'021}});
        QCOMPARE(acceptedRuns[0].gapReason, Reason::UNPROVEN_SRC);
        QVERIFY(!acceptedRuns[0].exactOneToOne);
        QVERIFY(!acceptedRuns[0].sourceBegin);
        QVERIFY(!acceptedRuns[0].sourceEnd);
        sink->set_processed_frames(400);
        const auto observed = engine.c2_src_retirement_observation();
        QCOMPARE(observed.reason, Reason::UNPROVEN_SRC);
        QCOMPARE(observed.consumedOutputExclusive, std::int64_t{400});
        QVERIFY(observed.noFutureSourcePrefixExclusive.has_value());
        QVERIFY(*observed.noFutureSourcePrefixExclusive > 0);
        QVERIFY(*observed.noFutureSourcePrefixExclusive <= 1'200);
        const auto untouched = engine.c2_consumed_prefix();
        QVERIFY(untouched.partitionRepresented);
        QCOMPARE(untouched.slices[0].kind, Kind::GAP_UNPROVEN);
        QCOMPARE(untouched.slices[0].reason, Reason::UNPROVEN_SRC);
        QVERIFY(!untouched.certifiedForLiveTruePeak);
        // The detached Windows worker projection must carry an independently
        // bounded SRC frontier, while the original GAP stays ownerless.
        using platform::windows::internal::project_c2_prefix;
        const auto projected = project_c2_prefix(untouched, &observed);
        QCOMPARE(projected.reason,
                 platform::windows::WindowsConsumedGapReason::UNPROVEN_SRC);
        QCOMPARE(projected.srcRetiredSourceEnd,
                 observed.noFutureSourcePrefixExclusive);
        QCOMPARE(projected.srcRealizationId,
                 std::optional{core::RealizationId{9'021}});
        QCOMPARE(projected.srcInputRateHz, inputHz);
        QCOMPARE(projected.srcOutputRateHz, outputHz);
        QVERIFY(!projected.certifiedForLiveTruePeak);
        QVERIFY(!projected.slices[0].realizationId);
        QVERIFY(!projected.slices[0].sourceBegin);
        QVERIFY(!projected.slices[0].sourceEnd);
        auto torn = observed;
        ++torn.generation;
        QVERIFY(!project_c2_prefix(untouched, &torn).srcRetiredSourceEnd);
        torn = observed;
        ++torn.consumedOutputExclusive;
        QVERIFY(!project_c2_prefix(untouched, &torn).srcRetiredSourceEnd);
        torn = observed;
        torn.realizationId.reset();
        QVERIFY(!project_c2_prefix(untouched, &torn).srcRetiredSourceEnd);
        torn = observed;
        torn.sourceRateHz = 96'000;
        QVERIFY(!project_c2_prefix(untouched, &torn).srcRetiredSourceEnd);
        torn = observed;
        torn.noFutureSourcePrefixExclusive.reset();
        QVERIFY(!project_c2_prefix(untouched, &torn).srcRetiredSourceEnd);
        QVERIFY(!untouched.slices[0].sourceBegin);
        QVERIFY(!untouched.slices[0].sourceEnd);

        const auto stale = engine.c2_src_retirement_observation(
            observed.generation + 1U);
        QCOMPARE(stale.reason, Reason::STALE_GENERATION);
        QVERIFY(!stale.noFutureSourcePrefixExclusive);
        sink->set_processed_frames(9'999);
        const auto ahead = engine.c2_src_retirement_observation();
        QCOMPARE(ahead.reason, Reason::CLOCK_AHEAD_OF_GENERATED);
        QVERIFY(!ahead.noFutureSourcePrefixExclusive);
        sink->set_processed_frames(400);
        QVERIFY(engine.seek(core::FrameIndex{300}));
        const auto postSeek = engine.c2_src_retirement_observation();
        QVERIFY(!postSeek.noFutureSourcePrefixExclusive);

        // A looped replay is OBSERVABLE only within one actually consumed
        // SRC traversal. It never upgrades the underlying OUTPUT GAP.
        auto otherAdapter = audio::PlaybackSampleRateAdapter::create(
            audio::PlaybackRateSpec{*inputRate.value(),
                *outputRate.value(), audio::ChannelLayout::STEREO_LR,
                frame_count(1'200)});
        QVERIFY(otherAdapter);
        PlaybackEngine looping;
        auto loopOutput = std::make_unique<FakeOutput>(8'192U, 4U);
        auto* loopSink = loopOutput.get();
        QVERIFY(looping.install_pcm_candidate(
            pcm.view(), std::move(loopOutput), DeviceSampleFormat::PCM_S16,
            std::move(*otherAdapter.value()), nullptr, core::RealizationId{9'022}));
        auto region = core::FrameRange::create(
            core::FrameIndex{200}, core::FrameIndex{900});
        QVERIFY(region);
        QVERIFY(looping.set_loop(*region.value()));
        QVERIFY(looping.play());
        loopSink->set_processed_frames(400);
        const auto loopWitness = looping.c2_src_retirement_observation();
        QVERIFY(loopWitness.noFutureSourcePrefixExclusive.has_value());
        QVERIFY(loopWitness.loopTraversalProven);
        QCOMPARE(loopWitness.loopWrapCount, std::uint64_t{0});
        const auto loopGap = looping.c2_consumed_prefix();
        const auto projectedLoop = project_c2_prefix(loopGap, &loopWitness);
        QVERIFY(projectedLoop.srcLoopTraversalProven);
        QCOMPARE(projectedLoop.slices[0].kind,
                 platform::windows::WindowsConsumedSliceKind::GAP_UNPROVEN);
        QVERIFY(!projectedLoop.certifiedForLiveTruePeak);
    }
}

void PlaybackSupportTest::c2D15SrcPartialAcceptedWritesRetainOnlyDiagnosticOwner()
{
    using Reason = platform::windows::internal::C2CoverageProbeReason;
    using Kind = platform::windows::internal::C2ConsumedSliceKind;
    // Tiny output queue forces multiple independent SRC partial-write
    // acceptances. Future-dependency retirement must use the consumed
    // clock and a *single* immutable owner, not the UI source cursor.
    for (const auto& pair : std::array<std::pair<std::int64_t,
                                                std::int64_t>, 2>{{
             {44'100, 48'000}, {48'000, 44'100}}}) {
        auto inputRate = core::SampleRate::create(pair.first);
        auto outputRate = core::SampleRate::create(pair.second);
        QVERIFY(inputRate && outputRate);
        auto adapter = audio::PlaybackSampleRateAdapter::create(
            audio::PlaybackRateSpec{*inputRate.value(),
                *outputRate.value(), audio::ChannelLayout::STEREO_LR,
                frame_count(1'200)});
        QVERIFY(adapter);
        auto pcm = make_buffer(pair.first, audio::ChannelLayout::STEREO_LR, 1'200);
        PlaybackEngine engine;
        auto output = std::make_unique<FakeOutput>(256U, 4U);
        auto* sink = output.get();
        QVERIFY(engine.install_pcm_candidate(
            pcm.view(), std::move(output), DeviceSampleFormat::PCM_S16,
            std::move(*adapter.value()), nullptr, core::RealizationId{9'030}));
        QVERIFY(engine.play());
        QCOMPARE(engine.c2_accepted_output_runs().size(), std::size_t{1});
        QCOMPARE(engine.c2_accepted_output_runs()[0].outputEnd,
                 std::int64_t{64});
        auto notConsumed = engine.c2_src_retirement_observation();
        QVERIFY(!notConsumed.noFutureSourcePrefixExclusive);
        // A clock that jumps ahead of accepted bytes is a gap, never proof.
        sink->set_processed_frames(128);
        auto impossible = engine.c2_src_retirement_observation();
        QCOMPARE(impossible.reason, Reason::CLOCK_AHEAD_OF_ACCEPTED);
        QVERIFY(!impossible.noFutureSourcePrefixExclusive);
        sink->set_processed_frames(0);
        for (int i = 0; i < 8; ++i) {
            sink->consume_all();
            engine.tick();
        }
        const auto accepted = engine.c2_accepted_output_runs();
        QVERIFY(!accepted.empty());
        QVERIFY(accepted.front().outputEnd >= 512);
        for (const auto& run : accepted) {
            QCOMPARE(run.realizationId,
                     std::optional{core::RealizationId{9'030}});
            QCOMPARE(run.gapReason, Reason::UNPROVEN_SRC);
            QVERIFY(!run.exactOneToOne);
            QVERIFY(!run.sourceBegin && !run.sourceEnd);
        }
        const auto result = engine.c2_src_retirement_observation();
        QCOMPARE(result.reason, Reason::UNPROVEN_SRC);
        QVERIFY(result.noFutureSourcePrefixExclusive.has_value());
        QVERIFY(*result.noFutureSourcePrefixExclusive > 0);
        const auto consumed = engine.c2_consumed_prefix();
        QVERIFY(consumed.partitionRepresented);
        QCOMPARE(consumed.slices[0].kind, Kind::GAP_UNPROVEN);
        QVERIFY(!consumed.certifiedForLiveTruePeak);
        QVERIFY(!consumed.slices[0].sourceBegin);
        QVERIFY(!consumed.slices[0].sourceEnd);
    }
}


void PlaybackSupportTest::c2D16SrcRetirementTracksRealConsumedSinkClock()
{
    using Reason = platform::windows::internal::C2CoverageProbeReason;
    // A real PlaybackEngine + FakeOutput consumed clock, not a synthetic
    // projection snapshot: prove forward SOURCE retirement over >1 second
    // in both SRC directions while OUTPUT acceptance runs ahead of listening.
    for (const auto& pair : std::array<std::pair<std::int64_t,
                                                std::int64_t>, 2>{{
             {44'100, 48'000}, {48'000, 44'100}}}) {
        const auto sourceHz = pair.first;
        const auto outputHz = pair.second;
        const auto inputRate = core::SampleRate::create(sourceHz);
        const auto outputRate = core::SampleRate::create(outputHz);
        QVERIFY(inputRate && outputRate);
        const auto adapter = audio::PlaybackSampleRateAdapter::create(
            audio::PlaybackRateSpec{*inputRate.value(), *outputRate.value(),
                audio::ChannelLayout::STEREO_LR, frame_count(2 * sourceHz)});
        QVERIFY(adapter);
        auto pcm = make_buffer(
            sourceHz, audio::ChannelLayout::STEREO_LR, 2 * sourceHz);
        PlaybackEngine engine;
        auto output = std::make_unique<FakeOutput>(4'096U, 4U);
        auto* sink = output.get();
        QVERIFY(engine.install_pcm_candidate(
            pcm.view(), std::move(output), DeviceSampleFormat::PCM_S16,
            std::move(*adapter.value()), nullptr, core::RealizationId{9'181}));
        QVERIFY(engine.play());

        // Encoding and enqueueing a whole block cannot retire any SOURCE
        // frame before the output device consumes at least one OUTPUT frame.
        const auto unconsumed = engine.c2_src_retirement_observation();
        QCOMPARE(unconsumed.consumedOutputExclusive, std::int64_t{0});
        QVERIFY(!unconsumed.noFutureSourcePrefixExclusive);

        std::int64_t lastOutput = 0;
        std::int64_t lastRetiredSource = 0;
        bool exceededOneSecond = false;
        for (int block = 0; block < 128; ++block) {
            // Consume the exact output queue, then refill from the same
            // source owner. Production output chronology is independently
            // recorded by the playback engine during each successful write.
            sink->consume_all();
            engine.tick();
            const auto current = engine.c2_src_retirement_observation();
            QCOMPARE(current.reason, Reason::UNPROVEN_SRC);
            QVERIFY(current.consumedOutputExclusive > lastOutput);
            QVERIFY(current.noFutureSourcePrefixExclusive.has_value());
            const auto sourceEnd =
                *current.noFutureSourcePrefixExclusive;
            QVERIFY(sourceEnd >= lastRetiredSource);
            QVERIFY(sourceEnd <= 2 * sourceHz);
            const auto consumed = engine.c2_consumed_prefix();
            QVERIFY(consumed.partitionRepresented);
            QVERIFY(!consumed.certifiedForLiveTruePeak);
            QCOMPARE(consumed.processedWatermarkExclusive,
                     current.consumedOutputExclusive);
            lastOutput = current.consumedOutputExclusive;
            lastRetiredSource = sourceEnd;
            if (lastOutput >= outputHz + outputHz / 10) {
                exceededOneSecond = true;
                break;
            }
        }
        QVERIFY(exceededOneSecond);
        // With more than 1.1 sec of physically simulated sink consumption,
        // the strict no-future-FIR-dependency frontier must retire at least
        // 1 sec of original SOURCE_PROCESSING_RATE samples.
        QVERIFY(lastRetiredSource >= sourceHz);

        // A new pump without sink consumption may enqueue OUTPUT samples,
        // but must never advance the already consumed SOURCE frontier.
        engine.tick();
        const auto stationary = engine.c2_src_retirement_observation();
        QCOMPARE(stationary.consumedOutputExclusive, lastOutput);
        QCOMPARE(stationary.noFutureSourcePrefixExclusive,
                 std::optional<std::int64_t>{lastRetiredSource});

        // An impossible sink clock must fail closed instead of manufacturing
        // extra SOURCE retirement even if the decoded track is much longer.
        sink->set_processed_frames(lastOutput + 3'000);
        QVERIFY(!engine.c2_src_retirement_observation()
            .noFutureSourcePrefixExclusive);
        sink->set_processed_frames(lastOutput);
        const auto restored = engine.c2_src_retirement_observation();
        QCOMPARE(restored.noFutureSourcePrefixExclusive,
                 std::optional<std::int64_t>{lastRetiredSource});
    }
}


void PlaybackSupportTest::c2D17SrcSeekRebasesOnlyActuallyConsumedOutput()
{
    using Reason = platform::windows::internal::C2CoverageProbeReason;
    using platform::windows::internal::project_c2_prefix;
    for (const auto& pair : std::array<std::pair<std::int64_t,
                                                std::int64_t>, 2>{{
             {44'100, 48'000}, {48'000, 44'100}}}) {
        const auto inputHz = pair.first;
        const auto outputHz = pair.second;
        auto inputRate = core::SampleRate::create(inputHz);
        auto outputRate = core::SampleRate::create(outputHz);
        QVERIFY(inputRate && outputRate);
        auto adapter = audio::PlaybackSampleRateAdapter::create(
            audio::PlaybackRateSpec{*inputRate.value(), *outputRate.value(),
                audio::ChannelLayout::STEREO_LR, frame_count(4 * inputHz)});
        QVERIFY(adapter);
        auto pcm = make_buffer(inputHz,
            audio::ChannelLayout::STEREO_LR, 4 * inputHz);
        PlaybackEngine engine;
        auto output = std::make_unique<FakeOutput>(4'096U, 4U);
        auto* sink = output.get();
        QVERIFY(engine.install_pcm_candidate(
            pcm.view(), std::move(output), DeviceSampleFormat::PCM_S16,
            std::move(*adapter.value()), nullptr, core::RealizationId{9'201}));
        QVERIFY(engine.play());
        const auto original = engine.c2_src_retirement_observation();
        const auto firstGeneration = original.generation;

        // Mid-play seek changes the real generation and OUTPUT absolute
        // start; the first queued block is NOT yet audible/consumed.
        const auto seekSource = inputHz + inputHz / 7;
        QVERIFY(engine.seek(core::FrameIndex{seekSource}));
        auto zero = engine.c2_src_retirement_observation();
        QVERIFY(zero.generation > firstGeneration);
        QCOMPARE(zero.consumedOutputExclusive, std::int64_t{0});
        QVERIFY(!zero.noFutureSourcePrefixExclusive);
        QVERIFY(!zero.firstSourceFrame);
        QCOMPARE(engine.c2_src_retirement_observation(firstGeneration).reason,
                 Reason::STALE_GENERATION);

        std::int64_t lastRetired = 0;
        for (int i = 0; i < 18; ++i) {
            sink->consume_all();
            engine.tick();
            const auto watched = engine.c2_src_retirement_observation();
            QCOMPARE(watched.reason, Reason::UNPROVEN_SRC);
            QVERIFY(watched.firstSourceFrame.has_value());
            QVERIFY(watched.noFutureSourcePrefixExclusive.has_value());
            QVERIFY(*watched.firstSourceFrame >= seekSource);
            QVERIFY(*watched.firstSourceFrame <= seekSource + 1);
            QVERIFY(*watched.noFutureSourcePrefixExclusive
                    > *watched.firstSourceFrame);
            QVERIFY(*watched.noFutureSourcePrefixExclusive >= lastRetired);
            QVERIFY(*watched.noFutureSourcePrefixExclusive <= 4 * inputHz);
            lastRetired = *watched.noFutureSourcePrefixExclusive;
            const auto projected = project_c2_prefix(
                engine.c2_consumed_prefix(), &watched);
            QVERIFY(projected.srcRetiredSourceBegin.has_value());
            QCOMPARE(projected.srcRetiredSourceBegin,
                     watched.firstSourceFrame);
            QCOMPARE(projected.srcRetiredSourceEnd,
                     watched.noFutureSourcePrefixExclusive);
            QVERIFY(!projected.certifiedForLiveTruePeak);
            QCOMPARE(projected.retainedOutputBegin, std::int64_t{0});
            QCOMPARE(projected.slices[0].outputBegin, std::int64_t{0});
            QVERIFY(!projected.slices[0].sourceBegin);
        }
        QVERIFY(lastRetired > seekSource + inputHz / 10);

        // Seeking while stopped and pressing PLAY must reestablish another
        // independent SOURCE origin; no earlier consumed peak may survive.
        QVERIFY(engine.stop());
        const auto nextSeek = inputHz / 2 + 11;
        QVERIFY(engine.seek(core::FrameIndex{nextSeek}));
        QVERIFY(engine.play());
        sink->consume_all();
        engine.tick();
        const auto startedAgain = engine.c2_src_retirement_observation();
        QVERIFY(startedAgain.firstSourceFrame.has_value());
        QVERIFY(*startedAgain.firstSourceFrame >= nextSeek);
        QVERIFY(*startedAgain.firstSourceFrame <= nextSeek + 1);
        QVERIFY(startedAgain.noFutureSourcePrefixExclusive.has_value());
        QVERIFY(*startedAgain.noFutureSourcePrefixExclusive
                > *startedAgain.firstSourceFrame);
        QVERIFY(startedAgain.generation > zero.generation);

        // Loop configuration still invalidates this single traversal SRC
        // observer; no cross-wrap values are ever published by this proof.
        auto loop = core::FrameRange::create(
            core::FrameIndex{inputHz / 2},
            core::FrameIndex{inputHz});
        QVERIFY(loop);
        QVERIFY(engine.set_loop(*loop.value()));
        QVERIFY(!engine.c2_src_retirement_observation()
            .noFutureSourcePrefixExclusive);
    }
}


void PlaybackSupportTest::c2D18SrcLoopRecoversAtEachActuallyConsumedWrap()
{
    using Reason = platform::windows::internal::C2CoverageProbeReason;
    using platform::windows::internal::project_c2_prefix;
    for (const auto& pair :
         std::array<std::pair<std::int64_t, std::int64_t>, 2>{{
             {44'100, 48'000}, {48'000, 44'100}}}) {
        const auto sourceHz = pair.first;
        const auto outputHz = pair.second;
        auto sourceRate = core::SampleRate::create(sourceHz);
        auto sinkRate = core::SampleRate::create(outputHz);
        QVERIFY(sourceRate && sinkRate);
        auto adapter = audio::PlaybackSampleRateAdapter::create(
            audio::PlaybackRateSpec{*sourceRate.value(), *sinkRate.value(),
                audio::ChannelLayout::STEREO_LR, frame_count(4 * sourceHz)});
        QVERIFY(adapter);
        auto pcm = make_buffer(
            sourceHz, audio::ChannelLayout::STEREO_LR, 4 * sourceHz);
        PlaybackEngine engine;
        auto device = std::make_unique<FakeOutput>(16'384U, 4U);
        auto* sink = device.get();
        QVERIFY(engine.install_pcm_candidate(
            pcm.view(), std::move(device), DeviceSampleFormat::PCM_S16,
            std::move(*adapter.value()), nullptr, core::RealizationId{9'301}));
        auto loop = core::FrameRange::create(
            core::FrameIndex{sourceHz}, core::FrameIndex{3 * sourceHz});
        QVERIFY(loop);
        QVERIFY(engine.set_loop(*loop.value()));
        QVERIFY(engine.seek(core::FrameIndex{sourceHz}));
        QVERIFY(engine.play());
        const auto firstGeneration = engine.c2_consumed_prefix().generation;
        QVERIFY(!engine.c2_src_retirement_observation()
            .noFutureSourcePrefixExclusive);

        std::int64_t lastConsumed = 0;
        std::uint64_t maxProvenWrap = 0;
        std::int64_t earliestAfterWrap = 0;
        bool sawFirst = false;
        bool sawWrapped = false;
        for (int i = 0; i < 150; ++i) {
            sink->consume_all();
            engine.tick();
            const auto consumed = engine.c2_src_retirement_observation();
            QCOMPARE(consumed.reason, Reason::UNPROVEN_SRC);
            QVERIFY(consumed.consumedOutputExclusive > lastConsumed);
            lastConsumed = consumed.consumedOutputExclusive;
            if (!consumed.noFutureSourcePrefixExclusive) continue;
            QVERIFY(consumed.loopTraversalProven);
            QCOMPARE(consumed.generation, firstGeneration);
            QVERIFY(consumed.firstSourceFrame.has_value());
            QVERIFY(*consumed.firstSourceFrame >= sourceHz);
            QVERIFY(*consumed.firstSourceFrame <= sourceHz + 1);
            QVERIFY(*consumed.noFutureSourcePrefixExclusive
                    > *consumed.firstSourceFrame);
            QVERIFY(*consumed.noFutureSourcePrefixExclusive <= 3 * sourceHz);
            QVERIFY(consumed.loopWrapCount >= maxProvenWrap);
            maxProvenWrap = consumed.loopWrapCount;
            const auto projected = project_c2_prefix(
                engine.c2_consumed_prefix(), &consumed);
            QVERIFY(projected.srcLoopTraversalProven);
            QCOMPARE(projected.srcLoopWrapCount, consumed.loopWrapCount);
            QCOMPARE(projected.srcRetiredSourceBegin,
                     consumed.firstSourceFrame);
            QCOMPARE(projected.srcRetiredSourceEnd,
                     consumed.noFutureSourcePrefixExclusive);
            QCOMPARE(projected.srcConsumedOutputBegin,
                     consumed.consumedOutputBegin);
            QVERIFY(!projected.certifiedForLiveTruePeak);
            // The entire SRC sink ledger is still a GAP, never 1:1 proof.
            for (const auto& part : projected.view()) {
                QCOMPARE(part.kind,
                         platform::windows::WindowsConsumedSliceKind::GAP_UNPROVEN);
                QVERIFY(!part.sourceBegin && !part.sourceEnd);
            }
            if (consumed.loopWrapCount == 0) {
                sawFirst = true;
            } else {
                sawWrapped = true;
                if (earliestAfterWrap == 0)
                    earliestAfterWrap = consumed.consumedOutputBegin;
                QVERIFY(consumed.consumedOutputBegin > 0);
                QVERIFY(*consumed.firstSourceFrame >= sourceHz);
                QVERIFY(consumed.consumedOutputBegin >= earliestAfterWrap);
            }
            if (maxProvenWrap >= 2) break;
        }
        QVERIFY(sawFirst);
        QVERIFY(sawWrapped);
        QVERIFY(maxProvenWrap >= 2);
        QVERIFY(earliestAfterWrap > 0);

        // Switching Loop Region OFF must preserve already queued PCM, and
        // recover once a wholly consumed non-loop SRC traversal becomes
        // audible. Until that boundary, even a true sink clock is not proof.
        QVERIFY(engine.set_loop(std::nullopt));
        QVERIFY(!engine.c2_src_retirement_observation()
                    .noFutureSourcePrefixExclusive);
        bool recoveredAfterOff = false;
        for (int i = 0; i < 45; ++i) {
            sink->consume_all();
            engine.tick();
            const auto off = engine.c2_src_retirement_observation();
            if (off.noFutureSourcePrefixExclusive
                && !off.loopTraversalProven) {
                const auto projected = project_c2_prefix(
                    engine.c2_consumed_prefix(), &off);
                QVERIFY(projected.srcRetiredSourceEnd.has_value());
                QVERIFY(!projected.srcLoopTraversalProven);
                QCOMPARE(projected.srcLoopWrapCount, off.loopWrapCount);
                recoveredAfterOff = true;
                break;
            }
        }
        QVERIFY(recoveredAfterOff);
        // The output watermark and owner cannot masquerade as another
        // consumed generation, even if its loop region was unchanged.
        QCOMPARE(engine.c2_src_retirement_observation(firstGeneration + 1)
                     .reason, Reason::STALE_GENERATION);
        QVERIFY(!engine.c2_src_retirement_observation(firstGeneration + 1)
                    .noFutureSourcePrefixExclusive);
        QVERIFY(engine.stop());
        QVERIFY(!engine.c2_src_retirement_observation()
            .noFutureSourcePrefixExclusive);
    }
}


void PlaybackSupportTest::c2D19ArmedLoopSeekBeforeInsideAfterRetainsConsumedProof()
{
    using platform::windows::internal::project_c2_prefix;
    using Reason = platform::windows::internal::C2CoverageProbeReason;
    for (const auto& pair :
         std::array<std::pair<std::int64_t, std::int64_t>, 2>{{
             {44'100, 48'000}, {48'000, 44'100}}}) {
        const auto sourceHz = pair.first;
        const auto outputHz = pair.second;
        auto inputRate = core::SampleRate::create(sourceHz);
        auto deviceRate = core::SampleRate::create(outputHz);
        QVERIFY(inputRate && deviceRate);
        auto adapter = audio::PlaybackSampleRateAdapter::create(
            audio::PlaybackRateSpec{*inputRate.value(), *deviceRate.value(),
                audio::ChannelLayout::STEREO_LR, frame_count(4 * sourceHz)});
        QVERIFY(adapter);
        auto pcm = make_buffer(sourceHz, audio::ChannelLayout::STEREO_LR,
            4 * sourceHz);
        PlaybackEngine engine;
        auto device = std::make_unique<FakeOutput>(16'384U, 4U);
        auto* sink = device.get();
        QVERIFY(engine.install_pcm_candidate(
            pcm.view(), std::move(device), DeviceSampleFormat::PCM_S16,
            std::move(*adapter.value()), nullptr, core::RealizationId{9'401}));
        const auto loop = *core::FrameRange::create(
            core::FrameIndex{sourceHz}, core::FrameIndex{2 * sourceHz}).value();
        QVERIFY(engine.set_loop(loop));
        const std::array<std::int64_t, 3> seeks{
            sourceHz / 2, sourceHz + sourceHz / 4,
            2 * sourceHz + sourceHz / 4};
        std::uint64_t lastGeneration = 0;
        for (std::size_t index = 0; index < seeks.size(); ++index) {
            QVERIFY(engine.seek(core::FrameIndex{seeks[index]}));
            if (index == 0U) QVERIFY(engine.play());
            const auto snapshot = engine.snapshot();
            QVERIFY(snapshot);
            QCOMPARE(snapshot.value()->state, core::PlaybackState::PLAYING);
            QCOMPARE(snapshot.value()->loop, std::optional{loop});
            QCOMPARE(snapshot.value()->position.value(), seeks[index]);
            const auto generation = engine.c2_consumed_prefix().generation;
            QVERIFY(generation > lastGeneration);
            lastGeneration = generation;
            // No generated/queued future output can prove a recent reading.
            QVERIFY(!engine.c2_src_retirement_observation()
                .noFutureSourcePrefixExclusive);
            bool got = false;
            for (int tick = 0; tick < 3; ++tick) {
                sink->consume_all();
                engine.tick();
                const auto proof = engine.c2_src_retirement_observation();
                QCOMPARE(proof.reason, Reason::UNPROVEN_SRC);
                if (!proof.noFutureSourcePrefixExclusive) continue;
                QVERIFY(proof.firstSourceFrame.has_value());
                QVERIFY(*proof.firstSourceFrame >= seeks[index]);
                QVERIFY(*proof.firstSourceFrame <= seeks[index] + 1);
                QVERIFY(*proof.noFutureSourcePrefixExclusive
                    > *proof.firstSourceFrame);
                QVERIFY(*proof.noFutureSourcePrefixExclusive
                    <= 4 * sourceHz);
                QCOMPARE(proof.loopTraversalProven, index != 2U);
                QCOMPARE(proof.loopWrapCount, std::uint64_t{0});
                const auto projected = project_c2_prefix(
                    engine.c2_consumed_prefix(), &proof);
                QVERIFY(projected.srcRetiredSourceBegin.has_value());
                QVERIFY(projected.srcRetiredSourceEnd.has_value());
                QCOMPARE(projected.srcLoopTraversalProven, index != 2U);
                QCOMPARE(projected.srcLoopWrapCount, std::uint64_t{0});
                QVERIFY(!projected.certifiedForLiveTruePeak);
                if (index == 2U) {
                    // Armed loop remains in snapshot but sink consumes normal
                    // post-region SOURCE frames. A real proof must recover.
                    QVERIFY(*projected.srcRetiredSourceBegin
                        >= loop.end().value());
                }
                got = true;
            }
            QVERIFY(got);
        }
        QVERIFY(engine.stop());
    }

    // Native 1:1 must likewise recover: an armed loop is not a traversed
    // loop after the playhead is deliberately sought beyond its end.
    auto pcm = make_buffer(48'000, audio::ChannelLayout::STEREO_LR,
        4 * 48'000);
    PlaybackEngine direct;
    auto device = std::make_unique<FakeOutput>(16'384U, 4U);
    auto* sink = device.get();
    QVERIFY(direct.install_pcm_candidate(pcm.view(), std::move(device),
        DeviceSampleFormat::PCM_S16, std::nullopt, nullptr,
        core::RealizationId{9'402}));
    const auto loop = *core::FrameRange::create(
        core::FrameIndex{48'000}, core::FrameIndex{96'000}).value();
    QVERIFY(direct.set_loop(loop));
    QVERIFY(direct.seek(core::FrameIndex{108'000}));
    QVERIFY(direct.play());
    for (int tick = 0; tick < 3; ++tick) {
        sink->consume_all();
        direct.tick();
    }
    const auto observed = direct.c2_consumed_prefix();
    QVERIFY(observed.partitionRepresented);
    QVERIFY(observed.size >= std::size_t{1});
    const auto& tail = observed.slices[observed.size - 1U];
    QCOMPARE(tail.kind,
        platform::windows::internal::C2ConsumedSliceKind::SOURCE_CANDIDATE_NOT_QUALIFIED);
    QVERIFY(tail.sourceBegin.has_value());
    QVERIFY(*tail.sourceBegin >= loop.end().value());
    QVERIFY(!tail.loopTraversalProven);
    QCOMPARE(direct.snapshot().value()->loop, std::optional{loop});
}

}  // namespace rgsml::tests

QTEST_APPLESS_MAIN(rgsml::tests::PlaybackSupportTest)

#include "test_playback_support.moc"
