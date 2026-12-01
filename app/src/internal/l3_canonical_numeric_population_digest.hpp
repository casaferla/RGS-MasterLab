#pragma once
#include "l3_m08_frozen_targeted_population.hpp"
#include "l3_m10_exact_native_graph_content.hpp"
#include <rgsml/core/sha256.hpp>
#include <bit>

namespace rgsml::app::l3_automatch::canonical {
// Cross-process comparison only. Owner/generation/graph identity is NOT
// claimed equal; compare numerical P/G/F values, selectors and support
// of every configured component rather than just aggregate Jtarget.
[[nodiscard]] inline std::string numerical_population_digest(
    const std::vector<m08_frozen::AuthenticatedPairSlot>& population) {
    using namespace m10_frozen::p2_cache_detail;
    m10_frozen::ExactCacheBytes bytes;
    const auto number=[&](double v){append_exact_field(bytes,std::to_string(std::bit_cast<std::uint64_t>(v)));};
    const auto optional_number=[&](const std::optional<double>& v){
        bytes.push_back(v?1U:0U);if(v)number(*v);
    };
    const auto optional_count=[&](const std::optional<std::uint64_t>& v){
        bytes.push_back(v?1U:0U);if(v)append_exact_field(bytes,std::to_string(*v));
    };
    append_exact_field(bytes,"rgsml.l3.canonical.numeric-population/1");
    append_exact_field(bytes,std::to_string(population.size()));
    for(const auto& slot:population) {
        append_exact_field(bytes,slot.binding_id);append_exact_field(bytes,slot.source_feature_id);
        bytes.push_back(slot.feature_authority_attested?1U:0U);
        append_exact_field(bytes,std::to_string(slot.configured.size()));
        for(const auto& c:slot.configured) {
            bytes.push_back(c.current_valid?1U:0U);bytes.push_back(c.candidate_required?1U:0U);
            number(c.paired_native_support);
            optional_number(c.prepared.z);bytes.push_back(static_cast<std::uint8_t>(c.prepared.endpoint));
            optional_number(c.reference.z);bytes.push_back(static_cast<std::uint8_t>(c.reference.endpoint));
            optional_number(c.current_candidate_z);
            optional_number(c.candidate_native.value);
            bytes.push_back(static_cast<std::uint8_t>(c.candidate_native.endpoint));
            optional_count(c.candidate_native.valid_count);optional_count(c.candidate_native.configured_count);
            append_exact_field(bytes,c.candidate_native.selector);
        }
    }
    return core::sha256_hex(std::as_bytes(std::span{bytes}));
}
} // namespace rgsml::app::l3_automatch::canonical
