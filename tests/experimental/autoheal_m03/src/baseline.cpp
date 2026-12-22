// Baseline adapter around the actual descriptive primitives present at the
// mandatory baseline. Product AutoHeal does not currently contain a
// thresholded 7-family classifier; the primitives below are real code from
// the repository, and the experimental threshold policy applied to them by
// main.cpp is explicitly a surrogate baseline for comparison only.
// This translation unit uses C++20 only because the unmodified repository
// headers themselves require std::span/std::numbers. The standalone
// candidate suite remains C++17.

#include "baseline.hpp"

#include <rgsml/analysis/dehum_h1.hpp>
#include <rgsml/audio/audio_buffer.hpp>
#include <rgsml/dsp/dc_observation.hpp>
#include "rp_raw_shape_observation.hpp"

namespace autoheal_m03 {

std::vector<std::size_t> baseline_spectral_window_starts(std::size_t frames) {
    constexpr std::size_t nfft = 4096U;
    std::vector<std::size_t> starts;
    if (frames < nfft) return starts;
    const std::size_t count = std::min<std::size_t>(3U, frames / nfft);
    starts.reserve(count);
    for (std::size_t k = 0; k < count; ++k) {
        const std::size_t begin = (count == 1U) ? 0U
            : (k == count - 1U) ? frames - nfft
                                : (frames - nfft) / 2U;
        starts.push_back(begin);
    }
    return starts;
}

ScoreResult baseline_dehum(const Case& c) {
    ScoreResult out;
    if (!finite_signal(c) || c.channels_pcm.empty() || c.channels_pcm[0].empty()) {
        out.valid = false;
        return out;
    }
    const std::size_t frames = c.channels_pcm[0].size();
    const std::size_t support = std::min<std::size_t>(frames, 65536U);
    const auto fs = static_cast<std::uint64_t>(c.sample_rate);
    if (support < (fs + 4U) / 5U) {
        out.valid = false;
        return out;
    }
    constexpr std::size_t fft_size = 65536U;
    const std::array<double, 2> frequencies{50.0, 60.0};
    const std::span<const double> freq_span(frequencies.data(), frequencies.size());
    std::vector<std::size_t> starts;
    if (c.channels_pcm.empty()) return out;
    const std::size_t n = frames;
    if (n / support >= 3U) {
        starts = {(n - support) / 2U, n - support, 0U};
    } else if (n / support >= 2U) {
        starts = {n - support, 0U};
    } else {
        starts = {0U};
    }
    bool any_valid = false;
    for (int ch = 0; ch < c.channels; ++ch) {
        const auto& plane = c.channels_pcm[static_cast<std::size_t>(ch)];
        for (std::size_t start : starts) {
            if (start + support > plane.size()) continue;
            const auto measured = rgsml::analysis::observe_dehum_h1(
                std::span<const double>(plane.data() + start, support),
                start, static_cast<double>(c.sample_rate), fft_size, freq_span, nullptr);
            if (!measured) {
                out.valid = false;
                return ScoreResult{false, 0.0, {}};
            }
            any_valid = true;
            const double t0 = static_cast<double>(start) / static_cast<double>(c.sample_rate);
            const double t1 = static_cast<double>(start + support) / static_cast<double>(c.sample_rate);
            for (const auto& bin : measured->bins) {
                if (!std::isfinite(bin.one_sided_psd) || bin.one_sided_psd < 0.0) {
                    return ScoreResult{false, 0.0, {}};
                }
                if (bin.one_sided_psd > out.score) out.score = bin.one_sided_psd;
                out.events.push_back(EventSpan{t0, t1, ch, bin.one_sided_psd});
            }
        }
    }
    if (!any_valid) out.valid = false;
    return out;
}

struct RawShapeCache {
    bool valid{false};
    std::vector<rgsml::app::internal::RpRawShapeChannel> sh;
};

RawShapeCache baseline_raw_shape(const Case& c) {
    RawShapeCache cache;
    if (!finite_signal(c) || c.channels_pcm.empty()) return cache;
    for (int ch = 0; ch < c.channels; ++ch) {
        const auto& plane = c.channels_pcm[static_cast<std::size_t>(ch)];
        if (plane.empty()) return cache;
        const auto shape = rgsml::app::internal::observe_raw_shape_channel(
            std::span<const double>(plane.data(), plane.size()), nullptr);
        if (!shape) return cache;
        cache.sh.push_back(*shape);
    }
    cache.valid = true;
    return cache;
}

ScoreResult baseline_spectral_metric(const Case& c, int which) {
    // which: 0=high_fraction (Dehiss), 1=flatness (Denoise),
    //        2=curvature_outlier_density (Decrackle)
    ScoreResult out;
    if (!finite_signal(c) || c.channels_pcm.empty()) {
        out.valid = false;
        return out;
    }
    bool any = false;
    for (int ch = 0; ch < c.channels; ++ch) {
        const auto& plane = c.channels_pcm[static_cast<std::size_t>(ch)];
        if (plane.empty()) {
            out.valid = false;
            return out;
        }
        const auto starts = baseline_spectral_window_starts(plane.size());
        for (std::size_t begin : starts) {
            const auto w = rgsml::app::internal::observe_raw_spectral_window(
                std::span<const double>(plane.data(), plane.size()), begin,
                static_cast<double>(c.sample_rate));
            if (w.length == 0U) continue;
            any = true;
            double value = 0.0;
            if (which == 0) {
                if (w.high_fraction) value = *w.high_fraction;
            } else if (which == 1) {
                if (w.flatness) value = *w.flatness;
            } else {
                if (w.curvature_outlier_density) value = *w.curvature_outlier_density;
            }
            if (!std::isfinite(value)) {
                out.valid = false;
                return ScoreResult{false, 0.0, {}};
            }
            if (value > out.score) out.score = value;
            const double t0 = static_cast<double>(begin) / static_cast<double>(c.sample_rate);
            const double t1 = static_cast<double>(begin + w.length) / static_cast<double>(c.sample_rate);
            out.events.push_back(EventSpan{t0, t1, ch, value});
        }
    }
    if (!any) out.valid = false;
    return out;
}

ScoreResult baseline_declick(const Case& c) {
    ScoreResult out;
    const auto cache = baseline_raw_shape(c);
    if (!cache.valid) {
        out.valid = false;
        return out;
    }
    for (int ch = 0; ch < c.channels; ++ch) {
        const auto& s = cache.sh[static_cast<std::size_t>(ch)];
        if (s.max_normalized_curvature) out.score = std::max(out.score, *s.max_normalized_curvature);
        for (std::size_t i = 0; i < s.curvature_peaks.count; ++i) {
            const auto& item = s.curvature_peaks.entries[i];
            const double t = static_cast<double>(item.frame) / static_cast<double>(c.sample_rate);
            out.events.push_back(EventSpan{t, t, ch, item.score});
        }
    }
    return out;
}

ScoreResult baseline_declip(const Case& c) {
    ScoreResult out;
    const auto cache = baseline_raw_shape(c);
    if (!cache.valid) {
        out.valid = false;
        return out;
    }
    for (int ch = 0; ch < c.channels; ++ch) {
        const auto& s = cache.sh[static_cast<std::size_t>(ch)];
        if (s.peak_run_length >= 2U) {
            const double ms = 1000.0 * static_cast<double>(s.peak_run_length) /
                static_cast<double>(c.sample_rate);
            out.score = std::max(out.score, ms);
            const double t0 = static_cast<double>(s.peak_run_begin) / static_cast<double>(c.sample_rate);
            const double t1 = static_cast<double>(s.peak_run_begin + s.peak_run_length) /
                static_cast<double>(c.sample_rate);
            out.events.push_back(EventSpan{t0, t1, ch, ms});
        }
        for (std::size_t i = 0; i < s.equal_runs.count; ++i) {
            const auto& item = s.equal_runs.entries[i];
            const double ms = 1000.0 * static_cast<double>(item.length) /
                static_cast<double>(c.sample_rate);
            const double t0 = static_cast<double>(item.begin) / static_cast<double>(c.sample_rate);
            const double t1 = static_cast<double>(item.begin + item.length) /
                static_cast<double>(c.sample_rate);
            out.events.push_back(EventSpan{t0, t1, ch, ms});
        }
    }
    return out;
}

ScoreResult baseline_dc(const Case& c) {
    ScoreResult out;
    if (!finite_signal(c) || c.channels_pcm.empty() || c.channels_pcm[0].empty() ||
        c.sample_rate <= 0) {
        out.valid = false;
        return out;
    }
    const auto sr = rgsml::core::SampleRate::create(c.sample_rate);
    if (!sr) { out.valid = false; return out; }
    const auto layout = c.channels == 1 ? rgsml::audio::ChannelLayout::MONO_C
                                        : rgsml::audio::ChannelLayout::STEREO_LR;
    const auto fmt = rgsml::audio::AudioFormat::create(*sr.value(), layout);
    if (!fmt) { out.valid = false; return out; }
    const auto frames = static_cast<std::int64_t>(c.channels_pcm[0].size());
    const auto count = rgsml::core::FrameCount::create(frames);
    if (!count) { out.valid = false; return out; }
    auto buf = rgsml::audio::AudioBuffer::create(*fmt.value(),
        rgsml::audio::FrameDomainId::SOURCE_PROCESSING_RATE,
        rgsml::core::FrameIndex{0}, *count.value());
    if (!buf) { out.valid = false; return out; }
    auto mv = buf.value()->mutable_view();
    for (int ch = 0; ch < c.channels; ++ch) {
        auto span = mv.channel(static_cast<std::size_t>(ch));
        if (!span) { out.valid = false; return out; }
        std::copy(c.channels_pcm[static_cast<std::size_t>(ch)].begin(),
            c.channels_pcm[static_cast<std::size_t>(ch)].end(), span.value()->begin());
    }
    const auto full = rgsml::core::FrameRange::create(
        rgsml::core::FrameIndex{0}, rgsml::core::FrameIndex{frames});
    if (!full) { out.valid = false; return out; }
    const auto measured = rgsml::dsp::observe_dc_mean(
        buf.value()->view(), *full.value(), *full.value());
    if (!measured) { out.valid = false; return out; }
    const auto& m = *measured.value();
    const double dur = static_cast<double>(frames) / static_cast<double>(c.sample_rate);
    for (int ch = 0; ch < c.channels; ++ch) {
        const auto& maybe = m.means_fs[static_cast<std::size_t>(ch)];
        if (!maybe || !std::isfinite(*maybe)) { out.valid = false; return ScoreResult{false, 0.0, {}}; }
        const double v = std::abs(*maybe);
        if (v > out.score) out.score = v;
        out.events.push_back(EventSpan{0.0, dur, ch, v});
    }
    return out;
}

ScoreResult baseline_detector(Detector d, const Case& c) {
    switch (d) {
    case Detector::Dehum: return baseline_dehum(c);
    case Detector::Dehiss: return baseline_spectral_metric(c, 0);
    case Detector::Declick: return baseline_declick(c);
    case Detector::Decrackle: return baseline_spectral_metric(c, 2);
    case Detector::Denoise: return baseline_spectral_metric(c, 1);
    case Detector::DcOffset: return baseline_dc(c);
    case Detector::Declip: return baseline_declip(c);
    default: return ScoreResult{false, 0.0, {}};
    }
}

} // namespace autoheal_m03
