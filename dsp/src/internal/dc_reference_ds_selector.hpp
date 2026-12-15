#pragma once
#include "dc_reference_ds.hpp"
namespace rgsml::dsp::internal {
// DS1 conditional finite comparator, not an actual review offer.
enum class DcStudyGate {fail,unknown,pass};
enum class DcStudySelectionStatus {invalid,withhold,no_candidate,unresolved,no_certified_benefit,conditional_winner};
struct DcStudyReceipt final {
    std::size_t ordinal;
    bool complete,current,rendered,no_op;
    std::array<DcStudyGate,4> gates; // technical, evidence, local risk, impact
    std::optional<DcStudyInterval> interval;
};
struct DcStudySelectionPremises final {bool complete,current,policy,bound;std::uint64_t denominator;};
struct DcStudySelection final {
    DcStudySelectionStatus status{DcStudySelectionStatus::invalid};
    std::optional<std::size_t> winner{};
    bool unresolved{};
};
[[nodiscard]] inline DcStudySelection dc_ds1_select(std::size_t expected,
    std::span<const DcStudyReceipt> receipts,DcStudySelectionPremises p,
    std::size_t cap,const std::atomic<bool>* cancel=nullptr){
    using Status=DcStudySelectionStatus;using Gate=DcStudyGate;using namespace dc_study_detail;
    if(!cap||expected>cap||receipts.size()>cap)return {};
    if(stopped(cancel))return {Status::withhold};
    try{
        std::vector<std::uint8_t> seen(expected,0);
        bool incomplete=!p.complete||!p.current||!p.policy||!p.bound||!p.denominator||receipts.size()!=expected;
        for(const auto& r:receipts){
            if(stopped(cancel))return {Status::withhold};
            if(r.ordinal>=expected||seen[r.ordinal]||(!r.rendered&&(r.no_op||r.interval))||
               (r.interval&&(!valid(*r.interval)||(p.denominator&&r.interval->denominator!=p.denominator)))||
               (r.no_op&&r.interval&&(!mag_zero(r.interval->lower.magnitude)||!mag_zero(r.interval->upper.magnitude))))return {};
            seen[r.ordinal]=1;
            for(auto gate:r.gates)if(gate!=Gate::fail&&gate!=Gate::unknown&&gate!=Gate::pass)return {};
            incomplete=incomplete||!r.complete||!r.current;
        }
        if(stopped(cancel)||incomplete)return {Status::withhold};
        if(!expected)return {Status::no_candidate};
        DcStudySelection out;
        std::optional<DcStudyScore> best;
        for(const auto& r:receipts){
            if(stopped(cancel))return {Status::withhold};
            if(std::any_of(r.gates.begin(),r.gates.end(),[](auto g){return g==Gate::fail;}))continue;
            if(!r.rendered||!r.interval||std::any_of(r.gates.begin(),r.gates.end(),[](auto g){return g!=Gate::pass;})){
                out.unresolved=true;continue;
            }
            if(r.no_op||!r.interval->upper.negative)continue;
            const auto& u=r.interval->upper;
            if(!best||order(u,*best)<0||(order(u,*best)==0&&r.ordinal<*out.winner)){
                best=u;out.winner=r.ordinal;
            }
        }
        if(stopped(cancel))return {Status::withhold};
        out.status=out.winner?Status::conditional_winner:out.unresolved?Status::unresolved:Status::no_certified_benefit;
        return out;
    }catch(...){return {};}
}
}
