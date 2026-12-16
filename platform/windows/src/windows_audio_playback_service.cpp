// Windows SDK min/max macros break std::numeric_limits<T>::max() and
// standard algorithms. Declare NOMINMAX before any Qt or platform header.
#if defined(_WIN32) && !defined(NOMINMAX)
#define NOMINMAX
#endif

#include <rgsml/platform/windows/windows_audio_playback_service.hpp>

#include "internal/playback_support.hpp"
#include "internal/stopped_pair_qualification.hpp"
#include "internal/stopped_pair_endpoint.hpp"
#include "internal/c2_consumed_prefix_projection.hpp"

#include <rgsml/analysis/live_spectrum_analyzer.hpp>
#include <rgsml/audio/wav_reader.hpp>
#include <rgsml/audio/monitoring_pcm_candidate.hpp>
#include <rgsml/audio/monitoring_frame_map.hpp>
#include <rgsml/audio/monitoring_rate_memory_advisor.hpp>
#include <rgsml/platform/windows/windows_resource_reader.hpp>

#include <QAudioDevice>
#include <QAudioFormat>
#include <QAudioSink>
#include <QByteArray>
#include <QIODevice>
#include <QMediaDevices>
#include <QMetaObject>
#include <QMutex>
#include <QMutexLocker>
#include <QObject>
#include <QThread>
#include <QTimer>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
// Third-party / previously imported SDK headers may already have installed
// legacy macros before NOMINMAX was applied. Keep this translation unit
// macro-free so existing playback math is unchanged.
#ifdef min
#undef min
#endif
#ifdef max
#undef max
#endif
// The Win32 headers also define ERROR as a numeric macro, which
// would rewrite our playback OutputState::ERROR enum into an invalid token.
#ifdef ERROR
#undef ERROR
#endif
#endif

#include <algorithm>
#include <cstring>
#include <limits>
#include <memory>
#include <new>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

namespace rgsml::platform::windows {
namespace {

using internal::DeviceSampleFormat;
using internal::IPlaybackOutput;
using internal::OutputState;

template <typename T>
[[nodiscard]] core::Result<T> failure(
    core::ErrorCode code,
    const char* message)
{
    return core::Result<T>::failure(core::Error{code, message});
}

[[nodiscard]] core::Status status_failure(
    core::ErrorCode code,
    const char* message)
{
    return core::Status::failure(core::Error{code, message});
}

class BufferedAudioDevice final : public QIODevice {
public:
    explicit BufferedAudioDevice(qsizetype capacity)
        : capacity_(capacity)
        , buffer_(static_cast<std::size_t>(capacity), std::byte{0})
    {
        open(QIODevice::ReadOnly);
    }

    [[nodiscard]] std::size_t writable_bytes() const noexcept
    {
        const auto head = head_.load(std::memory_order_relaxed);
        const auto tail = tail_.load(std::memory_order_acquire);
        const auto count = (head >= tail) ? (head - tail) : (capacity_ - (tail - head));
        return static_cast<std::size_t>(capacity_ - 1 - count);
    }

    [[nodiscard]] std::size_t queued_bytes() const noexcept
    {
        const auto head = head_.load(std::memory_order_acquire);
        const auto tail = tail_.load(std::memory_order_relaxed);
        return static_cast<std::size_t>((head >= tail) ? (head - tail) : (capacity_ - (tail - head)));
    }

    [[nodiscard]] std::size_t append(std::span<const std::byte> bytes)
    {
        const auto available = writable_bytes();
        const auto accepted = std::min(available, bytes.size());
        if (accepted == 0) {
            return 0;
        }

        auto head = head_.load(std::memory_order_relaxed);
        for (std::size_t i = 0; i < accepted; ++i) {
            buffer_[head] = bytes[i];
            head = (head + 1) % capacity_;
        }
        head_.store(head, std::memory_order_release);
        emit readyRead();
        return accepted;
    }

    void clear() noexcept
    {
        tail_.store(head_.load(std::memory_order_relaxed), std::memory_order_release);
    }

    void attach_analyzer(
        rgsml::analysis::LiveSpectrumAnalyzer* analyzer,
        std::uint32_t sampleRate,
        std::uint8_t channels,
        rgsml::analysis::SampleEncoding encoding)
    {
        sampleRate_ = sampleRate;
        channelCount_ = channels;
        encoding_ = encoding;
        analyzer_.store(analyzer, std::memory_order_release);
    }

    [[nodiscard]] bool isSequential() const override
    {
        return true;
    }

    [[nodiscard]] qint64 bytesAvailable() const override
    {
        return static_cast<qint64>(queued_bytes()) + QIODevice::bytesAvailable();
    }

protected:
    qint64 readData(char* destination, qint64 maximumBytes) override
    {
        if (maximumBytes <= 0) {
            return 0;
        }
        const auto available = queued_bytes();
        const auto count = std::min(static_cast<std::size_t>(maximumBytes), available);
        if (count == 0) {
            return 0;
        }

        auto tail = tail_.load(std::memory_order_relaxed);
        for (std::size_t i = 0; i < count; ++i) {
            destination[i] = static_cast<char>(buffer_[tail]);
            tail = (tail + 1) % capacity_;
        }
        tail_.store(tail, std::memory_order_release);

        auto* analyzer = analyzer_.load(std::memory_order_acquire);
        if (analyzer != nullptr) {
            analyzer->push_audio_bytes(
                destination,
                count,
                sampleRate_,
                channelCount_,
                encoding_);
        }

        return static_cast<qint64>(count);
    }

    qint64 writeData(const char*, qint64) override
    {
        return -1;
    }

private:
    std::size_t capacity_;
    std::vector<std::byte> buffer_;
    std::atomic<std::size_t> head_{0};
    std::atomic<std::size_t> tail_{0};

    std::atomic<rgsml::analysis::LiveSpectrumAnalyzer*> analyzer_{nullptr};
    std::uint32_t sampleRate_{44100};
    std::uint8_t channelCount_{2};
    rgsml::analysis::SampleEncoding encoding_{rgsml::analysis::SampleEncoding::IEEE_FLOAT32};
};

// Experimental monitor and finite private A/B routes pin an endpoint across prepare/play.
struct MonitoringEndpointLock final {
    QByteArray deviceId;
    int preferredRateHz;
};

[[nodiscard]] std::string_view opaque_device_id(const QByteArray& id) noexcept
{
    return {id.constData(),static_cast<std::size_t>(id.size())};
}

class QtPlaybackOutput final : public IPlaybackOutput {
public:
    // Fixed, preallocated queue: 0.68s at 48k stereo float32 for SRC jitter.
    static constexpr qsizetype kQueueCapacityBytes = 256 * 1024;

    QtPlaybackOutput(QAudioDevice device,QAudioFormat format,
        std::optional<MonitoringEndpointLock> monitorLock=std::nullopt)
        : device_(std::move(device))
        , format_(format)
        , queue_(kQueueCapacityBytes)
        , monitorLock_(std::move(monitorLock))
    {
    }

    ~QtPlaybackOutput() noexcept override
    {
        static_cast<void>(stop());
    }

    [[nodiscard]] std::size_t writable_bytes() const noexcept override
    {
        return queue_.writable_bytes();
    }

    [[nodiscard]] std::size_t queued_bytes() const noexcept override
    {
        return queue_.queued_bytes();
    }

    [[nodiscard]] core::Result<std::size_t> enqueue(
        std::span<const std::byte> bytes) override
    {
        return core::Result<std::size_t>::success(queue_.append(bytes));
    }

    void clear_queue() noexcept override
    {
        queue_.clear();
    }

    void attach_analyzer(
        rgsml::analysis::LiveSpectrumAnalyzer* analyzer) override
    {
        const auto sampleRate = static_cast<std::uint32_t>(format_.sampleRate());
        const auto channels = static_cast<std::uint8_t>(format_.channelCount());
        const auto encoding = (format_.sampleFormat() == QAudioFormat::Float)
            ? rgsml::analysis::SampleEncoding::IEEE_FLOAT32
            : rgsml::analysis::SampleEncoding::PCM16_LE;
        queue_.attach_analyzer(analyzer, sampleRate, channels, encoding);
    }

    [[nodiscard]] core::Status start() override
    {
        const auto currentDefault = QMediaDevices::defaultAudioOutput();
        if (currentDefault.isNull()
            || currentDefault.mode() != QAudioDevice::Output) {
            return status_failure(core::ErrorCode::UnsupportedOperation,
                "AUDIO_DEVICE_DISAPPEARED_BEFORE_START");
        }
        if(!monitor_endpoint_matches(currentDefault))
            return status_failure(core::ErrorCode::UnsupportedOperation,
                "MONITOR_ENDPOINT_CHANGED_BEFORE_START: regenerate device PCM.");
        // All OUTPUT candidates (ordinary SOURCE, terminal and private
        // monitor) must use the exact physical endpoint observed at
        // construction, not merely any later default with matching Hz.
        // A hotplug between PCM/FIR admission and Qt's actual start()
        // otherwise silently migrates SOURCE audio to a different device.
        const auto expectedId=device_.id();
        const auto currentId=currentDefault.id();
        if(!internal::monitoring_endpoint_is_current(
              opaque_device_id(expectedId),
              device_.preferredFormat().sampleRate(),
              opaque_device_id(currentId),
              currentDefault.preferredFormat().sampleRate(),
              currentDefault.isFormatSupported(format_))) {
            return status_failure(core::ErrorCode::UnsupportedOperation,
                "AUDIO_DEVICE_ENDPOINT_CHANGED_BEFORE_START: new prepare required");
        }
        device_ = currentDefault;
        try {
            sink_ = std::make_unique<QAudioSink>(device_, format_);
        } catch (const std::bad_alloc&) {
            return status_failure(
                core::ErrorCode::IoFailure,
                "Unable to allocate the Windows audio sink.");
        }
        if (sink_->isNull()) {
            sink_.reset();
            return status_failure(
                core::ErrorCode::UnsupportedOperation,
                "The default Windows audio sink could not be created.");
        }
        sink_->setBufferSize(static_cast<qsizetype>(64 * 1024));
        sink_->start(&queue_);
        if (sink_->error() != QtAudio::NoError) {
            const auto mapped = error();
            sink_->stop();
            sink_.reset();
            return core::Status::failure(mapped.value_or(core::Error{
                core::ErrorCode::IoFailure,
                "The Windows audio sink failed to start."}));
        }
        return core::Status::success();
    }

    [[nodiscard]] core::Status suspend() override
    {
        if (!sink_ || sink_->state() != QtAudio::ActiveState) {
            return status_failure(
                core::ErrorCode::InvalidState,
                "The Windows audio sink is not active.");
        }
        sink_->suspend();
        if(const auto backendError=error())
            return core::Status::failure(*backendError);
        return core::Status::success();
    }

    [[nodiscard]] core::Status resume() override
    {
        const auto currentDefault=QMediaDevices::defaultAudioOutput();
        if(monitorLock_ && !monitor_endpoint_matches(currentDefault))
            return status_failure(core::ErrorCode::UnsupportedOperation,
                "MONITOR_ENDPOINT_CHANGED_BEFORE_RESUME: regenerate device PCM.");
        if (!sink_ || sink_->state() != QtAudio::SuspendedState) {
            return status_failure(
                core::ErrorCode::InvalidState,
                "The Windows audio sink is not suspended.");
        }
        const auto expectedId=device_.id();
        const auto currentId=currentDefault.id();
        if(currentDefault.isNull()
           ||currentDefault.mode()!=QAudioDevice::Output
           ||!internal::monitoring_endpoint_is_current(
                opaque_device_id(expectedId),
                device_.preferredFormat().sampleRate(),
                opaque_device_id(currentId),
                currentDefault.preferredFormat().sampleRate(),
                currentDefault.isFormatSupported(format_)))
            return status_failure(core::ErrorCode::UnsupportedOperation,
                "AUDIO_DEVICE_ENDPOINT_CHANGED_BEFORE_RESUME");
        sink_->resume();
        if(const auto backendError=error())
            return core::Status::failure(*backendError);
        return core::Status::success();
    }

    [[nodiscard]] core::Status stop() override
    {
        if (sink_) {
            sink_->stop();
            sink_.reset();
        }
        queue_.clear();
        return core::Status::success();
    }

    [[nodiscard]] std::int64_t processed_frames() const noexcept override
    {
        if (!sink_) {
            return 0;
        }
        const auto microseconds = std::max<qint64>(0, sink_->processedUSecs());
        const long double frames = static_cast<long double>(microseconds)
            * static_cast<long double>(format_.sampleRate()) / 1'000'000.0L;
        if (frames >= static_cast<long double>(
                std::numeric_limits<std::int64_t>::max())) {
            return std::numeric_limits<std::int64_t>::max();
        }
        return static_cast<std::int64_t>(frames);
    }

    [[nodiscard]] OutputState state() const noexcept override
    {
        if (!sink_) {
            return OutputState::STOPPED;
        }
        if (sink_->error() != QtAudio::NoError) {
            return OutputState::ERROR;
        }
        switch (sink_->state()) {
        case QtAudio::ActiveState:
            return OutputState::ACTIVE;
        case QtAudio::SuspendedState:
            return OutputState::SUSPENDED;
        case QtAudio::IdleState:
            return OutputState::IDLE;
        case QtAudio::StoppedState:
            return OutputState::STOPPED;
        }
        return OutputState::ERROR;
    }

    [[nodiscard]] std::optional<core::Error> error() const override
    {
        // Owner-thread PlaybackEngine::tick() queries error() BEFORE pumping
        // more bytes. A mid-playback default-device or preferred-rate change
        // must stop this monitoring epoch, not retarget its already-resampled
        // PCM or claim a new M17/M16 LIVE realization. Normal SOURCE and M17
        // terminal sinks have no monitorLock_ and keep existing behavior.
        if(sink_ && monitorLock_
           && !monitor_endpoint_matches(QMediaDevices::defaultAudioOutput()))
            return core::Error{core::ErrorCode::UnsupportedOperation,
                "MONITOR_ENDPOINT_CHANGED_WHILE_PLAYING: regenerate device PCM."};
        if (!sink_ || sink_->error() == QtAudio::NoError) {
            return std::nullopt;
        }
        switch (sink_->error()) {
        case QtAudio::OpenError:
            return core::Error{
                core::ErrorCode::AccessDenied,
                "The default Windows audio output could not be opened."};
        case QtAudio::UnderrunError:
            return core::Error{
                core::ErrorCode::IoFailure,
                "The Windows audio output reported an underrun."};
        case QtAudio::IOError:
            return core::Error{
                core::ErrorCode::IoFailure,
                "The Windows audio output reported an I/O failure."};
        case QtAudio::FatalError:
            return core::Error{
                core::ErrorCode::IoFailure,
                "The Windows audio output reported a fatal backend failure."};
        case QtAudio::NoError:
            break;
        }
        return std::nullopt;
    }

private:
    [[nodiscard]] bool monitor_endpoint_matches(const QAudioDevice& now) const
    {
        if(!monitorLock_)return true;
        if(now.isNull()||now.mode()!=QAudioDevice::Output)return false;
        const auto nowId=now.id();
        return internal::monitoring_endpoint_is_current(
            opaque_device_id(monitorLock_->deviceId),
            monitorLock_->preferredRateHz,
            opaque_device_id(nowId),
            now.preferredFormat().sampleRate(),
            now.isFormatSupported(format_));
    }

