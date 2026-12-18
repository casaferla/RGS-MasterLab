#include "internal/l3_canonical_attempt_trace.hpp"
#include "internal/l3_canonical_gold_decomposition.hpp"
#include <cassert>
#include <cmath>
#include <limits>
#include <string>
#include <vector>

using namespace rgsml::app::l3_automatch::canonical;

int main() {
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
    assert(trace.ordering_complete());
    const auto ordered=trace.snapshot();
    assert(ordered.size()==4U);
    assert(ordered.front().execution==b);
    assert(ordered.front().stage==AttemptTraceStage::generation);
    assert(ordered.back().execution==a);

    HostAttemptTrace bounded(3U);
    bounded.begin_invocation({},parent);
    const auto id=bounded.begin_attempt(candidate_a,0U);
    bounded.record(id,AttemptTraceStage::claim,AttemptTraceValue::observed);
    bounded.record(id,AttemptTraceStage::permission,AttemptTraceValue::rejected,
        AttemptTraceReason::permission_denied,std::string(300U,'x'));
    bounded.record(id,AttemptTraceStage::evaluation,AttemptTraceValue::unknown);
    assert(bounded.truncated());
    assert(!bounded.ordering_complete());
    const auto retained=bounded.snapshot();
    assert(retained.size()==3U);
    assert(retained.back().reason_truncated);
    assert(retained.back().raw_reason.size()==HostAttemptTrace::max_reason_bytes);

    AttemptTraceContext context;
    context.fixed_graph.assign(HostAttemptTrace::max_identity_bytes+1U,'x');
    HostAttemptTrace context_bounded(2U);
    context_bounded.begin_invocation({},parent,std::move(context));
    assert(context_bounded.begin_attempt(candidate_a,0U)==0U);
    assert(context_bounded.context_truncated());
    assert(context_bounded.ordering_complete());

    auto large_identity=candidate_a;
    large_identity.resize(HostAttemptTrace::max_identity_bytes+1U,7U);
    HostAttemptTrace identity_bounded(4U);
    identity_bounded.begin_invocation({},parent);
    const auto large_execution=identity_bounded.begin_attempt(large_identity);
    identity_bounded.set_plan_ordinal(large_identity,3U);
    identity_bounded.record(large_execution,AttemptTraceStage::claim,AttemptTraceValue::observed);
    assert(identity_bounded.ordering_complete());
    assert(identity_bounded.latest_execution(large_identity)==large_execution);
    const auto large_events=identity_bounded.snapshot();
    assert(large_events.size()==2U&&large_events.front().identity_truncated);

    const std::vector<native_gold_detail::LossPair> rows{{0.4,0.1},{0.6,0.15}};
    const auto gold=native_gold_detail::decompose_ordinary(rows,1.0,1.0,0.5,50.0);
    assert(gold&&gold->contributions_pp.size()==2U);
    assert(std::abs(gold->sum_pp-50.0)<1e-12);
    assert(std::abs(gold->contributions_pp[0]-20.0)<1e-12);
    assert(std::abs(gold->contributions_pp[1]-30.0)<1e-12);
    assert(!native_gold_detail::decompose_ordinary(rows,1.0,1.0,0.5,49.0));
    assert(!native_gold_detail::decompose_ordinary({},1.0,1.0,0.5,50.0));
    assert(!native_gold_detail::decompose_ordinary(rows,0.0,1.0,0.5,50.0));
    const std::vector<native_gold_detail::LossPair> invalid{
        {std::numeric_limits<double>::quiet_NaN(),0.0}};
    assert(!native_gold_detail::decompose_ordinary(invalid,1.0,1.0,0.5,50.0));
}
