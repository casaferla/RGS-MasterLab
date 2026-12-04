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
        const MasteringChainState& ordinary,std::string* failure_detail=nullptr) {
        if(failure_detail)failure_detail->clear();
        const auto refuse=[&](std::string code)->std::optional<CleanProductReview>{
            if(failure_detail)*failure_detail=std::move(code);
            return {};
        };
        if(!session||!result||session->expected.exact_existing_linked_snapshot||
           session->baseline.document().referenceMatch!=project::OpaqueJsonValue::empty_object()||
           !result->candidate_ready()||!result->candidate()||!result->candidate_evidence())return refuse("L3_CANONICAL_REVIEW_RESULT_INVALID");
        const auto owners=result->uses_ordinary_instance_scope()?capture_legacy_ordinary_scope(*session):
            capture_canonical_live_registry_scope(session->capture);
        if(!owners)return refuse("L3_CANONICAL_REVIEW_OWNER_UNAVAILABLE");
        const auto& policy=session->policy;
        const auto& preview=*result->apply_preview;
        const auto& candidate=*result->candidate();
        const auto& evidence=*result->candidate_evidence();
        if(!product_delta_permitted(preview.rollback_ordinary(),candidate,permissions)||
           !product_delta_permitted(preview.rollback_ordinary(),preview.ordinary(),permissions)||
           preview.ordinary().candidate_identity!=candidate.candidate_identity||
           evidence.candidate_identity!=candidate.candidate_identity)return refuse("L3_CANONICAL_REVIEW_DELTA_OR_EVIDENCE_INVALID");
        std::string transaction_failure;
        const auto transaction=CleanApplyTransaction::prepare(preview,session->baseline,
            ordinary,preview.legacy().previous,{},session->linked_chain_id,*owners,
            *result->apply_fixed,policy.exact_generation,policy.amount,policy.requested,
            policy.independent_ceiling_db_tp,permissions,&transaction_failure);
        if(!transaction)return refuse(transaction_failure.empty()?"L3_CANONICAL_REVIEW_TRANSACTION_REJECTED":std::move(transaction_failure));
        const auto checkpoint=projectOwner.capture_private_canonical_clean_checkpoint(*transaction,*owners);
        if(!checkpoint)return refuse(checkpoint.error()->message());
        return CleanProductReview{std::move(session),std::move(result),permissions,
            std::move(*checkpoint.value())};
    }
    [[nodiscard]] core::Status apply_for_qualification(ProjectSessionViewModel& projectOwner,
        bool confirmed)const {
        const auto owners=result_->uses_ordinary_instance_scope()?capture_legacy_ordinary_scope(*session_):
            capture_canonical_live_registry_scope(session_->capture);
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
