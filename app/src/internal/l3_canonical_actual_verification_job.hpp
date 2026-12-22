#pragma once
#include "l3_canonical_actual_product_numerical.hpp"
#include "l3_native_qt_product_session.hpp"
#include <chrono>

namespace rgsml::app::l3_automatch::canonical {
// Owned worker input. The original captured session is historical
// search authority, not a claim that its mutation epoch is still live.
// No QObject is accessed by execute(); the Qt owner must admit readback
// both before dispatch and after completion.
class ActualProductVerificationJob final {
public:
    [[nodiscard]] static std::optional<ActualProductVerificationJob> create(
        const ActualProductReadback& readback,
        std::shared_ptr<const NativeQtProductSession> search,
        std::shared_ptr<const m11_frozen::NativeFixedPopulation> fixed,
        const NativeDraftQualification& accepted) {
        if(!search||!fixed)return {};
        const auto owners=search->capture.current.native_worker_scope();
        const auto& policy=search->policy;
        const auto& preview=readback.transaction().typed().graphs().preview();
        const auto context=qualification_context(owners,*fixed,policy.exact_generation,
            policy.amount,policy.requested,policy.independent_ceiling_db_tp);
        const auto candidateJob=NativeDraftJob::recreate(preview.rollback_ordinary(),preview.ordinary(),owners);
        const auto expected=candidateJob?qualification_ticket(*candidateJob,owners,policy.exact_generation,
            fixed->exact_fixed_ticket):std::nullopt;
        if(!expected||accepted.ticket!=*expected||!context||!accepted.context||!accepted.context->matches(*context)||
           !preview.render_owner_matches(owners)||accepted.pass!=QualificationPass::candidate||
           !accepted.admissible_diagnostic()||accepted.candidate_identity!=preview.ordinary().candidate_identity||
           !policy.file_based_lra_policy_attested||!policy.exact_current_endpoint_safety_attested||
           !readback.transaction().project().before_matches(search->baseline))return {};
        const auto owned=[](ProductNativeOnePassSpec spec) {
            spec.serial_timing=nullptr;spec.qualification_runtime=nullptr;
            spec.qualify_independent_analyzers=false;spec.candidate_activity.reset();
            return m13_frozen::M13OwnedNativeSpec::capture(std::move(spec));
        };
        auto prepared=owned(search->capture.common_spec.prepared);
        auto reference=owned(search->capture.common_spec.reference);
        if(!prepared||!reference)return {};
        return ActualProductVerificationJob{readback,std::move(search),std::move(fixed),accepted,
            std::move(*prepared),std::move(*reference)};
    }
    [[nodiscard]] std::optional<ActualProductNumericalEvidence> execute(
        const std::atomic<bool>* cancellation=nullptr)const {
        if(cancellation&&cancellation->load(std::memory_order_acquire))return {};
        const auto& capture=search_->capture;
        const auto& policy=search_->policy;
        const auto owners=capture.current.native_worker_scope();
        // Still remeasure both originals from scratch, independent of the
        // search evidence. No reuse of a search-era observation or digest.
        OriginalPairQualification pair{policy.qualify_independent_original_pair&&
            policy.playback_admission&&policy.playback_admission->allows(),false,0,policy.playback_admission,
            policy.processing_profile?policy.processing_profile->requested():offline::ProcessingProfile::automatic};
        const auto started=std::chrono::steady_clock::now();
        const auto originals=measure_product_qt_original_pair_native_worker(capture.current,
            prepared_.borrow(),reference_.borrow(),capture.common_spec.common,
            policy.definitions.exact_density_floor,policy.file_based_lra_policy_attested,
            policy.file_based_lra_policy_attested,cancellation,&pair);
        if(!originals||(cancellation&&cancellation->load(std::memory_order_acquire)))return {};
        const auto actual_started=std::chrono::steady_clock::now();
        auto result=measure_actual_product(readback_,accepted_,owners,*originals.value(),*fixed_,
            prepared_.borrow(),policy.exact_generation,policy.amount,policy.requested,
            policy.independent_ceiling_db_tp,policy.file_based_lra_policy_attested,cancellation);
        if(result){
            result->original_pair_ms=std::chrono::duration_cast<std::chrono::milliseconds>(actual_started-started).count();
            result->actual_measurement_ms=std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-actual_started).count();
            result->original_pair_dedicated=pair.dedicated;
            result->original_pair_overlap_us=pair.overlap_us;
        }
        return result;
    }
    [[nodiscard]] const ActualProductReadback& readback()const noexcept{return readback_;}
    [[nodiscard]] constexpr bool authorizes_verified()const noexcept{return false;}
private:
    ActualProductVerificationJob(ActualProductReadback readback,
        std::shared_ptr<const NativeQtProductSession> search,
        std::shared_ptr<const m11_frozen::NativeFixedPopulation> fixed,
        NativeDraftQualification accepted,m13_frozen::M13OwnedNativeSpec prepared,
        m13_frozen::M13OwnedNativeSpec reference):
        readback_(std::move(readback)),search_(std::move(search)),fixed_(std::move(fixed)),
        accepted_(std::move(accepted)),prepared_(std::move(prepared)),reference_(std::move(reference)){}
    ActualProductReadback readback_;
    std::shared_ptr<const NativeQtProductSession> search_;
    std::shared_ptr<const m11_frozen::NativeFixedPopulation> fixed_;
    NativeDraftQualification accepted_;
    m13_frozen::M13OwnedNativeSpec prepared_,reference_;
};
} // namespace rgsml::app::l3_automatch::canonical
