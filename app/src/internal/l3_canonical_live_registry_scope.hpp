#pragma once
#include "l3_native_qt_search_capture.hpp"
#include "l3_canonical_baseline.hpp"
#include "l3_ordinary_primary_project_identity.hpp"

namespace rgsml::app::l3_automatch::canonical {
// For canonical-only search the actual immutable MANUAL registry is
// the execution authority. No REF_LINKED factory expansion is needed.
// Keep the original legacy scope unchanged and refuse incomplete live
// inventories rather than substituting another registry at Apply.
[[nodiscard]] inline std::optional<m10_frozen::P2NativeProductWorkerScope>
capture_canonical_live_registry_scope(const NativeQtSearchCapture& captured,
    const OrdinaryPrimaryIdentity* primary=nullptr) {
    auto owners=captured.current.native_worker_scope();
    if(!captured.current.live_registry||!owners.current_prepared||
       !owners.current_owner.populated()||!captured.current.job.fixed_only()||
       owners.frozen_registry!=captured.current.live_registry||
       !owners.current_qt_product_epoch_and_m09_m11_attested)return {};
    const auto baseline=primary?capture_additive_baseline(owners.frozen_registry,owners.frozen_manual,
        owners.frozen_manual_bindings,{primary->ids.gain,primary->ids.eq,primary->ids.dynamic_eq,
            primary->ids.transient,primary->ids.compressor,primary->ids.stereo,primary->ids.p2},primary->ids.native_mbeq):
        capture(owners.frozen_registry,owners.frozen_manual,owners.frozen_manual_bindings);
    if(!baseline)return {};
    for(std::size_t i=0;i<baseline->chain.instances().size();++i)
        if(!owners.frozen_registry->create_module(baseline->chain.instances()[i].module_type_id(),
            baseline->bindings[i].parameters))return {};
    return owners;
}
} // namespace rgsml::app::l3_automatch::canonical
