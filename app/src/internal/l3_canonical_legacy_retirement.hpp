#pragma once
#include "l3_canonical_baseline.hpp"
#include <limits>
namespace rgsml::app::l3_automatch::canonical {
// A pure transition proposal. A nonempty REF_LINKED graph may not be
// silently cleared just because the ordinary graph is qualified.
struct LegacyRetirement final {
    std::shared_ptr<const dsp::ModuleRegistry> registry;
    dsp::ProcessingChain previous,proposed;
    std::vector<dsp::ModuleExecutionBinding> previous_bindings;
    m10_frozen::ExactCacheBytes previous_identity,proposed_identity;
    [[nodiscard]] bool matches(const dsp::ProcessingChain& live,
        std::span<const dsp::ModuleExecutionBinding> bindings)const {
        if(!registry)return false;
        const auto exact=m10_frozen::exact_native_graph_content(live,bindings,*registry);
        return exact&&*exact==previous_identity;
    }
    [[nodiscard]] constexpr bool authorizes_apply()const noexcept{return false;}
};
[[nodiscard]] inline std::optional<LegacyRetirement> stage_legacy_retirement(
    std::shared_ptr<const dsp::ModuleRegistry> registry,const dsp::ProcessingChain& linked,
    std::span<const dsp::ModuleExecutionBinding> bindings,bool explicitly_allow_retirement) {
    if(!registry||linked.context()!=dsp::ProcessingChainContext{
        dsp::ProcessingStage::MASTER,dsp::ChainSegment::REF_LINKED}||
       linked.instances().size()!=bindings.size()||
       (!linked.instances().empty()&&!explicitly_allow_retirement))return {};
    const auto nodes=linked.instances();
    for(std::size_t i=0;i<nodes.size();++i) {
        const auto& node=nodes[i];
        if(node.owner()!=dsp::ModuleOwner::REFERENCE_MATCH||node.provenance()!=dsp::ModuleProvenance::REFERENCE_MATCH||
           node.link_state()!=dsp::ModuleLinkState::REF_LINKED||!binding_matches_instance(node,bindings[i]))return {};
    }
    const auto prior=m10_frozen::exact_native_graph_content(linked,bindings,*registry);
    if(!prior||(!nodes.empty()&&linked.revision()==(std::numeric_limits<std::uint64_t>::max)()))return {};
    auto snapshot=dsp::ProcessingChain::restore(*registry,linked.context(),linked.revision(),{nodes.begin(),nodes.end()});
    auto empty=dsp::ProcessingChain::restore(*registry,linked.context(),linked.revision()+(nodes.empty()?0U:1U),{});
    if(!snapshot||!empty)return {};
    const auto proposed=m10_frozen::exact_native_graph_content(*empty.value(),{},*registry);
    if(!proposed)return {};
    return LegacyRetirement{std::move(registry),std::move(*snapshot.value()),std::move(*empty.value()),
        {bindings.begin(),bindings.end()},*prior,*proposed};
}
} // namespace rgsml::app::l3_automatch::canonical
