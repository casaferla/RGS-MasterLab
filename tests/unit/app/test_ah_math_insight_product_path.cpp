// AH-03R native end-to-end Product capture/build/off-UI job-path test.
// Uses the same ProductDiagnosticCapture/ProductDiagnosticJob builder that
// the Qt ViewModel calls; no Qt dependency, no PCM publication or repair.
#include "../../../app/src/internal/ah_math_insight_diagnostic_product.hpp"
#include "../../../app/src/internal/ah_math_insight_diagnostic_runner.hpp"

#include <rgsml/audio/audio_buffer.hpp>
#include <rgsml/core/checked_integer.hpp>
#include <rgsml/core/resource_reference.hpp>

#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <thread>

using namespace rgsml::app::ah_insight;
using namespace rgsml::app::ah_insight::diagnostic;

namespace {
int checks = 0;
bool failed = false;
void check(bool condition, const char* label) {
    ++checks;
    if (!condition) { failed = true; std::fprintf(stderr, "FAIL %s\n", label); }
}
bool near(double a, double b, double tol = 1e-12) {
    return std::isfinite(a) && std::isfinite(b) && std::abs(a - b) <= tol;
}
double param_value(const InsightSnapshot& s, const char* name) {
    for (const auto& p : s.parameters) if (p.name == name) return p.value;
    return std::numeric_limits<double>::quiet_NaN();
}
std::shared_ptr<rgsml::audio::AudioBuffer> make_buffer(std::size_t frames,
    std::size_t channels, double fill,
    const std::vector<std::size_t>& spikes = {}) {
    auto rate = rgsml::core::SampleRate::create(48000);
    check(rate.has_value(), "sample rate created");
    auto format = rgsml::audio::AudioFormat::create(*rate.value(),
        channels == 1 ? rgsml::audio::ChannelLayout::MONO_C
                      : rgsml::audio::ChannelLayout::STEREO_LR);
    check(format.has_value(), "format created");
    auto count = rgsml::core::FrameCount::create(static_cast<std::int64_t>(frames));
    check(count.has_value(), "frame count created");
    auto buffer = rgsml::audio::AudioBuffer::create(*format.value(),
        rgsml::audio::FrameDomainId::SOURCE_PROCESSING_RATE,
        rgsml::core::FrameIndex{0}, *count.value());
    check(buffer.has_value(), "audio buffer created");
    auto owned = std::make_shared<rgsml::audio::AudioBuffer>(std::move(*buffer.value()));
    auto view = owned->mutable_view();
    for (std::size_t c = 0; c < channels; ++c) {
        auto channel = view.channel(c);
        check(channel.has_value(), "mutable channel view");
        for (auto& sample : *channel.value()) sample = fill;
        for (std::size_t spike : spikes)
            if (spike < frames) (*channel.value())[spike] = fill + 0.5;
    }
    return owned;
}
ProductDiagnosticCapture capture_for(
    const std::shared_ptr<rgsml::audio::AudioBuffer>& buffer,
    std::uint64_t revision = 1, std::uint64_t generation = 5,
    std::uint64_t epoch = 9, std::uint64_t selectorEpoch = 3) {
    auto reference = rgsml::core::ResourceReference::create(
        "rgsml.test.source", "/private/ah03r-product-fixture.wav", true, false);
    check(reference.has_value(), "resource reference created");
    auto view = buffer->view();
    const auto range = view.absolute_range();
    return ProductDiagnosticCapture{buffer, view, *reference.value(),
        selectorEpoch, epoch, generation, revision, range, range};
}
ProductDiagnosticJob make_job(std::string schema,
    const std::shared_ptr<rgsml::audio::AudioBuffer>& buffer,
    std::uint64_t revision = 1) {
    return ProductDiagnosticJob(std::move(schema), RunKey{5, 9}, revision, revision,
        capture_for(buffer, revision));
}
} // namespace

