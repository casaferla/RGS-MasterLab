#pragma once
#include "rp_private_declip_input.hpp"
#include "rp_product_raw_session.hpp"

namespace rgsml::app::internal {
// Conservative checked reservation, not measured RSS. Includes owned
// immutable study and both full/native candidate copies.
[[nodiscard]] inline std::optional<RpProductRawSession::Ledger::Bytes>
rp_private_declip_extra_bytes(const RpPrivateDeclipInput& input) noexcept
{
    using B=RpProductRawSession::Ledger::Bytes;
    constexpr B max=(std::numeric_limits<B>::max)();
    if(!input.study||!input.predecessor)return {};
    const auto view=input.predecessor->view();
    const auto frames=view.frame_count().value();
    const auto channels=view.format().channel_count();
    if(frames<=0||(channels!=1&&channels!=2))return {};
    const auto& s=*input.study;
    B total=16384;
    const auto add=[&](std::uint64_t count,B per){
        if(!per||count>(max-total)/per)return false;
        total+=static_cast<B>(count)*per;
        return true;
    };
    if(!add(static_cast<std::uint64_t>(frames),64U*channels*sizeof(double))||
       !add(s.records.size(),8U*sizeof(dsp::internal::DeclipH10Region))||
       !add(s.latent.size(),16U*sizeof(dsp::internal::DeclipEvidenceInterval))||
       !add(s.radii.size(),8U*sizeof(double)))return {};
    return total;
}
}
