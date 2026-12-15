#pragma once
#include "rp_private_noise_render.hpp"
#include "rp_private_impulse_request.hpp"
#include "offline_fp_context.hpp"
#include "offline_worker_priority.hpp"
#include <functional>
#include <thread>

namespace rgsml::app::internal {
class RpPrivateSerialClosure;
class RpPrivateNoiseRequest;
// Callbacks run on the owner only. A weak generation does not substitute
// for independently established causal/dependency/write authority.
using RpPrivateNoiseInputAuthority=std::function<std::weak_ptr<const void>(const RpPrivateNoiseInput&)>;
class RpPrivateNoiseResult final {
public:
    RpPrivateNoiseResult(const RpPrivateNoiseResult&)=delete;
    RpPrivateNoiseResult& operator=(const RpPrivateNoiseResult&)=delete;
    [[nodiscard]] const RpPrivateNoiseInput& input()const noexcept{return *input_;}
    [[nodiscard]] std::shared_ptr<const render::RenderResult> candidate()const noexcept{return candidate_;}
    [[nodiscard]] const RpNativePcmDigest& digest()const noexcept{return digest_;}
private:
    friend class RpPrivateNoiseRequest;
    friend class RpPrivateSerialClosure;
    RpPrivateNoiseResult(std::shared_ptr<const RpPrivateNoiseInput> input,
        std::shared_ptr<const render::RenderResult> candidate,RpNativePcmDigest digest)
        :input_(std::move(input)),candidate_(std::move(candidate)),digest_(digest){}
    const std::shared_ptr<const RpPrivateNoiseInput> input_;
    const std::shared_ptr<const render::RenderResult> candidate_;
    const RpNativePcmDigest digest_;
};
}
