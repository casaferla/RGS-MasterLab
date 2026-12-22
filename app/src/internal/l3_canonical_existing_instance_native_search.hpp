#pragma once
#include "l3_canonical_existing_instance_seeds.hpp"
#include "l3_canonical_native_search_experiment.hpp"

namespace rgsml::app::l3_automatch::canonical {
struct ExistingInstanceNativeSearch final {
    std::vector<ExistingInstanceSeed> seeds;
    std::optional<NativeSearchExperiment> experiment;
    [[nodiscard]] bool diagnostic_candidate_ready()const noexcept {
        return experiment&&experiment->diagnostic_candidate_ready();
    }
    [[nodiscard]] constexpr bool authorizes_apply()const noexcept{return false;}
};
// Actual native execution on the already admitted immutable Fixed and
// original P/G pair. Reuse the same screen, objective, IDIR, independent
// safety and reserved fresh replay as the existing canonical experiment.
// No second P/G/F analysis or independent unbounded optimization.
[[nodiscard]] inline std::optional<ExistingInstanceNativeSearch> run_existing_instance_native_search(
    const Baseline& baseline,const m10_frozen::P2NativeProductWorkerScope& owners,
    const OriginalPreparedReferenceNativeFacts& originals,const m11_frozen::NativeFixedPopulation& fixed,
    const ProductNativeOnePassSpec& spec,const std::string& generation,
    const m08_frozen::AmountConfig& amount,const std::array<bool,4>& requested,double independent_ceiling,
    bool file_based_lra_policy_attested,const SearchBudget& budget,const SeedPermissions& permissions,
    std::optional<m09_frozen::NativeP2CoordinatePolicy> p2_policy={},
    const std::atomic<bool>* cancellation=nullptr,SeedParallelContext* parallel=nullptr,
    IncumbentPreview* preview=nullptr) {
    if(!file_based_lra_policy_attested||!valid_search_budget(budget)||
       budget.complement_attempts||budget.peak_repair_attempts||budget.tonal_gain_attempts||
       !qualification_context(owners,fixed,generation,amount,requested,independent_ceiling)||
       baseline.registry!=owners.frozen_registry||!baseline.matches(owners.frozen_manual,owners.frozen_manual_bindings)||
       !original_pair_matches_product_owner(originals,owners.current_owner)||
       (cancellation&&cancellation->load(std::memory_order_acquire)))return {};
    const auto gate=m11_frozen::assess_native_fixed_targets(fixed,amount,requested);
    if(!gate.valid_current||gate.all_requested_targets_met)return {};
    const auto rate=owners.current_prepared->view().format().sample_rate().value();
    // Only corrective domains may mutate this pass. The original full
    // requested mask still owns all measurement, reporting and safety.
    const auto allowed=direct_endpoint_permissions(permissions,gate.corrective);
    auto seeds=existing_instance_seeds(baseline,rate,allowed,gate.corrective,
        budget.refinement.step,budget.seed_attempts,p2_policy);
    if(!seeds)return {};
    ExistingInstanceNativeSearch out{std::move(*seeds),{}};
    if(out.seeds.empty())return out;
    std::vector<SeedStreamEntry> stream;
    stream.reserve(out.seeds.size());
    for(const auto& seed:out.seeds)
        stream.push_back({{},SeedDisposition::ready,seed.candidate});
    out.experiment=run_native_search_experiment(baseline,stream,owners,originals,fixed,spec,generation,
        amount,requested,independent_ceiling,file_based_lra_policy_attested,budget,allowed,
        [&](const CandidateDraft& selected) {
            const auto found=std::find_if(out.seeds.begin(),out.seeds.end(),[&](const auto& seed){
                return seed.candidate.candidate_identity==selected.candidate_identity;
            });
            return found==out.seeds.end()?std::optional<CoordinateInventory>{}:
                existing_instance_refinement_inventory(baseline,*found,rate,allowed,gate.corrective,p2_policy);
        },cancellation,parallel,preview);
    if(!out.experiment)return {};
    return out;
}
} // namespace rgsml::app::l3_automatch::canonical
