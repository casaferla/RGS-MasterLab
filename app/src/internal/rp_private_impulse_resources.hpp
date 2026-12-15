#pragma once
#include "rp_private_impulse_input.hpp"
#include "rp_product_raw_session.hpp"

namespace rgsml::app::internal {
// Conservative common-ledger envelope for existing IK. Dense matrices
// are individually capped by IK; include copies, SVD workspace, masks,
// index vectors and study storage. Not a measured RSS bound.
[[nodiscard]] inline std::optional<RpProductRawSession::Ledger::Bytes>
rp_private_impulse_extra_bytes(const RpPrivateImpulseInput& input) noexcept
{
    using B=RpProductRawSession::Ledger::Bytes;
    constexpr B max=(std::numeric_limits<B>::max)();
    if(!input.study||!input.predecessor)return {};
    const auto frames=input.predecessor->view().frame_count().value();
    if(frames<=0)return {};
    B total=0;
    const auto add=[&](std::uint64_t count,B per)->bool{
        if(count>(max-total)/per)return false;
        total+=static_cast<B>(count)*per;
        return true;
    };
    if(!add(input.study->parameters.matrix_element_cap,8U*sizeof(double))||
       !add(static_cast<std::uint64_t>(frames),8U*sizeof(std::size_t)+8U*sizeof(double))||
       !add(input.study->records.size(),8U*sizeof(dsp::internal::ImpulseReferenceRecord))||
       !add(input.study->domains.size(),8U*sizeof(dsp::internal::ImpulseReferenceDomain)))return {};
    return total;
}
}
