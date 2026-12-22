#pragma once
#include "noise_reference_selection.hpp"

namespace rgsml::dsp::internal {
// NS2 v0.38, private finite conditional selector, never an action,
// published offer, consent, authenticated receipt or persistent schema.
enum class NoiseSelectionGate {fail,unknown,pass};
enum class NoiseSelectionStatus {invalid,withhold,no_candidate,no_op,
    unresolved,no_certified_benefit,conditional_winner};
struct NoiseSelectionReceipt final {
    std::size_t ordinal;
    bool complete,current,no_op;
    NoiseSelectionGate technical,evidence,local_risk;
    std::optional<NoiseScoreInterval> interval;
};
struct NoiseSelectionResult final {
    NoiseSelectionStatus status{NoiseSelectionStatus::invalid};
    std::optional<std::size_t> winner{};
    std::size_t no_ops{};
    bool unresolved{};
};
struct NoiseSelectionPremises final {bool complete,current,policy,bound;};
[[nodiscard]] inline NoiseSelectionResult noise_ns2_reference(
    std::size_t expected_count,std::span<const NoiseSelectionReceipt> receipts,
    NoiseSelectionPremises premises,std::size_t receipt_cap,
    const std::atomic<bool>* cancellation=nullptr){
    using Status=NoiseSelectionStatus;
    using Gate=NoiseSelectionGate;
    using namespace noise_selection_detail;
    using noise_bank_detail::stopped;
    if(expected_count>receipt_cap||receipts.size()>receipt_cap)return {};
    if(stopped(cancellation))return {Status::withhold};
    try{
        std::vector<std::uint8_t> seen(expected_count,0);
        bool withheld=!premises.complete||!premises.current||!premises.policy||!premises.bound||
            receipts.size()!=expected_count;
        const auto gate_valid=[](Gate g){return g==Gate::fail||g==Gate::unknown||g==Gate::pass;};
        for(const auto& r:receipts){
            if(stopped(cancellation))return {Status::withhold};
            if(r.ordinal>=expected_count||seen[r.ordinal]||
               !gate_valid(r.technical)||!gate_valid(r.evidence)||!gate_valid(r.local_risk)||
               (r.interval&&!valid(*r.interval)))return {};
            if(r.no_op&&r.interval&&
               (!zero(r.interval->lower.magnitude)||!zero(r.interval->upper.magnitude)))return {};
            seen[r.ordinal]=1;
            withheld=withheld||!r.complete||!r.current;
        }
        if(stopped(cancellation)||withheld)return {Status::withhold};
        if(!expected_count)return {Status::no_candidate};
        NoiseSelectionResult out;
        std::optional<NoiseScore> best;
        for(const auto& r:receipts){
            if(stopped(cancellation))return {Status::withhold};
            if(r.no_op)++out.no_ops;
            if(r.technical==Gate::fail||r.evidence==Gate::fail||r.local_risk==Gate::fail)continue;
            if(r.technical!=Gate::pass||r.evidence!=Gate::pass||r.local_risk!=Gate::pass||!r.interval){
                out.unresolved=true;continue;
            }
            const auto& u=r.interval->upper;
            if(!u.negative)continue;
            if(!best||order(u,*best)<0||(order(u,*best)==0&&r.ordinal<*out.winner)){
                best=u;out.winner=r.ordinal;
            }
        }
        if(stopped(cancellation))return {Status::withhold};
        out.status=out.winner?Status::conditional_winner:out.unresolved?Status::unresolved:
            out.no_ops==expected_count?Status::no_op:Status::no_certified_benefit;
        return out;
    }catch(...){return {};}
}
} // namespace rgsml::dsp::internal
