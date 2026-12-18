#include "internal/l3_canonical_attempt_trace.hpp"
#include "internal/l3_canonical_gold_decomposition.hpp"
#include "internal/engine_v3/iso_loudness_projection.hpp"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <string>
#include <vector>

using namespace rgsml::app::l3_automatch::canonical;

#define CHECK(condition) do { \
    if (!(condition)) { \
        std::fprintf(stderr, "CHECK failed at line %d: %s\n", __LINE__, #condition); \
        std::abort(); \
    } \
} while (false)

int main() {
    CHECK(resolve_engine("V2.1",1U,EngineScope::qualification));
    CHECK(resolve_engine("V3",1U,EngineScope::qualification));
    CHECK(resolve_engine("V2.1+V3",1U,EngineScope::qualification));
    CHECK(!resolve_engine("V2.1",1U,EngineScope::product));
    CHECK(!resolve_engine("V3",2U,EngineScope::qualification));
    CHECK(uses_v2_seed_generation(EngineId::hybrid));
    const std::array<std::optional<double>,4> fixed_domains{1.0,2.0,0.5,4.0};
    const std::array<std::optional<double>,4> measured_domains{0.5,1.0,0.25,4.0};
    const auto tds=rgsml::app::l3_automatch::engine_v3::iso_tds_cost(
        fixed_domains,measured_domains);
    CHECK(tds&&*tds>0.0);
    CHECK(rgsml::app::l3_automatch::engine_v3::iso_level_within(-12.0,-12.049));
    CHECK(!rgsml::app::l3_automatch::engine_v3::iso_level_within(-12.0,-12.051));
    const auto projected=rgsml::app::l3_automatch::engine_v3::iso_project_gain(
        {0.0,0.5},{1.0,2.0},{1,1},0,-12.0,-12.0);
    CHECK(projected&&projected->size()==2U&&(*projected)[0]==-1.0&&(*projected)[1]==0.5);
    CHECK(!rgsml::app::l3_automatch::engine_v3::iso_project_gain(
        {0.0,0.5},{1e-8,2.0},{1,1},0,-12.0,-12.0));

    rgsml::app::l3_automatch::m10_frozen::ExactCacheBytes parent{1U};
    rgsml::app::l3_automatch::m10_frozen::ExactCacheBytes candidate_a{2U};
    rgsml::app::l3_automatch::m10_frozen::ExactCacheBytes candidate_b{3U};
    HostAttemptTrace trace(8U);
    trace.begin_invocation({},parent);
    const auto a=trace.begin_attempt(candidate_a,7U);
    const auto b=trace.begin_attempt(candidate_b,2U);
    trace.record(a,AttemptTraceStage::claim,AttemptTraceValue::rejected,
        AttemptTraceReason::budget_denied);
    trace.record(b,AttemptTraceStage::permission,AttemptTraceValue::unknown,
        AttemptTraceReason::unknown);
    CHECK(trace.ordering_complete());
    const auto ordered=trace.snapshot();
    CHECK(ordered.size()==4U);
    CHECK(ordered.front().execution==b);
    CHECK(ordered.front().stage==AttemptTraceStage::generation);
    CHECK(ordered.back().execution==a);

    HostAttemptTrace bounded(3U);
    bounded.begin_invocation({},parent);
    const auto id=bounded.begin_attempt(candidate_a,0U);
    bounded.record(id,AttemptTraceStage::claim,AttemptTraceValue::observed);
    bounded.record(id,AttemptTraceStage::permission,AttemptTraceValue::rejected,
        AttemptTraceReason::permission_denied,std::string(300U,'x'));
    bounded.record(id,AttemptTraceStage::evaluation,AttemptTraceValue::unknown);
    CHECK(bounded.truncated());
    CHECK(!bounded.ordering_complete());
    const auto retained=bounded.snapshot();
    CHECK(retained.size()==3U);
    CHECK(retained.back().reason_truncated);
    CHECK(retained.back().raw_reason.size()==HostAttemptTrace::max_reason_bytes);

    AttemptTraceContext context;
    context.fixed_graph.assign(HostAttemptTrace::max_identity_bytes+1U,'x');
    HostAttemptTrace context_bounded(2U);
    context_bounded.begin_invocation({},parent,std::move(context));
    CHECK(context_bounded.begin_attempt(candidate_a,0U)==0U);
    CHECK(context_bounded.context_truncated());
    CHECK(context_bounded.ordering_complete());

    auto large_identity=candidate_a;
    large_identity.resize(HostAttemptTrace::max_identity_bytes+1U,7U);
    HostAttemptTrace identity_bounded(4U);
    identity_bounded.begin_invocation({},parent);
    const auto large_execution=identity_bounded.begin_attempt(large_identity);
    identity_bounded.set_plan_ordinal(large_identity,3U);
    identity_bounded.record(large_execution,AttemptTraceStage::claim,AttemptTraceValue::observed);
    CHECK(identity_bounded.ordering_complete());
    CHECK(identity_bounded.latest_execution(large_identity)==large_execution);
    const auto large_events=identity_bounded.snapshot();
    CHECK(large_events.size()==2U&&large_events.front().identity_truncated);

    HostAttemptTrace exclusions(4U);
    exclusions.begin_invocation({},parent);
    rgsml::app::l3_automatch::m09_frozen::AbstractFamilyChoice family;
    family.macro=rgsml::app::l3_automatch::m09_frozen::MacroMode::linked_max;
    family.micro=rgsml::app::l3_automatch::m09_frozen::MicroMode::attack;
    exclusions.record_unissued({},1U,"producer reported duplicate",
        AttemptTraceStage::generation,AttemptTraceValue::rejected,
        AttemptTraceReason::duplicate,family);
    exclusions.record_unissued(large_identity,2U,"no observation",
        AttemptTraceStage::generation,AttemptTraceValue::unknown,
        AttemptTraceReason::unknown,family);
    CHECK(!exclusions.latest_execution(large_identity));
    const auto issued=exclusions.begin_attempt(candidate_b,3U,family);
    exclusions.record(issued,AttemptTraceStage::claim,AttemptTraceValue::observed);
    const auto excluded=exclusions.snapshot();
    CHECK(excluded.size()==4U&&exclusions.ordering_complete());
    CHECK(!excluded[0].execution_issued&&excluded[0].candidate_identity.empty());
    CHECK(excluded[0].request_family&&excluded[0].request_family->macro==family.macro&&
        excluded[0].request_family->micro==family.micro);
    CHECK(excluded[0].reason==AttemptTraceReason::duplicate);
    CHECK(!excluded[1].execution_issued&&excluded[1].identity_truncated&&
        excluded[1].candidate_fingerprint==large_events.front().candidate_fingerprint);
    CHECK(excluded[2].execution_issued&&excluded[3].execution_issued&&
        excluded[3].request_family&&excluded[3].request_family->micro==family.micro);
    exclusions.record_unissued({},4U,"overflow");
    CHECK(exclusions.truncated()&&!exclusions.ordering_complete());

    const std::vector<native_gold_detail::LossPair> rows{{0.4,0.1},{0.6,0.15}};
    const auto gold=native_gold_detail::decompose_ordinary(rows,1.0,1.0,0.5,50.0);
    CHECK(gold&&gold->contributions_pp.size()==2U);
    CHECK(std::abs(gold->sum_pp-50.0)<1e-12);
    CHECK(std::abs(gold->contributions_pp[0]-20.0)<1e-12);
    CHECK(std::abs(gold->contributions_pp[1]-30.0)<1e-12);
    const std::vector<native_gold_detail::LossPair> worse{{0.4,0.1},{0.6,2.15}};
    const auto negative=native_gold_detail::decompose_ordinary(worse,1.0,1.0,1.5,-50.0);
    CHECK(negative&&negative->contributions_pp.size()==2U);
    CHECK(negative->contributions_pp[0]>0.0);
    CHECK(negative->contributions_pp[1]<0.0);
    CHECK(std::abs(negative->sum_pp+50.0)<1e-12);
    CHECK(!native_gold_detail::decompose_ordinary(rows,1.0,1.0,0.5,49.0));
    CHECK(!native_gold_detail::decompose_ordinary({},1.0,1.0,0.5,50.0));
    CHECK(!native_gold_detail::decompose_ordinary(rows,0.0,1.0,0.5,50.0));
    const std::vector<native_gold_detail::LossPair> invalid{
        {std::numeric_limits<double>::quiet_NaN(),0.0}};
    CHECK(!native_gold_detail::decompose_ordinary(invalid,1.0,1.0,0.5,50.0));
}
