#pragma once
// Diagnostic only. Native Windows x64 little-endian binary64 PCM,
// channel-major, no WAV headers, no dither or output-rate conversion.
// Same byte contract as the full-track replay comparator.
#include <rgsml/audio/audio_buffer_view.hpp>
#include <QCryptographicHash>
#include <QString>
#include <span>
#include <limits>
namespace rgsml::app::internal {
[[nodiscard]] inline QString native_pcm_sha256(const audio::AudioBufferView& view)
{
    QCryptographicHash hash(QCryptographicHash::Sha256);
    const auto frames=view.frame_count().value();
    if(frames<=0||view.format().channel_count()==0)return {};
    for(std::size_t channel=0;channel<view.format().channel_count();++channel){
        const auto pcm=view.channel(channel);
        if(!pcm||pcm.value()->size()!=static_cast<std::size_t>(frames))return {};
        const auto bytes=std::as_bytes(*pcm.value());
        if(bytes.size()>static_cast<std::size_t>((std::numeric_limits<qsizetype>::max)()))return {};
        hash.addData(QByteArrayView(reinterpret_cast<const char*>(bytes.data()),
            static_cast<qsizetype>(bytes.size())));
    }
    return QString::fromLatin1(hash.result().toHex());
}
} // namespace rgsml::app::internal
