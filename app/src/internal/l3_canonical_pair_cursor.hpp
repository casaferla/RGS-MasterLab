#pragma once
#include "l3_canonical_coordinate_priority.hpp"
#include "l3_canonical_pair_decode.hpp"
namespace rgsml::app::l3_automatch::canonical {
struct PairCursor final {
    std::array<std::size_t,7> next{};
};
struct PairWork final {
    std::optional<std::size_t> coordinate_index;
    std::vector<CandidateDraft> drafts;
};
[[nodiscard]] inline std::optional<PairWork> next_slot_pair(
    const Baseline& baseline,const CandidateDraft& center,const CoordinateInventory& inventory,
    Slot block,double step,PairCursor& cursor,const std::vector<m10_frozen::ExactCacheBytes>& seen,
    std::span<const std::size_t> preferred={}) {
    const auto slot=slot_index(block);
    if(!slot)return {};
    auto ordered=ordered_slot_coordinates(inventory,block);
    if(!preferred.empty()){
        if(preferred.size()!=ordered.size()||
           !std::is_permutation(preferred.begin(),preferred.end(),ordered.begin(),ordered.end()))return {};
        ordered.assign(preferred.begin(),preferred.end());
    }
    if(ordered.empty())return PairWork{};
    for(std::size_t n=0;n<ordered.size();++n) {
        const auto position=cursor.next[*slot]%ordered.size();
        cursor.next[*slot]=(position+1U)%ordered.size();
        const auto index=ordered[position];
        auto drafts=decode_coordinate_pair(baseline,center,inventory,index,step,seen);
        if(!drafts)return {};
        if(!drafts->empty())return PairWork{index,std::move(*drafts)};
    }
    return PairWork{};
}
} // namespace rgsml::app::l3_automatch::canonical
