#pragma once
#include "project_session_view_model.hpp"

namespace rgsml::app::l3_automatch {
enum class ProductRouteMode { legacy_research, canonical_preview, canonical_default };
enum class ProductSearchRoute { canonical, existing_legacy, refused };
// This only chooses a route. No worker, lease, automatic migration or
// permission to apply is granted by a route classification.
[[nodiscard]] constexpr ProductSearchRoute select_product_search_route(
    ProductRouteMode mode,ProjectSessionViewModel::M12CurrentMatchState linked,
    bool canonical_available) noexcept {
    using S=ProjectSessionViewModel::M12CurrentMatchState;
    using R=ProductSearchRoute;
    if(mode==ProductRouteMode::legacy_research)
        return linked==S::manual_transfer?R::refused:R::existing_legacy;
    if(linked==S::none&&canonical_available)return R::canonical;
    if(mode==ProductRouteMode::canonical_default&&
       (linked==S::active||linked==S::suspended))
        return R::existing_legacy; // exact historic owner only, never a new linked chain
    return R::refused;
}
} // namespace rgsml::app::l3_automatch