    QAudioDevice device_;
    QAudioFormat format_;
    BufferedAudioDevice queue_;
    std::optional<MonitoringEndpointLock> monitorLock_;
    std::unique_ptr<QAudioSink> sink_;
};

// This backend cannot accept even one audio byte or start a sink.
// Only STOP is meaningful, with controlled failure for retirement tests.
class StoppedQualificationOutput final : public IPlaybackOutput {
public:
    explicit StoppedQualificationOutput(std::shared_ptr<internal::StoppedPairQualification> state)
        :state_(std::move(state)){}
    [[nodiscard]] std::size_t writable_bytes()const noexcept override{return 0;}
    [[nodiscard]] std::size_t queued_bytes()const noexcept override{return 0;}
    [[nodiscard]] core::Result<std::size_t> enqueue(std::span<const std::byte>)override{
        ++state_->enqueues;
        return failure<std::size_t>(core::ErrorCode::InvalidState,"AH_QUALIFICATION_NO_BYTES");
    }
    void clear_queue()noexcept override{}
    [[nodiscard]] core::Status start()override{
        ++state_->starts;return denied();
    }
    [[nodiscard]] core::Status suspend()override{return denied();}
    [[nodiscard]] core::Status resume()override{return denied();}
    [[nodiscard]] core::Status stop()override{
        ++state_->stops;
        return state_->refuse_stop.load(std::memory_order_acquire)?
            status_failure(core::ErrorCode::IoFailure,"AH_QUALIFICATION_RETIRE_REFUSED"):
            core::Status::success();
    }
    [[nodiscard]] std::int64_t processed_frames()const noexcept override{return 0;}
    [[nodiscard]] OutputState state()const noexcept override{return OutputState::STOPPED;}
    [[nodiscard]] std::optional<core::Error> error()const override{return std::nullopt;}
private:
    const std::shared_ptr<internal::StoppedPairQualification> state_;
    [[nodiscard]] static core::Status denied(){
        return status_failure(core::ErrorCode::InvalidState,"AH_QUALIFICATION_NO_PLAY");
    }
};

// Separate active laboratory sink: bounded queue of frame counts, not a
// QAudioSink or device. Consumption advances only by an exact owner step.
class ActiveQualificationOutput final : public IPlaybackOutput {
public:
    ActiveQualificationOutput(std::shared_ptr<internal::StoppedPairQualification> state,std::size_t frameBytes)
        :state_(std::move(state)),frameBytes_(frameBytes){
        state_->queued_frames=0;state_->consumed_frames=0;
    }
    [[nodiscard]] std::size_t writable_bytes()const noexcept override{return capacity_-queued_;}
    [[nodiscard]] std::size_t queued_bytes()const noexcept override{return queued_;}
    [[nodiscard]] core::Result<std::size_t> enqueue(std::span<const std::byte> bytes)override{
        ++state_->enqueues;
        if(bytes.size()>writable_bytes()||bytes.size()%frameBytes_)
            return failure<std::size_t>(core::ErrorCode::InvalidArgument,"AH_ACTIVE_QUALIFICATION_BAD_QUEUE");
        queued_+=bytes.size();state_->queued_frames=queued_/frameBytes_;
        if(outputState_==OutputState::IDLE&&queued_)outputState_=OutputState::ACTIVE;
        return core::Result<std::size_t>::success(bytes.size());
    }
    void clear_queue()noexcept override{queued_=0;state_->queued_frames=0;}
    [[nodiscard]] core::Status start()override{
        ++state_->starts;outputState_=queued_?OutputState::ACTIVE:OutputState::IDLE;
        return core::Status::success();
    }
    [[nodiscard]] core::Status suspend()override{
        ++state_->pauses;outputState_=OutputState::SUSPENDED;return core::Status::success();
    }
    [[nodiscard]] core::Status resume()override{
        ++state_->resumes;outputState_=queued_?OutputState::ACTIVE:OutputState::IDLE;
        return core::Status::success();
    }
    [[nodiscard]] core::Status stop()override{
        ++state_->stops;
        if(state_->refuse_stop.load(std::memory_order_acquire))
            return status_failure(core::ErrorCode::IoFailure,"AH_QUALIFICATION_RETIRE_REFUSED");
        outputState_=OutputState::STOPPED;clear_queue();processed_=0;
        return core::Status::success();
    }
    [[nodiscard]] std::int64_t processed_frames()const noexcept override{return processed_;}
    [[nodiscard]] OutputState state()const noexcept override{return outputState_;}
    [[nodiscard]] std::optional<core::Error> error()const override{return std::nullopt;}
    [[nodiscard]] bool consume(std::uint64_t frames)noexcept{
        if(outputState_!=OutputState::ACTIVE||!frames||frames>queued_/frameBytes_||
           frames>static_cast<std::uint64_t>((std::numeric_limits<std::int64_t>::max)()-processed_))return false;
        queued_-=static_cast<std::size_t>(frames)*frameBytes_;
        processed_+=static_cast<std::int64_t>(frames);
        state_->queued_frames=queued_/frameBytes_;state_->consumed_frames+=frames;
        if(!queued_)outputState_=OutputState::IDLE;
        return true;
    }
private:
    const std::shared_ptr<internal::StoppedPairQualification> state_;
    const std::size_t frameBytes_;
    static constexpr std::size_t capacity_=64U*1024U;
    std::size_t queued_{0};
    std::int64_t processed_{0};
    OutputState outputState_{OutputState::STOPPED};
};

struct OutputCandidate final {
    std::unique_ptr<IPlaybackOutput> output;
    DeviceSampleFormat sampleFormat;
    std::optional<audio::PlaybackSampleRateAdapter> rateAdapter;
    std::optional<InterventionDeviceBinding> finiteDevice{};
};

[[nodiscard]] core::Result<OutputCandidate> make_stopped_qualification_candidate(
    const audio::AudioFormat& format,double gain,
    const std::shared_ptr<internal::StoppedPairQualification>& state,bool active=false)
{
    if(!state||(active&&!state->active_capable)||!state->endpoint_current.load(std::memory_order_acquire)||
       (state->encoding!=InterventionDeviceEncoding::pcm_s16&&
        state->encoding!=InterventionDeviceEncoding::ieee_f32))
        return failure<OutputCandidate>(core::ErrorCode::InvalidState,"AH_QUALIFICATION_ENDPOINT_UNAVAILABLE");
    const auto rate=static_cast<int>(format.sample_rate().value());
    const auto channels=static_cast<int>(format.channel_count());
    const auto encoding=state->encoding==InterventionDeviceEncoding::ieee_f32?
        DeviceSampleFormat::IEEE_F32:DeviceSampleFormat::PCM_S16;
    try{
        std::unique_ptr<IPlaybackOutput> output;
        if(active)output=std::make_unique<ActiveQualificationOutput>(state,
            static_cast<std::size_t>(channels)*(state->encoding==InterventionDeviceEncoding::ieee_f32?4U:2U));
        else output=std::make_unique<StoppedQualificationOutput>(state);
        ++state->candidates;
        return core::Result<OutputCandidate>::success(OutputCandidate{
            std::move(output),encoding,std::nullopt,InterventionDeviceBinding{
                0,"qualification-only/stopped",rate,rate,channels,state->encoding,gain,true}});
    }catch(const std::bad_alloc&){
        return failure<OutputCandidate>(core::ErrorCode::IoFailure,"AH_QUALIFICATION_ALLOCATION_FAILED");
    }
}

[[nodiscard]] QAudioFormat make_format(
    const audio::AudioFormat& source,
    int sampleRate,
    QAudioFormat::SampleFormat sampleFormat)
{
    QAudioFormat format;
    format.setSampleRate(sampleRate);
    if (source.channel_layout() == audio::ChannelLayout::MONO_C) {
        format.setChannelConfig(QAudioFormat::ChannelConfigMono);
    } else {
        format.setChannelConfig(QAudioFormat::ChannelConfigStereo);
    }
    format.setSampleFormat(sampleFormat);
    return format;
}

// Read native capabilities twice on the actual default Qt endpoint.
// No queue allocation, QAudioSink construction or physical playback.
[[nodiscard]] core::Result<InterventionStoppedEndpointPlan> observe_stopped_endpoint(
    const audio::AudioFormat& format,const InterventionParkedReadback& parked,double gain)
{
    using R=core::Result<InterventionStoppedEndpointPlan>;
    const auto observe=[&]()->R{
        const auto device=QMediaDevices::defaultAudioOutput();
        if(device.isNull()||device.mode()!=QAudioDevice::Output||device.id().isEmpty())
            return failure<InterventionStoppedEndpointPlan>(core::ErrorCode::UnsupportedOperation,
                "AH_STOPPED_NATIVE_ENDPOINT_UNAVAILABLE");
        const auto rate=static_cast<int>(format.sample_rate().value());
        return internal::stopped_endpoint_plan(parked,std::string(opaque_device_id(device.id())),
            device.preferredFormat().sampleRate(),rate,static_cast<int>(format.channel_count()),
            device.isFormatSupported(make_format(format,rate,QAudioFormat::Float)),
            device.isFormatSupported(make_format(format,rate,QAudioFormat::Int16)),gain);
    };
    const auto before=observe();
    if(!before)return before;
    const auto after=observe();
    if(!after||*before.value()!=*after.value())
        return failure<InterventionStoppedEndpointPlan>(core::ErrorCode::InvalidState,
            "AH_STOPPED_ENDPOINT_CHANGED_DURING_OBSERVATION");
    return after;
}

// Re-observe the approved endpoint before constructing a STOPPED output.
// The candidate's own lock preserves the exact identity until any later
// start, which the stopped-only worker still refuses.
[[nodiscard]] core::Result<OutputCandidate> make_stopped_endpoint_candidate(
    const audio::AudioFormat& format,const InterventionStoppedEndpointPlan& expected)
{
    using R=core::Result<OutputCandidate>;
    const auto observed=observe_stopped_endpoint(format,expected.parked,expected.common_gain);
    if(!observed||*observed.value()!=expected||expected.qualification_only)
        return failure<OutputCandidate>(core::ErrorCode::InvalidState,"AH_STOPPED_ENDPOINT_PLAN_CHANGED");
    const auto device=QMediaDevices::defaultAudioOutput();
    const auto encoding=expected.encoding==InterventionDeviceEncoding::ieee_f32?
        DeviceSampleFormat::IEEE_F32:DeviceSampleFormat::PCM_S16;
    const auto qtFormat=make_format(format,expected.native_rate_hz,
        encoding==DeviceSampleFormat::IEEE_F32?QAudioFormat::Float:QAudioFormat::Int16);
    if(device.isNull()||device.mode()!=QAudioDevice::Output||device.id().isEmpty()||
       opaque_device_id(device.id())!=expected.opaque_endpoint_id||
       device.preferredFormat().sampleRate()!=expected.preferred_rate_hz||
       !device.isFormatSupported(qtFormat))
        return failure<OutputCandidate>(core::ErrorCode::InvalidState,"AH_STOPPED_ENDPOINT_PLAN_CHANGED");
    try{
        return R::success(OutputCandidate{
            std::make_unique<QtPlaybackOutput>(device,qtFormat,
                MonitoringEndpointLock{device.id(),expected.preferred_rate_hz}),
            encoding,std::nullopt,InterventionDeviceBinding{0,expected.opaque_endpoint_id,
                expected.preferred_rate_hz,expected.native_rate_hz,expected.channels,
                expected.encoding,expected.common_gain,false}});
    }catch(const std::bad_alloc&){
        return failure<OutputCandidate>(core::ErrorCode::IoFailure,"AH_STOPPED_OUTPUT_ALLOCATION_FAILED");
    }
}

[[nodiscard]] core::Result<OutputCandidate> make_output_candidate(
    const audio::AudioFormat& sourceFormat,
    core::FrameCount sourceFrameCount,std::optional<double> finiteGain=std::nullopt,
    bool exactNativeOnly=false)
{
    const auto defaultOutput = QMediaDevices::defaultAudioOutput();
    if (defaultOutput.isNull() || defaultOutput.mode() != QAudioDevice::Output) {
        return failure<OutputCandidate>(
            core::ErrorCode::UnsupportedOperation,
            "No default Windows audio output is available.");
    }

    const auto rawSourceRate=sourceFormat.sample_rate().value();
    if(rawSourceRate<=0||rawSourceRate>std::numeric_limits<int>::max())
        return failure<OutputCandidate>(core::ErrorCode::OutOfRange,
            "SOURCE_DEVICE_INVALID_SOURCE_RATE");
    const int sourceRate=static_cast<int>(rawSourceRate);
    const int preferred=defaultOutput.preferredFormat().sampleRate();
    constexpr std::array<int,6> sixRates{
        44'100,48'000,88'200,96'000,176'400,192'000};
    std::array<internal::ObservedSixRateDeviceFormat,6> observed{};
    for(std::size_t i=0;i<sixRates.size();++i) {
        const int hz=sixRates[i];
        const auto floatFormat=make_format(
            sourceFormat,hz,QAudioFormat::Float);
        const auto pcm16Format=make_format(
            sourceFormat,hz,QAudioFormat::Int16);
        observed[i]={hz,defaultOutput.isFormatSupported(floatFormat),
                        defaultOutput.isFormatSupported(pcm16Format)};
    }
    // Existing exact-rate playback for a non-six-rate SOURCE must not
    // regress: no unsupported FIR/SRC is implied. Only conversions use the
    // six-rate authenticated catalog. Every candidate is observed on the
    // current real endpoint, never guessed from the advertised preference.
    const auto sixSource=std::find(sixRates.begin(),sixRates.end(),sourceRate)
        !=sixRates.end();
    const auto exactFloat=make_format(
        sourceFormat,sourceRate,QAudioFormat::Float);
    const auto exactPcm16=make_format(
        sourceFormat,sourceRate,QAudioFormat::Int16);
    core::Result<internal::DeviceFormat> selected=sixSource
        ?internal::select_source_device_format_six_rate(
            sourceFormat,preferred,observed)
        :internal::select_device_format(
            sourceFormat,defaultOutput.isFormatSupported(exactFloat),
            defaultOutput.isFormatSupported(exactPcm16),false,false);
    if(!selected) {
        std::string detail=std::string(selected.error()->message())
            +" SOURCE="+std::to_string(sourceRate)
            +" Hz; DEFAULT_DEVICE_PREFERRED="+std::to_string(preferred)
            +" Hz; SIX_RATE_OBSERVED=";
        for(const auto& option:observed) {
            detail+=std::to_string(option.sampleRateHz);
            detail+="[F";
            detail+=option.ieeeFloat32Supported?"1":"0";
            detail+="P";
            detail+=option.pcm16Supported?"1":"0";
            detail+="] ";
        }
        return core::Result<OutputCandidate>::failure(
            core::Error{selected.error()->code(),detail});
    }
    const int selectedHz=selected.value()->sampleRateHz;
    if(exactNativeOnly&&(selectedHz!=sourceRate||selected.value()->srcApplied))
        return failure<OutputCandidate>(core::ErrorCode::UnsupportedOperation,
            "AH_PAIR_NATIVE_DEVICE_RATE_REQUIRED");
    const auto qtFormat=make_format(sourceFormat,selectedHz,
        selected.value()->sampleFormat==DeviceSampleFormat::IEEE_F32
            ?QAudioFormat::Float:QAudioFormat::Int16);

    std::optional<audio::PlaybackSampleRateAdapter> rateAdapter;
    if (selected.value()->srcApplied) {
        auto outputRate = core::SampleRate::create(selected.value()->sampleRateHz);
        if (!outputRate) {
            return core::Result<OutputCandidate>::failure(*outputRate.error());
        }
        auto adapter = audio::PlaybackSampleRateAdapter::create(
            audio::PlaybackRateSpec{
                sourceFormat.sample_rate(),
                *outputRate.value(),
                sourceFormat.channel_layout(),
                sourceFrameCount,
            });
        if (!adapter) {
            return core::Result<OutputCandidate>::failure(*adapter.error());
        }
        rateAdapter.emplace(std::move(*adapter.value()));
    }
    // Protect the entire six-rate FORMAT+FIR admission from a Windows
    // default-device hotplug. A stale endpoint cannot silently inherit a
    // newly selected SOURCE rate or produce audio on a different device.
    const auto currentOutput=QMediaDevices::defaultAudioOutput();
    if(currentOutput.isNull() ||currentOutput.mode()!=QAudioDevice::Output
       ||currentOutput.id()!=defaultOutput.id()
       ||currentOutput.preferredFormat().sampleRate()!=preferred
       ||!currentOutput.isFormatSupported(qtFormat))
        return failure<OutputCandidate>(core::ErrorCode::InvalidState,
            "SOURCE_DEVICE_ENDPOINT_CHANGED_DURING_ADMISSION");
    try {
        std::optional<MonitoringEndpointLock> lock;
        std::optional<InterventionDeviceBinding> binding;
        if(finiteGain){
            const auto id=defaultOutput.id();
            if(id.isEmpty()||preferred<=0)
                return failure<OutputCandidate>(core::ErrorCode::InvalidState,"AH_PAIR_DEVICE_ID_UNAVAILABLE");
            lock=MonitoringEndpointLock{id,preferred};
            binding=InterventionDeviceBinding{0,std::string(opaque_device_id(id)),preferred,
                selectedHz,qtFormat.channelCount(),
                selected.value()->sampleFormat==DeviceSampleFormat::IEEE_F32?
                    InterventionDeviceEncoding::ieee_f32:InterventionDeviceEncoding::pcm_s16,*finiteGain};
        }
        return core::Result<OutputCandidate>::success(OutputCandidate{
            std::make_unique<QtPlaybackOutput>(defaultOutput, qtFormat,std::move(lock)),
            selected.value()->sampleFormat,
            std::move(rateAdapter),std::move(binding)
        });
    } catch (const std::bad_alloc&) {
        return failure<OutputCandidate>(
            core::ErrorCode::IoFailure,
            "Unable to allocate the Windows playback output.");
    }
}


[[nodiscard]] core::Result<OutputCandidate> make_terminal_output_candidate(
    const audio::AudioFormat& format)
{
    const auto device=QMediaDevices::defaultAudioOutput();
    if(device.isNull()||device.mode()!=QAudioDevice::Output)
        return failure<OutputCandidate>(core::ErrorCode::UnsupportedOperation,
            "No default Windows audio output is available.");
    const auto hz=format.sample_rate().value();
    if(hz<=0||hz>std::numeric_limits<int>::max())
        return failure<OutputCandidate>(core::ErrorCode::OutOfRange,
            "Terminal PCM rate is not representable by Qt audio.");
    const auto floatQt=make_format(format,static_cast<int>(hz),QAudioFormat::Float);
    const auto pcmQt=make_format(format,static_cast<int>(hz),QAudioFormat::Int16);
    auto selected=internal::select_terminal_output_device_format(
        format,device.isFormatSupported(floatQt),device.isFormatSupported(pcmQt));
    if(!selected)return core::Result<OutputCandidate>::failure(*selected.error());
    if(selected.value()->srcApplied||selected.value()->sampleRateHz!=hz)
        return failure<OutputCandidate>(core::ErrorCode::InvalidState,
            "Terminal output may not undergo another device-side SRC.");
    try{
        return core::Result<OutputCandidate>::success(OutputCandidate{
            std::make_unique<QtPlaybackOutput>(device,
                selected.value()->sampleFormat==DeviceSampleFormat::IEEE_F32
                  ?floatQt:pcmQt),
            selected.value()->sampleFormat,std::nullopt});
    }catch(const std::bad_alloc&){
        return failure<OutputCandidate>(core::ErrorCode::IoFailure,
            "Failed to allocate exact-rate terminal audio output.");
    }
}

// The monitor sink never receives immutable master PCM. This is a Qt
// preferred-format capability, NOT proof of the physical DAC sample clock.
[[nodiscard]] core::Result<OutputCandidate> make_monitoring_output_candidate(
    const audio::MonitoringPcmCandidate& monitor)
{
    const auto validation=audio::validate_monitoring_pcm_candidate(monitor);
    if(!validation)
        return core::Result<OutputCandidate>::failure(*validation.error());
    const auto pcm=monitor.device_pcm.view();
    auto plan=audio::plan_master_monitoring_rate(
        monitor.immutable_master_rate,monitor.device_rate);
    if(!plan)return core::Result<OutputCandidate>::failure(*plan.error());
    if(pcm.timebase().frame_domain_id()!=audio::FrameDomainId::OUTPUT_RATE
       ||pcm.absolute_start_frame().value()!=0
       ||pcm.frame_count().value()<=0
       ||monitor.immutable_master_frames.value()<=0
       ||pcm.format().sample_rate()!=monitor.device_rate
       ||monitor.device_src_applied!=plan.value()->monitoring_src_required)
        return failure<OutputCandidate>(core::ErrorCode::InvalidArgument,
            "MONITOR_CANDIDATE_RATE_OR_OWNER_INVALID");
    const auto device=QMediaDevices::defaultAudioOutput();
    if(device.isNull()||device.mode()!=QAudioDevice::Output)
        return failure<OutputCandidate>(core::ErrorCode::UnsupportedOperation,
            "MONITOR_DEVICE_UNAVAILABLE");
    const int hz=device.preferredFormat().sampleRate();
    if(hz!=monitor.device_rate.value())
        return failure<OutputCandidate>(core::ErrorCode::UnsupportedOperation,
            "MONITOR_DEVICE_RATE_CHANGED: rebuild offline monitor PCM.");
    auto masterFmt=audio::AudioFormat::create(
        monitor.immutable_master_rate,pcm.format().channel_layout());
    if(!masterFmt)return core::Result<OutputCandidate>::failure(*masterFmt.error());
    const auto qtFloat=make_format(pcm.format(),hz,QAudioFormat::Float);
    const auto qtPcm=make_format(pcm.format(),hz,QAudioFormat::Int16);
    auto selected=internal::select_monitoring_device_format(
        *masterFmt.value(),hz,
        device.isFormatSupported(qtFloat),device.isFormatSupported(qtPcm));
    if(!selected)return core::Result<OutputCandidate>::failure(*selected.error());
    if(selected.value()->sampleRateHz!=hz
       ||selected.value()->srcApplied!=monitor.device_src_applied)
        return failure<OutputCandidate>(core::ErrorCode::InvalidState,
            "MONITOR_SINK_PROVENANCE_MISMATCH");
    const auto& selectedQt=
        selected.value()->sampleFormat==DeviceSampleFormat::IEEE_F32
            ?qtFloat:qtPcm;
    if(!internal::monitoring_candidate_matches_endpoint(
        monitor,opaque_device_id(device.id()),hz,
        device.isFormatSupported(selectedQt)))
        return failure<OutputCandidate>(core::ErrorCode::InvalidState,
            "MONITOR_SINK_ENDPOINT_TICKET_MISSING_OR_STALE");
    try {
        return core::Result<OutputCandidate>::success(OutputCandidate{
            std::make_unique<QtPlaybackOutput>(device,
                selected.value()->sampleFormat==DeviceSampleFormat::IEEE_F32
                    ?qtFloat:qtPcm,
                MonitoringEndpointLock{device.id(),hz}),
            selected.value()->sampleFormat,std::nullopt
        });
    }catch(const std::bad_alloc&){
        return failure<OutputCandidate>(core::ErrorCode::IoFailure,
            "MONITOR_SINK_ALLOCATION_FAILED");
    }
}

class PlaybackWorker final : public QObject {
public:
    explicit PlaybackWorker(std::shared_ptr<internal::StoppedPairQualification> qualification={})
        :qualification_(std::move(qualification)){}
    [[nodiscard]] core::Status start()
    {
        if (timer_ != nullptr) {
            return core::Status::success();
        }
        try {
            timer_ = new QTimer(this);
        } catch (const std::bad_alloc&) {
            return status_failure(
                core::ErrorCode::IoFailure,
                "Unable to allocate the Windows playback scheduler.");
        }
        timer_->setInterval(10);
        timer_->setTimerType(Qt::PreciseTimer);
        QObject::connect(timer_, &QTimer::timeout, this, [this] {
            // Laboratory transport has an explicit, deterministic clock.
            if(activeQualificationOutput_){
                // Watchdog only; no implicit consumption or pumping.
                if(!activeQualificationRevoked_&&
                   (!qualification_->command_authority.load(std::memory_order_acquire)||
                    !check_intervention_device())){
                    activeQualificationRevoked_=true;
                    (void)engine_.stop();
                }
                return;
            }
            // Unlike the isolated laboratory clock, a native review uses
            // the actual scheduler. Revocation is sticky and prevents any
            // subsequent tick; failed STOP is retried until exact retirement.
            if(nativeActivePermit_&&!native_active_current(nativeActivePermit_,interventionOwner_))
                return;
            refresh_retired_intervention_device();
            if(!check_intervention_device())return;
            const auto ticked=engine_.tick();
            if(nativeActivePermit_){
                if(!ticked){
                    (void)revoke_native_active_review(nativeActivePermit_,interventionOwner_);
                    return;
                }
                // Detect expiry during the tick too. This is a software
                // check, not an analog-output or zero-latency guarantee.
                if(!native_active_current(nativeActivePermit_,interventionOwner_))return;
            }
            auto snap = engine_.snapshot();
            const bool isPlaying = snap && (snap.value()->state == core::PlaybackState::PLAYING);
            if (wasPlaying_ && snap && snap.value()->state == core::PlaybackState::STOPPED) {
                if (analyzer_ != nullptr) {
                    analyzer_->invalidate_and_clear();
                }
            }
            wasPlaying_ = isPlaying;
        });
        timer_->start();
        return core::Status::success();
    }

