#pragma once
#include "rp_product_raw_session.hpp"
#include "rp_dehum_gq_reference.hpp"

namespace rgsml::app::internal {
// Private synchronous leased adapter, not an actual host capture or
// owner publication. The move-only scratch ticket must have been issued
// by the existing owner ledger. Scope is one search; the result retains
// its charge until its buffers are destroyed. No nested executor.
class DehumGQLeasedStudy final {
public:
    DehumGQLeasedStudy(RpProductRawSession::DehumGQScratch scratch,DehumGQConditionalStudy result)
        :scratch_(std::move(scratch)),result_(std::move(result)){}
    DehumGQLeasedStudy(const DehumGQLeasedStudy&)=delete;
    DehumGQLeasedStudy& operator=(const DehumGQLeasedStudy&)=delete;
    DehumGQLeasedStudy(DehumGQLeasedStudy&&) noexcept=default;
    DehumGQLeasedStudy& operator=(DehumGQLeasedStudy&&)=delete;
    [[nodiscard]] const DehumGQConditionalStudy& result()const noexcept{return result_;}
private:
    // Reverse destruction: release result buffers BEFORE the lease.
    RpProductRawSession::DehumGQScratch scratch_;
    DehumGQConditionalStudy result_;
};
template<class GateProvider>
[[nodiscard]] inline std::optional<DehumGQLeasedStudy> dehum_gq_leased_study(
    RpProductRawSession::DehumGQScratch scratch,
    const dsp::internal::DehumReferenceIntegratedSearch& search,
    std::span<const std::span<const double>> input,
    std::span<const std::span<const double>> hum,
    std::uint64_t fs,double radius,std::size_t sample_cap,
    const DehumGQStudyPremises& premises,GateProvider&& gate,
    offline::OfflineBatchExecutor& executor,const offline::BatchControls& controls,
    std::size_t lanes,bool parallel_safe_gates)
{
    if(input.empty()||!scratch.covers(input.front().size(),input.size(),search.plans.size(),lanes))return {};
    // Minimum retained element payload. The caller also reserves any
    // extra capacity/allocator overhead; provisional lane margins remain.
    constexpr auto bytes_per_plan=sizeof(dsp::internal::DehumReferenceComparison)+sizeof(offline::BatchReceipt)+sizeof(RpNativePcmDigest);
    if(search.plans.size()>scratch.retained_receipt_bytes()/bytes_per_plan)return {};
    const DehumGQStudyDispatch dispatch{executor,controls,lanes,true,parallel_safe_gates};
    auto study=dehum_gq_reference_conditional_study(search,input,hum,fs,radius,sample_cap,
        premises,std::forward<GateProvider>(gate),controls.cancellation,&dispatch);
    if(!study)return {};
    return DehumGQLeasedStudy{std::move(scratch),std::move(*study)};
}
}
