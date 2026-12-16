#include "engine_v3/gain_moment_prediction.hpp"
#include "engine_v3/ms_moment_prediction.hpp"
#include <cassert>
#include <limits>
#include <span>
#include <vector>

#ifdef NDEBUG
#error V3 moment tests require active assertions
#endif

using namespace rgsml::app::l3_automatch::engine_v3;

bool close(double predicted, double observed) {
    // Predeclared finite synthetic-fixture arithmetic tolerance, NOT a
    // mastering score, native qualification threshold or error guarantee.
    return std::abs(predicted - observed) <=
           2e-13 * (1.0 + std::max(std::abs(predicted), std::abs(observed)));
}

ScalarMoments measure(std::span<const double> pcm) {
    assert(!pcm.empty());
    long double sum = 0.0L;
    double peak = 0.0;
    for (double x : pcm) {
        sum += static_cast<long double>(x) * static_cast<long double>(x);
        peak = std::max(peak, std::abs(x));
    }
    return {static_cast<double>(sum / static_cast<long double>(pcm.size())), peak};
}

StereoMoments measure_stereo(std::span<const double> left, std::span<const double> right) {
    assert(!left.empty() && left.size() == right.size());
    long double m2 = 0.0L, s2 = 0.0L, ms = 0.0L, l2 = 0.0L, r2 = 0.0L, lr = 0.0L;
    const long double scale = 1.0L / std::sqrt(2.0L);
    for (std::size_t i = 0; i < left.size(); ++i) {
        const long double l = left[i], r = right[i];
        const long double m = (l + r) * scale, s = (l - r) * scale;
        m2 += m*m; s2 += s*s; ms += m*s;
        l2 += l*l; r2 += r*r; lr += l*r;
    }
    const long double n = static_cast<long double>(left.size());
    return {{static_cast<double>(m2/n), static_cast<double>(s2/n),
             static_cast<double>(ms/n)}, static_cast<double>(l2/n),
            static_cast<double>(r2/n), static_cast<double>(lr/n)};
}

int main() {
    const std::vector<double> left{0.25, -0.5, 0.125, -0.2, 0.4, 0.0, -0.1, 0.23};
    const std::vector<double> right{0.1, -0.2, -0.25, 0.05, 0.2, 0.3, -0.15, 0.1};
    const auto input = measure(left);
    assert(input.valid());
    for (double db : {-24.0, -12.0, 0.0, 6.0, 24.0}) {
        const auto predicted = predict_gain_moments(input, db);
        assert(predicted.refusal == Refusal::none && predicted.moments &&
               !predicted.authorizes_apply());
        std::vector<double> pcm;
        for (double x : left) pcm.push_back(x * std::pow(10.0, db / 20.0));
        const auto observed = measure(pcm);
        assert(close(predicted.moments->mean_square, observed.mean_square));
        assert(close(predicted.moments->sample_peak, observed.sample_peak));
        if (db == 24.0) assert(predicted.moments->sample_peak > 1.0); // no clip
    }
    assert(predict_gain_moments({0.0, 0.0}, 24.0).moments->sample_peak == 0.0);
    assert(!predict_gain_moments({0.0, 1.0}, 0.0).moments);
    assert(!predict_gain_moments({4.0, 1.0}, 0.0).moments);
    assert(!predict_gain_moments({-1.0, 1.0}, 0.0).moments);
    assert(predict_gain_moments(input, 24.1).refusal == Refusal::outside_model);
    assert(predict_gain_moments(input, std::numeric_limits<double>::quiet_NaN()).refusal ==
           Refusal::outside_model);
    assert(predict_gain_moments({std::numeric_limits<double>::max(),
                                 std::numeric_limits<double>::max()}, 24.0).refusal ==
           Refusal::numerical_failure);
    assert(predict_gain_moments({std::numeric_limits<double>::denorm_min(), 1e-160},
                                -24.0).refusal == Refusal::numerical_failure);

    const auto measured = measure_stereo(left, right);
    assert(measured.ms.valid());
    assert(std::abs(measured.ms.mid_side_cross) > 0.001); // nontrivial LR imbalance
    for (double mid : {-12.0, 0.0, 12.0})
        for (double side : {-24.0, -6.0, 0.0, 12.0})
            for (bool mute : {false, true}) {
                const auto p = predict_broadband_ms_moments(measured.ms, mid, side,
                                                            mute, mute, 2U);
                assert(p.refusal == Refusal::none && p.moments && !p.authorizes_apply());
                const double gm = std::pow(10.0, mid/20.0);
                const double gs = mute ? 0.0 : std::pow(10.0, side/20.0);
                std::vector<double> l, r;
                // Independent direct LR matrix on each sample, not the
                // closed-form moment propagation being tested.
                for (std::size_t i = 0; i < left.size(); ++i) {
                    l.push_back(0.5*((gm+gs)*left[i] + (gm-gs)*right[i]));
                    r.push_back(0.5*((gm-gs)*left[i] + (gm+gs)*right[i]));
                }
                const auto o = measure_stereo(l, r);
                assert(close(p.moments->ms.mid_square, o.ms.mid_square));
                assert(close(p.moments->ms.side_square, o.ms.side_square));
                assert(close(p.moments->ms.mid_side_cross, o.ms.mid_side_cross));
                assert(close(p.moments->left_square, o.left_square));
                assert(close(p.moments->right_square, o.right_square));
                assert(close(p.moments->left_right_cross, o.left_right_cross));
                if (mute) {
                    assert(p.moments->ms.side_square == 0.0);
                    assert(p.moments->left_square == p.moments->right_square);
                }
            }
    const auto dual_mono = predict_broadband_ms_moments({0.25, 0.0, 0.0}, 0.0, 12.0,
                                                        false, false, 2U);
    assert(dual_mono.moments && dual_mono.moments->ms.side_square == 0.0);
    const auto anti = predict_broadband_ms_moments({0.0, 0.25, 0.0}, 0.0, 0.0,
                                                   false, false, 2U);
    assert(anti.moments && anti.moments->left_right_cross < 0.0);
    const auto anti_mute = predict_broadband_ms_moments({0.0, 0.25, 0.0}, 0.0, 0.0,
                                                        true, true, 2U);
    assert(anti_mute.moments && anti_mute.moments->left_square == 0.0);
    assert(predict_broadband_ms_moments(measured.ms, 0.0, 0.0, false, true, 2U).refusal ==
           Refusal::unsupported_topology);
    assert(predict_broadband_ms_moments(measured.ms, 0.0, 0.0, false, false, 1U).refusal ==
           Refusal::unsupported_topology);
    assert(predict_broadband_ms_moments({1.0, 1.0, 2.0}, 0.0, 0.0, false, false, 2U).refusal ==
           Refusal::missing_evidence);
    assert(predict_broadband_ms_moments(measured.ms, 12.1, 0.0, false, false, 2U).refusal ==
           Refusal::outside_model);
    assert(predict_broadband_ms_moments(measured.ms, 0.0, -24.1, true, true, 2U).refusal ==
           Refusal::outside_model);
    return 0;
}