    [[nodiscard]] core::Status shutdown()
    {
        if (timer_ != nullptr) {
            timer_->stop();
        }
        if(interventionOwner_){
            if(nativeActivePermit_)nativeActivePermit_->revoke();
            auto cleared=engine_.clear();
            if(cleared){interventionOwner_=0;interventionDevice_.reset();interventionDeviceRevoked_=false;
                nativeActivePermit_.reset();
                activeQualificationOutput_=nullptr;activeQualificationRevoked_=false;}
            return cleared;
        }
        return clear();
    }

    [[nodiscard]] core::Status prepare(const core::ResourceReference& source)
    {
        if(qualification_||interventionOwner_)
            return status_failure(core::ErrorCode::InvalidState,"AH_PAIR_ORDINARY_INSTALL_REFUSED");
        auto resource = WindowsResourceReader::open_read_only(source);
        if (!resource) {
            return core::Status::failure(*resource.error());
        }
        auto reader = audio::WavReader::open(std::move(*resource.value()));
        if (!reader) {
            return core::Status::failure(*reader.error());
        }
        auto output = make_output_candidate(
            (*reader.value())->info().audio_format(),
            (*reader.value())->info().frame_count());
        if (!output) {
            return core::Status::failure(*output.error());
        }
        if (analyzer_ != nullptr) {
            output.value()->output->attach_analyzer(analyzer_);
        }
        auto installed = engine_.install_candidate(
            std::move(*reader.value()),
            std::move(output.value()->output),
            output.value()->sampleFormat,
            std::move(output.value()->rateAdapter));
        if (!installed) {
            return installed;
        }
        if (analyzer_ != nullptr) {
            analyzer_->set_stream_generation(nextStreamGeneration_++);
            analyzer_->invalidate_and_clear();
        }
        retiredInterventionDevice_.reset();
        preparedSource_ = source;
        preparedPcm_.reset();
        preparedPcmRealizationId_.reset();
        terminalPcmPrepared_=false;
        terminalPcmLifetime_.reset();
        preparedMonitoring_.reset();
        requestedMasterLoop_.reset();
        return core::Status::success();
    }

    [[nodiscard]] core::Result<InterventionParkedReadback> preflight_intervention_pair(
        audio::AudioBufferView withIntervention,audio::AudioBufferView withoutIntervention,
        const std::shared_ptr<const void>& withLifetime,const std::shared_ptr<const void>& withoutLifetime,
        std::optional<core::FrameRange> loop,core::AlternatingLoopClock::Arm initial,
        bool automatic,double commonGain,bool protectLoopDevice) const
    {
        const auto snap=engine_.snapshot();
        if(interventionOwner_||!snap||snap.value()->state!=core::PlaybackState::NO_SOURCE||
           !withLifetime||!withoutLifetime||
           withIntervention.format()!=withoutIntervention.format()||
           withIntervention.absolute_range()!=withoutIntervention.absolute_range()||
           withIntervention.absolute_start_frame().value()!=0||
           withIntervention.timebase().frame_domain_id()!=audio::FrameDomainId::SOURCE_PROCESSING_RATE||
           withoutIntervention.timebase().frame_domain_id()!=audio::FrameDomainId::SOURCE_PROCESSING_RATE||
           (!loop&&automatic)||(protectLoopDevice&&!loop)||
           (loop&&(loop->begin().value()<0||loop->begin()>=loop->end()||
           loop->end()>withIntervention.absolute_end_frame()))||
           (initial!=core::AlternatingLoopClock::Arm::with_intervention&&
            initial!=core::AlternatingLoopClock::Arm::without_intervention)||
           interventionSerial_==std::numeric_limits<std::uint64_t>::max())
            return failure<InterventionParkedReadback>(core::ErrorCode::InvalidState,
                "AH_PAIR_INSTALL_REQUIRES_EMPTY_OWNER_AND_VALID_GEOMETRY");
        if(!internal::intervention_common_gain_admitted(commonGain,loop.has_value(),protectLoopDevice))
            return failure<InterventionParkedReadback>(core::ErrorCode::InvalidArgument,
                "AH_PAIR_COMMON_GAIN_REFUSED");
        return core::Result<InterventionParkedReadback>::success(
            InterventionParkedReadback{*snap.value(),interventionSerial_});
    }

    [[nodiscard]] core::Result<InterventionStoppedEndpointPlan> probe_stopped_intervention_endpoint(
        const InterventionParkedReadback& expected,const audio::AudioFormat& format,double gain)const
    {
        const auto snapshot=engine_.snapshot();
        if(interventionOwner_||!snapshot||
           InterventionParkedReadback{*snapshot.value(),interventionSerial_}!=expected)
            return failure<InterventionStoppedEndpointPlan>(core::ErrorCode::InvalidState,
                "AH_PAIR_PARKED_READBACK_CHANGED");
        if(qualification_){
            if(!qualification_->endpoint_current.load(std::memory_order_acquire))
                return failure<InterventionStoppedEndpointPlan>(core::ErrorCode::InvalidState,
                    "AH_QUALIFICATION_ENDPOINT_UNAVAILABLE");
            const auto rate=static_cast<int>(format.sample_rate().value());
            return internal::stopped_endpoint_plan(expected,"qualification-only/stopped",rate,rate,
                static_cast<int>(format.channel_count()),
                qualification_->encoding==InterventionDeviceEncoding::ieee_f32,
                qualification_->encoding==InterventionDeviceEncoding::pcm_s16,gain,true);
        }
        return observe_stopped_endpoint(format,expected,gain);
    }

