#pragma once
// AH-03R real-Product diagnostic capture and off-UI builder boundary.
// A capture is an immutable raw-source snapshot reference (never a copy of
// playback ownership) plus the already authenticated owner identity. The
// worker copies samples privately and runs only isolated diagnostic/context
// carriers. No repair, publication, preview, export, consent or Undo/Redo.
#include "ah_math_insight_diagnostic_runtime.hpp"

#include <rgsml/audio/audio_buffer_view.hpp>
#include <rgsml/core/frame_time.hpp>
#include <rgsml/core/resource_reference.hpp>

#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace rgsml::app::ah_insight::diagnostic {

struct ProductDiagnosticCapture final {
    // Immutable owner keeping the view alive (AudioBuffer or RenderResult).
    std::shared_ptr<const void> owner;
    audio::AudioBufferView view;
    core::ResourceReference resource;
    std::uint64_t selector_source_epoch{};
    std::uint64_t owner_epoch{};
    std::uint64_t source_generation{};
    std::uint64_t request_revision{};
    core::FrameRange source_range;
    core::FrameRange analysis_range;

    ProductDiagnosticCapture() = delete;
    ProductDiagnosticCapture(std::shared_ptr<const void> owner_,
        audio::AudioBufferView view_, core::ResourceReference resource_,
        std::uint64_t selectorSourceEpoch_, std::uint64_t ownerEpoch_,
        std::uint64_t sourceGeneration_, std::uint64_t requestRevision_,
        core::FrameRange sourceRange_, core::FrameRange analysisRange_)
        : owner(std::move(owner_)), view(std::move(view_)),
          resource(std::move(resource_)),
          selector_source_epoch(selectorSourceEpoch_),
          owner_epoch(ownerEpoch_), source_generation(sourceGeneration_),
          request_revision(requestRevision_), source_range(sourceRange_),
          analysis_range(analysisRange_) {}

    [[nodiscard]] bool valid() const noexcept {
        if (!owner || owner_epoch == 0 || source_generation == 0 ||
            request_revision == 0 || selector_source_epoch == 0) return false;
        const auto frames = view.frame_count().value();
        if (frames <= 0) return false;
        if ((view.format().channel_count() != 1 && view.format().channel_count() != 2))
            return false;
        if (source_range.begin().value() < 0 || source_range.end().value() < 0 ||
            analysis_range.begin().value() < 0 ||
            analysis_range.end().value() <= analysis_range.begin().value())
            return false;
        if (analysis_range.begin().value() < source_range.begin().value() ||
            analysis_range.end().value() > source_range.end().value()) return false;
        if (view.absolute_range() != source_range) return false;
        return true;
    }
};

struct ProductDiagnosticJob final {
    std::string schema_id;
    RunKey owner{};
    Id instance{};
    Id revision{};
    ProductDiagnosticCapture capture;
    ProductDiagnosticJob(std::string schemaId, RunKey owner_,
        Id instance_, Id revision_, ProductDiagnosticCapture capture_)
        : schema_id(std::move(schemaId)), owner(owner_), instance(instance_),
          revision(revision_), capture(std::move(capture_)) {}
};

struct ProductDiagnosticBuildResult final {
    std::optional<InsightSnapshot> snapshot;
    std::string status;
};

