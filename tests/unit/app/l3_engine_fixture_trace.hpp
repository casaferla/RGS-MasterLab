#pragma once
#include "internal/l3_canonical_native_search_experiment.hpp"
#include "internal/l3_canonical_numeric_population_digest.hpp"
#include <QDebug>
#include <bit>
#include <string>

namespace rgsml::tests::engine_fixture_trace {
namespace can=rgsml::app::l3_automatch::canonical;
namespace m10=rgsml::app::l3_automatch::m10_frozen;
inline std::string digest(const m10::ExactCacheBytes& bytes) {
    return rgsml::core::sha256_hex(std::as_bytes(std::span{bytes}));
}
inline std::string number(const std::optional<double>& v) {
    return v?std::to_string(std::bit_cast<std::uint64_t>(*v)):"unavailable";
}
inline std::string observation(const std::optional<can::AttemptObservation>& value) {
    if(!value)return "unavailable";
    const auto& v=*value;
    std::string out=number(v.raw_target)+","+number(v.full_m16_peak)+","+
        number(v.independent_ceiling)+","+number(v.measured_l01_db);
    for(const auto& item:v.domain_target)out+=","+number(item);
    for(const auto& item:v.domain_proximity)out+=","+number(item);
    out+=","+std::to_string(v.peak_pass)+","+std::to_string(v.protected_pass)+","+
        std::to_string(v.stereo_required)+","+std::to_string(v.stereo_pass)+","+
        std::to_string(static_cast<unsigned>(v.peak_reason));
    return out;
}
// Exact deterministic fixture only. No UUID removal, no authority, no
// new renders; existing measured observations and actual final receipts.
[[nodiscard]] inline bool emit_witness(const can::Baseline& baseline,
    const std::vector<can::SeedStreamEntry>& stream,const can::NativeSearchExperiment& run) {
    if(!run.diagnostic_candidate_ready()||!run.search.refinement||!run.selected_candidate||
       !run.selected_evidence||!run.fresh||!run.total||!run.choice)return false;
    qInfo("PE4 exact fixture: begin baseline=%s attempts=%zu fresh=%zu",
        digest(baseline.graph_identity).c_str(),run.search.qualification_attempts,run.fresh_attempts);
    for(const auto& trial:run.search.screen.trials) {
        if(trial.stream_index>=stream.size()||!stream[trial.stream_index].candidate)return false;
        qInfo("PE4 exact fixture: seed index=%zu graph=%s measured=%d admissible=%d obs=%s",
            trial.stream_index,digest(stream[trial.stream_index].candidate->candidate_identity).c_str(),
            trial.measured?1:0,trial.admissible?1:0,observation(trial.observation).c_str());
    }
    const auto& ledger=run.search.refinement->ledger;
    if(!ledger.reconciled())return false;
    for(const auto& trial:ledger.attempts) {
        qInfo("PE4 exact fixture: idir pass=%u block=%u center=%s graph=%s measured=%d admissible=%d accepted=%d obs=%s",
            trial.pass_index,static_cast<unsigned>(trial.block),digest(trial.center_identity).c_str(),
            digest(trial.trial_identity).c_str(),trial.measured?1:0,trial.admissible?1:0,
            trial.accepted?1:0,observation(trial.observation).c_str());
    }
    qInfo("PE4 exact fixture: stop=%u passes=%u choice=%u graph=%s",
        static_cast<unsigned>(ledger.stop),ledger.passes,static_cast<unsigned>(*run.choice),
        digest(run.selected_candidate->candidate_identity).c_str());
    qInfo("PE4 exact fixture: selected ticket=%s population=%s raw=%s",
        run.selected_evidence->ticket.c_str(),can::numerical_population_digest(run.selected_evidence->native_population).c_str(),
        number(run.selected_evidence->target.j_target).c_str());
    qInfo("PE4 exact fixture: fresh ticket=%s population=%s pcm=%s",
        run.fresh->evidence().ticket.c_str(),can::numerical_population_digest(run.fresh->evidence().native_population).c_str(),
        run.fresh->evidence().fresh_pcm_sha256.c_str());
    qInfo("PE4 exact fixture: end");
    return true;
}
} // namespace rgsml::tests::engine_fixture_trace
