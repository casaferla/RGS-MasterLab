#pragma once
#include "l3_canonical_clean_apply_transaction.hpp"
#include "l3_canonical_delta_permissions.hpp"
#include "l3_canonical_fresh_conformance.hpp"
#include "l3_m13_owned_native_spec.hpp"

namespace rgsml::app::l3_automatch::canonical {
// Immutable capture of an already published ordinary Product result.
// No render or PCM copy. The Qt caller must independently obtain the
// current selector realization and recheck all owners after measurement.
class ActualProductReadback final {
public:
    [[nodiscard]] static std::optional<ActualProductReadback> capture(
        const CleanApplyTransaction& transaction,const project::ProjectSnapshot& project,
        const MasteringChainState& ordinary,
        const m10_frozen::P2NativeProductWorkerScope& search_owners,
        std::shared_ptr<const render::RenderResult> actual,core::RealizationId realization,
        std::uint64_t publication_epoch) {
        const auto& preview=transaction.typed().graphs().preview();
        const auto job=NativeDraftJob::recreate(preview.rollback_ordinary(),preview.ordinary(),search_owners);
        if(!product_delta_permitted(preview.rollback_ordinary(),preview.ordinary(),transaction.permissions())||
           !job||!preview.render_owner_matches(search_owners)||!actual||
           !realization.value||publication_epoch<=search_owners.current_owner.m18_owner_epoch||
           actual==search_owners.current_prepared||
           !transaction.staged_after_matches(project,ordinary,preview.legacy().proposed,{})||
           !job->result_has_expected_scope(*actual))return {};
        return ActualProductReadback{transaction,std::move(actual),realization,publication_epoch};
    }
    [[nodiscard]] bool matches(const project::ProjectSnapshot& project,
        const MasteringChainState& ordinary,const std::shared_ptr<const render::RenderResult>& actual,
        core::RealizationId realization,std::uint64_t publication_epoch)const {
        return actual==actual_&&realization==realization_&&publication_epoch==epoch_&&
            transaction_.staged_after_matches(project,ordinary,
                transaction_.typed().graphs().preview().legacy().proposed,{});
    }
    [[nodiscard]] const CleanApplyTransaction& transaction()const noexcept{return transaction_;}
    [[nodiscard]] const std::shared_ptr<const render::RenderResult>& actual()const noexcept{return actual_;}
    [[nodiscard]] core::RealizationId realization()const noexcept{return realization_;}
    [[nodiscard]] std::uint64_t publication_epoch()const noexcept{return epoch_;}
    [[nodiscard]] constexpr bool authorizes_verified()const noexcept{return false;}
private:
    ActualProductReadback(CleanApplyTransaction transaction,std::shared_ptr<const render::RenderResult> actual,
        core::RealizationId realization,std::uint64_t epoch):
        transaction_(std::move(transaction)),actual_(std::move(actual)),realization_(realization),epoch_(epoch){}
    CleanApplyTransaction transaction_;
    std::shared_ptr<const render::RenderResult> actual_;
    core::RealizationId realization_;
    std::uint64_t epoch_;
};
} // namespace rgsml::app::l3_automatch::canonical
