#include "engine_v3/prediction_contract.hpp"
#include <cassert>
#include <limits>

#ifdef NDEBUG
#error V3 contract tests require active assertions
#endif

using namespace rgsml::app::l3_automatch::engine_v3;

constexpr Fingerprint id(std::uint8_t marker) {
    Fingerprint result{};
    result[0] = marker;
    return result;
}

constexpr PredictionContext fixture() {
    return {id(1U), id(2U), id(3U), id(4U), id(11U), id(12U),
            44100U, 44100U, 2U, 2U, 3U};
}

static_assert(fixture().valid());
static_assert(!PredictionContext{}.valid());
static_assert(!supported_rate(32000U));
static_assert(supported_rate(192000U));
static_assert(!Prediction{}.authorizes_apply());

int main() {
    Prediction p{fixture(), id(5U), id(6U), prediction_contract_version,
                 {{1U, 2U, Quantity::decibels}, Support::exact_local_model,
                  Refusal::none, -2.0, std::nullopt}};
    assert(p.valid() && p.available() && !p.authorizes_apply());
    auto q = p;
    q.candidate_graph = id(7U);
    q.model = id(8U);
    q.cell.support = Support::approximate_local_model;
    q.cell.estimate = -1.5;
    assert(q.available() && same_quantity_context(p, q));
    assert(!q.cell.radius); // unknown is not a zero error
    q.cell.radius = ErrorRadius{0.25, RadiusKind::empirical_radius, id(9U)};
    assert(q.valid() && same_quantity_context(p, q));
    q.cell.radius->kind = RadiusKind::analytic_bound;
    assert(q.valid());
    q.cell.radius->evidence = {};
    assert(!q.valid() && !same_quantity_context(p, q));
    q.cell.radius = ErrorRadius{-1.0, RadiusKind::empirical_radius, id(9U)};
    assert(!q.valid());
    q.cell.radius = ErrorRadius{0.25, static_cast<RadiusKind>(255U), id(9U)};
    assert(!q.valid());
    q.cell.radius = ErrorRadius{std::numeric_limits<double>::infinity(),
                                RadiusKind::analytic_bound, id(9U)};
    assert(!q.valid());
    q.cell.estimate = std::numeric_limits<double>::max();
    q.cell.radius = ErrorRadius{std::numeric_limits<double>::max(),
                                RadiusKind::analytic_bound, id(9U)};
    assert(!q.valid());

    for (const auto reason : {Refusal::missing_evidence, Refusal::unsupported_topology,
                              Refusal::outside_model, Refusal::numerical_failure,
                              Refusal::cancelled}) {
        q = p;
        q.cell = {p.cell.feature, Support::unavailable, reason, {}, {}};
        assert(q.valid() && !q.available() && !same_quantity_context(p, q));
        q.cell.estimate = 0.0;
        assert(!q.valid()); // unavailable cannot masquerade as zero
        q.cell.estimate.reset();
        q.cell.radius = ErrorRadius{0.0, RadiusKind::empirical_radius, id(9U)};
        assert(!q.valid());
    }
    q = p;
    q.cell.support = Support::unavailable;
    q.cell.estimate.reset();
    assert(!q.valid()); // no refusal reason
    q.cell.refusal = static_cast<Refusal>(255U);
    assert(!q.valid());
    q = p; q.cell.support = static_cast<Support>(255U); assert(!q.valid());
    q = p; q.cell.refusal = Refusal::cancelled; assert(!q.valid());
    q = p; q.cell.estimate.reset(); assert(!q.valid());
    q = p; q.cell.estimate = std::numeric_limits<double>::quiet_NaN(); assert(!q.valid());
    q = p; q.cell.estimate = std::numeric_limits<double>::infinity(); assert(!q.valid());
    q = p; q.cell.radius = ErrorRadius{0.0, RadiusKind::analytic_bound, id(9U)}; assert(!q.valid());
    q = p; q.cell.feature.quantity = static_cast<Quantity>(255U); assert(!q.valid());

    q = p; q.version += 1U; assert(!q.valid());
    q = p; q.candidate_graph = {}; assert(!q.valid());
    q = p; q.model = {}; assert(!q.valid());
    q = p; q.context.original_pair = {}; assert(!q.valid());
    q = p; q.context.fixed_graph = {}; assert(!q.valid());
    q = p; q.context.metric_definitions = {}; assert(!q.valid());
    q = p; q.context.stage_input_pcm = {}; assert(!q.valid());
    q = p; q.context.target_policy = {}; assert(!q.valid());
    q = p; q.context.stage_boundary = {}; assert(!q.valid());
    q = p; q.context.frames = 0U; assert(!q.valid());
    q = p; q.context.channels = 3U; assert(!q.valid());
    q = p; q.context.sample_rate = 0U; assert(!q.valid());
    q = p; q.context.insertion_index = 4U; assert(!q.valid());

    q = p; q.context.original_pair = id(10U); assert(q.valid() && !same_quantity_context(p, q));
    q = p; q.context.fixed_graph = id(10U); assert(q.valid() && !same_quantity_context(p, q));
    q = p; q.context.metric_definitions = id(10U); assert(q.valid() && !same_quantity_context(p, q));
    q = p; q.context.stage_input_pcm = id(10U); assert(q.valid() && !same_quantity_context(p, q));
    q = p; q.context.target_policy = id(10U); assert(q.valid() && !same_quantity_context(p, q));
    q = p; q.context.stage_boundary = id(10U); assert(q.valid() && !same_quantity_context(p, q));
    q = p; q.context.sample_rate = 48000U; assert(q.valid() && !same_quantity_context(p, q));
    q = p; q.context.channels = 1U; assert(q.valid() && !same_quantity_context(p, q));
    q = p; q.context.frames += 1U; assert(q.valid() && !same_quantity_context(p, q));
    q = p; q.context.insertion_index = 0U; assert(q.valid() && !same_quantity_context(p, q));
    q = p; q.context.fixed_module_count += 1U; assert(q.valid() && !same_quantity_context(p, q));
    q = p; q.cell.feature.binding += 1U; assert(q.valid() && !same_quantity_context(p, q));
    q = p; q.cell.feature.component += 1U; assert(q.valid() && !same_quantity_context(p, q));
    q = p; q.cell.feature.quantity = Quantity::dimensionless; assert(q.valid() && !same_quantity_context(p, q));
    return 0;
}
