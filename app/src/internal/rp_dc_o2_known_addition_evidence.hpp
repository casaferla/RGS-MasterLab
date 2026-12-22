#pragma once
#include "rp_dc_o2_review_readback.hpp"
#include "rp_native_pcm_digest.hpp"
#include "rp_dc_o2_fp.hpp"
#include <chrono>
#include <functional>
#include <bit>

namespace rgsml::app::internal {
// No statistical inference from RAW. Independent digital-addition proof
// must predate candidate selection; verify exact reference, raw, known
// operation and owner provenance. An external trusted issuer is still
// required for real arbitrary user material. This port is private.
class RpDcO2KnownAdditionEvidence final {
public:
    using P=RpDcO2P1Policy;
    using G=P::G;
    using Clock=std::chrono::steady_clock;
    using Repair=RpDcRepairCoordinator;
    struct Record final {
        QString provenance_digest,reference_digest,raw_digest;
        std::uint64_t source_generation{};
        std::array<double,2> known_addition{};
        Clock::time_point valid_until{};
    };
    using Authenticator=std::function<G(const Record&)>;

    // Returns a typed, independent proof only after actual PCM matching.
    // UNKNOWN: no trusted issuer/current record. FAIL: contradictory data.
    // Hashes are binding, not by themselves authentication.
    struct Verification;
    [[nodiscard]] static Verification verify(const Record& record,
        const audio::AudioBufferView& reference,const audio::AudioBufferView& raw,
        std::uint64_t currentGeneration,const Authenticator& authenticate,Clock::time_point now,
        const std::atomic<bool>* cancellation=nullptr);
    [[nodiscard]] G current(const RpDcO2ReviewReadback& readback,const Repair& repair,
        const Authenticator& authenticate,Clock::time_point now)const noexcept{
        if(!readback.current(repair)||now>=record_.valid_until||!authenticate)return G::unknown;
        if(readback.source_generation()!=record_.source_generation||
           readback.raw_digest()!=record_.raw_digest||readback.scope()!=scope_)return G::fail;
        try{
            const auto v=authenticate(record_);
            return v==G::pass||v==G::unknown?v:G::fail;
        }catch(...){return G::unknown;}
    }
    [[nodiscard]] std::array<P::Premise,2> premises(const RpDcO2ReviewReadback& readback,
        const Repair& repair,const Authenticator& authenticate,Clock::time_point now)const noexcept{
        std::array<P::Premise,2> out{};
        const auto gate=current(readback,repair,authenticate,now);
        for(std::size_t c=0;c<channels_;++c)
            out[c]=gate==G::pass?bounds_[c]:P::Premise{gate,0.0,0.0};
        return out;
    }
    [[nodiscard]] const QString& provenance_digest()const noexcept{return record_.provenance_digest;}
private:
    RpDcO2KnownAdditionEvidence(Record record,core::FrameRange scope,std::size_t channels,
        std::array<P::Premise,2> bounds)
        :record_(std::move(record)),scope_(scope),channels_(channels),bounds_(bounds){}
    [[nodiscard]] static bool digest_format(const QString& s){
        if(s.size()!=64)return false;
        for(const auto ch:s){
            const auto v=ch.unicode();
            if(!((v>='0'&&v<='9')||(v>='a'&&v<='f')))return false;
        }
        return true;
    }
    Record record_;
    core::FrameRange scope_;
    std::size_t channels_;
    std::array<P::Premise,2> bounds_;
};
struct RpDcO2KnownAdditionEvidence::Verification final {
    G gate{G::unknown};
    std::optional<RpDcO2KnownAdditionEvidence> evidence;
};
inline RpDcO2KnownAdditionEvidence::Verification RpDcO2KnownAdditionEvidence::verify(
    const Record& record,const audio::AudioBufferView& reference,const audio::AudioBufferView& raw,
    std::uint64_t currentGeneration,const Authenticator& authenticate,Clock::time_point now,
    const std::atomic<bool>* cancellation){
    const auto cancelled=[&]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    if(cancelled()||!authenticate||now>=record.valid_until||!rp_dc_o2_strict_binary64())return {};
    try{
        const auto auth=authenticate(record);
        if(auth==G::unknown)return {};
        if(auth!=G::pass)return {G::fail,{}};
        if(!currentGeneration||record.source_generation!=currentGeneration||
           !digest_format(record.provenance_digest)||!digest_format(record.reference_digest)||
           !digest_format(record.raw_digest)||reference.format()!=raw.format()||
           reference.absolute_range()!=raw.absolute_range()||
           reference.absolute_start_frame().value()!=0||raw.frame_count().value()<=0||
           reference.timebase().frame_domain_id()!=audio::FrameDomainId::SOURCE_PROCESSING_RATE||
           raw.timebase().frame_domain_id()!=audio::FrameDomainId::SOURCE_PROCESSING_RATE)
            return {G::fail,{}};
        const auto rawDigest=rp_native_pcm_sha256_v1(raw,cancellation);
        const auto independentDigest=rp_native_pcm_sha256_v1(reference,cancellation);
        if(cancelled()||rawDigest.isEmpty()||independentDigest.isEmpty())return {};
        if(rawDigest!=record.raw_digest||independentDigest!=record.reference_digest)return {G::fail,{}};
        const auto channels=raw.format().channel_count();
        if(channels<1||channels>2)return {G::fail,{}};
        std::array<P::Premise,2> bounds{};
        for(std::size_t c=0;c<channels;++c){
            const auto bias=record.known_addition[c];
            if(!std::isfinite(bias))return {G::fail,{}};
            const auto original=reference.channel(c),actual=raw.channel(c);
            if(!original||!actual||original.value()->size()!=actual.value()->size())return {G::fail,{}};
            // Widen the known operation parameter to contain actual
            // represented differences as well. Rounding uncertainty is
            // derived from independent pre-operation PCM, never candidate.
            double lower=bias,upper=bias;
            for(std::size_t i=0;i<original.value()->size();++i){
                if((i%4096U)==0U&&cancelled())return {};
                const auto x=(*original.value())[i],y=(*actual.value())[i];
                if(!std::isfinite(x)||!std::isfinite(y))return {G::fail,{}};
                const auto expected=bias==0.0?x:x+bias;
                if(!std::isfinite(expected)||std::bit_cast<std::uint64_t>(expected)!=
                    std::bit_cast<std::uint64_t>(y))return {G::fail,{}};
                const auto d=y-x;
                if(!std::isfinite(d))return {};
                const auto exact=P::I::units(y)-P::I::units(x);
                const auto rounded=P::I::units(d);
                const auto lo=rounded>exact?std::nextafter(d,-std::numeric_limits<double>::infinity()):d;
                const auto hi=rounded<exact?std::nextafter(d,std::numeric_limits<double>::infinity()):d;
                if(!std::isfinite(lo)||!std::isfinite(hi))return {};
                lower=std::min(lower,lo);upper=std::max(upper,hi);
            }
            bounds[c]={G::pass,lower,upper};
        }
        if(cancelled())return {};
        // A late explicit contradiction is still FAIL; missing/revoked
        // availability and cancellation remain UNKNOWN. Never issue proof
        // after cancellation inside the final issuer callback.
        const auto finalAuth=authenticate(record);
        if(cancelled()||finalAuth==G::unknown)return {};
        if(finalAuth!=G::pass)return {G::fail,{}};
        return {G::pass,RpDcO2KnownAdditionEvidence{record,raw.absolute_range(),channels,bounds}};
    }catch(...){return {};}
}
} // namespace rgsml::app::internal
