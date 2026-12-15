#pragma once
#include "impulse_reference_score.hpp"

namespace rgsml::dsp::internal {
// IS2 v0.34: impulse-specific finite conditional comparator.
// No execution, consent, mode switch, policy or authenticated receipt.
enum class ImpulseSelectionGate {fail,unknown,pass};
enum class ImpulseSelectionStatus {invalid,withhold,no_candidate,unresolved,
    no_certified_benefit,conditional_winner};
struct ImpulseSelectionReceipt final {
    std::size_t ordinal;
    bool complete,current,rendered,no_op;
    ImpulseSelectionGate technical,evidence,local_risk;
    std::optional<ImpulseScoreInterval> interval;
};
struct ImpulseSelectionPremises final {
    bool complete,current,policy,common_binding;
    std::uint64_t common_denominator;
};
struct ImpulseSelectionResult final {
    ImpulseSelectionStatus status{ImpulseSelectionStatus::invalid};
    std::optional<std::size_t> winner{};
    std::size_t no_ops{};
    bool unresolved{};
};
[[nodiscard]] inline ImpulseSelectionResult impulse_is2_reference(
    std::size_t expected_count,std::span<const ImpulseSelectionReceipt> receipts,
    ImpulseSelectionPremises premises,std::size_t receipt_cap,
    const std::atomic<bool>* cancel=nullptr){
    using Status=ImpulseSelectionStatus;
    using Gate=ImpulseSelectionGate;
    using namespace impulse_score_detail;
    if(!receipt_cap||expected_count>receipt_cap||receipts.size()>receipt_cap)return {};
    if(stopped(cancel))return {Status::withhold};
    try{
        std::vector<std::uint8_t> seen(expected_count,0);
        bool withheld=!premises.complete||!premises.current||!premises.policy||
            !premises.common_binding||!premises.common_denominator||receipts.size()!=expected_count;
        const auto gate_valid=[](Gate g){return g==Gate::fail||g==Gate::unknown||g==Gate::pass;};
        for(const auto& r:receipts){
            if(stopped(cancel))return {Status::withhold};
            if(r.ordinal>=expected_count||seen[r.ordinal]||
               !gate_valid(r.technical)||!gate_valid(r.evidence)||!gate_valid(r.local_risk)||
               (!r.rendered&&(r.no_op||r.interval))||
               (r.interval&&(!valid(*r.interval)||
                (premises.common_denominator&&r.interval->denominator!=premises.common_denominator)))||
               (r.no_op&&r.interval&&(!zero(r.interval->lower.magnitude)||!zero(r.interval->upper.magnitude))))return {};
            seen[r.ordinal]=1;
            withheld=withheld||!r.complete||!r.current;
        }
        if(stopped(cancel)||withheld)return {Status::withhold};
        if(!expected_count)return {Status::no_candidate};
        ImpulseSelectionResult out;
        std::optional<ImpulseScore> best;
        for(const auto& r:receipts){
            if(stopped(cancel))return {Status::withhold};
            if(r.no_op)++out.no_ops;
            if(r.technical==Gate::fail||r.evidence==Gate::fail||r.local_risk==Gate::fail)continue;
            if(!r.rendered||r.technical!=Gate::pass||r.evidence!=Gate::pass||
               r.local_risk!=Gate::pass||!r.interval){
                out.unresolved=true;continue;
            }
            const auto& u=r.interval->upper;
            if(!u.negative)continue;
            if(!best||order(u,*best)<0||(order(u,*best)==0&&r.ordinal<*out.winner)){
                best=u;out.winner=r.ordinal;
            }
        }
        if(stopped(cancel))return {Status::withhold};
        out.status=out.winner?Status::conditional_winner:out.unresolved?Status::unresolved:Status::no_certified_benefit;
        return out;
    }catch(...){return {};}
}
} // namespace rgsml::dsp::internal
