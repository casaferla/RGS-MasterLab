#pragma once
#include "offline_worker_priority.hpp"
// L3 M05/M06 Product Qt -> once-only full native PREPARED/REFERENCE.
// The sole Qt-thread operation was ProductQtP2NativeAdmission::capture;
// this worker reads only immutable PREPARED RenderResult, retained
// GoldCapture and independently decoded native REFERENCE WAV. Exact
// M19/M20/P04 original producers, not M21's display metric cells.
// Caller MUST use ProductQtP2NativeAdmission::still_current_on_owner
// AFTER worker return. This is not a persistent/verified M10 result.
#include "l3_m10_p2_product_qt_owner_capture.hpp"
#include "l3_m05m06_product_reference_full_native_worker.hpp"
#include "l3_m05m06_original_prepared_reference_pair.hpp"
#include "offline_serial_worker.hpp"
#include "offline_resource_sample.hpp"
#include <atomic>
#include <memory>
#include <limits>
#include <utility>

namespace rgsml::app::l3_automatch {
// Qualification only: reserve conservative envelopes before two native
// original analyses. This is NOT a measured full allocation bound and
// not authorization for user playback or production concurrency.
[[nodiscard]] inline std::optional<offline::ResourceLedger::Envelope>
original_pair_qualification_envelope(std::uint64_t prepared_frames,std::uint64_t prepared_channels,
    std::uint64_t reference_frames,std::uint64_t reference_channels) noexcept {
    using B=offline::ResourceLedger::Bytes;
    constexpr B limit=std::numeric_limits<B>::max();
    constexpr B scratch=256ULL*1024ULL*1024ULL;
    const auto pcm=[](B frames,B channels)->std::optional<B>{
        if(!frames||(channels!=1&&channels!=2)||
           frames>std::numeric_limits<B>::max()/(channels*sizeof(double)))return {};
        return frames*channels*sizeof(double);
    };
    const auto p=pcm(prepared_frames,prepared_channels),r=pcm(reference_frames,reference_channels);
    if(!p||!r||*p>limit-*r||*p+*r>(limit-scratch)/4)return {};
    const auto bytes=4*(*p+*r)+scratch;
    return offline::ResourceLedger::Envelope{bytes,bytes};
}
struct OriginalPairQualification final {
    bool requested{},dedicated{};
    std::int64_t overlap_us{};
    std::shared_ptr<const offline::PlaybackAdmission> playback_admission;
    offline::ProcessingProfile worker_profile{offline::ProcessingProfile::automatic};
};
[[nodiscard]] inline core::Result<OriginalPreparedReferenceNativeFacts>
measure_product_qt_original_pair_native_worker(
    const ProductQtP2NativeAdmission::Accepted& captured,
    ProductNativeOnePassSpec exact_prepared_native_spec,
    ProductNativeOnePassSpec exact_reference_native_spec,
    m05m06_real::CommonTonalBandwidth exact_m07_common_tonal,
    double exact_m05_phase6_density_floor,
    bool prepared_ebu_trailing_attested,
    bool reference_ebu_trailing_attested,
    const std::atomic<bool>* cancellation=nullptr,
    OriginalPairQualification* qualification=nullptr)
{
    using R=core::Result<OriginalPreparedReferenceNativeFacts>;
    const auto fail=[](const char* reason){
        return R::failure(core::Error{
            core::ErrorCode::InvalidState,reason});
    };
    const auto& stamp=captured.job.owner_stamp();
    if(!stamp.populated()||
       !captured.source.prepared||
       !captured.source.source_full_frames||
       captured.source.prepared->view().frame_count().value()!=
           captured.source.source_full_frames||
       captured.source.prepared->view().absolute_start_frame().value()!=0||
       captured.source.source.provider_id()!=stamp.source_provider_id||
       captured.source.source.locator()!=stamp.source_locator||
       captured.reference.gold.provider_id()!=stamp.reference_provider_id||
       captured.reference.gold.locator()!=stamp.reference_locator||
       captured.reference.owner.epoch!=stamp.m18_owner_epoch||
       captured.reference.owner.identity.source_generation!=
           stamp.source_generation||
       captured.reference.selection_revision!=
           stamp.reference_selection_revision||
       (cancellation&&cancellation->load(std::memory_order_acquire)))
        return fail("L3_PRODUCT_NATIVE_PAIR_CAPTURE_OR_SCOPE_STALE");
    const auto common=m05m06_real::original_native_common_tonal_bandwidth(
        static_cast<std::uint32_t>(captured.source.prepared->view().format().sample_rate().value()),
        captured.reference.sample_rate_hz);
    if(!common||!m05m06_real::native_common_contains(*common,exact_m07_common_tonal))
        return fail("L3_PRODUCT_NATIVE_PAIR_COMMON_BANDWIDTH_INVALID");
    if(!bind_product_native_fft_metadata(exact_prepared_native_spec,
          static_cast<std::uint32_t>(captured.source.prepared->view().format().sample_rate().value()))||
       !bind_product_native_fft_metadata(exact_reference_native_spec,captured.reference.sample_rate_hz))
        return fail("L3_PRODUCT_NATIVE_PAIR_FFT_METADATA_INVALID");
    if(qualification){qualification->dedicated=false;qualification->overlap_us=0;}
    const auto observe_prepared=[&]{
        offline::ScopedWorkerPriority priority(qualification?qualification->worker_profile:offline::ProcessingProfile::automatic);
        return observe_original_owned_full_source_once(
        captured.source.prepared->buffer(),
        native_product_original_identity(
            stamp,OriginalProductRole::prepared),
        std::move(exact_prepared_native_spec),
        exact_m07_common_tonal,exact_m05_phase6_density_floor,
        prepared_ebu_trailing_attested,cancellation);};
    const auto observe_gold=[&]{
        offline::ScopedWorkerPriority priority(qualification?qualification->worker_profile:offline::ProcessingProfile::automatic);
        return measure_current_gold_full_native_worker(
        captured.reference,stamp,std::move(exact_reference_native_spec),
        exact_m07_common_tonal,exact_m05_phase6_density_floor,
        reference_ebu_trailing_attested,cancellation);};
    using Prepared=decltype(observe_prepared());
    using Gold=decltype(observe_gold());
    std::optional<Prepared> prepared_result;
    std::optional<Gold> gold_result;
#if defined(_WIN32) && defined(_M_X64)
    if(qualification&&qualification->requested&&offline::profile_allows_companion(qualification->worker_profile)&&
       std::thread::hardware_concurrency()>=2&&
       !exact_prepared_native_spec.serial_timing&&!exact_reference_native_spec.serial_timing&&
       captured.reference.full_frames>0) {
        const auto envelope=original_pair_qualification_envelope(
            static_cast<std::uint64_t>(captured.source.source_full_frames),
            captured.source.prepared->view().format().channel_count(),
            static_cast<std::uint64_t>(captured.reference.full_frames),captured.reference.channels);
        const auto sample=offline::current_resource_sample(
            !qualification->playback_admission||qualification->playback_admission->allows());
        offline::ResourceLedger ledger;
        if(envelope&&sample&&ledger.begin(1)&&ledger.sample(*sample,offline::ResourceLedger::Clock::now())) {
            const auto ticket=ledger.reserve(*envelope,offline::ResourceLedger::Clock::now());
            if(ticket&&ledger.materialize(*ticket,offline::ResourceLedger::Clock::now())&&
               (!qualification->playback_admission||qualification->playback_admission->allows())) {
                offline::SerialWorker executor;
                using Clock=std::chrono::steady_clock;
                Clock::time_point p0,p1,g0,g1;
                auto pair=executor.execute_independent_pair([&]{
                    p0=Clock::now();auto r=observe_prepared();p1=Clock::now();return r;
                },[&]{
                    g0=Clock::now();auto r=observe_gold();g1=Clock::now();return r;
                });
                const auto overlap=std::min(p1,g1)-std::max(p0,g0);
                qualification->overlap_us=std::max<std::int64_t>(0,
                    std::chrono::duration_cast<std::chrono::microseconds>(overlap).count());
                qualification->dedicated=executor.worker_calls()==1;
                prepared_result.emplace(std::move(pair.first));
                gold_result.emplace(std::move(pair.second));
                // All concurrent analysis has joined. The local charge
                // covers this isolated qualification region only; the
                // retained facts below remain part of the serial session.
                // A full production ledger must account for their lifetime.
            }
        }
    }
#endif
    if(!prepared_result)prepared_result.emplace(observe_prepared());
    auto& prepared=*prepared_result;
    if(!prepared)return R::failure(*prepared.error());
    if(cancellation&&cancellation->load(std::memory_order_acquire))
        return fail("L3_PRODUCT_NATIVE_PAIR_CANCELLED_AFTER_PREPARED");
    if(!gold_result)gold_result.emplace(observe_gold());
    auto& gold=*gold_result;
    if(!gold)return R::failure(*gold.error());
    if(cancellation&&cancellation->load(std::memory_order_acquire))
        return fail("L3_PRODUCT_NATIVE_PAIR_CANCELLED_AFTER_REFERENCE");
    // Gold's large decoded PCM is allowed to release here: all
    // original native feature families retain their exact observations.
    // No second full PCM copy or duplicate full M20 Fourier pass.
    OriginalPreparedReferenceNativeFacts pair{
        std::move(*prepared.value()),
        std::move(gold.value()->original_full_m05_m06)};
    if(!original_pair_matches_product_owner(pair,stamp))
        return fail("L3_PRODUCT_NATIVE_PAIR_ORIGINAL_GENERATION_MISMATCH");
    return R::success(std::move(pair));
}
} // namespace rgsml::app::l3_automatch