    [[nodiscard]] core::Result<std::uint64_t> prepare_intervention_pair(
        audio::AudioBufferView withIntervention,audio::AudioBufferView withoutIntervention,
        std::shared_ptr<const void> withLifetime,std::shared_ptr<const void> withoutLifetime,
        std::optional<core::FrameRange> loop,core::AlternatingLoopClock::Arm initial,
        bool automatic,double commonGain,bool protectLoopDevice,
        std::optional<InterventionParkedReadback> expectedStoppedOnly,
        std::optional<InterventionStoppedEndpointPlan> expectedEndpoint,
        std::shared_ptr<internal::StoppedPairQualification> activePermit={},
        std::shared_ptr<internal::NativePairAuthority> nativePermit={})
    {
        if(nativePermit&&(qualification_||activePermit||!expectedStoppedOnly||!expectedEndpoint||
           expectedEndpoint->qualification_only||nativePermit->plan()!=*expectedEndpoint||!nativePermit->live()||
           !nativePermit->geometry_matches(loop,initial,automatic,protectLoopDevice)))
            return failure<std::uint64_t>(core::ErrorCode::InvalidState,"AH_NATIVE_ACTIVE_INSTALL_REFUSED");
        if(activePermit&&(!qualification_||activePermit!=qualification_||
           !activePermit->active_capable||!activePermit->command_authority.load(std::memory_order_acquire)||
           !expectedStoppedOnly||!expectedEndpoint||!expectedEndpoint->qualification_only))
            return failure<std::uint64_t>(core::ErrorCode::InvalidState,"AH_ACTIVE_QUALIFICATION_INSTALL_REFUSED");
        const auto gate=preflight_intervention_pair(withIntervention,withoutIntervention,
            withLifetime,withoutLifetime,loop,initial,automatic,commonGain,protectLoopDevice);
        if(!gate)return core::Result<std::uint64_t>::failure(*gate.error());
        // Compare and install in one serialized worker operation. A prior
        // dry receipt is observation, never sufficient installation authority.
        if(expectedStoppedOnly&&*expectedStoppedOnly!=*gate.value())
            return failure<std::uint64_t>(core::ErrorCode::InvalidState,"AH_PAIR_PARKED_READBACK_CHANGED");
        if(expectedStoppedOnly&&loop&&!protectLoopDevice)
            return failure<std::uint64_t>(core::ErrorCode::InvalidArgument,"AH_PAIR_STOPPED_ONLY_REQUIRES_PROTECTED_LOOP");
        if(qualification_&&!expectedStoppedOnly)
            return failure<std::uint64_t>(core::ErrorCode::InvalidState,"AH_QUALIFICATION_STOPPED_ONLY");
        if(expectedEndpoint&&(!expectedStoppedOnly||expectedEndpoint->parked!=*gate.value()))
            return failure<std::uint64_t>(core::ErrorCode::InvalidState,"AH_STOPPED_ENDPOINT_WITHOUT_EXACT_PARKED_OWNER");
        std::optional<InterventionStoppedEndpointPlan> plan;
        if(expectedStoppedOnly){
            const auto fresh=probe_stopped_intervention_endpoint(*gate.value(),withIntervention.format(),commonGain);
            if(!fresh)return core::Result<std::uint64_t>::failure(*fresh.error());
            if(expectedEndpoint&&*fresh.value()!=*expectedEndpoint)
                return failure<std::uint64_t>(core::ErrorCode::InvalidState,"AH_STOPPED_ENDPOINT_PLAN_CHANGED");
            plan=*fresh.value();
        }
        auto output=qualification_?
            make_stopped_qualification_candidate(withIntervention.format(),commonGain,qualification_,bool(activePermit)):
            plan?make_stopped_endpoint_candidate(withIntervention.format(),*plan):
            make_output_candidate(withIntervention.format(),withIntervention.frame_count(),
                loop&&!protectLoopDevice?std::nullopt:std::optional<double>{commonGain});
        if(!output)return core::Result<std::uint64_t>::failure(*output.error());
        if(plan){
            if(!output.value()->finiteDevice||output.value()->rateAdapter)
                return failure<std::uint64_t>(core::ErrorCode::InvalidState,"AH_STOPPED_ENDPOINT_CANDIDATE_INVALID");
            auto binding=*output.value()->finiteDevice;
            binding.installation=interventionSerial_+1U;
            if(!plan->matches(binding))
                return failure<std::uint64_t>(core::ErrorCode::InvalidState,"AH_STOPPED_ENDPOINT_CANDIDATE_CHANGED");
            // Last read before engine mutation, also detects a change while
            // allocating the candidate queue. The output is not started.
            const auto last=probe_stopped_intervention_endpoint(*gate.value(),withIntervention.format(),commonGain);
            if(!last||*last.value()!=*plan)
                return failure<std::uint64_t>(core::ErrorCode::InvalidState,"AH_STOPPED_ENDPOINT_PLAN_CHANGED");
        }
        if(nativePermit&&(!plan||*plan!=nativePermit->plan()||!nativePermit->live()))
            return failure<std::uint64_t>(core::ErrorCode::InvalidState,"AH_NATIVE_ACTIVE_INSTALL_REVOKED");
        auto* activeOutput=activePermit?
            dynamic_cast<ActiveQualificationOutput*>(output.value()->output.get()):nullptr;
        if(activePermit&&!activeOutput)
            return failure<std::uint64_t>(core::ErrorCode::InvalidState,"AH_ACTIVE_QUALIFICATION_OUTPUT_REQUIRED");
        const auto rate=output.value()->rateAdapter?output.value()->rateAdapter->output_rate():
            withIntervention.format().sample_rate();
        // Deliberately do not attach the canonical analyzer to a mixed-arm
        // anonymous audition. Existing SOURCE/M17 measurements are retired.
        const auto installed=engine_.install_intervention_pair(withIntervention,withoutIntervention,
            std::move(withLifetime),std::move(withoutLifetime),std::move(output.value()->output),
            output.value()->sampleFormat,rate,loop,initial,automatic,commonGain,protectLoopDevice);
        if(!installed)return core::Result<std::uint64_t>::failure(*installed.error());
        retiredInterventionDevice_.reset();
        interventionOwner_=++interventionSerial_;
        interventionDevice_=std::move(output.value()->finiteDevice);
        interventionProtectedLoop_=protectLoopDevice;
        interventionStoppedOnly_=expectedStoppedOnly.has_value();
        activeQualificationOutput_=activeOutput;
        nativeActivePermit_=std::move(nativePermit);
        nativeStopConfirmed_=false;
        activeQualificationRevoked_=false;
        interventionDeviceRevoked_=false;
        if(interventionDevice_)interventionDevice_->installation=interventionOwner_;
        if(analyzer_){analyzer_->set_stream_generation(nextStreamGeneration_++);analyzer_->invalidate_and_clear();}
        return core::Result<std::uint64_t>::success(interventionOwner_);
    }

    [[nodiscard]] core::Status control_intervention_if_owned(
        std::uint64_t expected,InterventionTransportRequest request)
    {
        if(!expected||expected!=interventionOwner_)
            return status_failure(core::ErrorCode::InvalidState,"AH_PAIR_EXACT_OWNER_REQUIRED");
        // Stopped-only admission cannot be promoted by a raw token.
        if(!internal::intervention_installation_command_allowed(interventionStoppedOnly_,request.action))
            return status_failure(core::ErrorCode::InvalidState,"AH_PAIR_STOPPED_ONLY_NO_COMMAND_AUTHORITY");
        // Even a faulted pair can be retired by its exact owner.
        if(request.action==InterventionTransportAction::RETIRE){
            if(nativeActivePermit_)nativeActivePermit_->revoke();
            // Preserve only a healthy, actually compared finite binding.
            // No PCM owner, queue, or permission to play survives clear.
            retiredInterventionDevice_.reset();
            const bool deviceCurrent=check_intervention_device();
            const auto snap=engine_.snapshot();
            const auto policy=engine_.intervention_policy_readback();
            const bool compared=!interventionStoppedOnly_&&!interventionProtectedLoop_&&
                deviceCurrent&&interventionDevice_&&!interventionDevice_->qualification_only&&snap&&
                policy.withConsumed&&policy.withoutConsumed;
            const auto cleared=engine_.clear();
            if(cleared){
                if(compared)retiredInterventionDevice_=std::move(interventionDevice_);
                interventionOwner_=0;interventionDevice_.reset();interventionDeviceRevoked_=false;
                activeQualificationOutput_=nullptr;activeQualificationRevoked_=false;
                nativeActivePermit_.reset();
                refresh_retired_intervention_device();
            }else if(interventionDevice_){
                // A failed retirement is not a healthy comparison. A
                // later successful retry may release leases but cannot
                // reconstruct the witness for this installation.
                interventionDeviceRevoked_=true;
            }
            return cleared;
        }
        if(!check_intervention_device()){
            if(request.action==InterventionTransportAction::STOP)return engine_.stop();
            return status_failure(core::ErrorCode::InvalidState,"AH_PAIR_DEVICE_BINDING_REVOKED");
        }
        // Protected Dehum loop geometry is immutable for its device binding.
        if(interventionProtectedLoop_&&request.action==InterventionTransportAction::SET_LOOP)
            return status_failure(core::ErrorCode::InvalidState,"AH_PAIR_PROTECTED_LOOP_IMMUTABLE");
        switch(request.action){
        case InterventionTransportAction::PLAY:return engine_.play();
        case InterventionTransportAction::PAUSE:return engine_.pause();
        case InterventionTransportAction::STOP:return engine_.stop();
        case InterventionTransportAction::SEEK:return engine_.seek(request.frame);
        case InterventionTransportAction::SET_LOOP:return engine_.set_loop(request.loop);
        case InterventionTransportAction::SET_POLICY:
            return engine_.set_intervention_policy(request.automatic,request.arm);
        case InterventionTransportAction::SET_AUTOMATIC:
            return engine_.set_intervention_automatic(request.automatic);
        case InterventionTransportAction::TOGGLE_ARM:
            return engine_.toggle_intervention_arm(request.arm);
        case InterventionTransportAction::RETIRE:break;
        }
        return status_failure(core::ErrorCode::InvalidArgument,"AH_PAIR_UNKNOWN_COMMAND");
    }

    [[nodiscard]] core::Status revoke_active_qualification(
        const std::shared_ptr<internal::StoppedPairQualification>& permit,std::uint64_t token)
    {
        const auto exact=verify_active_qualification_owner(permit,token);
        if(!exact)return exact;
        activeQualificationRevoked_=true;
        return engine_.stop();
    }

    // Upstream accepted-stage liveness, not endpoint/command authority.
    // The exact laboratory owner may remain retained after revocation.
    [[nodiscard]] core::Status verify_active_qualification_owner(
        const std::shared_ptr<internal::StoppedPairQualification>& permit,std::uint64_t token)
    {
        if(!permit||permit!=qualification_||!permit->active_capable||!token||
           token!=interventionOwner_||!activeQualificationOutput_||!interventionStoppedOnly_||
           !interventionDevice_||!interventionDevice_->qualification_only)
            return status_failure(core::ErrorCode::InvalidState,"AH_ACTIVE_QUALIFICATION_EXACT_OWNER_REQUIRED");
        return core::Status::success();
    }

    [[nodiscard]] core::Status active_qualification_current(
        const std::shared_ptr<internal::StoppedPairQualification>& permit,std::uint64_t token)
    {
        if(!permit||permit!=qualification_||!permit->active_capable||!token||
           token!=interventionOwner_||!activeQualificationOutput_||!interventionStoppedOnly_)
            return status_failure(core::ErrorCode::InvalidState,"AH_ACTIVE_QUALIFICATION_EXACT_OWNER_REQUIRED");
        if(activeQualificationRevoked_)
            return status_failure(core::ErrorCode::InvalidState,"AH_ACTIVE_QUALIFICATION_REVOKED");
        if(!permit->command_authority.load(std::memory_order_acquire)||!check_intervention_device()){
            activeQualificationRevoked_=true;
            (void)engine_.stop();
            return status_failure(core::ErrorCode::InvalidState,"AH_ACTIVE_QUALIFICATION_REVOKED");
        }
        return core::Status::success();
    }

    [[nodiscard]] core::Status control_active_qualification(
        const std::shared_ptr<internal::StoppedPairQualification>& permit,
        std::uint64_t token,InterventionTransportRequest request)
    {
        const auto gate=active_qualification_current(permit,token);
        if(!gate)return gate;
        // Never retire through this command port or alter the installed
        // geometry. Raw worker token still admits RETIRE only.
        switch(request.action){
        case InterventionTransportAction::PLAY:return engine_.play();
        case InterventionTransportAction::PAUSE:return engine_.pause();
        case InterventionTransportAction::STOP:return engine_.stop();
        case InterventionTransportAction::SEEK:return engine_.seek(request.frame);
        case InterventionTransportAction::SET_POLICY:
            return engine_.set_intervention_policy(request.automatic,request.arm);
        case InterventionTransportAction::SET_AUTOMATIC:
            return engine_.set_intervention_automatic(request.automatic);
        case InterventionTransportAction::TOGGLE_ARM:
            return engine_.toggle_intervention_arm(request.arm);
        default:return status_failure(core::ErrorCode::InvalidArgument,"AH_ACTIVE_QUALIFICATION_COMMAND_REFUSED");
        }
    }

    [[nodiscard]] core::Status advance_active_qualification(
        const std::shared_ptr<internal::StoppedPairQualification>& permit,
        std::uint64_t token,std::uint64_t frames)
    {
        const auto gate=active_qualification_current(permit,token);
        if(!gate)return gate;
        const auto before=engine_.snapshot();
        if(!before||before.value()->state!=core::PlaybackState::PLAYING||
           !activeQualificationOutput_->consume(frames))
            return status_failure(core::ErrorCode::InvalidArgument,"AH_ACTIVE_QUALIFICATION_CLOCK_REFUSED");
        engine_.tick();
        const auto snap=engine_.snapshot();
        if(!snap){activeQualificationRevoked_=true;return core::Status::failure(*snap.error());}
        return core::Status::success();
    }

    // Exact ownership remains observable after revocation, independently
    // of hardware health. This is upstream-stage liveness, never consent.
    [[nodiscard]] core::Status verify_native_active_review_owner(
        const std::shared_ptr<internal::NativePairAuthority>& permit,std::uint64_t token)
    {
        if(!permit||permit!=nativeActivePermit_||qualification_||activeQualificationOutput_||
           !token||token!=interventionOwner_||!interventionStoppedOnly_||
           !interventionDevice_||interventionDevice_->qualification_only||
           !permit->plan().matches(*interventionDevice_))
            return status_failure(core::ErrorCode::InvalidState,"AH_NATIVE_ACTIVE_EXACT_OWNER_REQUIRED");
        return core::Status::success();
    }
    [[nodiscard]] core::Status revoke_native_active_review(
        const std::shared_ptr<internal::NativePairAuthority>& permit,std::uint64_t token)
    {
        const auto exact=verify_native_active_review_owner(permit,token);
        if(!exact)return exact;
        permit->revoke();
        if(nativeStopConfirmed_)return core::Status::success();
        const auto stopped=engine_.stop();
        nativeStopConfirmed_=bool(stopped);
        return stopped;
    }
    [[nodiscard]] core::Status native_active_current(
        const std::shared_ptr<internal::NativePairAuthority>& permit,std::uint64_t token)
    {
        const auto exact=verify_native_active_review_owner(permit,token);
        if(!exact)return exact;
        if(!permit->live()||!check_intervention_device()){
            (void)revoke_native_active_review(permit,token);
            return status_failure(core::ErrorCode::InvalidState,"AH_NATIVE_ACTIVE_REVOKED");
        }
        return core::Status::success();
    }
    [[nodiscard]] core::Status control_native_active_review(
        const std::shared_ptr<internal::NativePairAuthority>& permit,std::uint64_t token,
        InterventionTransportRequest request)
    {
        const auto gate=native_active_current(permit,token);
        if(!gate)return gate;
        // Exact fresh capability only. The raw token firewall and fixed
        // geometry remain unchanged; no comparison/repair receipt issued.
        switch(request.action){
        case InterventionTransportAction::PLAY:return engine_.play();
        case InterventionTransportAction::PAUSE:return engine_.pause();
        case InterventionTransportAction::STOP:return engine_.stop();
        case InterventionTransportAction::SEEK:return engine_.seek(request.frame);
        case InterventionTransportAction::SET_POLICY:
            return engine_.set_intervention_policy(request.automatic,request.arm);
        case InterventionTransportAction::SET_AUTOMATIC:
            return engine_.set_intervention_automatic(request.automatic);
        case InterventionTransportAction::TOGGLE_ARM:return engine_.toggle_intervention_arm(request.arm);
        default:return status_failure(core::ErrorCode::InvalidArgument,"AH_NATIVE_ACTIVE_COMMAND_REFUSED");
        }
    }

    [[nodiscard]] core::Result<InterventionTransportSnapshot>
    intervention_snapshot_if_owned(std::uint64_t expected)
    {
        if(!expected||expected!=interventionOwner_)
            return failure<InterventionTransportSnapshot>(core::ErrorCode::InvalidState,"AH_PAIR_EXACT_OWNER_REQUIRED");
        if(activeQualificationOutput_){
            const auto gate=active_qualification_current(qualification_,expected);
            if(!gate)return core::Result<InterventionTransportSnapshot>::failure(*gate.error());
        }
        if(nativeActivePermit_){
            const auto gate=native_active_current(nativeActivePermit_,expected);
            if(!gate)return core::Result<InterventionTransportSnapshot>::failure(*gate.error());
        }
        if(!check_intervention_device())return failure<InterventionTransportSnapshot>(
            core::ErrorCode::InvalidState,"AH_PAIR_DEVICE_BINDING_REVOKED");
        const auto snap=engine_.snapshot();
        if(!snap)return core::Result<InterventionTransportSnapshot>::failure(*snap.error());
        const auto policy=engine_.intervention_policy_readback();
        return core::Result<InterventionTransportSnapshot>::success(
            InterventionTransportSnapshot{*snap.value(),policy.consumedArm,policy.automatic,policy.pending,
                policy.withConsumed,policy.withoutConsumed,policy.selectedFiniteArm,
                interventionProtectedLoop_?std::nullopt:interventionDevice_,
                interventionProtectedLoop_?interventionDevice_:std::nullopt});
    }

    [[nodiscard]] core::Status verify_stopped_intervention_owner(std::uint64_t expected){
        // No endpoint query: a disconnected endpoint cannot invalidate
        // the already accepted upstream PCM stage. Exact retirement is
        // still required; no physical protection is asserted here.
        if(!expected||expected!=interventionOwner_||!interventionStoppedOnly_||activeQualificationOutput_||nativeActivePermit_)
            return status_failure(core::ErrorCode::InvalidState,"AH_PAIR_STOPPED_OWNER_REQUIRED");
        const auto snap=engine_.snapshot();
        const auto policy=engine_.intervention_policy_readback();
        if(!snap||snap.value()->state!=core::PlaybackState::STOPPED||
           snap.value()->position.value()!=0||!snap.value()->duration||
           snap.value()->audibleRealization.phase!=core::AudibleHandoffPhase::UNAVAILABLE||
           snap.value()->audibleRealization.realizationId||policy.consumedArm||
           policy.withConsumed||policy.withoutConsumed||policy.pending)
            return status_failure(core::ErrorCode::InvalidState,"AH_PAIR_STOPPED_OWNER_READBACK_REFUSED");
        return core::Status::success();
    }

