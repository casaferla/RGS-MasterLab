#pragma once
#include <rgsml/audio/audio_buffer_view.hpp>
#include <QCryptographicHash>
#include <QString>
#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <atomic>
#include <bit>
#include <limits>
#include <span>

namespace rgsml::app::internal {
// Version 1: channel-major, little-endian IEEE binary64 native SOURCE
// samples, without metadata or WAV headers. Geometry must be checked
// separately. No endian-dependent persistence on unsupported hosts.
// Read-only, bounded chunks; never duplicate full PCM.
[[nodiscard]] inline QString rp_native_pcm_sha256_v1(
    const audio::AudioBufferView& view,const std::atomic<bool>* cancellation=nullptr)
{
    if constexpr(std::endian::native!=std::endian::little||
                 sizeof(double)!=8||!std::numeric_limits<double>::is_iec559)return {};
    const auto cancelled=[&]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    if(cancelled()||view.timebase().frame_domain_id()!=audio::FrameDomainId::SOURCE_PROCESSING_RATE||
       view.absolute_start_frame().value()!=0||view.frame_count().value()<=0||
       view.format().channel_count()==0||view.format().channel_count()>2)return {};
    QCryptographicHash hash(QCryptographicHash::Sha256);
    for(std::size_t channel=0;channel<view.format().channel_count();++channel){
        const auto pcm=view.channel(channel);
        if(!pcm||pcm.value()->size()!=static_cast<std::size_t>(view.frame_count().value()))return {};
        const auto bytes=std::as_bytes(*pcm.value());
        constexpr std::size_t chunk=64U*1024U;
        for(std::size_t offset=0;offset<bytes.size();){
            if(cancelled())return {};
            const auto count=std::min(chunk,bytes.size()-offset);
            hash.addData(QByteArrayView(reinterpret_cast<const char*>(bytes.data()+offset),
                static_cast<qsizetype>(count)));
            offset+=count;
        }
    }
    if(cancelled())return {};
    return QString::fromLatin1(hash.result().toHex());
}
// Same v1 byte order as the AudioBufferView digest, without a buffer
// copy or a Qt string per retained record. Geometry is separate.
using RpNativePcmDigest=std::array<std::uint8_t,32>;
[[nodiscard]] inline std::optional<RpNativePcmDigest> rp_native_planar_pcm_sha256_v1(
    std::span<const std::span<const double>> planes,
    const std::atomic<bool>* cancellation=nullptr)
{
    if constexpr(std::endian::native!=std::endian::little||
                 sizeof(double)!=8||!std::numeric_limits<double>::is_iec559)return {};
    const auto stopped=[cancellation]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    if(stopped()||(planes.size()!=1&&planes.size()!=2)||planes.front().empty()||
       planes.front().size()>(std::numeric_limits<std::size_t>::max)()/sizeof(double))return {};
    try{
        QCryptographicHash hash(QCryptographicHash::Sha256);
        for(const auto plane:planes){
            if(plane.size()!=planes.front().size())return {};
            const auto bytes=std::as_bytes(plane);
            for(std::size_t offset=0;offset<bytes.size();){
                if(stopped())return {};
                const auto count=std::min(std::size_t{64U*1024U},bytes.size()-offset);
                hash.addData(QByteArrayView(reinterpret_cast<const char*>(bytes.data()+offset),
                    static_cast<qsizetype>(count)));
                offset+=count;
            }
        }
        if(stopped())return {};
        const auto digest=hash.result();
        if(digest.size()!=32)return {};
        RpNativePcmDigest out{};
        for(std::size_t i=0;i<out.size();++i)
            out[i]=static_cast<std::uint8_t>(digest.at(static_cast<qsizetype>(i)));
        return out;
    }catch(...){return {};}
}
// Binary digest of a complete native SOURCE view, using the existing
// canonical planar representation. Geometry remains an independent gate.
[[nodiscard]] inline std::optional<RpNativePcmDigest> rp_native_view_digest(
    audio::AudioBufferView view,const std::atomic<bool>* cancellation=nullptr)
{
    const auto count=view.format().channel_count();
    if(view.timebase().frame_domain_id()!=audio::FrameDomainId::SOURCE_PROCESSING_RATE||
       view.absolute_start_frame().value()!=0||view.frame_count().value()<=0||
       (count!=1&&count!=2))return {};
    std::array<std::span<const double>,2> planes{};
    for(std::size_t ch=0;ch<count;++ch){
        const auto channel=view.channel(ch);
        if(!channel||channel.value()->size()!=static_cast<std::size_t>(view.frame_count().value()))return {};
        planes[ch]=*channel.value();
    }
    return rp_native_planar_pcm_sha256_v1(std::span<const std::span<const double>>(planes).first(count),cancellation);
}
} // namespace rgsml::app::internal
