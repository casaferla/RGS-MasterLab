#pragma once
#include <rgsml/project/project_document.hpp>
#include <rgsml/platform/windows/windows_resource_reader.hpp>
#include <algorithm>

namespace rgsml::app::internal {
// Shared read-only locator resolution for ordinary and Restore Project
// preflight. Preserve first-supported-hint semantics; this is not proof
// of audio content or authorization to mutate a live source.
[[nodiscard]] inline core::Result<core::ResourceReference> project_external_reference(
    const project::ProjectDocument& document,core::Uuid id)
{
    using Out=core::Result<core::ResourceReference>;
    const auto resource=std::find_if(document.resources.begin(),document.resources.end(),
        [id](const project::Resource& item){return item.resourceId==id;});
    if(resource==document.resources.end())return Out::failure(core::Error{
        core::ErrorCode::InvalidArgument,"Project operation requires a local .rgsml path",{{"field","resourceId"}}});
    const auto hint=std::find_if(resource->locatorHints.begin(),resource->locatorHints.end(),
        [](const project::LocatorHint& item){
            return item.providerId==platform::windows::WindowsResourceReader::provider_id();
        });
    if(hint==resource->locatorHints.end())return Out::failure(core::Error{
        core::ErrorCode::UnsupportedOperation,"No supported Windows local-file locator",{{"field","locatorHints"}}});
    return platform::windows::WindowsResourceReader::make_read_reference(hint->locator,hint->displayName);
}
} // namespace rgsml::app::internal