    [[nodiscard]] core::Status revalidate_retired_intervention_device(
        const InterventionDeviceBinding& expected){
        refresh_retired_intervention_device();
        if(!expected.well_formed()||!retiredInterventionDevice_||
           *retiredInterventionDevice_!=expected)
            return status_failure(core::ErrorCode::InvalidState,"AH_PAIR_RETIRED_DEVICE_BINDING_UNAVAILABLE");
        return core::Status::success();
    }

    [[nodiscard]] core::Status preflight_source_pcm(
        audio::AudioBufferView source) const
    {
        if(qualification_)
            return status_failure(core::ErrorCode::InvalidState,"AH_QUALIFICATION_STOPPED_ONLY");
        // A read-only candidate admission while the MASTER monitor owns
        // the actual device. No engine methods, SOURCE epoch or sink change.
        if(source.timebase().frame_domain_id()
                !=audio::FrameDomainId::SOURCE_PROCESSING_RATE
           ||source.frame_count().value()<=0)
            return status_failure(core::ErrorCode::InvalidArgument,
                "SOURCE_DEVICE_PREFLIGHT_INVALID_PCM");
        auto candidate=make_output_candidate(
            source.format(),source.frame_count());
        return candidate?core::Status::success()
            :core::Status::failure(*candidate.error());
    }

    [[nodiscard]] core::Status prepare_pcm(
        audio::AudioBufferView source,
        std::shared_ptr<const void> lifetime = nullptr,
        std::optional<core::RealizationId> realizationId = std::nullopt)
    {
        if(qualification_||interventionOwner_)
            return status_failure(core::ErrorCode::InvalidState,"AH_PAIR_ORDINARY_INSTALL_REFUSED");
        auto output = make_output_candidate(
            source.format(), source.frame_count());
        if (!output) {
            return core::Status::failure(*output.error());
        }
        if (analyzer_ != nullptr) {
            output.value()->output->attach_analyzer(analyzer_);
        }
        auto installed = engine_.install_pcm_candidate(
            source,
            std::move(output.value()->output),
            output.value()->sampleFormat,
            std::move(output.value()->rateAdapter),
            std::move(lifetime),
            realizationId);
        if (!installed) {
            return installed;
        }
        if (analyzer_ != nullptr) {
            analyzer_->set_stream_generation(nextStreamGeneration_++);
            analyzer_->invalidate_and_clear();
        }
        preparedSource_.reset();
        retiredInterventionDevice_.reset();
        preparedPcm_ = source;
        preparedPcmRealizationId_ = realizationId;
        terminalPcmPrepared_=false;
        terminalPcmLifetime_.reset();
        preparedMonitoring_.reset();
        requestedMasterLoop_.reset();
        return core::Status::success();
    }


    [[nodiscard]] core::Result<core::SampleRate>
    preferred_terminal_output_rate(audio::ChannelLayout layout) const
    {
        const auto device=QMediaDevices::defaultAudioOutput();
        if(device.isNull() || device.mode()!=QAudioDevice::Output)
            return failure<core::SampleRate>(
                core::ErrorCode::UnsupportedOperation,
                "No default Windows output for M17 rate negotiation.");
        const int hz=device.preferredFormat().sampleRate();
        if(hz<=0)
            return failure<core::SampleRate>(
                core::ErrorCode::UnsupportedOperation,
                "Default Windows output has no valid preferred sample rate.");
        auto rate=core::SampleRate::create(hz);
        if(!rate)
            return core::Result<core::SampleRate>::failure(*rate.error());
        auto fmt=audio::AudioFormat::create(*rate.value(),layout);
        if(!fmt)
            return core::Result<core::SampleRate>::failure(*fmt.error());
        const auto nativeFloat=make_format(*fmt.value(),hz,QAudioFormat::Float);
        const auto nativePcm=make_format(*fmt.value(),hz,QAudioFormat::Int16);
        return internal::select_preferred_terminal_output_rate(
            hz,layout,device.isFormatSupported(nativeFloat),
            device.isFormatSupported(nativePcm));
    }

    [[nodiscard]] core::Status prepare_terminal_output_pcm(
        audio::AudioBufferView pcm,
        std::shared_ptr<const void> lifetime,
        core::RealizationId identity)
    {
        if(qualification_||interventionOwner_)
            return status_failure(core::ErrorCode::InvalidState,"AH_PAIR_ORDINARY_INSTALL_REFUSED");
        if(!lifetime||identity.value==0
           ||pcm.timebase().frame_domain_id()!=audio::FrameDomainId::OUTPUT_RATE
           ||pcm.absolute_start_frame().value()!=0
           ||pcm.frame_count().value()<=0)
            return status_failure(core::ErrorCode::InvalidArgument,
                "M17 output requires owned zero-origin OUTPUT_RATE PCM.");
        auto output=make_terminal_output_candidate(pcm.format());
        if(!output)return core::Status::failure(*output.error());
        if(output.value()->rateAdapter)
            return status_failure(core::ErrorCode::InvalidState,
                "M17 terminal PCM cannot have a second SRC.");
        if(analyzer_)output.value()->output->attach_analyzer(analyzer_);
        auto installed=engine_.install_terminal_output_pcm_candidate(
            pcm,std::move(output.value()->output),
            output.value()->sampleFormat,lifetime,identity,
            pcm.format().sample_rate());
        if(!installed)return installed;
        if(analyzer_){
            analyzer_->set_stream_generation(nextStreamGeneration_++);
            analyzer_->invalidate_and_clear();
        }
        preparedSource_.reset();
        retiredInterventionDevice_.reset();
        preparedPcm_=pcm;
        preparedPcmRealizationId_=identity;
        terminalPcmPrepared_=true;
        terminalPcmLifetime_=std::move(lifetime);
        preparedMonitoring_.reset();
        requestedMasterLoop_.reset();
        return core::Status::success();
    }

    [[nodiscard]] core::Status prepare_monitoring_output_pcm(
        std::shared_ptr<const audio::MonitoringPcmCandidate> candidate)
    {
        if(qualification_||interventionOwner_)
            return status_failure(core::ErrorCode::InvalidState,"AH_PAIR_ORDINARY_INSTALL_REFUSED");
        if(!candidate)
            return status_failure(core::ErrorCode::InvalidArgument,
                "MONITOR_CANDIDATE_OWNER_MISSING");
        auto output=make_monitoring_output_candidate(*candidate);
        if(!output)return core::Status::failure(*output.error());
        const auto pcm=candidate->device_pcm.view();
        if(analyzer_)output.value()->output->attach_analyzer(analyzer_);
        auto installed=engine_.install_monitoring_output_pcm_candidate(
            pcm,std::move(output.value()->output),
            output.value()->sampleFormat,
            std::shared_ptr<const void>(candidate),candidate->device_rate);
        if(!installed)return installed;
        if(analyzer_){
            analyzer_->set_stream_generation(nextStreamGeneration_++);
            analyzer_->invalidate_and_clear();
        }
        preparedSource_.reset();
        retiredInterventionDevice_.reset();
        preparedPcm_=pcm;
        preparedPcmRealizationId_.reset();
        terminalPcmPrepared_=false;
        terminalPcmLifetime_.reset();
        requestedMasterLoop_.reset();
        preparedMonitoring_=std::move(candidate);
        return core::Status::success();
    }

    [[nodiscard]] bool monitoring_output_is_owned(
        const std::shared_ptr<const audio::MonitoringPcmCandidate>& expected) const
    {
        const auto snap=engine_.snapshot();
        return snap && internal::monitoring_prepared_owner_is_current(
            expected,preparedMonitoring_,*snap.value());
    }

    [[nodiscard]] core::Status retire_monitoring_output_if_owned(
        const std::shared_ptr<const audio::MonitoringPcmCandidate>& expected)
    {
        if(!monitoring_output_is_owned(expected))
            return status_failure(core::ErrorCode::InvalidState,
                "MONITOR_RETIRE_EXACT_DEVICE_OWNER_REQUIRED");
        return clear();
    }


    [[nodiscard]] core::Status control_monitoring_output_if_owned(
        const std::shared_ptr<const audio::MonitoringPcmCandidate>& expected,
        MonitoringTransportRequest request)
    {
        const auto snap=engine_.snapshot();
        if(!snap || !internal::monitoring_transport_command_is_authorized(
            expected,preparedMonitoring_,*snap.value(),request.action))
            return status_failure(core::ErrorCode::InvalidState,
                "MONITOR_CONTROL_EXACT_OWNER_OR_STATE_REQUIRED");
        // Owner observation and operation are serialized on the same worker;
        // an intervening SOURCE/MANUAL or second monitor cannot win here.
        switch(request.action) {
        case MonitoringTransportAction::PLAY:return play();
        case MonitoringTransportAction::PAUSE:return pause();
        case MonitoringTransportAction::STOP:return stop();
        case MonitoringTransportAction::SEEK_MASTER:
            return seek_monitoring_master_frame(request.master_frame);
        case MonitoringTransportAction::SET_MASTER_LOOP:
            return set_monitoring_master_loop(request.master_loop);
        }
        return status_failure(core::ErrorCode::InvalidArgument,
            "MONITOR_CONTROL_UNKNOWN_ACTION");
    }

    [[nodiscard]] core::Result<audio::MonitoringMasterDisplaySnapshot>
    monitoring_master_snapshot_if_owned(
        const std::shared_ptr<const audio::MonitoringPcmCandidate>& expected)
        const
    {
        if(!monitoring_output_is_owned(expected))
            return core::Result<audio::MonitoringMasterDisplaySnapshot>::failure(
                core::Error{core::ErrorCode::InvalidState,
                    "MONITOR_SNAPSHOT_EXACT_OWNER_REQUIRED"});
        return monitoring_master_snapshot();
    }

    void set_research_p2_src_handoff_recovery(bool enabled) noexcept
    {
        engine_.set_research_p2_src_handoff_recovery(enabled);
    }

    [[nodiscard]] core::Status handoff_pcm(
        audio::AudioBufferView source,
        std::shared_ptr<const void> lifetime = nullptr,
        std::optional<core::RealizationId> realizationId = std::nullopt)
    {
        if(qualification_||interventionOwner_)
            return status_failure(core::ErrorCode::InvalidState,"AH_PAIR_ORDINARY_INSTALL_REFUSED");
        auto handedOff = engine_.handoff_pcm(
            source, lifetime, realizationId);
        if (!handedOff) {
            return handedOff;
        }
        preparedSource_.reset();
        retiredInterventionDevice_.reset();
        preparedPcm_ = source;
        preparedPcmRealizationId_ = realizationId;
        terminalPcmPrepared_=false;
        terminalPcmLifetime_.reset();
        preparedMonitoring_.reset();
        requestedMasterLoop_.reset();
        return core::Status::success();
    }

    [[nodiscard]] core::Status clear()
    {
        if(interventionOwner_)return status_failure(core::ErrorCode::InvalidState,"AH_PAIR_EXACT_OWNER_REQUIRED");
        auto cleared = engine_.clear();
        if (cleared) {
            retiredInterventionDevice_.reset();
            preparedSource_.reset();
            preparedPcm_.reset();
            preparedPcmRealizationId_.reset();
            terminalPcmPrepared_=false;
            terminalPcmLifetime_.reset();
        preparedMonitoring_.reset();
        requestedMasterLoop_.reset();
        }
        return cleared;
    }

    [[nodiscard]] core::Status play()
    {
        if(interventionOwner_)return status_failure(core::ErrorCode::InvalidState,"AH_PAIR_EXACT_OWNER_REQUIRED");
        auto snapshot = engine_.snapshot();
        if (!snapshot) {
            return core::Status::failure(*snapshot.error());
        }
        if (snapshot.value()->state == core::PlaybackState::STOPPED
            && (preparedSource_ || preparedPcm_)) {
            const auto preservedPosition = snapshot.value()->position;
            const auto preservedLoop = snapshot.value()->loop;
            const auto source = preparedSource_;
            const auto pcm = preparedPcm_;
            const auto pcmRealizationId = preparedPcmRealizationId_;
            const auto terminal=terminalPcmPrepared_;
            const auto owner=terminalPcmLifetime_;
            const auto monitoring=preparedMonitoring_;
            const auto requestedLoop=requestedMasterLoop_;
            if(terminal&&(!pcm||!pcmRealizationId||!owner))
                return status_failure(core::ErrorCode::InvalidState,
                    "Cannot reopen unowned terminal PCM.");
            auto reprepared = source
                ? prepare(*source)
                : monitoring
                  ? prepare_monitoring_output_pcm(monitoring)
                  : terminal
                    ? prepare_terminal_output_pcm(*pcm,owner,*pcmRealizationId)
                    : prepare_pcm(*pcm,nullptr,pcmRealizationId);
            if (!reprepared) {
                return reprepared;
            }
            auto sought = engine_.seek(preservedPosition);
            if (!sought) {
                return sought;
            }
            auto looped = engine_.set_loop(preservedLoop);
            if (!looped) {
                return looped;
            }
            if(monitoring) requestedMasterLoop_=requestedLoop;
        }
        return engine_.play();
    }

    [[nodiscard]] core::Status pause()
    {
        if(interventionOwner_)return status_failure(core::ErrorCode::InvalidState,"AH_PAIR_EXACT_OWNER_REQUIRED");
        if (analyzer_ != nullptr) {
            analyzer_->invalidate_and_clear();
        }
        return engine_.pause();
    }

    [[nodiscard]] core::Status stop()
    {
        if(interventionOwner_)return status_failure(core::ErrorCode::InvalidState,"AH_PAIR_EXACT_OWNER_REQUIRED");
        if (analyzer_ != nullptr) {
            analyzer_->invalidate_and_clear();
        }
        return engine_.stop();
    }

    [[nodiscard]] core::Status seek(core::FrameIndex position)
    {
        if(interventionOwner_)return status_failure(core::ErrorCode::InvalidState,"AH_PAIR_EXACT_OWNER_REQUIRED");
        if(preparedMonitoring_)
            return status_failure(core::ErrorCode::InvalidState,
                "MONITOR_SEEK_REQUIRES_MASTER_COORDINATES");
        if (analyzer_ != nullptr) {
            analyzer_->invalidate_and_clear();
        }
        return engine_.seek(position);
    }

    [[nodiscard]] core::Status set_loop(
        std::optional<core::FrameRange> loop)
    {
        if(interventionOwner_)return status_failure(core::ErrorCode::InvalidState,"AH_PAIR_EXACT_OWNER_REQUIRED");
        if(preparedMonitoring_)
            return status_failure(core::ErrorCode::InvalidState,
                "MONITOR_LOOP_REQUIRES_MASTER_COORDINATES");
        return engine_.set_loop(loop);
    }

    [[nodiscard]] core::Status seek_monitoring_master_frame(
        core::FrameIndex masterFrame)
    {
        if(!preparedMonitoring_)
            return status_failure(core::ErrorCode::InvalidState,
                "MONITOR_SEEK_REQUIRES_OWNED_DEVICE_PCM");
        auto map=audio::MonitoringFrameMap::create(*preparedMonitoring_);
        if(!map)return core::Status::failure(*map.error());
        auto target=map.value()->master_to_device(masterFrame);
        if(!target)return core::Status::failure(*target.error());
        // Do not re-clock or re-render M17. The existing monitoring sink
        // consumes DEVICE frames only; LIVE provenance remains unqualified.
        if(analyzer_) analyzer_->invalidate_and_clear();
        return engine_.seek(*target.value());
    }

    [[nodiscard]] core::Status set_monitoring_master_loop(
        std::optional<core::FrameRange> masterLoop)
    {
        if(!preparedMonitoring_)
            return status_failure(core::ErrorCode::InvalidState,
                "MONITOR_LOOP_REQUIRES_OWNED_DEVICE_PCM");
        auto map=audio::MonitoringFrameMap::create(*preparedMonitoring_);
        if(!map)return core::Status::failure(*map.error());
        std::optional<core::FrameRange> mappedLoop;
        if(masterLoop) {
            auto mapped=map.value()->master_loop_to_device(*masterLoop);
            if(!mapped)return core::Status::failure(*mapped.error());
            mappedLoop=*mapped.value();
        }
        auto committed=engine_.set_loop(mappedLoop);
        if(committed)requestedMasterLoop_=masterLoop;
        return committed;
    }



