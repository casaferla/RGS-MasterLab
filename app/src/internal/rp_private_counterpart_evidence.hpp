#pragma once
#include "rp_private_matched_impulse_study.hpp"
#include <cmath>

namespace rgsml::app::internal {
// AH-C3 counterpart intake: the only entry for independent evidence on a
// real track. The caller supplies an exact aligned counterpart, its
// independently bound causal scope and a live independent admission.
// This layer validates binding/geometry/scope, derives Declick/Decrackle
// evidence through RpPrivateMatchedImpulseStudy and refuses conservatively
// with a typed reason. It issues no grant, detector, threshold, order or
// productive publication; unsupported families never enter here, HOLD and
// O2-P1 are untouched and first listening stays NOT AUTHORIZED. Neither
// PCM is modified: views are borrowed and digests re-verified on intake
// and on benefit verification, so traceability is digest-bound.
class RpPrivateCounterpartEvidence final {
public:
    using Record=RpPrivateMatchedImpulseStudy::Record;
    using Domain=RpPrivateMatchedImpulseStudy::Domain;
    using Parameters=RpPrivateMatchedImpulseStudy::Parameters;
    using Binding=RpPrivateMatchedImpulseStudy::Binding;
    enum class Refusal {none,cancelled,admission_absent,identical_counterpart,
        digest_mismatch,geometry_mismatch,scope_invalid,domain_invalid,
        parameters_invalid,derivation_refused,benefit_not_demonstrated};
    struct Intake final {
        Binding binding;
        std::vector<Record> independently_bound_scope;
        std::vector<Domain> domains;
        Parameters parameters;
    };
    struct Trace final {
        RpNativePcmDigest predecessor,reference;
        RpPrivateImpulseMode mode;
        std::size_t scope_records,derived_records,domains;
    };
    struct Outcome;
    [[nodiscard]] static Outcome acquire(
        const audio::AudioBufferView& predecessor,const audio::AudioBufferView& reference,
        Intake intake,std::size_t sampleCap,std::size_t recordCap,
        const std::atomic<bool>* cancel=nullptr);
    [[nodiscard]] std::shared_ptr<const RpPrivateImpulseStudy> study()const noexcept{
        return evidence_.study();}
    [[nodiscard]] const Trace& trace()const noexcept{return trace_;}
    [[nodiscard]] bool matches_input(const RpPrivateImpulseInput& input)const noexcept{
        return evidence_.matches_input(input);}
    // Benefit must be demonstrated against the same digest-bound
    // counterpart; anything else is a conservative refusal, never an offer.
    [[nodiscard]] std::optional<dsp::internal::MatchedImpulseBenefit> verify_benefit(
        const RpPrivateImpulseResult& result,const audio::AudioBufferView& reference,
        std::size_t sampleCap,std::size_t recordCap,
        const std::atomic<bool>* cancel=nullptr)const{
        if(rp_native_view_digest(reference,cancel)!=
               std::optional<RpNativePcmDigest>{trace_.reference})return {};
        auto benefit=evidence_.verify(result,reference,sampleCap,recordCap,cancel);
        return benefit&&benefit->improved&&benefit->changed?benefit:std::nullopt;
    }
private:
    RpPrivateMatchedImpulseStudy evidence_;
    Trace trace_;
    RpPrivateCounterpartEvidence(RpPrivateMatchedImpulseStudy evidence,Trace trace)
        :evidence_(std::move(evidence)),trace_(trace){}
    static bool stopped(const std::atomic<bool>* c)noexcept{
        return c&&c->load(std::memory_order_acquire);}
    template<typename Item>
    static bool ordered(const std::vector<Item>& items,std::size_t channels,
        std::int64_t frames,std::size_t cap,const std::atomic<bool>* cancel){
        if(items.empty()||items.size()>cap)return false;
        for(std::size_t i=0;i<items.size();++i){
            if(stopped(cancel))return false;
            const auto& item=items[i];
            if(item.channel>=channels||item.begin<0||item.begin>=item.end||
               item.end>frames)return false;
            if(i){
                const auto& prev=items[i-1];
                if(item.channel<prev.channel||
                   (item.channel==prev.channel&&item.begin<prev.end))return false;
            }
        }
        return !stopped(cancel);
    }
};
// Defined after the enclosing class is complete: std::optional requires a
// complete type under MSVC (CI 665 C2139/C2079/C2338).
struct RpPrivateCounterpartEvidence::Outcome final {
    std::optional<RpPrivateCounterpartEvidence> evidence;
    Refusal refusal{Refusal::derivation_refused};
    [[nodiscard]] explicit operator bool()const noexcept{return evidence.has_value();}
};
inline RpPrivateCounterpartEvidence::Outcome RpPrivateCounterpartEvidence::acquire(
    const audio::AudioBufferView& predecessor,const audio::AudioBufferView& reference,
    Intake intake,std::size_t sampleCap,std::size_t recordCap,
    const std::atomic<bool>* cancel){
    const auto refuse=[](Refusal r){return Outcome{{},r};};
    if(stopped(cancel))return refuse(Refusal::cancelled);
    if(intake.binding.independent_admission.expired())
        return refuse(Refusal::admission_absent);
    if(intake.binding.predecessor==intake.binding.reference)
        return refuse(Refusal::identical_counterpart);
    const auto channels=predecessor.format().channel_count();
    const auto frames=predecessor.frame_count().value();
    if((channels!=1U&&channels!=2U)||frames<=0||!sampleCap||!recordCap||
       static_cast<std::uint64_t>(frames)>sampleCap/channels||
       predecessor.format()!=reference.format()||
       predecessor.absolute_range()!=reference.absolute_range()||
       predecessor.absolute_start_frame().value()!=0||
       predecessor.timebase().frame_domain_id()!=audio::FrameDomainId::SOURCE_PROCESSING_RATE||
       reference.timebase().frame_domain_id()!=audio::FrameDomainId::SOURCE_PROCESSING_RATE)
        return refuse(Refusal::geometry_mismatch);
    if(rp_native_view_digest(predecessor,cancel)!=
           std::optional<RpNativePcmDigest>{intake.binding.predecessor}||
       rp_native_view_digest(reference,cancel)!=
           std::optional<RpNativePcmDigest>{intake.binding.reference})
        return refuse(stopped(cancel)?Refusal::cancelled:Refusal::digest_mismatch);
    if(!ordered(intake.independently_bound_scope,channels,frames,recordCap,cancel))
        return refuse(stopped(cancel)?Refusal::cancelled:Refusal::scope_invalid);
    if(!ordered(intake.domains,channels,frames,recordCap,cancel))
        return refuse(stopped(cancel)?Refusal::cancelled:Refusal::domain_invalid);
    const auto& p=intake.parameters;
    if(p.order<1||p.min_training_rows<p.order||p.min_flank<p.order||
       p.max_record<1||p.max_component<p.max_record||p.order>=frames||
       p.max_component>frames||!std::isfinite(p.ridge_relative)||
       p.ridge_relative<=0.||!std::isfinite(p.rcond)||p.rcond<=0.||p.rcond>=1.||
       !p.sweep_budget||!p.matrix_element_cap)
        return refuse(Refusal::parameters_invalid);
    // Declick is singleton-record, Decrackle multi-sample; both are the
    // only supported modes and each record must fit the declared cap.
    for(const auto& record:intake.independently_bound_scope)
        if(record.end-record.begin>p.max_component)
            return refuse(Refusal::scope_invalid);
    const auto scopeCount=intake.independently_bound_scope.size();
    const auto domainCount=intake.domains.size();
    auto derived=RpPrivateMatchedImpulseStudy::derive(predecessor,reference,
        intake.binding,intake.independently_bound_scope,
        std::move(intake.domains),intake.parameters,sampleCap,recordCap,cancel);
    if(!derived)return refuse(stopped(cancel)?Refusal::cancelled
        :intake.binding.independent_admission.expired()
            ?Refusal::admission_absent:Refusal::derivation_refused);
    Trace trace{intake.binding.predecessor,intake.binding.reference,
        derived->study()->mode(),scopeCount,derived->study()->records.size(),domainCount};
    return Outcome{RpPrivateCounterpartEvidence{std::move(*derived),trace},Refusal::none};
}
}
