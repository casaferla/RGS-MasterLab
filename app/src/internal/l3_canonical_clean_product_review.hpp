#pragma once
#include "l3_canonical_qt_diagnostic.hpp"
#include "l3_canonical_delta_permissions.hpp"
#include "l3_canonical_clean_apply_request.hpp"
#include "l3_native_qt_product_session.hpp"

namespace rgsml::app::l3_automatch::canonical {
// Immutable review produced on the actual Qt owner from a worker
// result. Candidate review is not an implicit authorization to edit.
class CleanProductReview final {
public:
    [[nodiscard]] static std::optional<CleanProductReview> stage(
        std::shared_ptr<const NativeQtProductSession> session,const QtDiagnosticResult& result,
        const SeedPermissions& permissions,ProjectSessionViewModel& projectOwner,
        const MasteringChainState& ordinary) {
        return stage(std::move(session),std::make_shared<const QtDiagnosticResult>(result),
            permissions,projectOwner,ordinary);
    }
    [[nodiscard]] static std::optional<CleanProductReview> stage(
        std::shared_ptr<const NativeQtProductSession> session,std::shared_ptr<const QtDiagnosticResult> result,
        const SeedPermissions& permissions,ProjectSessionViewModel& projectOwner,
        const MasteringChainState& ordinary) {
        if(!session||!result||session->expected.exact_existing_linked_snapshot||
           session->baseline.document().referenceMatch!=project::OpaqueJsonValue::empty_object()||
           result->phase!=QtDiagnosticPhase::completed||!result->search||
           !result->search->experiment.diagnostic_candidate_ready()||
           !result->apply_fixed||!result->apply_preview)return {};
        const auto owners=capture_canonical_live_registry_scope(session->capture);
        if(!owners)return {};
        const auto& policy=session->policy;
        const auto& preview=*result->apply_preview;
        const auto& candidate=*result->search->experiment.selected_candidate;
        const auto& evidence=*result->search->experiment.selected_evidence;
        if(!protected_product_p2_permissions(preview.rollback_ordinary().inventory,permissions)||
           !protected_product_p2_unchanged(preview.rollback_ordinary(),candidate)||
           !protected_product_p2_unchanged(preview.rollback_ordinary(),preview.ordinary())||
           preview.ordinary().candidate_identity!=candidate.candidate_identity||
           evidence.candidate_identity!=candidate.candidate_identity)return {};
        const auto transaction=CleanApplyTransaction::prepare(preview,session->baseline,
            ordinary,preview.legacy().previous,{},session->linked_chain_id,*owners,
            *result->apply_fixed,policy.exact_generation,policy.amount,policy.requested,
            policy.independent_ceiling_db_tp,permissions);
        if(!transaction)return {};
        const auto checkpoint=projectOwner.capture_private_canonical_clean_checkpoint(*transaction,*owners);
        if(!checkpoint)return {};
        return CleanProductReview{std::move(session),std::move(result),permissions,
            std::move(*checkpoint.value())};
    }
    [[nodiscard]] core::Status apply_for_qualification(ProjectSessionViewModel& projectOwner,
        bool confirmed)const {
        const auto owners=capture_canonical_live_registry_scope(session_->capture);
        if(!owners)return core::Status::failure(core::Error{core::ErrorCode::InvalidState,
            "L3_CANONICAL_REVIEW_OWNER_UNAVAILABLE"});
        const auto& policy=session_->policy;
        const CleanApplyRequest request{*checkpoint_,*owners,*result_->apply_fixed,
            policy.exact_generation,policy.amount,policy.requested,policy.independent_ceiling_db_tp,
            permissions_,confirmed};
        return projectOwner.apply_private_canonical_clean_for_qualification(request);
    }
    [[nodiscard]] const NativeQtProductSession& session()const noexcept{return *session_;}
    [[nodiscard]] const std::shared_ptr<const NativeQtProductSession>& session_owner()const noexcept{return session_;}
    [[nodiscard]] const QtDiagnosticResult& result()const noexcept{return *result_;}
    [[nodiscard]] const std::shared_ptr<const QtDiagnosticResult>& result_owner()const noexcept{return result_;}
    [[nodiscard]] const CleanApplyTransaction& transaction()const noexcept{return checkpoint_->transaction();}
    [[nodiscard]] const CleanSessionCheckpoint& checkpoint()const noexcept{return *checkpoint_;}
    [[nodiscard]] constexpr bool authorizes_publication()const noexcept{return false;}
private:
    CleanProductReview(std::shared_ptr<const NativeQtProductSession> session,std::shared_ptr<const QtDiagnosticResult> result,
        SeedPermissions permissions,std::shared_ptr<const CleanSessionCheckpoint> checkpoint):
        session_(std::move(session)),result_(std::move(result)),permissions_(permissions),
        checkpoint_(std::move(checkpoint)){}
    std::shared_ptr<const NativeQtProductSession> session_;
    std::shared_ptr<const QtDiagnosticResult> result_;
    SeedPermissions permissions_;
    std::shared_ptr<const CleanSessionCheckpoint> checkpoint_;
};
} // namespace rgsml::app::l3_automatch::canonical
