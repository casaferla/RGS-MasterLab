#pragma once
#include "rp_dc_o2_review_contract.hpp"
#include "rp_dc_o2_p1_policy.hpp"
#include "rp_dc_repair_coordinator.hpp"

namespace rgsml::app::internal {
// Non-issuing view of an exact CURRENT private worker result. It retains
// only the weak offer identity and scalar metadata, not PCM leases. No
// QML action, route authorization, playback binding or commit entry point.
class RpDcO2ReviewReadback final {
public:
    using Repair=RpDcRepairCoordinator;
    using Offer=Repair::OfferIdentity;
    using Contract=RpDcO2ReviewContract;
    using Policy=RpDcO2P1Policy;
    [[nodiscard]] static std::optional<RpDcO2ReviewReadback> capture(
        const Repair& repair,const Offer& offer,double commonGain){
        if(!repair.matches_offer(offer))return {};
        const auto* value=repair.current();
        if(!value||!value->full_native_tap()||!value->full_tap_readback()||
           value->raw_digest().isEmpty()||value->prepared_digest().isEmpty())return {};
        const auto view=value->prepared_candidate()->view();
        const auto frames=static_cast<std::uint64_t>(view.frame_count().value());
        const auto channels=view.format().channel_count();
        const auto& pair=*value->full_tap_readback();
        if(view.absolute_range()!=value->scope()||!pair.complete(channels,frames))return {};
        return RpDcO2ReviewReadback{offer,value->owner_epoch(),value->source_generation(),
            value->scope(),value->parameters(),value->raw_digest(),value->prepared_digest(),
            pair,channels,frames,commonGain};
    }
    [[nodiscard]] bool current(const Repair& repair)const{
        if(!repair.matches_offer(offer_))return false;
        const auto* value=repair.current();
        return value&&value->full_native_tap()&&value->full_tap_readback()&&
            value->owner_epoch()==epoch_&&value->source_generation()==sourceGeneration_&&
            value->scope()==scope_&&value->parameters()==parameters_&&
            value->raw_digest()==rawDigest_&&value->prepared_digest()==candidateDigest_;
    }
    [[nodiscard]] Contract::Disposition assess(const Repair& repair,bool explicitExactIntent,
        const Contract::Authority& authority,const Contract::HardGates& gates,
        Contract::Risk risk=Contract::Risk::unknown,
        Contract::Benefit benefit=Contract::Benefit::unavailable)const{
        return Contract::classify_intent({current(repair),pair_.complete(channels_,frames_),
            pair_.numeric_change(),explicitExactIntent,
            pair_.shared_gain_within_sample_limit(commonGain_,channels_,frames_)},
            authority,gates,risk,benefit);
    }
    // Actual O2-P1 evaluation consumes independently authenticated premises
    // (still a private port, no issuer). Caller-supplied symbolic hard
    // gates cannot override the three actual numerical/evidence results.
    [[nodiscard]] Policy::PairResult p1_result(
        const std::array<Policy::Premise,2>& evidence)const noexcept{
        return Policy::assess(pair_,channels_,frames_,evidence);
    }
    [[nodiscard]] Contract::Disposition assess_p1(const Repair& repair,bool explicitExactIntent,
        const Contract::Authority& authority,Contract::HardGates gates,
        const std::array<Policy::Premise,2>& evidence)const{
        const auto result=p1_result(evidence);
        const auto both=[](Contract::Gate x,Contract::Gate y){
            using G=Contract::Gate;
            const auto valid=[](G g){return g==G::unknown||g==G::pass||g==G::fail;};
            if(!valid(x)||!valid(y)||x==G::fail||y==G::fail)return G::fail;
            if(x==G::pass&&y==G::pass)return G::pass;
            return G::unknown;
        };
        gates.independent_local_risk=both(gates.independent_local_risk,result.risk_gate);
        gates.ds2_impact=both(gates.ds2_impact,result.impact);
        gates.independent_evidence_admissibility=both(gates.independent_evidence_admissibility,result.evidence);
        return Contract::classify_intent({current(repair),pair_.complete(channels_,frames_),
            pair_.numeric_change(),explicitExactIntent,p1_monitor_gain()},
            authority,gates,result.risk,result.benefit);
    }
    [[nodiscard]] bool p1_monitor_gain()const noexcept{
        return pair_.p1_monitor_gain(commonGain_,channels_,frames_);
    }
    [[nodiscard]] bool same_binding(const RpDcO2ReviewReadback& other)const noexcept{
        return revision()==other.revision()&&epoch_==other.epoch_&&
            sourceGeneration_==other.sourceGeneration_&&scope_==other.scope_&&
            parameters_==other.parameters_&&rawDigest_==other.rawDigest_&&
            candidateDigest_==other.candidateDigest_&&
            std::bit_cast<std::uint64_t>(commonGain_)==std::bit_cast<std::uint64_t>(other.commonGain_);
    }
    [[nodiscard]] std::uint64_t revision()const noexcept{return offer_.revision();}
    [[nodiscard]] std::uint64_t owner_epoch()const noexcept{return epoch_;}
    [[nodiscard]] std::uint64_t source_generation()const noexcept{return sourceGeneration_;}
    [[nodiscard]] core::FrameRange scope()const noexcept{return scope_;}
    [[nodiscard]] const dsp::DcCorrectionParameters& parameters()const noexcept{return parameters_;}
    [[nodiscard]] const QString& raw_digest()const noexcept{return rawDigest_;}
    [[nodiscard]] const QString& candidate_digest()const noexcept{return candidateDigest_;}
    [[nodiscard]] const RpDcO2PairReadback& pair()const noexcept{return pair_;}
    [[nodiscard]] double common_gain()const noexcept{return commonGain_;}
private:
    RpDcO2ReviewReadback(Offer offer,std::uint64_t epoch,std::uint64_t generation,
        core::FrameRange scope,dsp::DcCorrectionParameters parameters,QString rawDigest,
        QString candidateDigest,RpDcO2PairReadback pair,std::size_t channels,
        std::uint64_t frames,double commonGain)
        :offer_(std::move(offer)),epoch_(epoch),sourceGeneration_(generation),scope_(scope),
         parameters_(parameters),rawDigest_(std::move(rawDigest)),candidateDigest_(std::move(candidateDigest)),
         pair_(pair),channels_(channels),frames_(frames),commonGain_(commonGain){}
    Offer offer_;
    std::uint64_t epoch_,sourceGeneration_;
    core::FrameRange scope_;
    dsp::DcCorrectionParameters parameters_;
    QString rawDigest_,candidateDigest_;
    RpDcO2PairReadback pair_;
    std::size_t channels_;
    std::uint64_t frames_;
    double commonGain_;
};
} // namespace rgsml::app::internal