    [[nodiscard]] core::Result<audio::MonitoringMasterDisplaySnapshot>
    monitoring_master_snapshot() const
    {
        if(!preparedMonitoring_)
            return core::Result<audio::MonitoringMasterDisplaySnapshot>::failure(
                core::Error{core::ErrorCode::InvalidState,
                    "MONITOR_SNAPSHOT_REQUIRES_OWNED_DEVICE_PCM"});
        auto map=audio::MonitoringFrameMap::create(*preparedMonitoring_);
        if(!map)
            return core::Result<audio::MonitoringMasterDisplaySnapshot>::failure(
                *map.error());
        auto snap=engine_.snapshot();
        if(!snap)
            return core::Result<audio::MonitoringMasterDisplaySnapshot>::failure(
                *snap.error());
        return map.value()->project_display_snapshot(
            *snap.value(),requestedMasterLoop_);
    }

    [[nodiscard]] core::Result<core::PlaybackSnapshot> snapshot() const
    {
        // No ordinary Product transport presentation for an unregistered
        // stopped-only pair. Its exact owner reads the private snapshot.
        if(interventionOwner_&&interventionStoppedOnly_)
            return failure<core::PlaybackSnapshot>(core::ErrorCode::InvalidState,"AH_PAIR_STOPPED_ONLY_PRIVATE_READBACK");
        return engine_.snapshot();
    }

    [[nodiscard]] WindowsConsumedOutputPrefix consumed_output_prefix(
        std::optional<std::uint64_t> expectedGeneration = std::nullopt) const noexcept
    {
        // Two owner-thread observations must match the *same* consumed
        // generation and watermark; the projector rejects torn clocks.
        // Isolated research P2: a pure NEW, actually consumed SRC suffix
        // may recover after the mixed handoff without losing the sink clock.
        // The immutable accepted GAP ledger is never rewritten; the witness
        // is attached only after the engine proves owner + FIR retirement.
        const auto researchSuffix =
            engine_.c2_research_p2_src_handoff_suffix(expectedGeneration);
        if (researchSuffix) {
            return internal::project_c2_prefix(
                researchSuffix->first, &researchSuffix->second);
        }
        const auto consumed = engine_.c2_consumed_prefix(expectedGeneration);
        const auto retired = engine_.c2_src_retirement_observation(
            expectedGeneration);
        return internal::project_c2_prefix(consumed, &retired);
    }

    void attach_analyzer(rgsml::analysis::LiveSpectrumAnalyzer* analyzer)
    {
        analyzer_ = analyzer;
    }

private:
    // The same exact software endpoint/format check is used while
    // installed and after retirement. Neither observes analog DC.
    [[nodiscard]] static bool intervention_endpoint_current(const InterventionDeviceBinding& binding){
        if(binding.qualification_only)return false;
        const auto device=QMediaDevices::defaultAudioOutput();
        QAudioFormat format;
        format.setSampleRate(binding.device_rate_hz);
        format.setChannelConfig(binding.channels==1?QAudioFormat::ChannelConfigMono:QAudioFormat::ChannelConfigStereo);
        format.setSampleFormat(binding.encoding==InterventionDeviceEncoding::ieee_f32?
            QAudioFormat::Float:QAudioFormat::Int16);
        const auto id=device.id();
        return binding.well_formed()&&!device.isNull()&&device.mode()==QAudioDevice::Output&&
           internal::monitoring_endpoint_is_current(binding.opaque_endpoint_id,binding.preferred_rate_hz,
               opaque_device_id(id),device.preferredFormat().sampleRate(),device.isFormatSupported(format));
    }
    void refresh_retired_intervention_device(){
        if(!retiredInterventionDevice_)return;
        const auto snap=engine_.snapshot();
        if(interventionOwner_||!snap||snap.value()->state!=core::PlaybackState::NO_SOURCE||
           !intervention_endpoint_current(*retiredInterventionDevice_))
            retiredInterventionDevice_.reset();
    }
    // Observed drift is sticky until exact retirement.
    [[nodiscard]] bool check_intervention_device(){
        if(!interventionDevice_)return true;
        if(interventionDeviceRevoked_)return false;
        const bool current=qualification_?
            interventionDevice_->qualification_only&&
                qualification_->endpoint_current.load(std::memory_order_acquire):
            intervention_endpoint_current(*interventionDevice_);
        if(current)return true;
        interventionDeviceRevoked_=true;
        (void)engine_.stop(); // exact ownership retained until RETIRE succeeds
        return false;
    }
    const std::shared_ptr<internal::StoppedPairQualification> qualification_;
    internal::PlaybackEngine engine_;
    std::optional<InterventionDeviceBinding> interventionDevice_;
    std::optional<InterventionDeviceBinding> retiredInterventionDevice_;
    bool interventionDeviceRevoked_{false};
    bool interventionProtectedLoop_{false};
    bool interventionStoppedOnly_{false};
    std::shared_ptr<internal::NativePairAuthority> nativeActivePermit_;
    bool nativeStopConfirmed_{false};
    ActiveQualificationOutput* activeQualificationOutput_{nullptr}; // borrowed from engine, worker thread only
    bool activeQualificationRevoked_{false};
    std::uint64_t interventionSerial_{0};
    std::uint64_t interventionOwner_{0};
    rgsml::analysis::LiveSpectrumAnalyzer* analyzer_{nullptr};
    std::uint64_t nextStreamGeneration_{2};
    bool wasPlaying_{false};
    QTimer* timer_{nullptr};
    std::optional<core::ResourceReference> preparedSource_;
    std::optional<audio::AudioBufferView> preparedPcm_;
    std::optional<core::RealizationId> preparedPcmRealizationId_;
    bool terminalPcmPrepared_{false};
    std::shared_ptr<const void> terminalPcmLifetime_;
    std::shared_ptr<const audio::MonitoringPcmCandidate> preparedMonitoring_;
    std::optional<core::FrameRange> requestedMasterLoop_;
};

}  // namespace

class WindowsAudioPlaybackService::Impl final {
public:
    explicit Impl(std::shared_ptr<internal::StoppedPairQualification> qualification={})
    {
        worker_ = new PlaybackWorker(std::move(qualification));
        worker_->moveToThread(&thread_);
        QObject::connect(
            &thread_, &QThread::finished, worker_, &QObject::deleteLater);
        thread_.setObjectName(QStringLiteral("RGSML playback worker"));
        thread_.start();

        std::optional<core::Status> started;
        const bool invoked = QMetaObject::invokeMethod(
            worker_,
            [&] { started.emplace(worker_->start()); },
            Qt::BlockingQueuedConnection);
        ready_ = invoked && started.has_value() && static_cast<bool>(*started);
    }

    ~Impl() noexcept
    {
        if (worker_ != nullptr && thread_.isRunning()) {
            static_cast<void>(QMetaObject::invokeMethod(
                worker_,
                [&] { static_cast<void>(worker_->shutdown()); },
                Qt::BlockingQueuedConnection));
        }
        thread_.quit();
        static_cast<void>(thread_.wait());
        worker_ = nullptr;
    }

    [[nodiscard]] core::Status prepare(const core::ResourceReference& source)
    {
        return invoke_status([source](PlaybackWorker& worker) {
            return worker.prepare(source);
        });
    }

    [[nodiscard]] core::Status prepare_pcm(
        audio::AudioBufferView source,
        std::shared_ptr<const void> lifetime = nullptr,
        std::optional<core::RealizationId> realizationId = std::nullopt)
    {
        return invoke_status(
            [source, lifetime = std::move(lifetime), realizationId](
                PlaybackWorker& worker) mutable {
                return worker.prepare_pcm(
                    source, std::move(lifetime), realizationId);
            });
    }


    [[nodiscard]] core::Result<InterventionStoppedEndpointPlan> probe_stopped_intervention_endpoint(
        const InterventionParkedReadback& expected,const audio::AudioFormat& format,double gain)const
    {
        if(!ready_||!worker_)
            return failure<InterventionStoppedEndpointPlan>(core::ErrorCode::IoFailure,"AH_PAIR_WORKER_UNAVAILABLE");
        if(QThread::currentThread()==worker_->thread())
            return worker_->probe_stopped_intervention_endpoint(expected,format,gain);
        std::optional<core::Result<InterventionStoppedEndpointPlan>> result;
        const bool invoked=QMetaObject::invokeMethod(worker_,[&]{
            result.emplace(worker_->probe_stopped_intervention_endpoint(expected,format,gain));
        },Qt::BlockingQueuedConnection);
        if(!invoked||!result)return failure<InterventionStoppedEndpointPlan>(
            core::ErrorCode::IoFailure,"AH_STOPPED_ENDPOINT_PROBE_INVOKE_FAILED");
        return std::move(*result);
    }

    [[nodiscard]] core::Result<std::uint64_t> prepare_intervention_pair(
        audio::AudioBufferView withIntervention,audio::AudioBufferView withoutIntervention,
        std::shared_ptr<const void> withLifetime,std::shared_ptr<const void> withoutLifetime,
        std::optional<core::FrameRange> loop,core::AlternatingLoopClock::Arm initial,
        bool automatic,double commonGain,bool protectLoopDevice,
        std::optional<InterventionParkedReadback> expectedStoppedOnly,
        std::optional<InterventionStoppedEndpointPlan> expectedEndpoint,
        std::shared_ptr<internal::StoppedPairQualification> activePermit={},
        std::shared_ptr<internal::NativePairAuthority> nativePermit={})
    {
        if(!ready_||!worker_)
            return failure<std::uint64_t>(core::ErrorCode::IoFailure,"AH_PAIR_WORKER_UNAVAILABLE");
        if(QThread::currentThread()==worker_->thread())
            return worker_->prepare_intervention_pair(withIntervention,withoutIntervention,
                std::move(withLifetime),std::move(withoutLifetime),loop,initial,automatic,commonGain,protectLoopDevice,expectedStoppedOnly,expectedEndpoint,activePermit,nativePermit);
        std::optional<core::Result<std::uint64_t>> result;
        const bool invoked=QMetaObject::invokeMethod(worker_,[&]{
            result.emplace(worker_->prepare_intervention_pair(withIntervention,withoutIntervention,
                std::move(withLifetime),std::move(withoutLifetime),loop,initial,automatic,commonGain,protectLoopDevice,expectedStoppedOnly,expectedEndpoint,activePermit,nativePermit));
        },Qt::BlockingQueuedConnection);
        if(!invoked||!result)return failure<std::uint64_t>(core::ErrorCode::IoFailure,"AH_PAIR_INSTALL_INVOKE_FAILED");
        return std::move(*result);
    }

    [[nodiscard]] core::Status verify_native_active_review_owner(
        const std::shared_ptr<internal::NativePairAuthority>& permit,std::uint64_t token)
    {
        return invoke_status([&](PlaybackWorker& worker){
            return worker.verify_native_active_review_owner(permit,token);
        });
    }
    [[nodiscard]] core::Status revoke_native_active_review(
        const std::shared_ptr<internal::NativePairAuthority>& permit,std::uint64_t token)
    {
        return invoke_status([&](PlaybackWorker& worker){
            return worker.revoke_native_active_review(permit,token);
        });
    }
    [[nodiscard]] core::Status control_native_active_review(
        const std::shared_ptr<internal::NativePairAuthority>& permit,std::uint64_t token,
        InterventionTransportRequest request)
    {
        return invoke_status([&](PlaybackWorker& worker){
            return worker.control_native_active_review(permit,token,request);
        });
    }
    [[nodiscard]] core::Status revoke_active_qualification(
        const std::shared_ptr<internal::StoppedPairQualification>& permit,std::uint64_t token)
    {
        return invoke_status([&](PlaybackWorker& worker){
            return worker.revoke_active_qualification(permit,token);
        });
    }
    [[nodiscard]] core::Status verify_active_qualification_owner(
        const std::shared_ptr<internal::StoppedPairQualification>& permit,std::uint64_t token)
    {
        return invoke_status([&](PlaybackWorker& worker){
            return worker.verify_active_qualification_owner(permit,token);
        });
    }
    [[nodiscard]] core::Status control_active_qualification(
        const std::shared_ptr<internal::StoppedPairQualification>& permit,
        std::uint64_t token,InterventionTransportRequest request)
    {
        return invoke_status([&](PlaybackWorker& worker){
            return worker.control_active_qualification(permit,token,request);
        });
    }
    [[nodiscard]] core::Status advance_active_qualification(
        const std::shared_ptr<internal::StoppedPairQualification>& permit,
        std::uint64_t token,std::uint64_t frames)
    {
        return invoke_status([&](PlaybackWorker& worker){
            return worker.advance_active_qualification(permit,token,frames);
        });
    }

    [[nodiscard]] core::Status control_intervention_if_owned(
        std::uint64_t expected,InterventionTransportRequest request)
    {
        return invoke_status([expected,request](PlaybackWorker& worker){
            return worker.control_intervention_if_owned(expected,request);
        });
    }

    [[nodiscard]] core::Result<InterventionParkedReadback> preflight_intervention_pair(
        audio::AudioBufferView withIntervention,audio::AudioBufferView withoutIntervention,
        const std::shared_ptr<const void>& withLifetime,const std::shared_ptr<const void>& withoutLifetime,
        std::optional<core::FrameRange> loop,core::AlternatingLoopClock::Arm initial,
        bool automatic,double commonGain,bool protectLoopDevice)const
    {
        if(!ready_||!worker_)
            return failure<InterventionParkedReadback>(core::ErrorCode::IoFailure,"AH_PAIR_WORKER_UNAVAILABLE");
        if(QThread::currentThread()==worker_->thread())
            return worker_->preflight_intervention_pair(withIntervention,withoutIntervention,
                withLifetime,withoutLifetime,loop,initial,automatic,commonGain,protectLoopDevice);
        std::optional<core::Result<InterventionParkedReadback>> result;
        const bool invoked=QMetaObject::invokeMethod(worker_,[&]{
            result.emplace(worker_->preflight_intervention_pair(withIntervention,withoutIntervention,
                withLifetime,withoutLifetime,loop,initial,automatic,commonGain,protectLoopDevice));
        },Qt::BlockingQueuedConnection);
        if(!invoked||!result)return failure<InterventionParkedReadback>(
            core::ErrorCode::IoFailure,"AH_PAIR_PREFLIGHT_INVOKE_FAILED");
        return std::move(*result);
    }

    [[nodiscard]] core::Result<InterventionTransportSnapshot>
    intervention_snapshot_if_owned(std::uint64_t expected)const
    {
        if(!ready_||!worker_)
            return failure<InterventionTransportSnapshot>(core::ErrorCode::IoFailure,"AH_PAIR_WORKER_UNAVAILABLE");
        if(QThread::currentThread()==worker_->thread())
            return worker_->intervention_snapshot_if_owned(expected);
        std::optional<core::Result<InterventionTransportSnapshot>> result;
        const bool invoked=QMetaObject::invokeMethod(worker_,[&]{
            result.emplace(worker_->intervention_snapshot_if_owned(expected));
        },Qt::BlockingQueuedConnection);
        if(!invoked||!result)return failure<InterventionTransportSnapshot>(core::ErrorCode::IoFailure,
            "AH_PAIR_SNAPSHOT_INVOKE_FAILED");
        return std::move(*result);
    }

    [[nodiscard]] core::Status verify_stopped_intervention_owner(std::uint64_t expected){
        return invoke_status([expected](PlaybackWorker& worker){
            return worker.verify_stopped_intervention_owner(expected);
        });
    }

    [[nodiscard]] core::Status revalidate_retired_intervention_device(
        const InterventionDeviceBinding& expected){
        return invoke_status([&expected](PlaybackWorker& worker){
            return worker.revalidate_retired_intervention_device(expected);
        });
    }

    [[nodiscard]] core::Status preflight_source_pcm(
        audio::AudioBufferView source) const
    {
        if(!ready_ || worker_==nullptr)
            return status_failure(core::ErrorCode::IoFailure,
                "SOURCE_DEVICE_PREFLIGHT_WINDOWS_WORKER_UNAVAILABLE");
        if(QThread::currentThread()==worker_->thread())
            return worker_->preflight_source_pcm(source);
        std::optional<core::Status> result;
        const bool invoked=QMetaObject::invokeMethod(worker_,[&] {
            result.emplace(worker_->preflight_source_pcm(source));
        },Qt::BlockingQueuedConnection);
        if(!invoked||!result)
            return status_failure(core::ErrorCode::IoFailure,
                "SOURCE_DEVICE_PREFLIGHT_OWNER_THREAD_QUERY_FAILED");
        return std::move(*result);
    }

