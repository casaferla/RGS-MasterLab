#pragma once
#include "rp_dehum_gq_native_tap.hpp"
#include "rp_native_pcm_digest.hpp"

namespace rgsml::app::internal {
// CA1 native root uses existing actual PREPARED tap, RAW retention and
// M18 epoch. A digest is content evidence, not owner identity.
class RpPrivateSerialRoot final {
public:
    using Tap=RpDehumGQNativeTap;
    [[nodiscard]] static std::optional<RpPrivateSerialRoot> capture(
        const Tap::Selector& selector,const SourceSelectionViewModel& source,
        const Tap::Fanout& fanout,std::uint64_t revision,const std::atomic<bool>* cancel=nullptr)
    {
        const auto stopped=[cancel]{return cancel&&cancel->load(std::memory_order_acquire);};
        if(stopped())return {};
        const auto tap=Tap::capture(selector,source,fanout,revision);
        if(!tap)return {};
        const auto digest=rp_native_view_digest(tap->native_view(),cancel);
        if(!digest||stopped()||!tap->current(selector,source,fanout,revision))return {};
        return RpPrivateSerialRoot{*tap,*digest};
    }
    [[nodiscard]] bool current(const Tap::Selector& selector,const SourceSelectionViewModel& source,
        const Tap::Fanout& fanout)const{
        return tap_.current(selector,source,fanout,tap_.stamp().request_revision);
    }
    [[nodiscard]] const Tap::Request& stamp()const noexcept{return tap_.stamp();}
    [[nodiscard]] const RpNativePcmDigest& digest()const noexcept{return digest_;}
    [[nodiscard]] std::shared_ptr<const render::RenderResult> predecessor()const noexcept{
        return tap_.predecessor();
    }
    // Per-stage request revisions may differ; the common physical root
    // must not. Actual predecessor-owner equality is checked separately.
    [[nodiscard]] bool same_source(const Tap::Request& other)const noexcept{
        const auto& s=stamp();
        return s.resource.same_resource_identity(other.resource)&&s.owner_epoch==other.owner_epoch&&
            s.source_generation==other.source_generation&&s.native_format==other.native_format&&
            s.source_range==other.source_range;
    }
private:
    RpPrivateSerialRoot(Tap tap,RpNativePcmDigest digest):tap_(std::move(tap)),digest_(digest){}
    Tap tap_;
    RpNativePcmDigest digest_;
};
}
