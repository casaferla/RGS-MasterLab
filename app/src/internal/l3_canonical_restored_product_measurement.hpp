#pragma once
#include "l3_canonical_actual_product_numerical.hpp"
#include "l3_native_qt_product_session.hpp"

namespace rgsml::app::l3_automatch::canonical {
// A fresh, descriptive observation of a restored ordinary Product buffer.
// It is intentionally not an ActualProductNumericalEvidence or a new M13
// verification; Undo/Redo does not repeat the search or accept a candidate.
struct RestoredProductObservation final {
    core::RealizationId realization;
    std::uint64_t publication_epoch{};
    std::string ticket,pcm_sha256;
    m08_frozen::NativeProximityPopulationResult reporting;
    [[nodiscard]] constexpr bool authorizes_verified()const noexcept{return false;}
};

// Retain only the immutable search inputs and definition policy needed by
// the read-only worker. The caller must enforce the live history journal,
// source/reference identities and exact published PCM before and after it.
class RestoredProductMeasurementSource final {
public:
    [[nodiscard]] static std::optional<RestoredProductMeasurementSource> create(
        std::shared_ptr<const NativeQtProductSession> search,
        std::shared_ptr<const m11_frozen::NativeFixedPopulation> fixed) {
        if(!search||!fixed||!search->policy.file_based_lra_policy_attested||
           !search->policy.exact_current_endpoint_safety_attested||
           search->policy.exact_generation!=fixed->exact_m07_generation||
           fixed->exact_fixed_ticket.empty())return {};
        const auto owned=[](ProductNativeOnePassSpec spec){
            spec.serial_timing=nullptr;spec.qualification_runtime=nullptr;
            spec.qualify_independent_analyzers=false;spec.candidate_activity.reset();
            return m13_frozen::M13OwnedNativeSpec::capture(std::move(spec));
        };
        auto prepared=owned(search->capture.common_spec.prepared);
        auto reference=owned(search->capture.common_spec.reference);
        if(!prepared||!reference)return {};
        return RestoredProductMeasurementSource{std::move(search),std::move(fixed),
            std::move(*prepared),std::move(*reference)};
    }
    [[nodiscard]] bool originals_match(
        const std::shared_ptr<const render::RenderResult>& prepared,std::uint64_t reference_revision)const {
        return prepared&&prepared==search_->capture.current.source.prepared&&
            reference_revision==search_->capture.current.reference.selection_revision;
    }
    [[nodiscard]] std::optional<RestoredProductObservation> execute(
        const std::shared_ptr<const render::RenderResult>& actual,core::RealizationId realization,
        std::uint64_t publication_epoch,const std::atomic<bool>* cancellation=nullptr)const {
        const auto stopped=[&]{return cancellation&&cancellation->load(std::memory_order_acquire);};
        const auto& capture=search_->capture;
        const auto& policy=search_->policy;
        const auto owners=capture.current.native_worker_scope();
        if(stopped()||!actual||!realization.value||
           publication_epoch<=owners.current_owner.m18_owner_epoch)return {};
        const auto digest=rgsml::app::internal::native_pcm_sha256(actual->view()).toStdString();
        if(digest.size()!=64U||stopped())return {};
        // Fresh independent originals, not the previously accepted predictions.
        // Use the ordinary serial lane: history measurement creates no parallel
        // candidate or synthetic qualification workload.
        OriginalPairQualification pair{false,false,0,policy.playback_admission,
            policy.processing_profile?policy.processing_profile->requested():offline::ProcessingProfile::automatic};
        const auto originals=measure_product_qt_original_pair_native_worker(capture.current,
            prepared_.borrow(),reference_.borrow(),capture.common_spec.common,
            policy.definitions.exact_density_floor,policy.file_based_lra_policy_attested,
            policy.file_based_lra_policy_attested,cancellation,&pair);
        if(!originals||stopped())return {};
        const auto ticket=fixed_->exact_fixed_ticket+"/restored-product/"+
            std::to_string(publication_epoch)+"/"+std::to_string(realization.value)+"/"+digest;
        return with_actual_native_population<RestoredProductObservation>(*actual,owners,*originals.value(),
            *fixed_,prepared_.borrow(),policy.exact_generation,ticket,policy.file_based_lra_policy_attested,
            cancellation,[&](const auto&,const auto&,const auto& population)
                ->std::optional<RestoredProductObservation> {
            auto reporting=m08_frozen::measure_native_gold_proximity(population,{true,true,true,true},true);
            if(!reporting.canonical_population_current||stopped())return {};
            return RestoredProductObservation{realization,publication_epoch,ticket,digest,std::move(reporting)};
        });
    }
private:
    RestoredProductMeasurementSource(std::shared_ptr<const NativeQtProductSession> search,
        std::shared_ptr<const m11_frozen::NativeFixedPopulation> fixed,
        m13_frozen::M13OwnedNativeSpec prepared,m13_frozen::M13OwnedNativeSpec reference):
        search_(std::move(search)),fixed_(std::move(fixed)),prepared_(std::move(prepared)),reference_(std::move(reference)){}
    std::shared_ptr<const NativeQtProductSession> search_;
    std::shared_ptr<const m11_frozen::NativeFixedPopulation> fixed_;
    m13_frozen::M13OwnedNativeSpec prepared_,reference_;
};
} // namespace rgsml::app::l3_automatch::canonical
