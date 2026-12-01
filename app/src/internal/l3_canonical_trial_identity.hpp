#pragma once
#include "l3_canonical_native_job.hpp"
#include <rgsml/core/sha256.hpp>
namespace rgsml::app::l3_automatch::canonical {
// Content-addressed diagnostic identity; no REF_LINKED cache reuse.
[[nodiscard]] inline std::optional<std::string> qualification_ticket(
    const NativeDraftJob& job,const m10_frozen::P2NativeProductWorkerScope& owners,
    const std::string& generation,const std::string& fixed_ticket) {
    if(generation.empty()||fixed_ticket.empty()||!job.still_current(owners))return {};
    m10_frozen::ExactCacheBytes bytes;
    using namespace m10_frozen::p2_cache_detail;
    append_exact_field(bytes,"rgsml.l3.canonical-native-qualification/1");
    append_exact_field(bytes,generation);append_exact_field(bytes,fixed_ticket);
    append_exact_field(bytes,std::to_string(owners.maximum_block_frames.value()));
    append_exact_byte_field(bytes,job.candidate().baseline_identity);
    append_exact_byte_field(bytes,job.candidate().candidate_identity);
    return fixed_ticket+"/canonical/"+core::sha256_hex(std::as_bytes(std::span{bytes}));
}
} // namespace rgsml::app::l3_automatch::canonical
