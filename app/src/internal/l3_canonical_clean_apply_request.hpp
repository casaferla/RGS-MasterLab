#pragma once
#include "l3_canonical_clean_session_checkpoint.hpp"

namespace rgsml::app::l3_automatch::canonical {
// Borrowed synchronous owner command. The confirmation expresses the
// caller's explicit choice, NOT the physical writer or M13 authority.
// All values are checked again against the captured transaction.
struct CleanApplyRequest final {
    const CleanSessionCheckpoint& checkpoint;
    const m10_frozen::P2NativeProductWorkerScope& owners;
    const m11_frozen::NativeFixedPopulation& fixed;
    const std::string& generation;
    const m08_frozen::AmountConfig& amount;
    const std::array<bool,4>& requested;
    double ceiling;
    const SeedPermissions& permissions;
    bool explicitly_confirmed{};
};
} // namespace rgsml::app::l3_automatch::canonical
