#pragma once
#include "rp_private_impulse_request.hpp"
#include "../../../dsp/src/internal/autoheal_matched_impulse.hpp"

namespace rgsml::app::internal {
// Evidence-bound Declick/Decrackle input adapter, not an authority provider.
// Caller must hold a separately verified exact aligned reference, rights,
// causal scope, dependency/fit policy and a live independent admission.
// The worker receives borrowed PCM while the caller retains both carriers.
// No reference audio crosses into Product state or creates a second engine.
class RpPrivateMatchedImpulseStudy final {
public:
    using Record=dsp::internal::ImpulseReferenceRecord;
    using Domain=dsp::internal::ImpulseReferenceDomain;
    using Parameters=dsp::internal::ImpulseReferenceParameters;
    struct Binding final {
        RpNativePcmDigest predecessor,reference;
        std::weak_ptr<const void> independent_admission;
    };
    [[nodiscard]] static std::optional<RpPrivateMatchedImpulseStudy> derive(
        const audio::AudioBufferView& predecessor,const audio::AudioBufferView& reference,
        Binding binding,std::span<const Record> independentlyBoundScope,
        std::vector<Domain> domains,Parameters params,std::size_t sampleCap,std::size_t recordCap,
        const std::atomic<bool>* cancel=nullptr){
        if(!bounded(predecessor,sampleCap)||!recordCap||independentlyBoundScope.size()>recordCap||
           domains.empty()||domains.size()>recordCap||!views_match(predecessor,reference,binding,cancel))return {};
        const auto b=planes(predecessor),a=planes(reference);
        if(!b||!a)return {};
        const auto count=predecessor.format().channel_count();
        auto records=dsp::internal::matched_impulse_records(
            std::span<const std::span<const double>>(*b).first(count),
            std::span<const std::span<const double>>(*a).first(count),
            independentlyBoundScope,sampleCap,recordCap,cancel);
        if(!records||binding.independent_admission.expired())return {};
        try{
            std::vector<std::uint8_t> selected(records->size(),1U);
            auto study=std::make_shared<const RpPrivateImpulseStudy>(RpPrivateImpulseStudy{
                std::move(*records),std::move(domains),std::move(selected),params});
            const auto& p=study->parameters;
            const auto geometry=dsp::internal::impulse_reference_components(
                predecessor.frame_count().value(),count,study->records,study->domains,study->selected,
                p.order,p.min_flank,p.max_record,p.max_component,p.singleton_record);
            if(!geometry||geometry->empty()||stopped(cancel)||binding.independent_admission.expired())return {};
            return RpPrivateMatchedImpulseStudy{std::move(binding),std::move(study)};
        }catch(...){return {};}
    }
    [[nodiscard]] std::shared_ptr<const RpPrivateImpulseStudy> study()const noexcept{return study_;}
    [[nodiscard]] const Binding& binding()const noexcept{return binding_;}
    // Required on actual native render before an evidence-bound offer.
    // The existing typed stage authority and local risk/impact decision
    // are still required. This result never issues a grant or changes PCM.
    [[nodiscard]] std::optional<dsp::internal::MatchedImpulseBenefit> verify(
        const RpPrivateImpulseResult& result,const audio::AudioBufferView& reference,
        std::size_t sampleCap,std::size_t recordCap,const std::atomic<bool>* cancel=nullptr)const{
        const auto& input=result.input();
        if(!matches_input(input)||!result.candidate()||stopped(cancel)||
           !recordCap||study_->records.size()>recordCap)return {};
        const auto predecessor=input.predecessor->view(),candidate=result.candidate()->view();
        if(!bounded(predecessor,sampleCap)||!views_match(predecessor,reference,binding_,cancel)||
           !same_geometry(predecessor,candidate)||
           rp_native_view_digest(candidate,cancel)!=std::optional<RpNativePcmDigest>{result.digest()})return {};
        const auto b=planes(predecessor),a=planes(reference),c=planes(candidate);
        if(!b||!a||!c)return {};
        const auto count=predecessor.format().channel_count();
        auto benefit=dsp::internal::matched_impulse_benefit(
            std::span<const std::span<const double>>(*b).first(count),
            std::span<const std::span<const double>>(*a).first(count),
            std::span<const std::span<const double>>(*c).first(count),
            study_->records,sampleCap,recordCap,cancel);
        return benefit&&matches_input(input)&&!stopped(cancel)?benefit:std::nullopt;
    }
    [[nodiscard]] bool matches_input(const RpPrivateImpulseInput& input)const noexcept{
        if(binding_.independent_admission.expired()||input.prefix_generation.expired()||
           !input.predecessor||!input.study||!input.plan||
           (input.ordinal==0U)!=input.root_first_stage||
           !input.plan->at(input.ordinal)||!RpPrivateSerialPlan::same_intent(*input.plan->at(input.ordinal),input.intent)||
           input.digest!=binding_.predecessor||
           input.study->mode()!=study_->mode()||input.study->records.size()!=study_->records.size()||
           input.study->domains.size()!=study_->domains.size()||input.study->selected!=study_->selected)return false;
        const auto same=[](const auto& a,const auto& b){
            return a.channel==b.channel&&a.begin==b.begin&&a.end==b.end;
        };
        for(std::size_t i=0;i<study_->records.size();++i)
            if(!same(input.study->records[i],study_->records[i]))return false;
        for(std::size_t i=0;i<study_->domains.size();++i)
            if(!same(input.study->domains[i],study_->domains[i]))return false;
        const auto& a=input.study->parameters;const auto& b=study_->parameters;
        return a.order==b.order&&a.min_training_rows==b.min_training_rows&&
            a.min_flank==b.min_flank&&a.max_record==b.max_record&&a.max_component==b.max_component&&
            a.ridge_relative==b.ridge_relative&&a.rcond==b.rcond&&a.matrix_element_cap==b.matrix_element_cap&&
            a.sweep_budget==b.sweep_budget&&a.singleton_record==b.singleton_record;
    }
private:
    Binding binding_;
    std::shared_ptr<const RpPrivateImpulseStudy> study_;
    RpPrivateMatchedImpulseStudy(Binding binding,std::shared_ptr<const RpPrivateImpulseStudy> study)
        :binding_(std::move(binding)),study_(std::move(study)){}
    static bool stopped(const std::atomic<bool>* c)noexcept{
        return c&&c->load(std::memory_order_acquire);
    }
    static bool bounded(const audio::AudioBufferView& v,std::size_t cap)noexcept{
        const auto count=v.format().channel_count();
        const auto frames=v.frame_count().value();
        return (count==1U||count==2U)&&frames>0&&static_cast<std::uint64_t>(frames)<=cap/count;
    }
    static bool same_geometry(const audio::AudioBufferView& a,const audio::AudioBufferView& b){
        return a.format()==b.format()&&a.absolute_range()==b.absolute_range()&&
            a.absolute_start_frame().value()==0&&
            a.timebase().frame_domain_id()==audio::FrameDomainId::SOURCE_PROCESSING_RATE&&
            b.timebase().frame_domain_id()==audio::FrameDomainId::SOURCE_PROCESSING_RATE;
    }
    static bool views_match(const audio::AudioBufferView& predecessor,const audio::AudioBufferView& reference,
        const Binding& binding,const std::atomic<bool>* cancel){
        return !stopped(cancel)&&!binding.independent_admission.expired()&&
            binding.predecessor!=binding.reference&&same_geometry(predecessor,reference)&&
            rp_native_view_digest(predecessor,cancel)==std::optional<RpNativePcmDigest>{binding.predecessor}&&
            rp_native_view_digest(reference,cancel)==std::optional<RpNativePcmDigest>{binding.reference}&&
            !binding.independent_admission.expired()&&!stopped(cancel);
    }
    static std::optional<std::array<std::span<const double>,2>> planes(const audio::AudioBufferView& view){
        std::array<std::span<const double>,2> out{};
        const auto count=view.format().channel_count();
        if(count!=1&&count!=2)return {};
        for(std::size_t ch=0;ch<count;++ch){
            const auto pcm=view.channel(ch);if(!pcm)return {};
            out[ch]=*pcm.value();
        }
        return out;
    }
};
}
