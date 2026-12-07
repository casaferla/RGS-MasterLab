#pragma once
#include "l3_canonical_ordinary_addition_seeds.hpp"

namespace rgsml::app::l3_automatch::canonical {
struct AnchoredOrdinarySeed final {
    SeedStreamEntry entry;
    CoordinateInventory anchor;
};
struct PredictiveTonalWitness final {
    std::size_t stream_index{};
    double initial_proxy_loss{},final_proxy_loss{},estimated_energy_change_db{};
    std::optional<std::size_t> compensated_stream_index{};
    std::optional<double> compensation_gain_db{};
    std::optional<std::size_t> backoff_stream_index{};
    std::optional<double> backoff_fraction{};
};
enum class PredictiveTonalState : std::uint8_t {
    not_requested,missing_authority,unavailable_zero,unavailable_targets,
    no_scored_seed,no_proxy_improvement,duplicate,no_budget_slot,invalid_candidate,inserted
};
struct PredictiveTonalAudit final {
    PredictiveTonalState state{PredictiveTonalState::not_requested};
    std::size_t native_prefixes{},bank_proposals{},scored{},decoded{},improved{};
    std::optional<double> zero_loss{},parent_loss{},best_loss{};
    bool global_ready{},global_inserted{};
};
enum class MbeqSeedState : std::uint8_t {
    not_requested,unavailable_factory,no_budget_slot,allocation_refused,
    no_prediction,invalid_graph,inserted
};
struct MbeqSeedAudit final {
    MbeqSeedState state{MbeqSeedState::not_requested};
    std::optional<std::size_t> stream_index{};
    std::size_t capacity{},active_bands{};
    double strength{},zero_loss{},proxy_cost{};
    bool reused_existing{};
    std::size_t reuse_capacity{};
};
struct MixedOrdinarySeedStream final {
    std::vector<SeedStreamEntry> entries;
    std::vector<CoordinateInventory> anchors;
    std::size_t existing{},additive{};
    std::optional<PredictiveTonalWitness> predictive_tonal{};
    PredictiveTonalAudit predictive_audit{};
    std::vector<m09_frozen::NativeEqAtom> global_tonal_dictionary{};
    MbeqSeedAudit mbeq_audit{};
    [[nodiscard]] std::optional<CoordinateInventory> anchor_for(const CandidateDraft& seed)const {
        if(entries.size()!=anchors.size())return {};
        for(std::size_t i=0;i<entries.size();++i)
            if(entries[i].candidate&&entries[i].candidate->candidate_identity==seed.candidate_identity)
                return anchors[i];
        return {};
    }
};
// Merge two hypothesis sources into ONE screen budget. Preserve order
// within each source and whole existing-coordinate +/- blocks. Exact
// duplicates cost no render slot. Unavailable alternatives cannot win.
[[nodiscard]] inline std::optional<MixedOrdinarySeedStream> merge_ordinary_seed_streams(
    const Baseline& baseline,std::span<const ExistingInstanceSeed> existing,
    std::span<const AnchoredOrdinarySeed> additions,std::int64_t sample_rate,
    const SeedPermissions& permissions,const std::array<bool,4>& requested,
    std::size_t cap,std::optional<m09_frozen::NativeP2CoordinatePolicy> p2_policy={}) {
    if(!cap||cap>32U||!baseline.inventory.usable()||!baseline.matches(baseline.chain,baseline.bindings))return {};
    const auto allowed=direct_endpoint_permissions(permissions,requested);
    MixedOrdinarySeedStream out;
    const auto novel=[&](const CandidateDraft& candidate) {
        return std::none_of(out.entries.begin(),out.entries.end(),[&](const auto& entry){
            return entry.candidate&&entry.candidate->candidate_identity==candidate.candidate_identity;
        });
    };
    const auto append=[&](const SeedStreamEntry& entry,const CoordinateInventory& anchor,bool additive) {
        out.entries.push_back(entry);out.anchors.push_back(anchor);
        if(additive)++out.additive;else ++out.existing;
    };
    std::size_t ei=0U,ai=0U;
    while(out.entries.size()<cap&&(ei<existing.size()||ai<additions.size())) {
        if(ei<existing.size()) {
            const auto first=ei++;
            while(ei<existing.size()&&same_coordinate(existing[first].coordinate,existing[ei].coordinate))++ei;
            if(ei-first>2U)return {};
            std::vector<AnchoredOrdinarySeed> block;
            for(std::size_t k=first;k<ei;++k) {
                const auto& seed=existing[k];
                if(seed.candidate.chain.instances().size()!=baseline.chain.instances().size()||
                   !product_delta_permitted(baseline,seed.candidate,allowed))return {};
                if(!novel(seed.candidate))continue;
                const auto anchor=existing_instance_refinement_inventory(baseline,seed,sample_rate,allowed,requested,p2_policy);
                if(!anchor)continue;
                if(std::any_of(block.begin(),block.end(),[&](const auto& item){
                    return item.entry.candidate->candidate_identity==seed.candidate.candidate_identity;
                }))continue;
                block.push_back({{{},SeedDisposition::ready,seed.candidate},*anchor});
            }
            if(block.size()<=cap-out.entries.size())for(const auto& item:block)append(item.entry,item.anchor,false);
        }
        // Spend at least one slot on the other source if it is available;
        // skip duplicates without consuming capacity or a whole round.
        while(ai<additions.size()&&out.entries.size()<cap) {
            const auto& item=additions[ai++];
            if(item.entry.disposition!=SeedDisposition::ready||!item.entry.candidate||
               item.entry.candidate->chain.instances().size()<=baseline.chain.instances().size()||
               !product_delta_permitted(baseline,*item.entry.candidate,allowed))return {};
            if(!novel(*item.entry.candidate))continue;
            const auto anchor=ordinary_addition_inventory(baseline,*item.entry.candidate,sample_rate,allowed,requested,p2_policy);
            if(!anchor||anchor->center_identity!=item.anchor.center_identity||
               anchor->bindings.size()!=item.anchor.bindings.size())return {};
            // Recompute rather than trust the proposal's cached coordinate
            // values or bounds. The measured winner keeps this exact anchor.
            append(item.entry,*anchor,true);break;
        }
    }
    return out;
}
} // namespace rgsml::app::l3_automatch::canonical
