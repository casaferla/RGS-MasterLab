#pragma once
#include "l3_canonical_idir_proposals.hpp"
#include <algorithm>
#include <vector>

namespace rgsml::app::l3_automatch::canonical {
[[nodiscard]] inline std::optional<std::vector<CandidateDraft>> idir_decode_block(
    const Baseline& baseline,const CandidateDraft& center,const CoordinateInventory& inventory,
    Slot block,double step,std::size_t limit,
    const std::vector<m10_frozen::ExactCacheBytes>& seen) {
    if(inventory.center_identity!=center.candidate_identity||limit==0U)return {};
    // Decode the entire bounded block before applying the attempt cap,
    // so skipped duplicate/no-op proposals do not waste a physical trial.
    const auto proposals=idir_proposals(inventory,block,step,2U*inventory.bindings.size());
    if(!proposals)return {};
    std::vector<CandidateDraft> out;
    for(const auto& proposal:*proposals) {
        auto decoded=decode_coordinates(baseline,center,inventory,proposal.normalized);
        if(!decoded||decoded->candidate_identity==center.candidate_identity||
           std::find(seen.begin(),seen.end(),decoded->candidate_identity)!=seen.end()||
           std::any_of(out.begin(),out.end(),[&](const auto& d){return d.candidate_identity==decoded->candidate_identity;}))
            continue;
        out.push_back(std::move(*decoded));
        // Return a sentinel-sized vector rather than silently accepting a
        // partial block; the caller will stop before spending attempts.
        if(out.size()>limit)break;
    }
    return out;
}
} // namespace rgsml::app::l3_automatch::canonical
