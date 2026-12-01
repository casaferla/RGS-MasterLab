#pragma once
#include "l3_canonical_clean_apply_transaction.hpp"
#include <rgsml/core/audio_playback_service.hpp>

namespace rgsml::app::l3_automatch::canonical {
// Session-scoped staging only. The real Qt owner must obtain its
// exclusive lease and repeat these checks before any visible write.
class CleanSessionCheckpoint final {
public:
    [[nodiscard]] static std::optional<CleanSessionCheckpoint> capture(
        const CleanApplyTransaction& transaction,const project::ProjectSnapshot& actual,
        const MasteringChainState& ordinary,const dsp::ProcessingChain& linked,
        std::span<const dsp::ModuleExecutionBinding> bindings,
        const m10_frozen::P2NativeProductWorkerScope& owner,
        std::uint64_t session_epoch,const core::PlaybackSnapshot& transport) {
        if(!session_epoch||!idle(transport)||
           !transaction.project().before_matches(actual)||
           !transaction.typed().before_matches(ordinary,linked,bindings)||
           !transaction.typed().graphs().preview().render_owner_matches(owner)||
           !project_owner_locators_match(actual.document(),owner.current_owner))return {};
        return CleanSessionCheckpoint{transaction,owner.current_owner,owner.current_prepared,
            session_epoch,transport};
    }
    [[nodiscard]] bool matches(
        const project::ProjectSnapshot& actual,const MasteringChainState& ordinary,
        const dsp::ProcessingChain& linked,std::span<const dsp::ModuleExecutionBinding> bindings,
        const m10_frozen::P2NativeProductWorkerScope& owner,std::uint64_t session_epoch,
        const core::PlaybackSnapshot& transport)const {
        return session_epoch==session_epoch_&&owner.current_owner==owner_&&
            owner.current_prepared==prepared_&&idle(transport)&&transport==transport_&&
            transaction_.project().before_matches(actual)&&
            transaction_.typed().before_matches(ordinary,linked,bindings)&&
            transaction_.typed().graphs().preview().render_owner_matches(owner)&&
            project_owner_locators_match(actual.document(),owner.current_owner);
    }
    [[nodiscard]] const CleanApplyTransaction& transaction()const noexcept{return transaction_;}
    [[nodiscard]] std::uint64_t session_epoch()const noexcept{return session_epoch_;}
    [[nodiscard]] constexpr bool authorizes_publication()const noexcept{return false;}
private:
    [[nodiscard]] static bool idle(const core::PlaybackSnapshot& playback)noexcept {
        return playback.state==core::PlaybackState::STOPPED;
    }
    CleanSessionCheckpoint(CleanApplyTransaction transaction,OfflineProductOwnerStamp owner,
        std::shared_ptr<const render::RenderResult> prepared,std::uint64_t session_epoch,
        core::PlaybackSnapshot transport):
        transaction_(std::move(transaction)),owner_(std::move(owner)),prepared_(std::move(prepared)),
        session_epoch_(session_epoch),transport_(std::move(transport)){}
    CleanApplyTransaction transaction_;
    OfflineProductOwnerStamp owner_;
    std::shared_ptr<const render::RenderResult> prepared_;
    std::uint64_t session_epoch_;
    core::PlaybackSnapshot transport_;
};
} // namespace rgsml::app::l3_automatch::canonical
