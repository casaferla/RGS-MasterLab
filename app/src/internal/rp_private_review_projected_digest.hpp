#pragma once
#include "rp_native_pcm_digest.hpp"
#include "../../../dsp/src/internal/dehum_reference_audition.hpp"

namespace rgsml::app::internal {
// Reference identity of gain applied exactly once to unscaled native
// crop. Bounded stack chunk, no owned full PCM and no device encoding.
template<class Stop>
[[nodiscard]] inline std::optional<RpNativePcmDigest> rp_private_review_projected_digest(
    const audio::AudioBufferView& view,double gain,Stop stopped)
{
    if constexpr(std::endian::native!=std::endian::little||
                 sizeof(double)!=8||!std::numeric_limits<double>::is_iec559)return {};
    const auto channels=view.format().channel_count();
    const auto count=view.frame_count().value();
    if(stopped()||(channels!=1&&channels!=2)||count<=0||
       view.absolute_start_frame().value()!=0||
       view.timebase().frame_domain_id()!=audio::FrameDomainId::SOURCE_PROCESSING_RATE)return {};
    try{
        QCryptographicHash hash(QCryptographicHash::Sha256);
        std::array<double,256> block{};
        for(std::size_t ch=0;ch<channels;++ch){
            const auto plane=view.channel(ch);
            if(!plane||plane.value()->size()!=static_cast<std::size_t>(count))return {};
            std::size_t used=0;
            const auto flush=[&]{
                hash.addData(QByteArrayView(reinterpret_cast<const char*>(block.data()),
                    static_cast<qsizetype>(used*sizeof(double))));
                used=0;
            };
            for(const auto x:*plane.value()){
                if(stopped())return {};
                const auto y=dsp::internal::dehum_audition_detail::project_sample(x,gain);
                if(!y)return {};
                block[used++]=*y;
                if(used==block.size())flush();
            }
            if(used)flush();
        }
        if(stopped())return {};
        const auto bytes=hash.result();
        if(bytes.size()!=32)return {};
        RpNativePcmDigest out{};
        for(std::size_t i=0;i<out.size();++i)
            out[i]=static_cast<std::uint8_t>(bytes.at(static_cast<qsizetype>(i)));
        return out;
    }catch(...){return {};}
}
}
