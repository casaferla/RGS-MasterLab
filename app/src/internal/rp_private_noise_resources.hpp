#pragma once
#include "rp_private_noise_input.hpp"
#include "rp_product_raw_session.hpp"

namespace rgsml::app::internal {
// Conservative common-ledger envelope includes full correction, norm,
// scratch spectra and profile buffers. Not measured RSS or production FFT.
[[nodiscard]] inline std::optional<RpProductRawSession::Ledger::Bytes>
rp_private_noise_extra_bytes(const RpPrivateNoiseInput& input) noexcept
{
    using B=RpProductRawSession::Ledger::Bytes;
    constexpr B max=(std::numeric_limits<B>::max)();
    if(!input.study||!input.predecessor||input.study->window<=0)return {};
    const auto view=input.predecessor->view();
    const auto frames=view.frame_count().value();
    const auto channels=view.format().channel_count();
    if(frames<=0||(channels!=1&&channels!=2))return {};
    B total=0;
    const auto add=[&](std::uint64_t count,B per)->bool{
        if(!per||count>(max-total)/per)return false;
        total+=static_cast<B>(count)*per;
        return true;
    };
    if(!add(static_cast<std::uint64_t>(frames),4U*static_cast<B>(channels)*sizeof(double))||
       !add(static_cast<std::uint64_t>(input.study->window),32U*static_cast<B>(channels)*sizeof(double))||
       !add(input.study->starts.size(),4U*sizeof(std::int64_t)))return {};
    return total;
}
}
