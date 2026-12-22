#pragma once
#include "l3_canonical_project_transition_carriers.hpp"

namespace rgsml::app::l3_automatch::canonical {
struct ProjectGraphLookup final {
    std::size_t ordinary{};
    std::optional<std::size_t> linked;
};
// Do not infer the MANUAL owner merely from a matching module list.
// The actual pipeline must designate the unique ordinary MASTER chain.
[[nodiscard]] inline std::optional<ProjectGraphLookup> locate_project_graphs(
    const project::ProjectDocument& doc,core::Uuid manual_id,core::Uuid linked_id) {
    if(manual_id.is_nil()||linked_id.is_nil()||manual_id==linked_id||
       !doc.pipeline.masteringChainId||*doc.pipeline.masteringChainId!=manual_id)return {};
    std::optional<std::size_t> ordinary,linked;
    for(std::size_t i=0;i<doc.chains.size();++i) {
        const auto& chain=doc.chains[i];
        if(chain.stage=="MASTER"&&chain.segment=="MANUAL") {
            if(ordinary||chain.chainId!=manual_id)return {};
            ordinary=i;
        } else if(chain.stage=="MASTER"&&chain.segment=="REF_LINKED") {
            if(linked||chain.chainId!=linked_id)return {};
            linked=i;
        } else if(chain.segment=="REF_LINKED"||chain.chainId==manual_id||chain.chainId==linked_id)return {};
    }
    if(!ordinary)return {};
    return ProjectGraphLookup{*ordinary,linked};
}
} // namespace rgsml::app::l3_automatch::canonical
