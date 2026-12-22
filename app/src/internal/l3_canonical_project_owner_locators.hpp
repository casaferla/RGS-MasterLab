#pragma once
#include "l3_canonical_project_graph_lookup.hpp"
#include "l3_product_offline_trial_job.hpp"

namespace rgsml::app::l3_automatch::canonical {
// Locator consistency is an additional rejection gate, never proof of
// the current PCM or a replacement for the Product's authoritative stamp.
[[nodiscard]] inline bool project_owner_locators_match(
    const project::ProjectDocument& doc,const OfflineProductOwnerStamp& stamp) {
    if(!stamp.populated()||doc.projectId.is_nil()||doc.sourceResourceId.is_nil()||
       !doc.references.activeReferenceId||doc.references.activeReferenceId->is_nil())return false;
    const project::Reference* selected=nullptr;
    for(const auto& ref:doc.references.items) {
        if(ref.referenceId!=*doc.references.activeReferenceId)continue;
        if(selected)return false;
        selected=&ref;
    }
    if(!selected||selected->resourceId.is_nil()||selected->resourceId==doc.sourceResourceId)return false;
    const project::Resource* source=nullptr;
    const project::Resource* reference=nullptr;
    for(const auto& resource:doc.resources) {
        if(resource.resourceId==doc.sourceResourceId) {
            if(source)return false;
            source=&resource;
        }
        if(resource.resourceId==selected->resourceId) {
            if(reference)return false;
            reference=&resource;
        }
    }
    const auto matches=[](const project::Resource* resource,const std::string& provider,const std::string& locator) {
        return resource&&std::any_of(resource->locatorHints.begin(),resource->locatorHints.end(),
            [&](const project::LocatorHint& hint){return hint.providerId==provider&&hint.locator==locator;});
    };
    return matches(source,stamp.source_provider_id,stamp.source_locator)&&
           matches(reference,stamp.reference_provider_id,stamp.reference_locator);
}
} // namespace rgsml::app::l3_automatch::canonical
