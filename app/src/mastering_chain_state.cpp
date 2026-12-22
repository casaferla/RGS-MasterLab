#include "mastering_chain_state.hpp"
#include "internal/l3_canonical_ordinary_additions.hpp"
#include "internal/dsp_ordinary_chain_reset.hpp"
#include <rgsml/dsp/multiband_eq_defaults.hpp>

#include <algorithm>
#include <limits>

#include <rgsml/core/error.hpp>

#include <QUuid>

#include <utility>

namespace rgsml::app {
namespace {

using rgsml::core::Error;
using rgsml::core::ErrorCode;
using rgsml::core::Result;
using rgsml::core::Status;
using rgsml::core::Uuid;
using namespace rgsml::dsp;

constexpr auto kGainTypeId = "rgsml.dsp.gain";
constexpr auto kEqTypeId = "rgsml.dsp.parametric-eq";
constexpr auto kMbeqTypeId = "rgsml.dsp.multiband-eq";
constexpr auto kCompressorTypeId = "rgsml.dsp.compressor";
constexpr auto kStereoMsTypeId = "rgsml.dsp.stereo-ms";
constexpr auto kStreamingP2TypeId = "rgsml.dsp.streaming-true-peak-limiter";
constexpr auto kDynamicEqTypeId = "rgsml.dsp.dynamic-eq";
constexpr auto kTransientTypeId = "rgsml.dsp.transient-shaper";

[[nodiscard]] Error chain_state_error(ErrorCode code, std::string category, std::string message)
{
    return Error{code, std::move(message), {{"category", std::move(category)}}};
}

}  // namespace

Result<MasteringChainState> MasteringChainState::create_default(
    const ModuleRegistry& registry,
    Uuid chain_id,
    ModuleInstanceId gain_id,
    ModuleInstanceId eq_id)
{
    const auto comp_uuid = *Uuid::parse(QUuid::createUuid().toString(QUuid::WithoutBraces).toLower().toStdString()).value();
    const auto comp_id = *ModuleInstanceId::from_uuid(comp_uuid).value();
    return create_default(registry, chain_id, gain_id, eq_id, comp_id);
}

Result<MasteringChainState> MasteringChainState::create_default(
    const ModuleRegistry& registry,
    Uuid chain_id,
    ModuleInstanceId gain_id,
    ModuleInstanceId eq_id,
    ModuleInstanceId compressor_id)
{
    auto default_gain = GainParameters::create(0.0);
    if (!default_gain) {
        return Result<MasteringChainState>::failure(*default_gain.error());
    }
    auto default_eq = ParametricEqParameters::create_legacy_default();
    if (!default_eq) {
        return Result<MasteringChainState>::failure(*default_eq.error());
    }
    auto default_comp = CompressorParameters::create_default();
    if (!default_comp) {
        return Result<MasteringChainState>::failure(*default_comp.error());
    }

    return create(
        registry,
        chain_id,
        gain_id,
        *default_gain.value(),
        false,
        eq_id,
        *default_eq.value(),
        false,
        compressor_id,
        *default_comp.value(),
        true);
}

Result<MasteringChainState> MasteringChainState::create_product_default(
    const ModuleRegistry& registry,
    Uuid chain_id,
    ModuleInstanceId gain_id,
    ModuleInstanceId eq_id,
    ModuleInstanceId compressor_id,
    ModuleInstanceId stereo_ms_id)
{
    auto default_ms = StereoMsParameters::create_default();
    if (!default_ms) {
        return Result<MasteringChainState>::failure(*default_ms.error());
    }
    return create_with_stereo_ms(
        registry, chain_id, gain_id, eq_id, compressor_id,
        stereo_ms_id, *default_ms.value(), true);
}

Result<MasteringChainState> MasteringChainState::with_native_mbeq(
    MasteringChainState baseline,ModuleInstanceId id,const MultiBandEqParameters& parameters)
{
    namespace can=l3_automatch::canonical;
    const auto fail=[](){
        return Result<MasteringChainState>::failure(
            Error{ErrorCode::InvalidState,"NATIVE_MBEQ_BOOTSTRAP_INVALID"});
    };
    if(baseline.m18_chain_admission_installed()||baseline.native_mbeq_id_||
       !baseline.registry_||!is_native_mbeq_neutral(parameters))return fail();
    const auto gap=baseline.instances().size()-(baseline.streaming_p2_preview_id_?1U:0U);
    const can::OrdinaryAddition add{gap,id,kMbeqTypeId,parameters};
    const auto graph=can::stage_ordinary_additions(baseline.registry_,baseline.chain_,
        baseline.execution_bindings(),std::span<const can::OrdinaryAddition>{&add,1});
    if(!graph)return fail();
    auto staged=baseline.prepare_ordinary_additions_state(graph->chain,graph->bindings);
    if(!staged)return staged;
    auto& next=*staged.value();
    if(!next.chain_.set_user_bypass(id,true))return fail();
    next.native_mbeq_id_=id;
    return staged;
}

Result<MasteringChainState> MasteringChainState::with_manual_match_dsps(
    MasteringChainState baseline,
    ModuleInstanceId dynamic_id, DynamicEqParameters dynamic_parameters,
    ModuleInstanceId transient_id, TransientShaperParameters transient_parameters)
{
    const auto fail=[](const char* message) {
        return Result<MasteringChainState>::failure(Error{ErrorCode::InvalidState,message});
    };
    if(baseline.m18_chain_admission_installed() || !baseline.registry_)
        return fail("MANUAL_MATCH_DSP_REQUIRES_PRE_WRITER_REGISTRY");
    if(baseline.dynamic_eq_id_ || baseline.dynamic_eq_params_ ||
       baseline.transient_shaper_id_ || baseline.transient_shaper_params_)
        return fail("MANUAL_MATCH_DSP_ALREADY_PRESENT");
    if(!baseline.registry_->has_factory(kDynamicEqTypeId) ||
       !baseline.registry_->has_factory(kTransientTypeId))
        return fail("MANUAL_MATCH_DSP_FACTORY_MISSING");
    if(dynamic_id.uuid().is_nil() || transient_id.uuid().is_nil() ||
       dynamic_id==transient_id)
        return fail("MANUAL_MATCH_DSP_INVALID_IDS");
    for(const auto& node:baseline.chain_.instances()) {
        if(node.instance_id()==dynamic_id || node.instance_id()==transient_id)
            return fail("MANUAL_MATCH_DSP_DUPLICATE_ID");
    }
    // Existing canonical MANUAL topology has Gain, EQ, Compressor.
    // Reject unknown order; never silently move an existing user node.
    const auto nodes=baseline.chain_.instances();
    if(nodes.size()<3 || nodes[0].instance_id()!=baseline.gain_id_ ||
       nodes[1].instance_id()!=baseline.eq_id_ ||
       nodes[2].instance_id()!=baseline.compressor_id_)
        return fail("MANUAL_MATCH_DSP_UNEXPECTED_ORDER");
    auto status=baseline.chain_.add(dynamic_id,kDynamicEqTypeId,2U);
    if(!status)return Result<MasteringChainState>::failure(*status.error());
    status=baseline.chain_.set_user_bypass(dynamic_id,true);
    if(!status)return Result<MasteringChainState>::failure(*status.error());
    status=baseline.chain_.add(transient_id,kTransientTypeId,3U);
    if(!status)return Result<MasteringChainState>::failure(*status.error());
    status=baseline.chain_.set_user_bypass(transient_id,true);
    if(!status)return Result<MasteringChainState>::failure(*status.error());
    baseline.dynamic_eq_id_=dynamic_id;
    baseline.dynamic_eq_params_=std::move(dynamic_parameters);
    baseline.transient_shaper_id_=transient_id;
    baseline.transient_shaper_params_=std::move(transient_parameters);
    return Result<MasteringChainState>::success(std::move(baseline));
}

Result<MasteringChainState> MasteringChainState::with_streaming_true_peak_preview(
    MasteringChainState baseline,
    ModuleInstanceId p2_id,
    StreamingTruePeakLimiterParameters parameters,
    bool bypassed)
{
    // This constructs an ephemeral research state, never a persisted project.
    // Reject admission after a Product M18 epoch is installed; caller must
    // create the preview state before the Product writer starts.
    if (baseline.m18_chain_admission_installed()) {
        return Result<MasteringChainState>::failure(chain_state_error(
            ErrorCode::InvalidState, "P2_PREVIEW_M18_EPOCH_ACTIVE",
            "Cannot install research P2 after the Product writer epoch begins."));
    }
    if (baseline.streaming_p2_preview_id_) {
        return Result<MasteringChainState>::failure(chain_state_error(
            ErrorCode::InvalidState, "P2_PREVIEW_ALREADY_PRESENT",
            "Only one research Streaming True Peak Limiter is allowed."));
    }
    if (!baseline.registry_) {
        return Result<MasteringChainState>::failure(chain_state_error(
            ErrorCode::InvalidState, "P2_PREVIEW_NO_REGISTRY",
            "Streaming P2 requires an immutable opt-in registry."));
    }
    if (p2_id.uuid().is_nil()) {
        return Result<MasteringChainState>::failure(chain_state_error(
            ErrorCode::InvalidArgument, "P2_PREVIEW_INVALID_INSTANCE_ID",
            "P2 instance ID must be non-nil."));
    }
    for (const auto& instance : baseline.chain_.instances()) {
        if (instance.instance_id() == p2_id) {
            return Result<MasteringChainState>::failure(chain_state_error(
                ErrorCode::InvalidArgument, "P2_PREVIEW_DUPLICATE_INSTANCE_ID",
                "P2 must have a unique module instance ID."));
        }
    }
    auto descriptor = baseline.registry_->find_descriptor(kStreamingP2TypeId);
    if (!descriptor || !baseline.registry_->has_factory(kStreamingP2TypeId)) {
        return Result<MasteringChainState>::failure(chain_state_error(
            ErrorCode::UnsupportedOperation, "P2_PREVIEW_NOT_REGISTERED",
            "P2 preview requires an explicit opt-in Product registry."));
    }
    const auto added = baseline.chain_.add(
        p2_id,kStreamingP2TypeId,baseline.chain_.instances().size());
    if (!added) {
        return Result<MasteringChainState>::failure(*added.error());
    }
    if (bypassed) {
        const auto bypass = baseline.chain_.set_user_bypass(p2_id,true);
        if (!bypass) {
            return Result<MasteringChainState>::failure(*bypass.error());
        }
    }
    baseline.streaming_p2_preview_id_ = p2_id;
    baseline.streaming_p2_preview_params_ = parameters;
    return Result<MasteringChainState>::success(std::move(baseline));
}

Result<MasteringChainState> MasteringChainState::create_with_stereo_ms(
    const ModuleRegistry& registry,
    Uuid chain_id,
    ModuleInstanceId gain_id,
    ModuleInstanceId eq_id,
    ModuleInstanceId compressor_id,
    ModuleInstanceId stereo_ms_id,
    StereoMsParameters stereo_ms_params,
    bool stereo_ms_bypassed)
{
    if (stereo_ms_id.uuid().is_nil()
        || stereo_ms_id == gain_id
        || stereo_ms_id == eq_id
        || stereo_ms_id == compressor_id) {
        return Result<MasteringChainState>::failure(chain_state_error(
            ErrorCode::InvalidArgument, "DUPLICATE_MODULE_INSTANCE_ID",
            "Stereo/M-S requires a distinct non-nil module instance ID."));
    }
    auto candidate = create_default(registry, chain_id, gain_id, eq_id, compressor_id);
    if (!candidate) {
        return candidate;
    }
    auto& state = *candidate.value();
    auto status = state.chain_.add(
        stereo_ms_id, kStereoMsTypeId, state.chain_.instances().size());
    if (!status) {
        return Result<MasteringChainState>::failure(*status.error());
    }
    if (stereo_ms_bypassed) {
        status = state.chain_.set_user_bypass(stereo_ms_id, true);
        if (!status) {
            return Result<MasteringChainState>::failure(*status.error());
        }
    }
    state.stereo_ms_id_ = stereo_ms_id;
    state.stereo_ms_params_ = std::move(stereo_ms_params);
    return candidate;
}

Result<MasteringChainState> MasteringChainState::create(
    const ModuleRegistry& registry,
    Uuid chain_id,
    ModuleInstanceId gain_id,
    GainParameters gain_params,
    bool gain_bypassed,
    ModuleInstanceId eq_id,
    ParametricEqParameters eq_params,
    bool eq_bypassed)
{
    const auto comp_uuid = *Uuid::parse(QUuid::createUuid().toString(QUuid::WithoutBraces).toLower().toStdString()).value();
    const auto comp_id = *ModuleInstanceId::from_uuid(comp_uuid).value();
    const auto comp_params = *CompressorParameters::create_default().value();
    return create(
        registry,
        chain_id,
        gain_id,
        std::move(gain_params),
        gain_bypassed,
        eq_id,
        std::move(eq_params),
        eq_bypassed,
        comp_id,
        comp_params,
        true);
}

Result<MasteringChainState> MasteringChainState::create(
    const ModuleRegistry& registry,
    Uuid chain_id,
    ModuleInstanceId gain_id,
    GainParameters gain_params,
    bool gain_bypassed,
    ModuleInstanceId eq_id,
    ParametricEqParameters eq_params,
    bool eq_bypassed,
    ModuleInstanceId compressor_id,
    CompressorParameters compressor_params,
    bool compressor_bypassed)
{
    if (chain_id.is_nil()) {
        return Result<MasteringChainState>::failure(chain_state_error(
            ErrorCode::InvalidArgument,
            "INVALID_CHAIN_ID",
            "MasteringChainState requires an explicit non-nil chain_id."));
    }
    if (gain_id.uuid().is_nil()) {
        return Result<MasteringChainState>::failure(chain_state_error(
            ErrorCode::InvalidArgument,
            "INVALID_MODULE_INSTANCE_ID",
            "MasteringChainState requires an explicit non-nil gain_instance_id."));
    }
    if (eq_id.uuid().is_nil()) {
        return Result<MasteringChainState>::failure(chain_state_error(
            ErrorCode::InvalidArgument,
            "INVALID_MODULE_INSTANCE_ID",
            "MasteringChainState requires an explicit non-nil eq_instance_id."));
    }
    if (compressor_id.uuid().is_nil()) {
        return Result<MasteringChainState>::failure(chain_state_error(
            ErrorCode::InvalidArgument,
            "INVALID_MODULE_INSTANCE_ID",
            "MasteringChainState requires an explicit non-nil compressor_instance_id."));
    }
    if (gain_id == eq_id || gain_id == compressor_id || eq_id == compressor_id) {
        return Result<MasteringChainState>::failure(chain_state_error(
            ErrorCode::InvalidArgument,
            "DUPLICATE_MODULE_INSTANCE_ID",
            "Gain, Parametric EQ, and Compressor module instance IDs must be unique."));
    }

    auto reg_ptr = std::make_shared<const ModuleRegistry>(registry);

    auto chain_res = ProcessingChain::create(
        *reg_ptr,
        ProcessingChainContext{ProcessingStage::MASTER, ChainSegment::MANUAL});
    if (!chain_res) {
        return Result<MasteringChainState>::failure(*chain_res.error());
    }
    auto chain = std::move(*chain_res.value());

    auto gain_add_status = chain.add(gain_id, kGainTypeId, 0U);
    if (!gain_add_status) {
        return Result<MasteringChainState>::failure(*gain_add_status.error());
    }
    if (gain_bypassed) {
        auto bypass_status = chain.set_user_bypass(gain_id, true);
        if (!bypass_status) {
            return Result<MasteringChainState>::failure(*bypass_status.error());
        }
    }

    auto eq_add_status = chain.add(eq_id, kEqTypeId, 1U);
    if (!eq_add_status) {
        return Result<MasteringChainState>::failure(*eq_add_status.error());
    }
    if (eq_bypassed) {
        auto bypass_status = chain.set_user_bypass(eq_id, true);
        if (!bypass_status) {
            return Result<MasteringChainState>::failure(*bypass_status.error());
        }
    }

    auto comp_add_status = chain.add(compressor_id, kCompressorTypeId, 2U);
    if (!comp_add_status) {
        return Result<MasteringChainState>::failure(*comp_add_status.error());
    }
    if (compressor_bypassed) {
        auto bypass_status = chain.set_user_bypass(compressor_id, true);
        if (!bypass_status) {
            return Result<MasteringChainState>::failure(*bypass_status.error());
        }
    }

    return Result<MasteringChainState>::success(MasteringChainState{
        std::move(reg_ptr),
        chain_id,
        std::move(chain),
        gain_id,
        std::move(gain_params),
        eq_id,
        std::move(eq_params),
        compressor_id,
        std::move(compressor_params)});
}

Result<MasteringChainState> MasteringChainState::restore(
    std::shared_ptr<const ModuleRegistry> registry,
    Uuid chain_id,
    ProcessingChain chain,
    ModuleInstanceId gain_id,
    GainParameters gain_params,
    ModuleInstanceId eq_id,
    ParametricEqParameters eq_params)
{
    const auto comp_uuid = *Uuid::parse(QUuid::createUuid().toString(QUuid::WithoutBraces).toLower().toStdString()).value();
    const auto comp_id = *ModuleInstanceId::from_uuid(comp_uuid).value();
    const auto comp_params = *CompressorParameters::create_default().value();
    return restore(
        std::move(registry),
        chain_id,
        std::move(chain),
        gain_id,
        std::move(gain_params),
        eq_id,
        std::move(eq_params),
        comp_id,
        comp_params);
}

Result<MasteringChainState> MasteringChainState::restore(
    std::shared_ptr<const ModuleRegistry> registry,
    Uuid chain_id,
    ProcessingChain chain,
    ModuleInstanceId gain_id,
    GainParameters gain_params,
    ModuleInstanceId eq_id,
    ParametricEqParameters eq_params,
    ModuleInstanceId compressor_id,
    CompressorParameters compressor_params,
    std::optional<ModuleInstanceId> stereo_ms_id,
    std::optional<StereoMsParameters> stereo_ms_params,
    std::optional<ModuleInstanceId> streaming_p2_id,
    std::optional<StreamingTruePeakLimiterParameters> streaming_p2_params,
    std::optional<ModuleInstanceId> dynamic_eq_id,
    std::optional<DynamicEqParameters> dynamic_eq_params,
    std::optional<ModuleInstanceId> transient_shaper_id,
    std::optional<TransientShaperParameters> transient_shaper_params)
{
    if (!registry) {
        return Result<MasteringChainState>::failure(chain_state_error(
            ErrorCode::InvalidArgument,
            "NO_REGISTRY",
            "MasteringChainState restore requires a valid module registry."));
    }
    if (chain_id.is_nil()) {
        return Result<MasteringChainState>::failure(chain_state_error(
            ErrorCode::InvalidArgument,
            "INVALID_CHAIN_ID",
            "MasteringChainState requires an explicit non-nil chain_id."));
    }
    if (gain_id.uuid().is_nil()) {
        return Result<MasteringChainState>::failure(chain_state_error(
            ErrorCode::InvalidArgument,
            "INVALID_MODULE_INSTANCE_ID",
            "MasteringChainState requires an explicit non-nil gain_instance_id."));
    }
    if (eq_id.uuid().is_nil()) {
        return Result<MasteringChainState>::failure(chain_state_error(
            ErrorCode::InvalidArgument,
            "INVALID_MODULE_INSTANCE_ID",
            "MasteringChainState requires an explicit non-nil eq_instance_id."));
    }
    if (compressor_id.uuid().is_nil()) {
        return Result<MasteringChainState>::failure(chain_state_error(
            ErrorCode::InvalidArgument,
            "INVALID_MODULE_INSTANCE_ID",
            "MasteringChainState requires an explicit non-nil compressor_instance_id."));
    }
    if (gain_id == eq_id || gain_id == compressor_id || eq_id == compressor_id) {
        return Result<MasteringChainState>::failure(chain_state_error(
            ErrorCode::InvalidArgument,
            "DUPLICATE_MODULE_INSTANCE_ID",
            "Gain, Parametric EQ, and Compressor module instance IDs must be unique."));
    }
    // Do not guess a fourth module from chain length alone. A missing half
    // of this typed identity/payload pair would discard persisted DSP state.
    if (stereo_ms_id.has_value() != stereo_ms_params.has_value()) {
        return Result<MasteringChainState>::failure(chain_state_error(
            ErrorCode::InvalidArgument, "STEREO_MS_INCOMPLETE_RESTORE",
            "Stereo/M-S restore requires both identity and parameters."));
    }
    if (stereo_ms_id && (stereo_ms_id->uuid().is_nil()
        || *stereo_ms_id == gain_id || *stereo_ms_id == eq_id
        || *stereo_ms_id == compressor_id)) {
        return Result<MasteringChainState>::failure(chain_state_error(
            ErrorCode::InvalidArgument, "STEREO_MS_DUPLICATE_RESTORE",
            "Stereo/M-S restore requires a unique non-nil instance ID."));
    }
    if (streaming_p2_id.has_value() != streaming_p2_params.has_value()) {
        return Result<MasteringChainState>::failure(chain_state_error(
            ErrorCode::InvalidArgument, "P2_INCOMPLETE_RESTORE",
            "Streaming P2 requires both typed parameters and instance identity."));
    }
    // The preview P2 is the fifth MANUAL processor, AFTER Stereo/M-S.
    // Never reinterpret a historical 3/4-node saved project as a P2 graph.
    if (streaming_p2_id &&
        (!stereo_ms_id || streaming_p2_id->uuid().is_nil()
         || *streaming_p2_id == gain_id || *streaming_p2_id == eq_id
         || *streaming_p2_id == compressor_id
         || *streaming_p2_id == *stereo_ms_id
         || !registry->has_factory(kStreamingP2TypeId))) {
        return Result<MasteringChainState>::failure(chain_state_error(
            ErrorCode::InvalidArgument, "P2_INVALID_RESTORE",
            "Streaming P2 requires an opt-in factory and unique fifth identity."));
    }
    if (chain.context().stage != ProcessingStage::MASTER || chain.context().segment != ChainSegment::MANUAL) {
        return Result<MasteringChainState>::failure(chain_state_error(
            ErrorCode::InvalidArgument,
            "INVALID_CHAIN_CONTEXT",
            "MasteringChainState requires a MASTER/MANUAL processing chain context."));
    }
    const bool extended=dynamic_eq_id.has_value();
    if(extended!=dynamic_eq_params.has_value() ||
       extended!=transient_shaper_id.has_value() ||
       extended!=transient_shaper_params.has_value() ||
       (extended && (!registry->has_factory(kDynamicEqTypeId) ||
                     !registry->has_factory(kTransientTypeId)))) {
        return Result<MasteringChainState>::failure(chain_state_error(
            ErrorCode::InvalidArgument,"MANUAL_MATCH_DSP_INCOMPLETE_RESTORE",
            "Manual Dynamic EQ and Transient Shaper require both typed identities and factories."));
    }
    const std::size_t offset=extended?2U:0U;
    if (chain.instances().size() != (streaming_p2_id ? 5U : stereo_ms_id ? 4U : 3U)+offset) {
        return Result<MasteringChainState>::failure(chain_state_error(
            ErrorCode::InvalidArgument,
            "INVALID_MODULE_COUNT",
            "MasteringChainState requires 3/4 legacy modules or exactly 5 with typed P2."));
    }
    if (chain.instances()[0].instance_id() != gain_id || chain.instances()[0].module_type_id() != kGainTypeId) {
        return Result<MasteringChainState>::failure(chain_state_error(
            ErrorCode::InvalidArgument,
            "INVALID_GAIN_MODULE",
            "Module 0 must be Input Gain with matching instance_id."));
    }
    if (chain.instances()[1].instance_id() != eq_id || chain.instances()[1].module_type_id() != kEqTypeId) {
        return Result<MasteringChainState>::failure(chain_state_error(
            ErrorCode::InvalidArgument,
            "INVALID_EQ_MODULE",
            "Module 1 must be Parametric EQ with matching instance_id."));
    }
    if(extended &&
       (chain.instances()[2].instance_id()!=*dynamic_eq_id ||
        chain.instances()[2].module_type_id()!=kDynamicEqTypeId ||
        chain.instances()[3].instance_id()!=*transient_shaper_id ||
        chain.instances()[3].module_type_id()!=kTransientTypeId)) {
        return Result<MasteringChainState>::failure(chain_state_error(
            ErrorCode::InvalidArgument,"MANUAL_MATCH_DSP_INVALID_ORDER",
            "Manual Dynamic EQ and Transient Shaper must precede Compressor."));
    }
    if (chain.instances()[2+offset].instance_id() != compressor_id || chain.instances()[2+offset].module_type_id() != kCompressorTypeId) {
        return Result<MasteringChainState>::failure(chain_state_error(
            ErrorCode::InvalidArgument,
            "INVALID_COMPRESSOR_MODULE",
            "Module 2 must be Compressor with matching instance_id."));
    }
    if (stereo_ms_id && (chain.instances()[3+offset].instance_id() != *stereo_ms_id
        || chain.instances()[3+offset].module_type_id() != kStereoMsTypeId)) {
        return Result<MasteringChainState>::failure(chain_state_error(
            ErrorCode::InvalidArgument, "INVALID_STEREO_MS_MODULE",
            "Module 3 must be Stereo/M-S with matching instance_id."));
    }

    if (streaming_p2_id &&
        (chain.instances()[4+offset].instance_id() != *streaming_p2_id
         || chain.instances()[4+offset].module_type_id() != kStreamingP2TypeId)) {
        return Result<MasteringChainState>::failure(chain_state_error(
            ErrorCode::InvalidArgument, "P2_INVALID_FIFTH_MODULE",
            "Streaming P2 must be the fifth MANUAL node with exact typed identity."));
    }
    MasteringChainState restored{
        std::move(registry),
        chain_id,
        std::move(chain),
        gain_id,
        std::move(gain_params),
        eq_id,
        std::move(eq_params),
        compressor_id,
        std::move(compressor_params)};
    restored.dynamic_eq_id_=std::move(dynamic_eq_id);
    restored.dynamic_eq_params_=std::move(dynamic_eq_params);
    restored.transient_shaper_id_=std::move(transient_shaper_id);
    restored.transient_shaper_params_=std::move(transient_shaper_params);
    restored.stereo_ms_id_ = std::move(stereo_ms_id);
    restored.stereo_ms_params_ = std::move(stereo_ms_params);
    restored.streaming_p2_preview_id_ = std::move(streaming_p2_id);
    restored.streaming_p2_preview_params_ = std::move(streaming_p2_params);
    return Result<MasteringChainState>::success(std::move(restored));
}

MasteringChainState::MasteringChainState(
    std::shared_ptr<const ModuleRegistry> registry,
    Uuid chain_id,
    ProcessingChain chain,
    ModuleInstanceId gain_id,
    GainParameters gain_params,
    ModuleInstanceId eq_id,
    ParametricEqParameters eq_params,
    ModuleInstanceId compressor_id,
    CompressorParameters compressor_params) noexcept
    : registry_(std::move(registry))
    , chain_id_(chain_id)
    , chain_(std::move(chain))
    , gain_id_(gain_id)
    , gain_params_(std::move(gain_params))
    , eq_id_(eq_id)
    , eq_params_(std::move(eq_params))
    , compressor_id_(compressor_id)
    , compressor_params_(std::move(compressor_params))
{
}

const Uuid& MasteringChainState::chain_id() const noexcept { return chain_id_; }
const ProcessingChain& MasteringChainState::chain() const noexcept { return chain_; }
std::shared_ptr<const ModuleRegistry> MasteringChainState::registry_snapshot() const noexcept { return registry_; }
std::span<const ModuleInstance> MasteringChainState::instances() const noexcept { return chain_.instances(); }
std::size_t MasteringChainState::module_count() const noexcept { return chain_.instances().size(); }

const ModuleInstanceId& MasteringChainState::gain_instance_id() const noexcept { return gain_id_; }
const ModuleInstanceId& MasteringChainState::eq_instance_id() const noexcept { return eq_id_; }
const ModuleInstanceId& MasteringChainState::compressor_instance_id() const noexcept { return compressor_id_; }
const std::optional<ModuleInstanceId>& MasteringChainState::stereo_ms_instance_id() const noexcept { return stereo_ms_id_; }
const std::optional<ModuleInstanceId>& MasteringChainState::streaming_p2_preview_instance_id() const noexcept { return streaming_p2_preview_id_; }
const std::optional<StreamingTruePeakLimiterParameters>& MasteringChainState::streaming_p2_preview_parameters() const noexcept { return streaming_p2_preview_params_; }

Result<std::reference_wrapper<const ModuleInstance>> MasteringChainState::gain_instance() const
{
    return chain_.find_instance(gain_id_);
}

Result<std::reference_wrapper<const ModuleInstance>> MasteringChainState::eq_instance() const
{
    return chain_.find_instance(eq_id_);
}

Result<std::reference_wrapper<const ModuleInstance>> MasteringChainState::compressor_instance() const
{
    return chain_.find_instance(compressor_id_);
}

Result<std::reference_wrapper<const ModuleInstance>> MasteringChainState::stereo_ms_instance() const
{
    if (!stereo_ms_id_) {
        return Result<std::reference_wrapper<const ModuleInstance>>::failure(
            chain_state_error(ErrorCode::InvalidState, "STEREO_MS_NOT_PRESENT",
                              "Stereo/M-S is not in this product chain."));
    }
    return chain_.find_instance(*stereo_ms_id_);
}

Result<std::reference_wrapper<const ModuleDescriptor>> MasteringChainState::find_descriptor(std::string_view type_id) const
{
    if (!registry_) {
        return Result<std::reference_wrapper<const ModuleDescriptor>>::failure(
            chain_state_error(ErrorCode::InvalidState, "NO_REGISTRY", "MasteringChainState has no valid registry."));
    }
    return registry_->find_descriptor(type_id);
}

void MasteringChainState::set_private_m18_chain_mutation_admission(
    M18MutationAdmission gate)
{
    // Only the Product's original writer may replace or remove an active
    // gate. Callback reentrancy must not be allowed to uninstall itself.
    if(m18MutationAdmission_.admitting)return;
    if(m18MutationAdmission_.callback
       &&std::this_thread::get_id()!=m18MutationAdmission_.ownerThread)
        return;
    if(gate) {
        m18MutationAdmission_.ownerThread=std::this_thread::get_id();
        m18MutationAdmission_.callback=
            std::make_shared<M18MutationAdmission>(std::move(gate));
    } else {
        m18MutationAdmission_.callback.reset();
        m18MutationAdmission_.ownerThread={};
    }
}

void MasteringChainState::adopt_chain_after_authorized_project_open(
    MasteringChainState replacement)
{
    // Keep the active Product epoch policy when replacing the authoritative
    // chain from an already-admitted Project transaction. The restored
    // project's private runtime guard must never overwrite Product policy.
    auto existing=std::move(m18MutationAdmission_);
    *this=std::move(replacement);
    m18MutationAdmission_=std::move(existing);
}

Status MasteringChainState::admit_m18_chain_mutation(
    const char* operation) const
{
    if(m18MutationAdmission_.transferFrozen)
        return Status::failure(Error{ErrorCode::InvalidState,
            "MANUAL_MATCH_TRANSFER_REQUIRES_TRANSACTIONAL_EDIT"});
    if(!m18MutationAdmission_.callback
       ||!(*m18MutationAdmission_.callback))
        return Status::success();
    if(std::this_thread::get_id()!=m18MutationAdmission_.ownerThread)
        return Status::failure(Error{
            ErrorCode::InvalidState,
            "M18_CHAIN_MUTATION_WRONG_OWNER_THREAD"});
    if(m18MutationAdmission_.admitting)
        return Status::failure(Error{
            ErrorCode::InvalidState,
            "M18_CHAIN_MUTATION_REENTRANT_ADMISSION"});
    m18MutationAdmission_.admitting=true;
    struct Reset final {
        bool* flag;
        ~Reset(){*flag=false;}
    } reset{&m18MutationAdmission_.admitting};
    try {return (*m18MutationAdmission_.callback)(operation);}
    catch(...) {
        return Status::failure(Error{
            ErrorCode::InvalidState,
            "M18_CHAIN_MUTATION_ADMISSION_THROWN"});
    }
}

const GainParameters& MasteringChainState::gain_parameters() const noexcept { return gain_params_; }

Status MasteringChainState::set_gain_parameters(const GainParameters& params)
{
    if(const auto allowed=admit_m18_chain_mutation("gain_parameters");
       !allowed)return allowed;
    gain_params_ = params;
    return Status::success();
}

const ParametricEqParameters& MasteringChainState::parametric_eq_parameters() const noexcept { return eq_params_; }

Status MasteringChainState::set_parametric_eq_parameters(const ParametricEqParameters& params)
{
    if(!additional_bindings_.empty())return set_instance_parameters(eq_id_,params);
    if(const auto allowed=admit_m18_chain_mutation("eq_parameters");
       !allowed)return allowed;
    eq_params_ = params;
    return Status::success();
}

const CompressorParameters& MasteringChainState::compressor_parameters() const noexcept { return compressor_params_; }

Status MasteringChainState::set_compressor_parameters(const CompressorParameters& params)
{
    if(const auto allowed=admit_m18_chain_mutation("compressor_parameters");
       !allowed)return allowed;
    compressor_params_ = params;
    return Status::success();
}

const std::optional<StereoMsParameters>& MasteringChainState::stereo_ms_parameters() const noexcept
{
    return stereo_ms_params_;
}

Status MasteringChainState::set_stereo_ms_parameters(const StereoMsParameters& params)
{
    if (!stereo_ms_id_ || !stereo_ms_params_) {
        return Status::failure(chain_state_error(ErrorCode::InvalidState,
            "STEREO_MS_NOT_PRESENT", "Cannot edit absent Stereo/M-S module."));
    }
    if(const auto allowed=admit_m18_chain_mutation("stereo_ms_parameters");
       !allowed)return allowed;
    stereo_ms_params_ = params;
    return Status::success();
}

Status MasteringChainState::set_dynamic_eq_parameters(const DynamicEqParameters& parameters)
{
    if(!dynamic_eq_id_ || !dynamic_eq_params_)
        return Status::failure(Error{ErrorCode::InvalidState,"MANUAL_DYNAMIC_EQ_NOT_PRESENT"});
    if(*dynamic_eq_params_==parameters)return Status::success();
    if(!additional_bindings_.empty())return set_instance_parameters(*dynamic_eq_id_,parameters);
    if(const auto allowed=admit_m18_chain_mutation("dynamic_eq_parameters");!allowed)return allowed;
    dynamic_eq_params_=parameters;
    return Status::success();
}

Status MasteringChainState::set_transient_shaper_parameters(const TransientShaperParameters& parameters)
{
    if(!transient_shaper_id_ || !transient_shaper_params_)
        return Status::failure(Error{ErrorCode::InvalidState,"MANUAL_TRANSIENT_SHAPER_NOT_PRESENT"});
    if(*transient_shaper_params_==parameters)return Status::success();
    if(const auto allowed=admit_m18_chain_mutation("transient_shaper_parameters");!allowed)return allowed;
    transient_shaper_params_=parameters;
    return Status::success();
}

Status MasteringChainState::acquire_manual_p2(ModuleInstanceId id,
    const StreamingTruePeakLimiterParameters& parameters)
{
    if(streaming_p2_preview_id_||streaming_p2_preview_params_||!registry_||
       !stereo_ms_id_||!registry_->has_factory(kStreamingP2TypeId)||id.uuid().is_nil())
        return Status::failure(Error{ErrorCode::InvalidState,"P2_MANUAL_ACQUISITION_UNAVAILABLE"});
    auto next=chain_;
    const auto added=next.add(id,kStreamingP2TypeId,next.instances().size());
    if(!added)return added;
    if(const auto allowed=admit_m18_chain_mutation("manual_p2_acquire");!allowed)return allowed;
    chain_=std::move(next);
    streaming_p2_preview_id_=id;
    streaming_p2_preview_params_=parameters;
    return Status::success();
}

Status MasteringChainState::release_manual_p2()
{
    if(!streaming_p2_preview_id_&&!streaming_p2_preview_params_)return Status::success();
    if(!streaming_p2_preview_id_||!streaming_p2_preview_params_)
        return Status::failure(Error{ErrorCode::InvalidState,"P2_MANUAL_OWNERSHIP_INCOMPLETE"});
    auto next=chain_;
    const auto removed=next.remove(*streaming_p2_preview_id_);
    if(!removed)return removed;
    if(const auto allowed=admit_m18_chain_mutation("manual_p2_release");!allowed)return allowed;
    chain_=std::move(next);
    streaming_p2_preview_id_.reset();
    streaming_p2_preview_params_.reset();
    return Status::success();
}

Status MasteringChainState::set_streaming_p2_preview_parameters(
    const StreamingTruePeakLimiterParameters& parameters)
{
    if (!streaming_p2_preview_id_ || !streaming_p2_preview_params_) {
        return Status::failure(chain_state_error(ErrorCode::InvalidState,
            "P2_PREVIEW_NOT_PRESENT", "No research P2 instance is installed."));
    }
    if (const auto allowed=admit_m18_chain_mutation("streaming_p2_preview_parameters");
        !allowed) return allowed;
    streaming_p2_preview_params_ = parameters;
    return Status::success();
}

Result<bool> MasteringChainState::is_bypassed(const ModuleInstanceId& instance_id) const
{
    auto inst_res = chain_.find_instance(instance_id);
    if (!inst_res) {
        return Result<bool>::failure(*inst_res.error());
    }
    return Result<bool>::success(inst_res.value()->get().user_bypass());
}

Status MasteringChainState::set_user_bypass(const ModuleInstanceId& instance_id, bool bypassed)
{
    if(const auto allowed=admit_m18_chain_mutation("module_bypass");
       !allowed)return allowed;
    return chain_.set_user_bypass(instance_id, bypassed);
}

core::Result<MasteringChainState> MasteringChainState::restore_ordinary_instance_graph(
    std::shared_ptr<const ModuleRegistry> registry,core::Uuid chainId,
    const ProcessingChain& graph,std::span<const ModuleExecutionBinding> bindings,
    const OrdinaryPrimaryIds& primary,std::span<const core::Uuid> protectedIds)
{
    namespace can=l3_automatch::canonical;
    const auto invalid=[](){
        return core::Result<MasteringChainState>::failure(
            Error{ErrorCode::InvalidState,"ORDINARY_INSTANCE_GRAPH_RESTORE_INVALID"});
    };
    const auto nodes=graph.instances();
    if(!registry||chainId.is_nil()||nodes.size()!=bindings.size()||
       graph.context()!=ProcessingChainContext{ProcessingStage::MASTER,ChainSegment::MANUAL}||
       !l3_automatch::m10_frozen::exact_native_graph_content(graph,bindings,*registry))return invalid();
    std::vector<ModuleInstanceId> ordered{primary.gain,primary.eq};
    if(primary.dynamic_eq.has_value()!=primary.transient.has_value())return invalid();
    if(primary.dynamic_eq){ordered.push_back(*primary.dynamic_eq);ordered.push_back(*primary.transient);}
    ordered.push_back(primary.compressor);
    if(primary.stereo)ordered.push_back(*primary.stereo);
    if(primary.p2)ordered.push_back(*primary.p2);
    std::vector<core::Uuid> ids{chainId};
    const auto remember=[&](core::Uuid value){
        if(value.is_nil()||std::find(ids.begin(),ids.end(),value)!=ids.end())return false;
        ids.push_back(value);return true;
    };
    for(const auto& id:protectedIds)if(!remember(id))return invalid();
    std::vector<ModuleInstance> baseNodes;
    std::vector<ModuleExecutionBinding> baseBindings,extra;
    std::size_t cursor=0;
    for(std::size_t i=0;i<nodes.size();++i){
        const auto& node=nodes[i];const auto& binding=bindings[i];
        if(!can::ordinary_streaming_type(node.module_type_id())||
           node.owner()!=ModuleOwner::USER||node.provenance()!=ModuleProvenance::MANUAL||
           node.link_state()!=ModuleLinkState::UNLINKED||node.semantic_node_id()||
           !remember(node.instance_id().uuid())||
           !registry->create_module(node.module_type_id(),binding.parameters))return invalid();
        if(const auto* eq=std::get_if<ParametricEqParameters>(&binding.parameters))
            for(const auto& band:eq->bands())if(!remember(band.band_id()))return invalid();
        if(const auto* eq=std::get_if<MultiBandEqParameters>(&binding.parameters))
            for(const auto& band:eq->bands())if(!remember(band.band_id()))return invalid();
        if(const auto* eq=std::get_if<DynamicEqParameters>(&binding.parameters))
            for(const auto& band:eq->bands())if(!remember(band.spec().band_id))return invalid();
        if(cursor<ordered.size()&&node.instance_id()==ordered[cursor]){
            baseNodes.push_back(node);baseBindings.push_back(binding);++cursor;
        }else{
            if(std::find(ordered.begin(),ordered.end(),node.instance_id())!=ordered.end()||
               node.module_type_id()==kStreamingP2TypeId)return invalid();
            extra.push_back(binding);
        }
    }
    if(cursor!=ordered.size()|| (primary.p2&&nodes.back().instance_id()!=*primary.p2))return invalid();
    const auto payload=[&](const ModuleInstanceId& id)->const ModuleParameterPayload*{
        for(const auto& b:baseBindings)if(b.instance_id==id)return &b.parameters;
        return nullptr;
    };
    const auto typed=[&]<class T>(const std::optional<ModuleInstanceId>& id)->std::optional<T>{
        if(!id)return {};
        const auto* p=payload(*id);
        const auto* value=p?std::get_if<T>(p):nullptr;
        return value?std::optional<T>(*value):std::nullopt;
    };
    const auto gain=typed.template operator()<GainParameters>(primary.gain);
    const auto eq=typed.template operator()<ParametricEqParameters>(primary.eq);
    const auto compressor=typed.template operator()<CompressorParameters>(primary.compressor);
    if(!gain||!eq||!compressor)return invalid();
    auto skeleton=ProcessingChain::restore(*registry,graph.context(),graph.revision(),std::move(baseNodes));
    if(!skeleton)return invalid();
    auto state=restore(registry,chainId,std::move(*skeleton.value()),
        primary.gain,*gain,primary.eq,*eq,primary.compressor,*compressor,
        primary.stereo,typed.template operator()<StereoMsParameters>(primary.stereo),
        primary.p2,typed.template operator()<StreamingTruePeakLimiterParameters>(primary.p2),
        primary.dynamic_eq,typed.template operator()<DynamicEqParameters>(primary.dynamic_eq),
        primary.transient,typed.template operator()<TransientShaperParameters>(primary.transient));
    if(!state)return state;
    auto restored=std::move(*state.value());
    auto full=ProcessingChain::restore(*registry,graph.context(),graph.revision(),
        std::vector<ModuleInstance>(nodes.begin(),nodes.end()));
    if(!full)return invalid();
    restored.chain_=std::move(*full.value());restored.additional_bindings_=std::move(extra);
    if(primary.native_mbeq){
        const auto node=restored.chain_.find_instance(*primary.native_mbeq);
        const auto binding=restored.execution_binding(*primary.native_mbeq);
        if(!node||node.value()->get().module_type_id()!=kMbeqTypeId||
           !binding||!std::holds_alternative<MultiBandEqParameters>(binding->parameters))return invalid();
        restored.native_mbeq_id_=primary.native_mbeq;
    }
    const auto exact_before=l3_automatch::m10_frozen::exact_native_graph_content(graph,bindings,*registry);
    const auto exact_after=l3_automatch::m10_frozen::exact_native_graph_content(
        restored.chain_,restored.execution_bindings(),*registry);
    if(!exact_before||!exact_after||*exact_before!=*exact_after)return invalid();
    const auto actual=restored.execution_bindings();
    if(!std::equal(actual.begin(),actual.end(),bindings.begin(),bindings.end()))return invalid();
    return core::Result<MasteringChainState>::success(std::move(restored));
}

core::Result<MasteringChainState> MasteringChainState::prepare_ordinary_additions_state(
    const dsp::ProcessingChain& nextChain,
    std::span<const ModuleExecutionBinding> nextBindings,
    std::span<const core::Uuid> protectedProjectIds) const
{
    namespace can=l3_automatch::canonical;
    const auto invalid=[](const char* reason){
        return core::Result<MasteringChainState>::failure(Error{ErrorCode::InvalidState,reason});
    };
    const auto prior=chain_.instances();
    const auto next=nextChain.instances();
    const auto before=execution_bindings();
    if(!registry_||prior.empty()||before.size()!=prior.size()||
       next.size()<=prior.size()||nextBindings.size()!=next.size()||
       nextChain.context()!=chain_.context())
        return invalid("ORDINARY_ADDITIONS_STATE_CONTEXT_INVALID");

    std::vector<core::Uuid> ids(protectedProjectIds.begin(),protectedProjectIds.end());
    ids.push_back(chain_id_);
    const auto reconstructed=can::reconstruct_ordinary_additions(registry_,chain_,before,nextChain,nextBindings,ids);
    if(!reconstructed)return invalid("ORDINARY_ADDITIONS_STATE_EXACT_RECONSTRUCTION_FAILED");
    const auto& additions=*reconstructed;
    auto staged=can::stage_ordinary_additions(registry_,chain_,before,additions,ids);
    if(!staged)return invalid("ORDINARY_ADDITIONS_STATE_EXACT_RECONSTRUCTION_FAILED");

    auto after=*this;
    after.chain_=std::move(staged->chain);
    for(const auto& add:additions){
        if(add.type==kStreamingP2TypeId){
            const auto* params=std::get_if<StreamingTruePeakLimiterParameters>(&add.parameters);
            if(!params||!after.stereo_ms_id_||after.streaming_p2_preview_id_||
               after.streaming_p2_preview_params_)
                return invalid("ORDINARY_ADDITIONS_STATE_TERMINAL_CONFLICT");
            after.streaming_p2_preview_id_=add.instance;
            after.streaming_p2_preview_params_=*params;
        }else{
            after.additional_bindings_.push_back({add.instance,add.parameters});
        }
    }
    const auto bindings=after.execution_bindings();
    if(!after.additional_band_ids_current()||
       !std::equal(bindings.begin(),bindings.end(),nextBindings.begin(),nextBindings.end()))
        return invalid("ORDINARY_ADDITIONS_STATE_BINDINGS_NOT_EXACT");
    return core::Result<MasteringChainState>::success(std::move(after));
}

bool MasteringChainState::is_removable_ordinary_addition(const dsp::ModuleInstanceId& id) const noexcept
{
    if(native_mbeq_id_&&id==*native_mbeq_id_)return false;
    const auto found=std::find_if(additional_bindings_.begin(),additional_bindings_.end(),
        [&](const auto& b){return b.instance_id==id;});
    if(found==additional_bindings_.end())return false;
    const auto node=chain_.find_instance(id);
    if(!node||!registry_)return false;
    const auto& n=node.value()->get();
    const auto type=n.module_type_id();
    return n.owner()==ModuleOwner::USER&&n.provenance()==ModuleProvenance::MANUAL&&
        n.link_state()==ModuleLinkState::UNLINKED&&!n.semantic_node_id()&&
        type!=kStreamingP2TypeId&&l3_automatch::canonical::ordinary_streaming_type(type);
}

core::Result<MasteringChainState> MasteringChainState::prepare_ordinary_removal_state(
    const dsp::ModuleInstanceId& id) const
{
    using R=core::Result<MasteringChainState>;
    const auto fail=[](const char* reason){return R::failure(Error{ErrorCode::InvalidState,reason});};
    if(!is_removable_ordinary_addition(id))return fail("ORDINARY_REMOVE_PROTECTED_OR_STALE_ID");
    const auto before=execution_bindings();
    if(before.size()!=chain_.instances().size()||!additional_band_ids_current()||
       !l3_automatch::m10_frozen::exact_native_graph_content(chain_,before,*registry_))
        return fail("ORDINARY_REMOVE_INVALID_BASE");
    auto after=*this;
    const auto status=after.chain_.remove(id);
    if(!status)return R::failure(*status.error());
    const auto removed=std::erase_if(after.additional_bindings_,[&](const auto& b){return b.instance_id==id;});
    if(removed!=1U)return fail("ORDINARY_REMOVE_BINDING_NOT_UNIQUE");
    auto expected=before;
    if(std::erase_if(expected,[&](const auto& b){return b.instance_id==id;})!=1U||
       after.execution_bindings()!=expected||!after.additional_band_ids_current()||
       !l3_automatch::m10_frozen::exact_native_graph_content(after.chain_,expected,*registry_))
        return fail("ORDINARY_REMOVE_REMAINING_BINDINGS_NOT_EXACT");
    return R::success(std::move(after));
}

core::Result<MasteringChainState> MasteringChainState::prepare_ordinary_reset_state() const
{
    using R=core::Result<MasteringChainState>;
    const auto fail=[](const char* reason){return R::failure(Error{ErrorCode::InvalidState,reason});};
    const auto before=execution_bindings();
    const auto instances=chain_.instances();
    if(!registry_||instances.empty()||instances.size()!=before.size()||
       !additional_band_ids_current()||
       !l3_automatch::m10_frozen::exact_native_graph_content(chain_,before,*registry_))
        return fail("ORDINARY_RESET_INVALID_BASE");
    std::vector<ModuleInstance> nodes(instances.begin(),instances.end());
    auto bindings=before;
    for(std::size_t i=0;i<nodes.size();++i){
        auto& node=nodes[i];
        if(node.owner()!=ModuleOwner::USER||node.provenance()!=ModuleProvenance::MANUAL||
           node.link_state()!=ModuleLinkState::UNLINKED||node.semantic_node_id())
            return fail("ORDINARY_RESET_NON_MANUAL_NODE");
        if(node.module_type_id()==kStreamingP2TypeId){
            // Preserve the installed real terminal instance including flags,
            // payload, position and ID; never use its GUI default.
            if(!streaming_p2_preview_id_||node.instance_id()!=*streaming_p2_preview_id_)
                return fail("ORDINARY_RESET_UNOWNED_TERMINAL");
            continue;
        }
        const auto payload=internal::ordinary_reset_payload(bindings[i].parameters,
            native_mbeq_id_&&node.instance_id()==*native_mbeq_id_);
        if(!payload)return fail("ORDINARY_RESET_TYPED_DEFAULT_UNAVAILABLE");
        bindings[i].parameters=payload->parameters;
        node.set_enabled(true);
        node.set_user_bypass(payload->bypass);
    }
    if(bindings==before&&std::equal(nodes.begin(),nodes.end(),instances.begin(),instances.end()))
        return R::success(*this);
    if(chain_.revision()==(std::numeric_limits<std::uint64_t>::max)())
        return fail("ORDINARY_RESET_REVISION_EXHAUSTED");
    const auto graph=ProcessingChain::restore(*registry_,chain_.context(),
        chain_.revision()+1U,std::move(nodes));
    if(!graph)return R::failure(*graph.error());
    auto next=prepare_explicit_manual_preset_state(*graph.value(),bindings);
    if(!next)return next;
    if(next.value()->execution_bindings()!=bindings||
       !l3_automatch::m10_frozen::exact_native_graph_content(next.value()->chain(),bindings,*registry_))
        return fail("ORDINARY_RESET_STAGED_BINDINGS_NOT_EXACT");
    return next;
}

core::Result<MasteringChainState> MasteringChainState::prepare_explicit_manual_preset_state(
    const dsp::ProcessingChain& nextChain,
    std::span<const ModuleExecutionBinding> nextBindings) const
{
    const auto invalid=[](const char* reason){
        return core::Result<MasteringChainState>::failure(Error{ErrorCode::InvalidState,reason});
    };
    const auto oldNodes=chain_.instances();
    const auto newNodes=nextChain.instances();
    if(!registry_||
       nextChain.context()!=chain_.context()||
       nextChain.revision()!=chain_.revision()+1U||
       oldNodes.size()!=newNodes.size()||
       nextBindings.size()!=oldNodes.size()||
       oldNodes.empty())
        return invalid("DSP_PRESET_COMMIT_WRONG_CHAIN_OR_REVISION");
    // Every instance ID and module identity MUST survive. New topology
    // and linked/foreign ownership can only arrive via M12 reviewed
    // materialization, NEVER via the standalone preset workflow.
    for(std::size_t i=0;i<oldNodes.size();++i) {
        const auto& prev=oldNodes[i];
        const auto& now=newNodes[i];
        if(prev.instance_id()!=now.instance_id()||
           prev.module_type_id()!=now.module_type_id()||
           prev.provenance()!=ModuleProvenance::MANUAL||
           now.provenance()!=ModuleProvenance::MANUAL||
           prev.owner()!=ModuleOwner::USER||
           now.owner()!=ModuleOwner::USER||
           prev.link_state()!=ModuleLinkState::UNLINKED||
           now.link_state()!=ModuleLinkState::UNLINKED||
           prev.semantic_node_id().has_value()||
           now.semantic_node_id().has_value()||
           prev.controller_suspended()!=now.controller_suspended()||
           prev.domain_suspended()!=now.domain_suspended()||
           nextBindings[i].instance_id!=now.instance_id())
            return invalid("DSP_PRESET_COMMIT_PROTECTED_NODE_CHANGED");
        const auto& payload=nextBindings[i].parameters;
        const auto type=now.module_type_id();
        const bool typed=
            (type==kGainTypeId&&std::holds_alternative<GainParameters>(payload))||
            (type==kEqTypeId&&std::holds_alternative<ParametricEqParameters>(payload))||
            (type==kMbeqTypeId&&std::holds_alternative<MultiBandEqParameters>(payload))||
            (type==kCompressorTypeId&&std::holds_alternative<CompressorParameters>(payload))||
            (type==kDynamicEqTypeId&&std::holds_alternative<DynamicEqParameters>(payload))||
            (type==kTransientTypeId&&std::holds_alternative<TransientShaperParameters>(payload))||
            (type==kStereoMsTypeId&&std::holds_alternative<StereoMsParameters>(payload))||
            (type==kStreamingP2TypeId&&
                std::holds_alternative<StreamingTruePeakLimiterParameters>(payload));
        if(!typed||!registry_->has_factory(type))
            return invalid("DSP_PRESET_COMMIT_INVALID_TYPED_PARAMETERS");
    }
    // Recreate with the SAME immutable Registry so ordering/singleton
    // rules cannot be bypassed using a foreign ProcessingChain.
    std::vector<ModuleInstance> nodes(newNodes.begin(),newNodes.end());
    auto checked=ProcessingChain::restore(
        *registry_,chain_.context(),nextChain.revision(),std::move(nodes));
    if(!checked)return core::Result<MasteringChainState>::failure(*checked.error());
    // Preallocate the entire after-state BEFORE acquiring the one M18
    // admission. No partial setter sequence, no duplicate DSP render.
    auto after=*this;
    after.chain_=std::move(*checked.value());
    for(const auto& binding:nextBindings)
        if(!after.store_instance_parameters(binding.instance_id,binding.parameters))
            return invalid("DSP_PRESET_COMMIT_BINDING_ID_NOT_OWNED");
    if(!after.additional_band_ids_current())
        return invalid("DSP_PRESET_COMMIT_ADDITIONAL_BAND_ID_COLLISION");
    return core::Result<MasteringChainState>::success(std::move(after));
}

Status MasteringChainState::apply_explicit_manual_preset_draft(
    const dsp::ProcessingChain& nextChain,
    std::span<const ModuleExecutionBinding> nextBindings)
{
    auto after=prepare_explicit_manual_preset_state(nextChain,nextBindings);
    if(!after)return Status::failure(*after.error());
    if(const auto admitted=admit_m18_chain_mutation(
           "explicit_user_manual_preset_restore");!admitted)
        return admitted;
    *this=std::move(*after.value());
    return Status::success();
}

bool MasteringChainState::store_instance_parameters(
    const ModuleInstanceId& id,const ModuleParameterPayload& parameters)
{
    // Do not infer identity from the variant type. A second EQ must not
    // overwrite the primary EQ (nor a second Gain overwrite Input Gain).
    const auto current=execution_binding(id);
    if(!current||current->parameters.index()!=parameters.index())return false;
    if(id==gain_id_)gain_params_=std::get<GainParameters>(parameters);
    else if(id==eq_id_)eq_params_=std::get<ParametricEqParameters>(parameters);
    else if(id==compressor_id_)compressor_params_=std::get<CompressorParameters>(parameters);
    else if(dynamic_eq_id_&&id==*dynamic_eq_id_)dynamic_eq_params_=std::get<DynamicEqParameters>(parameters);
    else if(transient_shaper_id_&&id==*transient_shaper_id_)transient_shaper_params_=std::get<TransientShaperParameters>(parameters);
    else if(stereo_ms_id_&&id==*stereo_ms_id_)stereo_ms_params_=std::get<StereoMsParameters>(parameters);
    else if(streaming_p2_preview_id_&&id==*streaming_p2_preview_id_)streaming_p2_preview_params_=std::get<StreamingTruePeakLimiterParameters>(parameters);
    else{
        const auto found=std::find_if(additional_bindings_.begin(),additional_bindings_.end(),
            [&](const auto& binding){return binding.instance_id==id;});
        if(found==additional_bindings_.end())return false;
        found->parameters=parameters;
    }
    return true;
}

bool MasteringChainState::additional_band_ids_current() const
{
    // Keep historical primary-only state semantics, but once additional
    // ordinary nodes exist, no editor may reuse another module/band ID.
    if(additional_bindings_.empty())return true;
    const auto bindings=execution_bindings();
    if(bindings.size()!=chain_.instances().size())return false;
    std::vector<core::Uuid> ids{chain_id_};
    const auto remember=[&](core::Uuid value){
        if(value.is_nil()||std::find(ids.begin(),ids.end(),value)!=ids.end())return false;
        ids.push_back(value);return true;
    };
    for(const auto& binding:bindings)
        if(!remember(binding.instance_id.uuid()))return false;
    for(const auto& binding:bindings){
        if(const auto* eq=std::get_if<ParametricEqParameters>(&binding.parameters))
            for(const auto& band:eq->bands())if(!remember(band.band_id()))return false;
        if(const auto* eq=std::get_if<MultiBandEqParameters>(&binding.parameters))
            for(const auto& band:eq->bands())if(!remember(band.band_id()))return false;
        if(const auto* eq=std::get_if<DynamicEqParameters>(&binding.parameters))
            for(const auto& band:eq->bands())if(!remember(band.spec().band_id))return false;
    }
    return true;
}

Status MasteringChainState::set_instance_parameters(
    const ModuleInstanceId& id,const ModuleParameterPayload& parameters)
{
    return set_instance_state(id,parameters,std::nullopt);
}

Status MasteringChainState::set_instance_state(
    const ModuleInstanceId& id,const ModuleParameterPayload& parameters,
    std::optional<bool> bypass)
{
    const auto current=execution_binding(id);
    const auto node=chain_.find_instance(id);
    if(!registry_||!current||!node||current->parameters.index()!=parameters.index()||
       node.value()->get().owner()!=ModuleOwner::USER||
       node.value()->get().link_state()!=ModuleLinkState::UNLINKED||
       !registry_->create_module(node.value()->get().module_type_id(),parameters))
        return Status::failure(Error{ErrorCode::InvalidState,"ORDINARY_INSTANCE_EDIT_INVALID"});
    auto after=*this;
    if(!after.store_instance_parameters(id,parameters)||!after.additional_band_ids_current())
        return Status::failure(Error{ErrorCode::InvalidState,"ORDINARY_INSTANCE_EDIT_ID_COLLISION"});
    if(bypass&&node.value()->get().user_bypass()!=*bypass){
        const auto status=after.chain_.set_user_bypass(id,*bypass);
        if(!status)return status;
    }
    if(const auto allowed=admit_m18_chain_mutation("ordinary_instance_parameters");!allowed)return allowed;
    *this=std::move(after);
    return Status::success();
}

std::optional<ModuleExecutionBinding> MasteringChainState::execution_binding(
    const ModuleInstanceId& id) const
{
    if(!chain_.find_instance(id))return {};
    if(id==gain_id_)return ModuleExecutionBinding{id,gain_params_};
    if(id==eq_id_)return ModuleExecutionBinding{id,eq_params_};
    if(id==compressor_id_)return ModuleExecutionBinding{id,compressor_params_};
    if(dynamic_eq_id_&&id==*dynamic_eq_id_&&dynamic_eq_params_)
        return ModuleExecutionBinding{id,*dynamic_eq_params_};
    if(transient_shaper_id_&&id==*transient_shaper_id_&&transient_shaper_params_)
        return ModuleExecutionBinding{id,*transient_shaper_params_};
    if(stereo_ms_id_&&id==*stereo_ms_id_&&stereo_ms_params_)
        return ModuleExecutionBinding{id,*stereo_ms_params_};
    if(streaming_p2_preview_id_&&id==*streaming_p2_preview_id_&&streaming_p2_preview_params_)
        return ModuleExecutionBinding{id,*streaming_p2_preview_params_};
    for(const auto& binding:additional_bindings_)
        if(binding.instance_id==id)return binding;
    return {};
}

std::vector<ModuleExecutionBinding> MasteringChainState::execution_bindings() const
{
    std::vector<ModuleExecutionBinding> bindings;
    bindings.reserve(chain_.instances().size());
    for(const auto& node:chain_.instances()){
        auto binding=execution_binding(node.instance_id());
        if(!binding)return {}; // never publish a partial render binding set
        bindings.push_back(std::move(*binding));
    }
    return bindings;
}

}  // namespace rgsml::app
