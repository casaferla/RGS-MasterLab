#pragma once
#include "rp_private_impulse_render.hpp"
#include "offline_fp_context.hpp"
#include "offline_worker_priority.hpp"
#include <functional>
#include <thread>

namespace rgsml::app::internal {
class RpPrivateSerialClosure;
class RpPrivateImpulseRequest;
// Callbacks run on the owner only. A weak generation does not substitute
// for independently established causal/dependency/write authority.
using RpPrivateImpulseInputAuthority=std::function<std::weak_ptr<const void>(const RpPrivateImpulseInput&)>;
[[nodiscard]] inline bool rp_private_impulse_same_grant(const std::weak_ptr<const void>& a,
    const std::weak_ptr<const void>& b) noexcept
{
    return !a.expired()&&!b.expired()&&!a.owner_before(b)&&!b.owner_before(a);
}
class RpPrivateImpulseResult final {
public:
    [[nodiscard]] const RpPrivateImpulseInput& input()const noexcept{return *input_;}
    [[nodiscard]] std::shared_ptr<const render::RenderResult> candidate()const noexcept{return candidate_;}
    [[nodiscard]] const RpNativePcmDigest& digest()const noexcept{return digest_;}
private:
    friend class RpPrivateImpulseRequest;
    friend class RpPrivateSerialClosure;
    RpPrivateImpulseResult(std::shared_ptr<const RpPrivateImpulseInput> input,
        std::shared_ptr<const render::RenderResult> candidate,RpNativePcmDigest digest)
        :input_(std::move(input)),candidate_(std::move(candidate)),digest_(digest){}
    const std::shared_ptr<const RpPrivateImpulseInput> input_;
    const std::shared_ptr<const render::RenderResult> candidate_;
    const RpNativePcmDigest digest_;
};
}