    [[nodiscard]] core::Result<core::SampleRate>
    preferred_terminal_output_rate(audio::ChannelLayout layout) const
    {
        if(!ready_ || worker_==nullptr)
            return failure<core::SampleRate>(
                core::ErrorCode::IoFailure,"Windows audio worker is unavailable.");
        if(QThread::currentThread()==worker_->thread())
            return worker_->preferred_terminal_output_rate(layout);
        std::optional<core::Result<core::SampleRate>> result;
        const bool invoked=QMetaObject::invokeMethod(worker_,[&] {
            result.emplace(worker_->preferred_terminal_output_rate(layout));
        },Qt::BlockingQueuedConnection);
        if(!invoked || !result)
            return failure<core::SampleRate>(
                core::ErrorCode::IoFailure,"Windows preferred-rate probe failed.");
        return std::move(*result);
    }

    [[nodiscard]] core::Status prepare_terminal_output_pcm(
        audio::AudioBufferView pcm,
        std::shared_ptr<const void> lifetime,
        core::RealizationId identity)
    {
        return invoke_status(
            [pcm,lifetime=std::move(lifetime),identity](
                PlaybackWorker& worker) mutable {
                return worker.prepare_terminal_output_pcm(
                    pcm,std::move(lifetime),identity);
            });
    }

    [[nodiscard]] core::Status prepare_monitoring_output_pcm(
        std::shared_ptr<const audio::MonitoringPcmCandidate> candidate)
    {
        return invoke_status([candidate=std::move(candidate)](
            PlaybackWorker& worker) mutable {
            return worker.prepare_monitoring_output_pcm(std::move(candidate));
        });
    }

    [[nodiscard]] core::Result<bool> monitoring_output_is_owned(
        std::shared_ptr<const audio::MonitoringPcmCandidate> expected) const
    {
        if(!ready_ || !worker_)
            return failure<bool>(core::ErrorCode::IoFailure,
                "MONITOR_WINDOWS_OWNER_WORKER_UNAVAILABLE");
        if(QThread::currentThread()==worker_->thread())
            return core::Result<bool>::success(
                worker_->monitoring_output_is_owned(expected));
        std::optional<bool> observed;
        const bool invoked=QMetaObject::invokeMethod(worker_,[&] {
            observed=worker_->monitoring_output_is_owned(expected);
        },Qt::BlockingQueuedConnection);
        if(!invoked || !observed)
            return failure<bool>(core::ErrorCode::IoFailure,
                "MONITOR_WINDOWS_OWNER_OBSERVATION_FAILED");
        return core::Result<bool>::success(*observed);
    }

    [[nodiscard]] core::Status retire_monitoring_output_if_owned(
        std::shared_ptr<const audio::MonitoringPcmCandidate> expected)
    {
        return invoke_status([expected=std::move(expected)](
            PlaybackWorker& worker) {
            return worker.retire_monitoring_output_if_owned(expected);
        });
    }


    [[nodiscard]] core::Status control_monitoring_output_if_owned(
        std::shared_ptr<const audio::MonitoringPcmCandidate> expected,
        MonitoringTransportRequest request)
    {
        return invoke_status([expected=std::move(expected),request](
            PlaybackWorker& worker) {
            return worker.control_monitoring_output_if_owned(expected,request);
        });
    }

    [[nodiscard]] core::Result<audio::MonitoringMasterDisplaySnapshot>
    monitoring_master_snapshot_if_owned(
        std::shared_ptr<const audio::MonitoringPcmCandidate> expected) const
    {
        using Snapshot=audio::MonitoringMasterDisplaySnapshot;
        if(!ready_||!worker_)
            return failure<Snapshot>(core::ErrorCode::IoFailure,
                "MONITOR_SNAPSHOT_WINDOWS_WORKER_UNAVAILABLE");
        if(QThread::currentThread()==worker_->thread())
            return worker_->monitoring_master_snapshot_if_owned(expected);
        std::optional<core::Result<Snapshot>> result;
        const bool invoked=QMetaObject::invokeMethod(worker_,[&] {
            result.emplace(worker_->monitoring_master_snapshot_if_owned(
                expected));
        },Qt::BlockingQueuedConnection);
        if(!invoked||!result)
            return failure<Snapshot>(core::ErrorCode::IoFailure,
                "MONITOR_SNAPSHOT_WINDOWS_OWNER_QUERY_FAILED");
        return std::move(*result);
    }

    [[nodiscard]] core::Status set_research_p2_src_handoff_recovery(
        bool enabled)
    {
        return invoke_status([enabled](PlaybackWorker& worker) {
            worker.set_research_p2_src_handoff_recovery(enabled);
            return core::Status::success();
        });
    }

    [[nodiscard]] core::Status handoff_pcm(
        audio::AudioBufferView source,
        std::shared_ptr<const void> lifetime = nullptr,
        std::optional<core::RealizationId> realizationId = std::nullopt)
    {
        return invoke_status(
            [source, lifetime = std::move(lifetime), realizationId](
                PlaybackWorker& worker) mutable {
                return worker.handoff_pcm(
                    source, std::move(lifetime), realizationId);
            });
    }

    [[nodiscard]] core::Status clear()
    {
        return invoke_status([](PlaybackWorker& worker) {
            return worker.clear();
        });
    }

    [[nodiscard]] core::Status play()
    {
        return invoke_status([](PlaybackWorker& worker) {
            return worker.play();
        });
    }

    [[nodiscard]] core::Status pause()
    {
        return invoke_status([](PlaybackWorker& worker) {
            return worker.pause();
        });
    }

    [[nodiscard]] core::Status stop()
    {
        return invoke_status([](PlaybackWorker& worker) {
            return worker.stop();
        });
    }

    [[nodiscard]] core::Status seek(core::FrameIndex position)
    {
        return invoke_status([position](PlaybackWorker& worker) {
            return worker.seek(position);
        });
    }

    [[nodiscard]] core::Status set_loop(
        std::optional<core::FrameRange> loop)
    {
        return invoke_status([loop](PlaybackWorker& worker) {
            return worker.set_loop(loop);
        });
    }

    [[nodiscard]] core::Status seek_monitoring_master_frame(
        core::FrameIndex masterFrame)
    {
        return invoke_status([masterFrame](PlaybackWorker& worker) {
            return worker.seek_monitoring_master_frame(masterFrame);
        });
    }

    [[nodiscard]] core::Status set_monitoring_master_loop(
        std::optional<core::FrameRange> masterLoop)
    {
        return invoke_status([masterLoop](PlaybackWorker& worker) {
            return worker.set_monitoring_master_loop(masterLoop);
        });
    }



    [[nodiscard]] core::Result<audio::MonitoringMasterDisplaySnapshot>
    monitoring_master_snapshot() const
    {
        using Snapshot=audio::MonitoringMasterDisplaySnapshot;
        if(!ready_ || worker_==nullptr)
            return core::Result<Snapshot>::failure(core::Error{
                core::ErrorCode::IoFailure,"MONITOR_WORKER_UNAVAILABLE"});
        if(QThread::currentThread()==worker_->thread())
            return worker_->monitoring_master_snapshot();
        std::optional<core::Result<Snapshot>> reply;
        const bool invoked=QMetaObject::invokeMethod(worker_,[&] {
            reply.emplace(worker_->monitoring_master_snapshot());
        },Qt::BlockingQueuedConnection);
        if(!invoked || !reply)
            return core::Result<Snapshot>::failure(core::Error{
                core::ErrorCode::IoFailure,"MONITOR_SNAPSHOT_INVOKE_FAILED"});
        return std::move(*reply);
    }

    [[nodiscard]] core::Result<core::PlaybackSnapshot> snapshot() const
    {
        if (!ready_ || worker_ == nullptr) {
            return failure<core::PlaybackSnapshot>(
                core::ErrorCode::IoFailure,
                "The Windows playback worker is unavailable.");
        }
        if (QThread::currentThread() == worker_->thread()) {
            return worker_->snapshot();
        }
        std::optional<core::Result<core::PlaybackSnapshot>> result;
        const bool invoked = QMetaObject::invokeMethod(
            worker_,
            [&] { result.emplace(worker_->snapshot()); },
            Qt::BlockingQueuedConnection);
        if (!invoked || !result.has_value()) {
            return failure<core::PlaybackSnapshot>(
                core::ErrorCode::IoFailure,
                "Unable to query the Windows playback worker.");
        }
        return std::move(*result);
    }

    [[nodiscard]] core::Result<WindowsConsumedOutputPrefix>
    consumed_output_prefix(std::optional<std::uint64_t> expectedGeneration) const
    {
        if (!ready_ || worker_ == nullptr) {
            return failure<WindowsConsumedOutputPrefix>(
                core::ErrorCode::IoFailure,
                "The Windows playback observer worker is unavailable.");
        }
        if (QThread::currentThread() == worker_->thread()) {
            return core::Result<WindowsConsumedOutputPrefix>::success(
                worker_->consumed_output_prefix(expectedGeneration));
        }
        std::optional<WindowsConsumedOutputPrefix> observed;
        const bool invoked = QMetaObject::invokeMethod(
            worker_,
            [&] { observed.emplace(
                worker_->consumed_output_prefix(expectedGeneration)); },
            Qt::BlockingQueuedConnection);
        if (!invoked || !observed.has_value()) {
            return failure<WindowsConsumedOutputPrefix>(
                core::ErrorCode::IoFailure,
                "Unable to query the Windows playback observer.");
        }
        return core::Result<WindowsConsumedOutputPrefix>::success(
            std::move(*observed));
    }

    void attach_analyzer(analysis::LiveSpectrumAnalyzer* analyzer)
    {
        if (!ready_ || worker_ == nullptr) {
            return;
        }
        static_cast<void>(QMetaObject::invokeMethod(
            worker_,
            [this, analyzer] { worker_->attach_analyzer(analyzer); },
            Qt::BlockingQueuedConnection));
    }

private:
    template <typename Operation>
    [[nodiscard]] core::Status invoke_status(Operation&& operation)
    {
        if (!ready_ || worker_ == nullptr) {
            return status_failure(
                core::ErrorCode::IoFailure,
                "The Windows playback worker is unavailable.");
        }
        if (QThread::currentThread() == worker_->thread()) {
            return operation(*worker_);
        }
        std::optional<core::Status> result;
        const bool invoked = QMetaObject::invokeMethod(
            worker_,
            [&] { result.emplace(operation(*worker_)); },
            Qt::BlockingQueuedConnection);
        if (!invoked || !result.has_value()) {
            return status_failure(
                core::ErrorCode::IoFailure,
                "Unable to invoke the Windows playback worker.");
        }
        return std::move(*result);
    }

