#pragma once
#include "l3_m08_native_gold_proximity.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <optional>

namespace rgsml::app::l3_automatch::canonical {
// Balance uses the same signed M08 measurements shown by the four buttons.
// Maximize the weakest score, then the second weakest, etc. No missing
// evidence is imputed. The measured Fixed chain participates as incumbent.
struct BalanceRank final {
    std::array<double,4> ascending{};
    std::array<double,4> coverage{};
    double sum{};
    std::array<double,4> domain{};
};
[[nodiscard]] inline std::optional<BalanceRank> balance_rank(
    const m08_frozen::NativeProximityPopulationResult& measured) {
    if(!measured.canonical_population_current)return {};
    BalanceRank out;
    for(std::size_t d=0;d<4;++d) {
        const auto& row=measured.domains[d];
        if(!row.requested||!row.proximity.comparable()||!row.effective_coverage||
           !std::isfinite(*row.proximity.raw)||!std::isfinite(*row.effective_coverage)||
           *row.effective_coverage<0.60||*row.effective_coverage>1.0)return {};
        out.ascending[d]=*row.proximity.raw;
        out.domain[d]=*row.proximity.raw;
        out.coverage[d]=*row.effective_coverage;
        out.sum+=*row.proximity.raw;
    }
    if(!std::isfinite(out.sum))return {};
    std::sort(out.ascending.begin(),out.ascending.end());
    return out;
}
[[nodiscard]] inline bool balance_beats(const BalanceRank& incumbent,const BalanceRank& next) {
    return incumbent.coverage==next.coverage&&next.ascending>incumbent.ascending;
}
// Focus only deficient domains. Retain the four-domain measurement and
// independent host safeguards even when the search changes fewer DSP roles.
[[nodiscard]] inline std::array<bool,4> balance_focus(
    const BalanceRank& fixed,const std::array<bool,4>& corrective) {
    std::array<bool,4> focus{};
    const double median=(fixed.ascending[1]+fixed.ascending[2])*0.5;
    for(std::size_t d=0;d<4;++d)
        focus[d]=corrective[d]&&fixed.domain[d]<median;
    // A tied lower half (including an unmodified Fixed baseline) must not
    // produce an empty search. Select all equally weakest corrective domains;
    // never select an already satisfied or incomparable domain by default.
    if(std::none_of(focus.begin(),focus.end(),[](bool selected){return selected;})){
        std::optional<double> weakest;
        for(std::size_t d=0;d<4;++d)
            if(corrective[d]&&(!weakest||fixed.domain[d]<*weakest))weakest=fixed.domain[d];
        if(weakest)for(std::size_t d=0;d<4;++d)
            focus[d]=corrective[d]&&fixed.domain[d]==*weakest;
    }
    return focus;
}
[[nodiscard]] inline bool balance_preserves_strong_domains(
    const BalanceRank& fixed,const BalanceRank& next) {
    const double median=(fixed.ascending[1]+fixed.ascending[2])*0.5;
    for(std::size_t d=0;d<4;++d)
        if(fixed.domain[d]>=median&&next.domain[d]+1e-9<fixed.domain[d])return false;
    return true;
}
// A compromise may trade one domain against another, but must not reduce
// the measured four-domain mean versus the current chain.
[[nodiscard]] inline bool balance_eligible(const BalanceRank& fixed,const BalanceRank& next) {
    return balance_beats(fixed,next)&&next.sum>=fixed.sum;
}
}
