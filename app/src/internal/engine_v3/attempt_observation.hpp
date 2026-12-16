#pragma once
#include "prediction_contract.hpp"
#include <span>
#include <vector>

namespace rgsml::app::l3_automatch::engine_v3 {

// Host-observed dispositions, not a new search scheduler or permission.
// In particular an unmeasured refusal cannot be called a guard rejection.
enum class AttemptState:std::uint8_t {
    not_available,duplicate,budget_excluded,ready_not_issued,
    issued_no_measurement,measured_rejected,admitted_nonwinner,selected
};
enum class FreshState:std::uint8_t {not_attempted,failed,verified};
struct AttemptObservation final {
    std::uint64_t ordinal{};
    AttemptState state{AttemptState::not_available};
    Fingerprint candidate{},receipt{},reason{};
    [[nodiscard]] bool valid()const noexcept{
        switch(state){
        case AttemptState::not_available:case AttemptState::duplicate:case AttemptState::budget_excluded:
            return !present(receipt)&&present(reason);
        case AttemptState::ready_not_issued:
            return present(candidate)&&!present(receipt)&&present(reason);
        case AttemptState::issued_no_measurement:
            return present(candidate)&&!present(receipt)&&present(reason);
        case AttemptState::measured_rejected:
            return present(candidate)&&present(receipt)&&present(reason);
        case AttemptState::admitted_nonwinner:case AttemptState::selected:
            return present(candidate)&&present(receipt)&&!present(reason);
        }
        return false;
    }
};
struct FreshObservation final {
    FreshState state{FreshState::not_attempted};
    Fingerprint candidate{},receipt{},pcm{},reason{};
};
struct AttemptSummary final {
    std::array<std::size_t,8> counts{};
    std::size_t issued{},measured{},admitted{};
    FreshState fresh{FreshState::not_attempted};
};
// Diagnostic snapshot over one invocation, built by host after drain.
// An ordinal identifies an attempt, not a unique candidate. The same
// candidate can legally be revisited with a separate native evaluation.
// Receipt IDs are not independently authenticated here; do not use as
// search authority or infer native render counts from host claims.
[[nodiscard]] inline std::optional<AttemptSummary> summarize_attempts(
    std::span<const AttemptObservation> rows,std::size_t host_issued,
    std::size_t cap,const FreshObservation& fresh) {
    if(host_issued>cap||rows.size()>65536U)return {};
    std::vector<std::uint64_t> ordinals;
    ordinals.reserve(rows.size());
    const AttemptObservation* selected=nullptr;
    AttemptSummary s;
    for(const auto& row:rows){
        if(!row.valid())return {};
        ordinals.push_back(row.ordinal);
        const auto n=static_cast<std::size_t>(row.state);
        ++s.counts[n];
        if(row.state==AttemptState::issued_no_measurement||
           row.state==AttemptState::measured_rejected||
           row.state==AttemptState::admitted_nonwinner||row.state==AttemptState::selected)++s.issued;
        if(row.state==AttemptState::measured_rejected||
           row.state==AttemptState::admitted_nonwinner||row.state==AttemptState::selected)++s.measured;
        if(row.state==AttemptState::admitted_nonwinner||row.state==AttemptState::selected)++s.admitted;
        if(row.state==AttemptState::selected){
            if(selected)return {};
            selected=&row;
        }
    }
    std::sort(ordinals.begin(),ordinals.end());
    if(std::adjacent_find(ordinals.begin(),ordinals.end())!=ordinals.end()||
       s.issued!=host_issued)return {};
    switch(fresh.state){
    case FreshState::not_attempted:
        if(present(fresh.candidate)||present(fresh.receipt)||present(fresh.pcm)||present(fresh.reason))return {};
        break;
    case FreshState::failed:
        if(!selected||fresh.candidate!=selected->candidate||present(fresh.pcm)||
           !present(fresh.reason)||(present(fresh.receipt)&&fresh.receipt==selected->receipt))return {};
        break;
    case FreshState::verified:
        if(!selected||fresh.candidate!=selected->candidate||!present(fresh.receipt)||
           fresh.receipt==selected->receipt||!present(fresh.pcm)||present(fresh.reason))return {};
        break;
    default:return {};
    }
    s.fresh=fresh.state;
    return s;
}
} // namespace rgsml::app::l3_automatch::engine_v3
