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
// A compromise may trade one domain against another, but must not reduce
// the measured four-domain mean versus the current chain.
[[nodiscard]] inline bool balance_eligible(const BalanceRank& fixed,const BalanceRank& next) {
    return balance_beats(fixed,next)&&next.sum>=fixed.sum;
}
}
