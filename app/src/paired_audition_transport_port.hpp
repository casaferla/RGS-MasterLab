#pragma once
#include <rgsml/core/audio_playback_service.hpp>
#include <memory>
#include <QVariantMap>

namespace rgsml::app {

// Private SOURCE-domain display and navigation of an exact paired sink.
// No accepted realization, canonical Region edit, export or analyzer
// authority. The implementation must recheck the native installation
// for every command; weak liveness prevents a dangling controller call.
class PairedAuditionTransportPort {
public:
    enum class Action { play,pause,stop,seek,set_loop };
    struct Request final {
        Action action{Action::stop};
        core::FrameIndex frame{0};
        std::optional<core::FrameRange> loop;
    };
    virtual ~PairedAuditionTransportPort()=default;
    [[nodiscard]] virtual bool owns_playback(const core::IAudioPlaybackService&)const noexcept=0;
    [[nodiscard]] virtual std::weak_ptr<const void> session_liveness()const noexcept=0;
    [[nodiscard]] virtual core::Result<core::SampleRate> source_rate()const=0;
    [[nodiscard]] virtual core::Result<core::PlaybackSnapshot> snapshot()const=0;
    // Bind must compare the exact worker coordinates, not a crop mapped
    // onto the canonical waveform. Existing full-source routes are identical.
    [[nodiscard]] virtual core::Result<core::PlaybackSnapshot> installation_snapshot()const{return snapshot();}
    [[nodiscard]] virtual bool navigation_allowed()const=0;
    [[nodiscard]] virtual core::Status command(Request)=0;
    struct Presentation final {
        core::PlaybackSnapshot transport;
        QVariantMap selector;
        bool navigationAllowed;
    };
    // One serialized readback drives position, loop and consumed arm.
    [[nodiscard]] virtual core::Result<Presentation> presentation_snapshot()const=0;
    [[nodiscard]] virtual core::Status request_toggle(const QString& owner,const QString& session,const QString& arm)=0;
    [[nodiscard]] virtual core::Status request_automatic(const QString& owner,const QString& session,bool automatic)=0;
};

} // namespace rgsml::app
