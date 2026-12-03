#pragma once
#include "l3_canonical_apply_preview.hpp"

namespace rgsml::app::l3_automatch::canonical {
// Immutable two-segment comparison. Never authorize publication of one
// segment without the other; revision is part of each exact identity.
class TransitionGraphs final {
public:
    [[nodiscard]] static std::optional<TransitionGraphs> capture(const ApplyPreview& preview) {
        const auto& base=preview.rollback_ordinary();
        const auto& next=preview.ordinary();
        const auto& legacy=preview.legacy();
        if(!base.registry||base.registry!=legacy.registry||
           !(preview.expanded()?reconstruct_ordinary_additions(base.registry,base.chain,base.bindings,next.chain,next.bindings).has_value():
               exact_draft_current(base,next,base.chain,base.bindings))||
           !legacy.matches(legacy.previous,legacy.previous_bindings)||
           !legacy.proposed.instances().empty())return {};
        // Stable ordinary identities cannot also be retired legacy IDs.
        for(const auto& ordinary:base.chain.instances())
            for(const auto& linked:legacy.previous.instances())
                if(ordinary.instance_id()==linked.instance_id())return {};
        const auto empty=m10_frozen::exact_native_graph_content(legacy.proposed,{},*base.registry);
        if(!empty||*empty!=legacy.proposed_identity)return {};
        return TransitionGraphs{preview};
    }
    [[nodiscard]] bool before_matches(const dsp::ProcessingChain& ordinary,
        std::span<const dsp::ModuleExecutionBinding> ordinary_bindings,
        const dsp::ProcessingChain& linked,std::span<const dsp::ModuleExecutionBinding> linked_bindings)const {
        return preview_.rollback_ordinary().matches(ordinary,ordinary_bindings)&&
            preview_.legacy().matches(linked,linked_bindings);
    }
    [[nodiscard]] bool after_matches(const dsp::ProcessingChain& ordinary,
        std::span<const dsp::ModuleExecutionBinding> ordinary_bindings,
        const dsp::ProcessingChain& linked,std::span<const dsp::ModuleExecutionBinding> linked_bindings)const {
        const auto& next=preview_.ordinary();
        const auto a=m10_frozen::exact_native_graph_content(ordinary,ordinary_bindings,*next.registry);
        const auto b=m10_frozen::exact_native_graph_content(linked,linked_bindings,*next.registry);
        return a&&b&&*a==next.candidate_identity&&*b==preview_.legacy().proposed_identity;
    }
    [[nodiscard]] const ApplyPreview& preview()const noexcept{return preview_;}
    [[nodiscard]] constexpr bool authorizes_apply()const noexcept{return false;}
private:
    explicit TransitionGraphs(ApplyPreview preview):preview_(std::move(preview)){}
    ApplyPreview preview_;
};
} // namespace rgsml::app::l3_automatch::canonical