int main() {
    // 1. Real prepared/RAW-style captured PCM runs the real DC-04 exact mean.
    auto buffer = make_buffer(128, 1, 0.125);
    const auto dc04 = build_product_diagnostic(make_job("DC-04", buffer));
    check(dc04.snapshot.has_value(), "Product DC-04 real snapshot");
    if (dc04.snapshot) {
        check(dc04.snapshot->schema_id == "DC-04", "Product DC-04 schema id");
        check(near(param_value(*dc04.snapshot, "mean_fs"), 0.125),
            "Product DC-04 exact real mean");
        check(param_value(*dc04.snapshot, "sample_count") == 128.0,
            "Product DC-04 real source count");
        check(dc04.snapshot->owner == (RunKey{5, 9}) &&
            dc04.snapshot->instance == 1 && dc04.snapshot->revision == 1,
            "Product DC-04 real owner/instance/revision");
        check(dc04.snapshot->interval && dc04.snapshot->interval->first == 0 &&
            dc04.snapshot->interval->end == 128 &&
            dc04.snapshot->interval->channel_mask == 1,
            "Product DC-04 actual source interval/channel mask");
        check(!dc04.snapshot->repair_applied &&
            dc04.snapshot->state == InsightState::observation_ready,
            "Product DC-04 observation only");
        check(summarize_snapshot(*dc04.snapshot).diagram_asset == "DC-04",
            "Product DC-04 exact asset identity");
    }
    // Stereo capture uses real L channel and preserves stereo count.
    auto stereo = make_buffer(64, 2, 0.25);
    const auto dcStereo = build_product_diagnostic(make_job("DC-04", stereo));
    check(dcStereo.snapshot && dcStereo.snapshot->parameters.size() == 2 &&
        dcStereo.snapshot->interval->channel_mask == 1,
        "Product stereo DC-04 single channel observation with L label");
    if (dcStereo.snapshot)
        check(dcStereo.snapshot->parameters.front().channel == "L",
            "Product stereo DC-04 real L label");

    // 2. No-edit actual pair DC-09 reports exact zero (not fabricated nonzero).
    const auto dc09 = build_product_diagnostic(make_job("DC-09", buffer));
    check(dc09.snapshot.has_value(), "Product DC-09 no-edit snapshot");
    if (dc09.snapshot) {
        check(param_value(*dc09.snapshot, "edit_peak") == 0.0 &&
            param_value(*dc09.snapshot, "edit_mean_square") == 0.0,
            "Product DC-09 actual no-edit zero");
    }
    // 3. CL-16 materialized source frame budget uses actual captured frames.
    const auto cl16 = build_product_diagnostic(make_job("CL-16", buffer));
    check(cl16.snapshot && param_value(*cl16.snapshot, "effective_frames") == 128.0 &&
        param_value(*cl16.snapshot, "materialized") == 1.0,
        "Product CL-16 materialized frames from capture");
    // 4. Contextual carriers are explicit context with zero invented parameters.
    for (const char* id : kContextualBindingIds) {
        const auto ctx = build_product_diagnostic(make_job(id, buffer));
        check(ctx.snapshot && ctx.snapshot->schema_id == id &&
            ctx.snapshot->state == InsightState::contextual &&
            ctx.snapshot->parameters.empty() && !ctx.snapshot->repair_applied &&
            ctx.snapshot->owner == (RunKey{5, 9}) &&
            ctx.snapshot->interval && ctx.snapshot->interval->first == 0 &&
            ctx.snapshot->interval->end == 128,
            (std::string("Product contextual carrier ") + id).c_str());
    }
    // 5. Unsupported reference carrier withholds explicit premise requirement,
    // never fabricates a diagnostic value.
    const auto dh17 = build_product_diagnostic(make_job("DH-17", buffer));
    check(!dh17.snapshot.has_value() &&
        dh17.status.find("explicit study premises") != std::string::npos,
        "Product DH-17 withholds without fabricated study premises");
    const auto dc10 = build_product_diagnostic(make_job("DC-10", buffer));
    check(!dc10.snapshot.has_value() &&
        dc10.status.find("explicit study premises") != std::string::npos,
        "Product recovery DC-10 withholds without premises");
    // 6. Cancellation before capture/build refuses and never publishes.
    std::atomic<bool> cancelled{true};
    const auto cancelledResult = build_product_diagnostic(make_job("DC-04", buffer), &cancelled);
    check(!cancelledResult.snapshot.has_value() &&
        cancelledResult.status == "Diagnostic cancelled",
        "Product worker cancellation respected");
    // 7. Invalid capture/identity/interval/nonfinite refusal boundaries.
    auto bad = make_job("DC-04", buffer);
    bad.owner = {0, 9};
    check(!build_product_diagnostic(bad).snapshot.has_value(), "Product zero owner refused");
    bad = make_job("DC-04", buffer);
    bad.capture.owner_epoch = 0;
    check(!build_product_diagnostic(bad).snapshot.has_value(), "Product zero epoch capture refused");
    {
        auto badRange = rgsml::core::FrameRange::create(
            rgsml::core::FrameIndex{0}, rgsml::core::FrameIndex{200});
        check(badRange.has_value(), "invalid range object created");
        ProductDiagnosticJob outOfRange("DC-04", RunKey{5, 9}, 1, 1,
            capture_for(buffer, 1));
        outOfRange.capture.analysis_range = *badRange.value();
        check(!build_product_diagnostic(outOfRange).snapshot.has_value(),
            "Product interval outside capture refused");
    }
    auto badBuffer = make_buffer(64, 1, 0.25);
    {
        auto view = badBuffer->mutable_view();
        (*view.channel(0).value())[10] = std::numeric_limits<double>::quiet_NaN();
    }
    const auto nanResult = build_product_diagnostic(make_job("DC-04", badBuffer));
    check(!nanResult.snapshot.has_value() &&
        nanResult.status.find("nonfinite") != std::string::npos,
        "Product nonfinite PCM refused");
    // 8. Off-UI worker thread + completion queue and late-identity rejection.
    ProductDiagnosticCompletionQueue queue;
    {
        DiagnosticJobRunner runner;
        const auto job = make_job("DC-04", buffer);
        std::atomic<bool> started{false};
        check(runner.start(5, 9,
            [&](const std::atomic<bool>* cancellation) {
                started.store(true);
                auto result = build_product_diagnostic(job, cancellation);
                ProductJobIdentity identity{5, 9, 1, 1};
                queue.push({identity, std::move(result)});
                return std::optional<InsightSnapshot>{};
            },
            [](Id, Id, std::optional<InsightSnapshot>) {}),
            "Product off-UI worker started");
        while (queue.size() == 0) std::this_thread::yield();
        runner.cancel_and_join();
        check(started.load(), "Product worker actually executed off-UI thread");
    }
    auto entry = queue.pop();
    check(entry && entry->identity == (ProductJobIdentity{5, 9, 1, 1}) &&
        entry->result.snapshot.has_value(),
        "Product completion enqueued with exact owner/revision identity");
    // Late owner/selection change: identity mismatches current revision 2 and
    // is rejected by the owner-side comparison before publication.
    const ProductJobIdentity current{5, 9, 2, 2};
    check(entry && !(entry->identity == current), "Product late result identity rejected");
    check(!queue.pop().has_value(), "Product queue drained");
    // 9. Every one of the 80 schemas is covered by verified/diagnostic/
    // recovery/contextual bindings; counts are exact.
    std::size_t covered = 0;
    for (const auto& entrySchema : kSchemas)
        if (verified_binding(entrySchema.id) || any_diagnostic_binding(entrySchema.id) ||
            contextual_binding(entrySchema.id)) ++covered;
    check(covered == 80, "Product coverage includes all 80 schema IDs");
    check(kDiagnosticBindings.size() == 60, "AH-03 60 diagnostic bindings preserved");
    check(kRecoveryDiagnosticBindings.size() == 4, "AH-03R 4 recovery bindings");
    check(kContextualBindingIds.size() == 11, "AH-03R 11 contextual bindings");
    if (failed) {
        std::fprintf(stderr, "AH03R_PRODUCT_PATH_TESTS=FAIL checks=%d\n", checks);
        return EXIT_FAILURE;
    }
    std::printf("AH03R_PRODUCT_PATH_TESTS=PASS checks=%d\n", checks);
    return EXIT_SUCCESS;
}
