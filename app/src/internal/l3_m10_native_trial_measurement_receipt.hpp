#pragma once
// Nonpublishing single-use native measurement receipt. Only the actual
// native renderer can construct it. Borrowed job must remain immutable
// and alive until retirement. No cache, scoring or attempt authority.
#include "l3_m10_p2_full_native_evidence.hpp"
#include "l3_m10_native_scope_key.hpp"
#include <memory>
namespace rgsml::app::l3_automatch::m10_frozen {
class NativeTrialMeasurementReceipt final {
public:
    using Result=core::Result<M10P2FullNativeEvidence>;
    NativeTrialMeasurementReceipt(const NativeTrialMeasurementReceipt&)=delete;
    NativeTrialMeasurementReceipt& operator=(const NativeTrialMeasurementReceipt&)=delete;
    [[nodiscard]] static std::unique_ptr<NativeTrialMeasurementReceipt> execute(
        const M10P2RealNativeProductJob& job,ProductNativeOnePassSpec spec,
        const M10P2ExactPrefix* pre_p2=nullptr,
        const std::atomic<bool>* cancellation=nullptr,
        const M10ExactFixedPrefix* fixed=nullptr)
    {
        auto scope=exact_native_analysis_scope_content(spec);
        if(!scope)return {};
        const bool retain=spec.retain_native_spectral_energy;
        auto measured=measure_m10_p2_full_native_once(job,std::move(spec),
            pre_p2,cancellation,fixed);
        return std::unique_ptr<NativeTrialMeasurementReceipt>(
            new NativeTrialMeasurementReceipt(job,std::move(*scope),retain,std::move(measured)));
    }
    [[nodiscard]] std::optional<Result> take_for(
        const M10P2RealNativeProductJob& job,const ProductNativeOnePassSpec& spec)
    {
        if(&job!=job_||!measured_||retain_!=spec.retain_native_spectral_energy||
           exact_native_analysis_scope_content(spec)!=std::optional<ExactCacheBytes>{scope_})return {};
        if(*measured_&&!job.result_has_expected_scope(measured_->value()->native.actual.rendered))
            return {};
        auto result=std::move(measured_);
        measured_.reset();
        return result;
    }
private:
    NativeTrialMeasurementReceipt(const M10P2RealNativeProductJob& job,ExactCacheBytes scope,
        bool retain,Result measured)
        :job_(&job),scope_(std::move(scope)),retain_(retain),measured_(std::move(measured)){}
    const M10P2RealNativeProductJob* job_;
    ExactCacheBytes scope_;
    bool retain_{};
    std::optional<Result> measured_;
};
} // namespace rgsml::app::l3_automatch::m10_frozen
