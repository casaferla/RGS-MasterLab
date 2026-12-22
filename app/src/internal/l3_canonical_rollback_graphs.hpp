#pragma once
#include "l3_canonical_transition_graphs.hpp"
#include <limits>

namespace rgsml::app::l3_automatch::canonical {
// Rollback preparation is not a live undo command. Never resurrect an
// earlier revision after an observable publication, even for equal PCM.
struct RollbackGraphs final {
    std::shared_ptr<const dsp::ModuleRegistry> registry;
    dsp::ProcessingChain ordinary,linked;
    std::vector<dsp::ModuleExecutionBinding> ordinary_bindings,linked_bindings;
    [[nodiscard]] constexpr bool authorizes_rollback()const noexcept{return false;}
};
[[nodiscard]] inline std::optional<RollbackGraphs> prepare_rollback_graphs(
    const TransitionGraphs& transaction,const dsp::ProcessingChain& ordinary,
    std::span<const dsp::ModuleExecutionBinding> ordinary_bindings,
    const dsp::ProcessingChain& linked,std::span<const dsp::ModuleExecutionBinding> linked_bindings) {
    if(!transaction.after_matches(ordinary,ordinary_bindings,linked,linked_bindings))return {};
    const auto& before=transaction.preview().rollback_ordinary();
    const auto& legacy=transaction.preview().legacy();
    const auto maximum=(std::numeric_limits<std::uint64_t>::max)();
    const bool restores_linked=!legacy.previous.instances().empty();
    if(ordinary.revision()==maximum||(restores_linked&&linked.revision()==maximum))return {};
    const auto old_ordinary=before.chain.instances(),old_linked=legacy.previous.instances();
    auto a=dsp::ProcessingChain::restore(*before.registry,ordinary.context(),ordinary.revision()+1U,
        {old_ordinary.begin(),old_ordinary.end()});
    auto b=dsp::ProcessingChain::restore(*before.registry,linked.context(),
        linked.revision()+(restores_linked?1U:0U),{old_linked.begin(),old_linked.end()});
    if(!a||!b)return {};
    return RollbackGraphs{before.registry,std::move(*a.value()),std::move(*b.value()),
        before.bindings,legacy.previous_bindings};
}
} // namespace rgsml::app::l3_automatch::canonical