// Off-UI builder. It is total/withholding: unsupported schemas or missing
// explicit experimental study premises return no snapshot and a precise
// status instead of fabricating inputs.
[[nodiscard]] inline ProductDiagnosticBuildResult build_product_diagnostic(
    const ProductDiagnosticJob& job, const std::atomic<bool>* cancel = nullptr) {
    ProductDiagnosticBuildResult out;
    if (!job.capture.valid() || job.schema_id.empty() ||
        job.owner.generation == 0 || job.owner.run == 0 ||
        job.instance == 0 || job.revision == 0) {
        out.status = "Diagnostic capture/identity invalid";
        return out;
    }
    const auto& view = job.capture.view;
    const std::size_t channels = view.format().channel_count();
    const std::size_t frames = static_cast<std::size_t>(view.frame_count().value());
    const std::size_t begin = static_cast<std::size_t>(job.capture.analysis_range.begin().value());
    const std::size_t end = static_cast<std::size_t>(job.capture.analysis_range.end().value());
    if (begin >= end || end > frames) {
        out.status = "Diagnostic analysis interval outside captured source";
        return out;
    }
    Planes pcm;
    pcm.reserve(channels);
    for (std::size_t c = 0; c < channels; ++c) {
        if (cancel && cancel->load(std::memory_order_acquire)) {
            out.status = "Diagnostic cancelled";
            return out;
        }
        const auto plane = view.channel(c);
        if (!plane || !plane.value()) {
            out.status = "Diagnostic channel capture failed";
            return out;
        }
        const auto span = *plane.value();
        if (span.size() != frames) {
            out.status = "Diagnostic channel length mismatch";
            return out;
        }
        pcm.emplace_back(span.begin(), span.end());
        for (double v : pcm.back()) {
            if (cancel && cancel->load(std::memory_order_acquire)) {
                out.status = "Diagnostic cancelled";
                return out;
            }
            if (!std::isfinite(v)) {
                out.status = "Diagnostic nonfinite source PCM refused";
                return out;
            }
        }
    }
    const std::uint64_t fs = static_cast<std::uint64_t>(view.format().sample_rate().value());
    const std::size_t source_begin = static_cast<std::size_t>(job.capture.source_range.begin().value());
    const std::size_t source_end = static_cast<std::size_t>(job.capture.source_range.end().value());
    if (source_begin >= source_end || source_end > frames) {
        out.status = "Diagnostic source range invalid";
        return out;
    }
    if (contextual_binding(job.schema_id)) {
        const auto ctx = make_contextual_diagnostic(job.schema_id, job.owner,
            job.instance, job.revision, channels, 0,
            static_cast<Id>(source_begin), static_cast<Id>(source_end));
        if (!ctx) {
            out.status = "Contextual carrier refused by validation";
            return out;
        }
        out.snapshot = ctx;
        out.status = "Contextual context only - not an executed event";
        return out;
    }
    if (job.schema_id == "DC-04") {
        DcDiagnosticInput in;
        in.owner = job.owner; in.instance = job.instance; in.revision = job.revision;
        in.channel_count = channels; in.channel = 0;
        in.first = static_cast<Id>(begin); in.end = static_cast<Id>(end);
        in.pcm = pcm; in.fs = fs;
        const auto s = make_dc04_diagnostic(in, cancel);
        if (s) { out.snapshot = s; out.status = "DC-04 real source exact mean observation"; }
        else out.status = "DC-04 refused (native capture/preconditions)";
        return out;
    }
    if (job.schema_id == "DC-09") {
        DcDiagnosticInput in;
        in.owner = job.owner; in.instance = job.instance; in.revision = job.revision;
        in.channel_count = channels; in.channel = 0;
        in.first = static_cast<Id>(begin); in.end = static_cast<Id>(end);
        in.pcm = pcm; in.after = pcm; // actual pair: source with itself (no edit)
        in.fs = fs;
        in.limits = dspi::DcStudyImpactLimits{0.0, 0.0, 0.0};
        in.zero_bias_supplied_premise = false;
        const auto s = make_dc09_diagnostic(in, cancel);
        if (s) { out.snapshot = s; out.status = "DC-09 actual no-edit pair impact observation (zero edit)"; }
        else out.status = "DC-09 refused (native capture/preconditions)";
        return out;
    }
    if (job.schema_id == "CL-16") {
        Cl16DiagnosticInput in;
        in.owner = job.owner; in.instance = job.instance; in.revision = job.revision;
        in.channel_count = channels; in.channel = 0;
        in.first = static_cast<Id>(source_begin);
        in.end = static_cast<Id>(source_end);
        in.has_materialized_budget = true;
        in.materialized_frames = static_cast<std::uint64_t>(source_end - source_begin);
        const auto s = make_cl16_diagnostic(in);
        if (s) { out.snapshot = s; out.status = "CL-16 materialized source frame budget observation"; }
        else out.status = "CL-16 refused (invalid materialized budget)";
        return out;
    }
    // Explicit experimental study premises/parameters are required for the
    // remaining reference carriers. Product capture does not fabricate them.
    if (any_diagnostic_binding(job.schema_id) || recovery_binding(job.schema_id)) {
        out.status = "Diagnostic carrier requires explicit study premises/parameters "
                     "(not fabricated by Product capture)";
    } else {
        out.status = "Unknown diagnostic schema";
    }
    return out;
}

// Thread-safe owner-thread publication queue used by Qt/native integration
// tests. Worker threads push completed snapshots; the owner drains on its
// thread, preserving late-result rejection with exact job identity.
struct ProductJobIdentity final {
    std::uint64_t generation{}, run{}, instance{}, revision{};
    bool operator==(const ProductJobIdentity&) const = default;
};

class ProductDiagnosticCompletionQueue final {
public:
    struct Entry final {
        ProductJobIdentity identity;
        ProductDiagnosticBuildResult result;
    };
    void push(Entry entry) {
        std::lock_guard<std::mutex> lock(mutex_);
        entries_.push_back(std::move(entry));
    }
    [[nodiscard]] std::optional<Entry> pop() {
        std::lock_guard<std::mutex> lock(mutex_);
        if (entries_.empty()) return std::nullopt;
        Entry e = std::move(entries_.front());
        entries_.erase(entries_.begin());
        return e;
    }
    [[nodiscard]] std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return entries_.size();
    }
private:
    mutable std::mutex mutex_;
    std::vector<Entry> entries_;
};

} // namespace rgsml::app::ah_insight::diagnostic
