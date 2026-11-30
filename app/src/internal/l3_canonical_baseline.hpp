#pragma once
#include "l3_canonical_inventory.hpp"
#include "l3_m10_exact_native_graph_content.hpp"
#include <memory>
namespace rgsml::app::l3_automatch::canonical {
struct Baseline final {
    // Shared registry outlives ProcessingChain's non-owning registry.
    std::shared_ptr<const dsp::ModuleRegistry> registry;
    dsp::ProcessingChain chain;
    std::vector<dsp::ModuleExecutionBinding> bindings;
    m10_frozen::ExactCacheBytes graph_identity;
    Inventory inventory;
    [[nodiscard]] bool matches(const dsp::ProcessingChain& current,
        std::span<const dsp::ModuleExecutionBinding> current_bindings)const {
        if(!registry)return false;
        const auto exact=m10_frozen::exact_native_graph_content(current,current_bindings,*registry);
        return exact&&*exact==graph_identity;
    }
};
// No resource/epoch/owner attestation and no render permission.
[[nodiscard]] inline std::optional<Baseline> capture(
    std::shared_ptr<const dsp::ModuleRegistry> registry,const dsp::ProcessingChain& chain,
    std::span<const dsp::ModuleExecutionBinding> bindings) {
    if(!registry)return {};
    const auto inventory=inspect(chain,bindings);
    if(!inventory.complete())return {};
    const auto identity=m10_frozen::exact_native_graph_content(chain,bindings,*registry);
    if(!identity)return {};
    const auto nodes=chain.instances();
    auto copy=dsp::ProcessingChain::restore(*registry,chain.context(),chain.revision(),
        {nodes.begin(),nodes.end()});
    if(!copy)return {};
    return Baseline{std::move(registry),std::move(*copy.value()),
        {bindings.begin(),bindings.end()},*identity,inventory};
}
} // namespace rgsml::app::l3_automatch::canonical