    QThread thread_;
    PlaybackWorker* worker_{nullptr};
    bool ready_{false};
};

WindowsAudioPlaybackService::WindowsAudioPlaybackService()
    : impl_(std::make_unique<Impl>())
{
}

WindowsAudioPlaybackService::WindowsAudioPlaybackService(
    std::shared_ptr<internal::StoppedPairQualification> qualification)
    :impl_(std::make_unique<Impl>(std::move(qualification))){}

WindowsAudioPlaybackService::~WindowsAudioPlaybackService() noexcept = default;

core::Status WindowsAudioPlaybackService::prepare(
    const core::ResourceReference& source)
{
    return impl_->prepare(source);
}

core::Status WindowsAudioPlaybackService::prepare_pcm(
    audio::AudioBufferView source)
{
    return impl_->prepare_pcm(source, nullptr, std::nullopt);
}

core::Status WindowsAudioPlaybackService::prepare_pcm(
    audio::AudioBufferView source,
    std::shared_ptr<const void> lifetime,
    std::optional<core::RealizationId> realizationId)
{
    return impl_->prepare_pcm(
        source, std::move(lifetime), realizationId);
}

core::Status WindowsAudioPlaybackService::preflight_source_pcm(
    audio::AudioBufferView source) const
{
    return impl_->preflight_source_pcm(source);
}

core::Result<core::SampleRate>
WindowsAudioPlaybackService::preferred_terminal_output_rate(
    audio::ChannelLayout layout) const
{
    return impl_->preferred_terminal_output_rate(layout);
}

core::Status WindowsAudioPlaybackService::prepare_terminal_output_pcm(
    audio::AudioBufferView pcm,
    std::shared_ptr<const void> lifetime,
    core::RealizationId candidateIdentity)
{
    return impl_->prepare_terminal_output_pcm(
        pcm,std::move(lifetime),candidateIdentity);
}

core::Result<core::SampleRate>
WindowsAudioPlaybackService::preferred_monitoring_output_rate(
    audio::ChannelLayout layout) const
{
    // Dedicated monitoring query; still only an advisory exact-format probe.
    return impl_->preferred_terminal_output_rate(layout);
}

core::Result<std::vector<audio::MonitoringRateMemoryAdvice>>
WindowsAudioPlaybackService::advise_prepare_master_rate_memory(
    core::SampleRate sourceRate,core::FrameCount sourceFrames,
    audio::ChannelLayout layout,
    std::uint64_t otherPrepareReserveBytes) const
{
    using Advice=std::vector<audio::MonitoringRateMemoryAdvice>;
    // The Qt preferred-device probe is advisory: no MASTER rate changes
    // and no implicit opening of an audio sink. Invalid or absent hardware
    // yields NO recommendations, never guessed "green" choices.
    const auto deviceRate=preferred_monitoring_output_rate(layout);
    if(!deviceRate)return core::Result<Advice>::failure(*deviceRate.error());
#if defined(_WIN32)
    MEMORYSTATUSEX memory{};
    memory.dwLength=sizeof(memory);
    if(!GlobalMemoryStatusEx(&memory)) {
        // No measurable OS headroom: emit six UNKNOWN proposals rather than
        // an optimistic classification or a fabricated zero-cost budget.
        // Only the initial, separately checked device rate is retained.
        return audio::advise_monitoring_master_rates_for_prepare(
            sourceRate,sourceFrames,*deviceRate.value(),layout,
            audio::MonitoringMemoryObservation{0,0,otherPrepareReserveBytes});
    }
    return audio::advise_monitoring_master_rates_for_prepare(
        sourceRate,sourceFrames,*deviceRate.value(),layout,
        audio::MonitoringMemoryObservation{
            static_cast<std::uint64_t>(memory.ullAvailPhys),
            static_cast<std::uint64_t>(memory.ullAvailPageFile),
            otherPrepareReserveBytes});
#else
    return failure<Advice>(core::ErrorCode::UnsupportedOperation,
        "MONITOR_PREPARE_WINDOWS_MEMORY_QUERY_REQUIRED");
#endif
}

core::Result<audio::MonitoringPcmPreallocationAdvice>
WindowsAudioPlaybackService::advise_imminent_monitoring_pcm_allocation(
    core::SampleRate ownedMasterRate,core::FrameCount ownedMasterFrames,
    audio::ChannelLayout layout,
    std::uint64_t otherPrepareReserveBytes) const
{
    using Advice=audio::MonitoringPcmPreallocationAdvice;
    const auto deviceRate=preferred_monitoring_output_rate(layout);
    if(!deviceRate)
        return core::Result<Advice>::failure(*deviceRate.error());
#if defined(_WIN32)
    MEMORYSTATUSEX memory{};
    memory.dwLength=sizeof(memory);
    // Query at each explicit imminent-allocation call, never reuse the
    // earlier six-rate Prepare snapshot. Failed probes remain UNKNOWN.
    audio::MonitoringMemoryObservation fresh{
        0,0,otherPrepareReserveBytes};
    if(GlobalMemoryStatusEx(&memory)) {
        fresh.available_physical_bytes=
            static_cast<std::uint64_t>(memory.ullAvailPhys);
        fresh.available_commit_bytes=
            static_cast<std::uint64_t>(memory.ullAvailPageFile);
    }
    return audio::advise_imminent_monitoring_pcm_allocation(
        ownedMasterRate,ownedMasterFrames,*deviceRate.value(),layout,fresh);
#else
    return failure<Advice>(core::ErrorCode::UnsupportedOperation,
        "MONITOR_ALLOC_WINDOWS_MEMORY_QUERY_REQUIRED");
#endif
}

core::Result<MonitoringAsyncDevicePlan>
WindowsAudioPlaybackService::probe_monitoring_async_device(
    audio::AudioBufferView immutableMaster,
    const std::function<core::Status(
        const audio::MonitoringPcmPreallocationAdvice&)>& decision) const
{
    using Result=core::Result<MonitoringAsyncDevicePlan>;
    const auto reject=[](const char* message)->Result {
        return Result::failure(core::Error{
            core::ErrorCode::InvalidState,message});
    };
    if(!decision)return reject("MONITOR_ASYNC_EXPLICIT_MEMORY_DECISION_REQUIRED");
    const auto before=QMediaDevices::defaultAudioOutput();
    if(before.isNull()||before.id().isEmpty())
        return reject("MONITOR_ASYNC_DEFAULT_ENDPOINT_NOT_AVAILABLE");
    const auto layout=immutableMaster.format().channel_layout();
    const auto observedRate=preferred_monitoring_output_rate(layout);
    if(!observedRate)return Result::failure(*observedRate.error());
    auto planned=audio::project_monitoring_pcm_resource_cost(
        immutableMaster.format().sample_rate(),
        immutableMaster.frame_count(),*observedRate.value(),layout);
    if(!planned)return Result::failure(*planned.error());
    const auto fresh=advise_imminent_monitoring_pcm_allocation(
        immutableMaster.format().sample_rate(),
        immutableMaster.frame_count(),layout);
    if(!fresh)return Result::failure(*fresh.error());
    if(const auto status=audio::evaluate_imminent_monitoring_preallocation(
        *fresh.value(),*observedRate.value(),*planned.value(),decision);
        !status)
        return Result::failure(*status.error());
    const auto after=QMediaDevices::defaultAudioOutput();
    if(after.isNull()||after.id()!=before.id())
        return reject("MONITOR_ASYNC_DEFAULT_ENDPOINT_CHANGED_DURING_PREFLIGHT");
    const auto id=before.id();
    return Result::success(MonitoringAsyncDevicePlan{
        *observedRate.value(),
        std::string{id.constData(),static_cast<std::size_t>(id.size())}
    });
}

core::Status WindowsAudioPlaybackService::recheck_monitoring_async_device(
    const MonitoringAsyncDevicePlan& plan,
    audio::AudioBufferView immutableMaster,
    const std::function<core::Status(
        const audio::MonitoringPcmPreallocationAdvice&)>& decision) const
{
    const auto current=probe_monitoring_async_device(
        immutableMaster,decision);
    if(!current)return core::Status::failure(*current.error());
    if(current.value()->device_rate!=plan.device_rate
       ||current.value()->opaque_endpoint_id!=plan.opaque_endpoint_id)
        return core::Status::failure(core::Error{
            core::ErrorCode::InvalidState,
            "MONITOR_ASYNC_DEVICE_ENDPOINT_OR_RATE_CHANGED_DURING_CONVERSION"});
    return core::Status::success();
}

core::Result<std::shared_ptr<const audio::MonitoringPcmCandidate>>
WindowsAudioPlaybackService::materialize_monitoring_pcm_with_preflight(
    audio::AudioBufferView alreadyOwnedMaster,
    core::FrameCount outputBlock,
    std::uint64_t otherPrepareReserveBytes,
    const std::function<core::Status(
        const audio::MonitoringPcmPreallocationAdvice&)>&
        explicitDecision) const
{
    using Candidate=std::shared_ptr<const audio::MonitoringPcmCandidate>;
    if(!explicitDecision)
        return failure<Candidate>(core::ErrorCode::InvalidArgument,
            "MONITOR_ALLOC_EXPLICIT_DECISION_REQUIRED");

    // Pin the observed default endpoint ID across the expensive SRC. A
    // post-allocation check must not silently accept a different device
    // which happens to support the same rate. The physical sink will also
    // check the endpoint on its future explicit Prepare/Play boundary.
    const auto firstDevice=QMediaDevices::defaultAudioOutput();
    if(firstDevice.isNull())
        return failure<Candidate>(core::ErrorCode::InvalidState,
            "MONITOR_ALLOC_NO_DEFAULT_ENDPOINT");
    const auto expectedId=firstDevice.id();
    const auto layout=alreadyOwnedMaster.format().channel_layout();
    const auto deviceRate=preferred_monitoring_output_rate(layout);
    if(!deviceRate)
        return core::Result<Candidate>::failure(*deviceRate.error());
    if(QMediaDevices::defaultAudioOutput().id()!=expectedId)
        return failure<Candidate>(core::ErrorCode::InvalidState,
            "MONITOR_ALLOC_ENDPOINT_CHANGED_DURING_PROBE");

    auto materialized=audio::materialize_monitoring_pcm_candidate(
        alreadyOwnedMaster,*deviceRate.value(),outputBlock,
        [this,alreadyOwnedMaster,deviceRate=*deviceRate.value(),
         otherPrepareReserveBytes,&explicitDecision](
            const audio::MonitoringPcmResourceProjection& projected)
            ->core::Status {
            // This callback executes AFTER the cheap resource projection
            // but BEFORE materialize_output_master_monitoring_rate_candidate
            // can allocate the full device-rate buffer.
            const auto fresh=advise_imminent_monitoring_pcm_allocation(
                alreadyOwnedMaster.format().sample_rate(),
                alreadyOwnedMaster.frame_count(),
                alreadyOwnedMaster.format().channel_layout(),
                otherPrepareReserveBytes);
            if(!fresh)return core::Status::failure(*fresh.error());
            // Validate the fresh DEVICE/resource identity before invoking
            // the explicit caller's policy, even for UNKNOWN memory.
            return audio::evaluate_imminent_monitoring_preallocation(
                *fresh.value(),deviceRate,projected,explicitDecision);
        });
    if(!materialized)
        return core::Result<Candidate>::failure(*materialized.error());
    // A device may disappear or change during many seconds of FIR work.
    // Do not hand a stale PCM owner to the later monitoring installer.
    const auto finalDevice=QMediaDevices::defaultAudioOutput();
    if(finalDevice.isNull()||finalDevice.id()!=expectedId)
        return failure<Candidate>(core::ErrorCode::InvalidState,
            "MONITOR_ALLOC_ENDPOINT_CHANGED_DURING_CONVERSION");
    const auto finalRate=preferred_monitoring_output_rate(layout);
    if(!finalRate||*finalRate.value()!=*deviceRate.value())
        return failure<Candidate>(core::ErrorCode::InvalidState,
            "MONITOR_ALLOC_DEVICE_RATE_CHANGED_DURING_CONVERSION");
    // Carry the exact opaque default-endpoint ID into the candidate owner
    // until the later explicit Windows sink installation. ID and rate must
    // still be valid then, even if another default device offers 48 kHz.
    // QByteArray device IDs may contain NUL bytes: never use a C-string.
    // Even successful DEVICE PCM construction may leave insufficient heap
    // memory to allocate the distinct owner and endpoint token.
    try {
        auto owner=std::move(*materialized.value());
        owner.windows_prepared_endpoint_id.assign(
            expectedId.constData(),static_cast<std::size_t>(expectedId.size()));
        if(owner.windows_prepared_endpoint_id.empty())
            return failure<Candidate>(core::ErrorCode::InvalidState,
                "MONITOR_ALLOC_DEFAULT_ENDPOINT_ID_MISSING");
        return core::Result<Candidate>::success(
            std::make_shared<const audio::MonitoringPcmCandidate>(
                std::move(owner)));
    } catch(const std::bad_alloc&) {
        return failure<Candidate>(core::ErrorCode::IoFailure,
            "MONITOR_CANDIDATE_OWNER_OUT_OF_MEMORY");
    }
}

core::Status WindowsAudioPlaybackService::prepare_monitoring_output_pcm(
    std::shared_ptr<const audio::MonitoringPcmCandidate> candidate)
{
    return impl_->prepare_monitoring_output_pcm(std::move(candidate));
}

core::Result<bool> WindowsAudioPlaybackService::monitoring_output_is_owned(
    std::shared_ptr<const audio::MonitoringPcmCandidate> expected) const
{
    return impl_->monitoring_output_is_owned(std::move(expected));
}

core::Status WindowsAudioPlaybackService::retire_monitoring_output_if_owned(
    std::shared_ptr<const audio::MonitoringPcmCandidate> expected)
{
    return impl_->retire_monitoring_output_if_owned(std::move(expected));
}

core::Status WindowsAudioPlaybackService::control_monitoring_output_if_owned(
    std::shared_ptr<const audio::MonitoringPcmCandidate> expected,
    MonitoringTransportRequest command)
{
    return impl_->control_monitoring_output_if_owned(
        std::move(expected),command);
}

core::Result<audio::MonitoringMasterDisplaySnapshot>
WindowsAudioPlaybackService::monitoring_master_snapshot_if_owned(
    std::shared_ptr<const audio::MonitoringPcmCandidate> expected) const
{
    return impl_->monitoring_master_snapshot_if_owned(std::move(expected));
}

core::Status WindowsAudioPlaybackService::seek_monitoring_master_frame(
    core::FrameIndex masterFrame)
{
    return impl_->seek_monitoring_master_frame(masterFrame);
}

core::Status WindowsAudioPlaybackService::set_monitoring_master_loop(
    std::optional<core::FrameRange> masterLoop)
{
    return impl_->set_monitoring_master_loop(masterLoop);
}

core::Result<audio::MonitoringMasterDisplaySnapshot>
WindowsAudioPlaybackService::monitoring_master_snapshot() const
{
    return impl_->monitoring_master_snapshot();
}

core::Status WindowsAudioPlaybackService::set_research_p2_src_handoff_recovery(
    bool enabled)
{
    return impl_->set_research_p2_src_handoff_recovery(enabled);
}

core::Result<InterventionStoppedEndpointPlan>
WindowsAudioPlaybackService::probe_stopped_intervention_endpoint(
    const InterventionParkedReadback& expected,const audio::AudioFormat& format,double gain)const
{
    return impl_->probe_stopped_intervention_endpoint(expected,format,gain);
}

core::Result<std::uint64_t> WindowsAudioPlaybackService::prepare_intervention_pair(
    audio::AudioBufferView withIntervention,audio::AudioBufferView withoutIntervention,
    std::shared_ptr<const void> withLifetime,std::shared_ptr<const void> withoutLifetime,
    std::optional<core::FrameRange> loop,core::AlternatingLoopClock::Arm initial,
        bool automatic,double commonGain,bool protectLoopDevice,
        std::optional<InterventionParkedReadback> expectedStoppedOnly,
        std::optional<InterventionStoppedEndpointPlan> expectedEndpoint)
{
    return impl_->prepare_intervention_pair(withIntervention,withoutIntervention,
        std::move(withLifetime),std::move(withoutLifetime),loop,initial,automatic,commonGain,protectLoopDevice,expectedStoppedOnly,expectedEndpoint);
}

core::Result<InterventionParkedReadback>
WindowsAudioPlaybackService::preflight_intervention_pair(
    audio::AudioBufferView withIntervention,audio::AudioBufferView withoutIntervention,
    std::shared_ptr<const void> withLifetime,std::shared_ptr<const void> withoutLifetime,
    std::optional<core::FrameRange> loop,core::AlternatingLoopClock::Arm initial,
    bool automatic,double commonGain,bool protectLoopDevice) const
{
    return impl_->preflight_intervention_pair(withIntervention,withoutIntervention,
        withLifetime,withoutLifetime,loop,initial,automatic,commonGain,protectLoopDevice);
}

core::Result<std::uint64_t> WindowsAudioPlaybackService::prepare_active_qualification(
    const std::shared_ptr<internal::StoppedPairQualification>& permit,
    audio::AudioBufferView withIntervention,audio::AudioBufferView withoutIntervention,
    std::shared_ptr<const void> withLifetime,std::shared_ptr<const void> withoutLifetime,
    std::optional<core::FrameRange> loop,core::AlternatingLoopClock::Arm initial,
    bool automatic,double commonGain,const InterventionStoppedEndpointPlan& expected)
{
    if(!permit)return failure<std::uint64_t>(core::ErrorCode::InvalidState,"AH_ACTIVE_QUALIFICATION_INSTALL_REFUSED");
    return impl_->prepare_intervention_pair(withIntervention,withoutIntervention,
        std::move(withLifetime),std::move(withoutLifetime),loop,initial,automatic,commonGain,
        loop.has_value(),expected.parked,expected,permit);
}

core::Result<std::uint64_t> WindowsAudioPlaybackService::prepare_native_active_review(
    const std::shared_ptr<internal::NativePairAuthority>& permit,
    audio::AudioBufferView withIntervention,audio::AudioBufferView withoutIntervention,
    std::shared_ptr<const void> withLifetime,std::shared_ptr<const void> withoutLifetime,
    std::optional<core::FrameRange> loop,core::AlternatingLoopClock::Arm initial,
    bool automatic,double commonGain,const InterventionStoppedEndpointPlan& expected)
{
    if(!permit||!permit->live()||expected.qualification_only||permit->plan()!=expected)
        return failure<std::uint64_t>(core::ErrorCode::InvalidState,"AH_NATIVE_ACTIVE_INSTALL_REFUSED");
    return impl_->prepare_intervention_pair(withIntervention,withoutIntervention,
        std::move(withLifetime),std::move(withoutLifetime),loop,initial,automatic,commonGain,
        loop.has_value(),expected.parked,expected,{},permit);
}
core::Status WindowsAudioPlaybackService::verify_native_active_review_owner(
    const std::shared_ptr<internal::NativePairAuthority>& permit,std::uint64_t token)
{
    return impl_->verify_native_active_review_owner(permit,token);
}
core::Status WindowsAudioPlaybackService::revoke_native_active_review(
    const std::shared_ptr<internal::NativePairAuthority>& permit,std::uint64_t token)
{
    return impl_->revoke_native_active_review(permit,token);
}
core::Status WindowsAudioPlaybackService::control_native_active_review(
    const std::shared_ptr<internal::NativePairAuthority>& permit,std::uint64_t token,
    InterventionTransportRequest request)
{
    return impl_->control_native_active_review(permit,token,request);
}

core::Status WindowsAudioPlaybackService::revoke_active_qualification(
    const std::shared_ptr<internal::StoppedPairQualification>& permit,std::uint64_t token)
{
    return impl_->revoke_active_qualification(permit,token);
}

core::Status WindowsAudioPlaybackService::verify_active_qualification_owner(
    const std::shared_ptr<internal::StoppedPairQualification>& permit,std::uint64_t token)
{
    return impl_->verify_active_qualification_owner(permit,token);
}

core::Status WindowsAudioPlaybackService::control_active_qualification(
    const std::shared_ptr<internal::StoppedPairQualification>& permit,
    std::uint64_t token,InterventionTransportRequest request)
{
    return impl_->control_active_qualification(permit,token,request);
}

core::Status WindowsAudioPlaybackService::advance_active_qualification(
    const std::shared_ptr<internal::StoppedPairQualification>& permit,
    std::uint64_t token,std::uint64_t frames)
{
    return impl_->advance_active_qualification(permit,token,frames);
}

core::Status WindowsAudioPlaybackService::control_intervention_if_owned(
    std::uint64_t expected,InterventionTransportRequest request)
{
    return impl_->control_intervention_if_owned(expected,request);
}

core::Result<InterventionTransportSnapshot>
WindowsAudioPlaybackService::intervention_snapshot_if_owned(std::uint64_t expected)const
{
    return impl_->intervention_snapshot_if_owned(expected);
}

core::Status WindowsAudioPlaybackService::verify_stopped_intervention_owner(std::uint64_t expected)
{
    return impl_->verify_stopped_intervention_owner(expected);
}

core::Status WindowsAudioPlaybackService::revalidate_retired_intervention_device(
    const InterventionDeviceBinding& expected)
{
    return impl_->revalidate_retired_intervention_device(expected);
}

core::Status WindowsAudioPlaybackService::handoff_pcm(
    audio::AudioBufferView source,
    std::shared_ptr<const void> lifetime,
    std::optional<core::RealizationId> realizationId)
{
    return impl_->handoff_pcm(
        source, std::move(lifetime), realizationId);
}

core::Status WindowsAudioPlaybackService::clear()
{
    return impl_->clear();
}

core::Status WindowsAudioPlaybackService::play()
{
    return impl_->play();
}

core::Status WindowsAudioPlaybackService::pause()
{
    return impl_->pause();
}

core::Status WindowsAudioPlaybackService::stop()
{
    return impl_->stop();
}

core::Status WindowsAudioPlaybackService::seek(core::FrameIndex position)
{
    return impl_->seek(position);
}

core::Status WindowsAudioPlaybackService::set_loop(
    std::optional<core::FrameRange> loop)
{
    return impl_->set_loop(loop);
}

core::Result<core::PlaybackSnapshot>
WindowsAudioPlaybackService::snapshot() const
{
    return impl_->snapshot();
}

core::Result<WindowsConsumedOutputPrefix>
WindowsAudioPlaybackService::consumed_output_prefix(
    std::optional<std::uint64_t> expectedGeneration) const
{
    return impl_->consumed_output_prefix(expectedGeneration);
}

void WindowsAudioPlaybackService::attach_analyzer(
    analysis::LiveSpectrumAnalyzer* analyzer)
{
    impl_->attach_analyzer(analyzer);
}

}  // namespace rgsml::platform::windows
