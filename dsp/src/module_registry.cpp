#include <rgsml/dsp/module_registry.hpp>

#include <rgsml/core/error.hpp>
#include <rgsml/dsp/compressor_module.hpp>
#include <rgsml/dsp/compressor_parameters.hpp>
#include <rgsml/dsp/dynamic_eq_module.hpp>
#include <rgsml/dsp/dynamic_eq_parameters.hpp>
#include <rgsml/dsp/transient_shaper_module.hpp>
#include <rgsml/dsp/transient_shaper_parameters.hpp>
#include <rgsml/dsp/gain_module.hpp>
#include <rgsml/dsp/gain_parameters.hpp>
#include <rgsml/dsp/parametric_eq_module.hpp>
#include <rgsml/dsp/multiband_eq_module.hpp>
#include <rgsml/dsp/parametric_eq_parameters.hpp>
#include <rgsml/dsp/stereo_ms_module.hpp>
#include <rgsml/dsp/stereo_ms_parameters.hpp>
#include <rgsml/dsp/true_peak_limiter_module.hpp>
#include <rgsml/dsp/true_peak_limiter_parameters.hpp>


// Explicit preview-only P2 source: all productive paths remain opt-in.
// Pin the approved P2 cache/recovery/tail profile in this factory translation
// unit; a divergent research macro profile can violate the Payload ODR/ABI.
#ifndef RESEARCH_EASED_TAIL
#define RESEARCH_EASED_TAIL 1
#endif
#ifndef RESEARCH_P2_RECOVERY
#define RESEARCH_P2_RECOVERY 1
#endif
#ifndef RESEARCH_P2_CACHE
#define RESEARCH_P2_CACHE 1
#endif
#include "../../research/r1d-p2-live/research_p2_imodule.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cmath>
#include <functional>
#include <string>
#include <type_traits>
#include <utility>

namespace rgsml::dsp {
namespace {

using rgsml::core::Error;
using rgsml::core::ErrorCode;
using rgsml::core::Result;

constexpr auto kGainTypeId = "rgsml.dsp.gain";
constexpr auto kDynamicEqTypeId = "rgsml.dsp.dynamic-eq";
constexpr auto kTransientTypeId = "rgsml.dsp.transient-shaper";
constexpr auto kEqTypeId = "rgsml.dsp.parametric-eq";
constexpr auto kMbeqTypeId = "rgsml.dsp.multiband-eq";
constexpr auto kCompressorTypeId = "rgsml.dsp.compressor";
constexpr auto kStereoMsTypeId = "rgsml.dsp.stereo-ms";
constexpr auto kLimiterTypeId = "rgsml.dsp.true-peak-limiter";
constexpr auto kStreamingPreviewTypeId = "rgsml.dsp.streaming-true-peak-limiter";

class GainFactory final : public IModuleFactory {
public:
    explicit GainFactory(ModuleDescriptor descriptor)
        : descriptor_(std::move(descriptor))
    {
    }

    [[nodiscard]] std::string_view module_type_id() const noexcept override
    {
        return descriptor_.type_id();
    }

    [[nodiscard]] Result<std::unique_ptr<IModule>> create() const override
    {
        auto parameters = GainParameters::create(0.0);
        if (!parameters) {
            return Result<std::unique_ptr<IModule>>::failure(*parameters.error());
        }
        auto module = GainModule::create(descriptor_, *parameters.value());
        if (!module) {
            return Result<std::unique_ptr<IModule>>::failure(*module.error());
        }
        std::unique_ptr<IModule> result = std::move(*module.value());
        return Result<std::unique_ptr<IModule>>::success(std::move(result));
    }

private:
    ModuleDescriptor descriptor_;
};

class ParametricEqFactory final : public IModuleFactory {
public:
    explicit ParametricEqFactory(ModuleDescriptor descriptor)
        : descriptor_(std::move(descriptor))
    {
    }

    [[nodiscard]] std::string_view module_type_id() const noexcept override
    {
        return descriptor_.type_id();
    }

    [[nodiscard]] Result<std::unique_ptr<IModule>> create() const override
    {
        auto parameters = ParametricEqParameters::create_legacy_default();
        if (!parameters) {
            return Result<std::unique_ptr<IModule>>::failure(*parameters.error());
        }
        auto module = ParametricEqModule::create(descriptor_, *parameters.value());
        if (!module) {
            return Result<std::unique_ptr<IModule>>::failure(*module.error());
        }
        std::unique_ptr<IModule> result = std::move(*module.value());
        return Result<std::unique_ptr<IModule>>::success(std::move(result));
    }

private:
    ModuleDescriptor descriptor_;
};

// Explicit L3 offline factory: unlike a GUI control, a candidate is never
// generated from implicit random/default parameters. Typed binding required.
class DynamicEqOfflineFactory final : public IModuleFactory {
public:
    explicit DynamicEqOfflineFactory(ModuleDescriptor descriptor)
        : descriptor_(std::move(descriptor)) {}
    [[nodiscard]] std::string_view module_type_id() const noexcept override {
        return descriptor_.type_id();
    }
    [[nodiscard]] Result<std::unique_ptr<IModule>> create() const override {
        return Result<std::unique_ptr<IModule>>::failure(
            Error{ErrorCode::InvalidArgument,
                  "Dynamic EQ offline execution requires explicit typed parameters.",
                  {{"category","DYNAMIC_EQ_TYPED_BINDING_REQUIRED"}}});
    }
private:
    ModuleDescriptor descriptor_;
};

// Only an explicit, validated typed offline binding may instantiate M03.
// The frozen default Product registry retains its unbound L1 placeholder.
class TransientShaperOfflineFactory final:public IModuleFactory {
public:
    explicit TransientShaperOfflineFactory(ModuleDescriptor descriptor)
        :descriptor_(std::move(descriptor)) {}
    [[nodiscard]] std::string_view module_type_id() const noexcept override {
        return descriptor_.type_id();
    }
    [[nodiscard]] Result<std::unique_ptr<IModule>> create() const override {
        return Result<std::unique_ptr<IModule>>::failure(
            Error{ErrorCode::InvalidArgument,
                "Transient Shaper offline needs typed two-control binding.",
                {{"category","TRANSIENT_SHAPER_TYPED_BINDING_REQUIRED"}}});
    }
private:
    ModuleDescriptor descriptor_;
};

class MultiBandEqTypedFactory final : public IModuleFactory {
public:
    explicit MultiBandEqTypedFactory(ModuleDescriptor descriptor)
        : descriptor_(std::move(descriptor)) {}
    [[nodiscard]] std::string_view module_type_id() const noexcept override {
        return descriptor_.type_id();
    }
    [[nodiscard]] Result<std::unique_ptr<IModule>> create() const override {
        return Result<std::unique_ptr<IModule>>::failure(
            Error{ErrorCode::InvalidArgument,
                "MBEQ requires explicit typed band identities and parameters.",
                {{"category","MBEQ_TYPED_BINDING_REQUIRED"}}});
    }
private:
    ModuleDescriptor descriptor_;
};

class CompressorFactory final : public IModuleFactory {
public:
    explicit CompressorFactory(ModuleDescriptor descriptor)
        : descriptor_(std::move(descriptor))
    {
    }

    [[nodiscard]] std::string_view module_type_id() const noexcept override
    {
        return descriptor_.type_id();
    }

    [[nodiscard]] Result<std::unique_ptr<IModule>> create() const override
    {
        auto parameters = CompressorParameters::create_default();
        if (!parameters) {
            return Result<std::unique_ptr<IModule>>::failure(*parameters.error());
        }
        auto module = CompressorModule::create(descriptor_, *parameters.value());
        if (!module) {
            return Result<std::unique_ptr<IModule>>::failure(*module.error());
        }
        std::unique_ptr<IModule> result = std::move(*module.value());
        return Result<std::unique_ptr<IModule>>::success(std::move(result));
    }

private:
    ModuleDescriptor descriptor_;
};

class StereoMsFactory final : public IModuleFactory {
public:
    explicit StereoMsFactory(ModuleDescriptor descriptor)
        : descriptor_(std::move(descriptor))
    {
    }

    [[nodiscard]] std::string_view module_type_id() const noexcept override
    {
        return descriptor_.type_id();
    }

    [[nodiscard]] Result<std::unique_ptr<IModule>> create() const override
    {
        auto params = StereoMsParameters::create_default();
        if (!params) {
            return Result<std::unique_ptr<IModule>>::failure(*params.error());
        }
        auto module = StereoMsModule::create(descriptor_, *params.value());
        if (!module) {
            return Result<std::unique_ptr<IModule>>::failure(*module.error());
        }
        std::unique_ptr<IModule> result = std::move(*module.value());
        return Result<std::unique_ptr<IModule>>::success(std::move(result));
    }

private:
    ModuleDescriptor descriptor_;
};

// This factory produces only a real IModule with the single authorized
// Ceiling parameter. Its default is used ONLY by the zero-argument overload.
class TruePeakLimiterFactory final : public IModuleFactory {
public:
    explicit TruePeakLimiterFactory(ModuleDescriptor descriptor)
        : descriptor_(std::move(descriptor)) {}
    [[nodiscard]] std::string_view module_type_id() const noexcept override
    {
        return descriptor_.type_id();
    }
    [[nodiscard]] Result<std::unique_ptr<IModule>> create() const override
    {
        auto parameters = TruePeakLimiterParameters::create_default();
        if (!parameters)
            return Result<std::unique_ptr<IModule>>::failure(*parameters.error());
        auto module = TruePeakLimiterModule::create(descriptor_,*parameters.value());
        if (!module)
            return Result<std::unique_ptr<IModule>>::failure(*module.error());
        std::unique_ptr<IModule> result=std::move(*module.value());
        return Result<std::unique_ptr<IModule>>::success(std::move(result));
    }
private:
    ModuleDescriptor descriptor_;
};


// The original package_v1 factory remains unchanged. This one is only
// constructed after an explicit preview opt-in.
class StreamingP2PreviewFactory final : public IModuleFactory {
public:
    explicit StreamingP2PreviewFactory(ModuleDescriptor descriptor)
        : descriptor_(std::move(descriptor)) {}
    [[nodiscard]] std::string_view module_type_id() const noexcept override
    {
        return descriptor_.type_id();
    }
    [[nodiscard]] Result<std::unique_ptr<IModule>> create() const override
    {
        using namespace rgsml::research::r1d_p2;
        // The factory exists only in the explicit preview-opt-in registry.
        // Enable the bit-exact batched callback solely in that sandbox;
        // package_v1, Final TP/M17 and all unrelated DSPs are unchanged.
        const Configuration defaults{48000, 2, 2, 0.8912509381337456,
                                     0.0, true};
        std::unique_ptr<IModule> module = std::make_unique<ResearchP2IModule>(
            descriptor_, defaults, false);
        return Result<std::unique_ptr<IModule>>::success(std::move(module));
    }
private:
    ModuleDescriptor descriptor_;
};

[[nodiscard]] Error registry_error(
    ErrorCode code,
    std::string category,
    std::string message)
{
    return Error{code, std::move(message), {{"category", std::move(category)}}};
}

[[nodiscard]] bool unsigned_ascii_less(
    std::string_view left,
    std::string_view right) noexcept
{
    return std::lexicographical_compare(
        left.begin(),
        left.end(),
        right.begin(),
        right.end(),
        [](char lhs, char rhs) {
            return static_cast<unsigned char>(lhs) < static_cast<unsigned char>(rhs);
        });
}

[[nodiscard]] ModuleDescriptorSpec make_spec(
    std::string typeId,
    std::vector<ModuleCategory> categories,
    std::vector<ProcessingStage> stages,
    std::vector<ChainSegment> segments,
    bool duplicable,
    PlacementClass placement,
    std::optional<TerminalSlot> terminalSlot,
    std::vector<std::string> recommendedBefore = {},
    bool mustBeLast = false,
    bool singleActive = false,
    std::optional<std::string> algorithmVersion = std::nullopt,
    std::optional<std::string> parameterSchemaId = std::nullopt)
{
    const auto displayNameKey = typeId + ".display-name";
    return ModuleDescriptorSpec{
        std::move(typeId),
        displayNameKey,
        std::move(categories),
        std::move(stages),
        std::move(segments),
        duplicable,
        true,
        placement,
        terminalSlot,
        {},
        {},
        std::move(recommendedBefore),
        {},
        mustBeLast,
        singleActive,
        std::move(algorithmVersion),
        std::move(parameterSchemaId)};
}

[[nodiscard]] std::vector<ModuleDescriptorSpec> package_v1_specs()
{
    using enum ChainSegment;
    using enum ModuleCategory;
    using enum PlacementClass;
    using enum ProcessingStage;
    using enum TerminalSlot;

    std::vector<ModuleDescriptorSpec> specs;
    specs.reserve(11);
    specs.push_back(make_spec(
        "rgsml.dsp.dc-offset",
        {RESTORATION},
        {RESTORE_PREP},
        {REPAIR},
        true,
        INLINE_CHAIN,
        std::nullopt));
    specs.push_back(make_spec(
        "rgsml.dsp.declip",
        {RESTORATION},
        {RESTORE_PREP},
        {REPAIR},
        true,
        INLINE_CHAIN,
        std::nullopt));
    specs.push_back(make_spec(
        "rgsml.dsp.dehum",
        {RESTORATION},
        {RESTORE_PREP},
        {REPAIR},
        true,
        INLINE_CHAIN,
        std::nullopt));
    specs.push_back(make_spec(
        "rgsml.dsp.gain",
        {UTILITY},
        {RESTORE_PREP, MASTER},
        {PRE_MASTER_CONDITIONING, MANUAL, DNA_LINKED, REF_LINKED},
        true,
        INLINE_CHAIN,
        std::nullopt,
        {},
        false,
        false,
        "1.0.0",
        "rgsml.dsp.gain.parameters/1.0.0"));
    specs.push_back(make_spec(
        "rgsml.dsp.parametric-eq",
        {FILTER_EQ},
        {RESTORE_PREP, MASTER},
        {REPAIR, PRE_MASTER_CONDITIONING, MANUAL, DNA_LINKED, REF_LINKED},
        true,
        INLINE_CHAIN,
        std::nullopt,
        {},
        false,
        false,
        "1.0.0",
        "rgsml.dsp.parametric-eq.parameters/1.0.0"));
    specs.push_back(make_spec(
        "rgsml.dsp.compressor",
        {DYNAMICS},
        {MASTER},
        {MANUAL, DNA_LINKED, REF_LINKED},
        true,
        INLINE_CHAIN,
        std::nullopt,
        {},
        false,
        false,
        "1.0.0",
        "rgsml.dsp.compressor.parameters/1.0.0"));
    specs.push_back(make_spec(
        "rgsml.dsp.stereo-ms",
        {SPATIAL},
        {MASTER},
        {MANUAL, DNA_LINKED, REF_LINKED},
        true,
        INLINE_CHAIN,
        std::nullopt,
        {},
        false,
        false,
        "1.0.0",
        "rgsml.dsp.stereo-ms.parameters/1.0.0"));
    specs.push_back(make_spec(
        "rgsml.dsp.true-peak-limiter",
        {DYNAMICS, OUTPUT},
        {MASTER},
        {TERMINAL},
        false,
        TERMINAL_SLOT,
        FINAL_TRUE_PEAK_LIMITER,
        {},
        false,
        true,
        "1.0.0",
        "rgsml.dsp.true-peak-limiter.parameters/1.0.0"));
    specs.push_back(make_spec(
        "rgsml.dsp.dither",
        {OUTPUT},
        {MASTER},
        {TERMINAL},
        false,
        TERMINAL_SLOT,
        DITHER,
        {},
        true,
        true));
    specs.push_back(make_spec(
        "rgsml.dsp.dynamic-eq",
        {FILTER_EQ, DYNAMICS},
        {RESTORE_PREP, MASTER},
        {PRE_MASTER_CONDITIONING, MANUAL, DNA_LINKED, REF_LINKED},
        true,
        INLINE_CHAIN,
        std::nullopt,
        {"rgsml.dsp.true-peak-limiter"},
        false,
        false,
        "1.0.0",
        "rgsml.dsp.dynamic-eq.parameters/1.0.0"));
    specs.push_back(make_spec(
        "rgsml.dsp.transient-shaper",
        {DYNAMICS},
        {RESTORE_PREP, MASTER},
        {PRE_MASTER_CONDITIONING, MANUAL, DNA_LINKED, REF_LINKED},
        true,
        INLINE_CHAIN,
        std::nullopt,
        {"rgsml.dsp.true-peak-limiter"},
        false,
        false,
        "1.0.0",
        "rgsml.dsp.transient-shaper.parameters/1.0.0"));
    return specs;
}

[[nodiscard]] bool has_hard_cycle(
    const std::vector<ModuleRegistration>& registrations)
{
    const auto index_of = [&registrations](std::string_view typeId) {
        const auto iterator = std::lower_bound(
            registrations.begin(),
            registrations.end(),
            typeId,
            [](const ModuleRegistration& registration, std::string_view value) {
                return unsigned_ascii_less(registration.descriptor.type_id(), value);
            });
        return static_cast<std::size_t>(iterator - registrations.begin());
    };

    std::vector<std::vector<std::size_t>> edges(registrations.size());
    for (std::size_t index = 0; index < registrations.size(); ++index) {
        const auto& descriptor = registrations[index].descriptor;
        for (const auto& target : descriptor.must_precede()) {
            edges[index].push_back(index_of(target));
        }
        for (const auto& source : descriptor.must_follow()) {
            edges[index_of(source)].push_back(index);
        }
    }

    std::vector<std::uint8_t> state(registrations.size(), 0U);
    const std::function<bool(std::size_t)> visit =
        [&edges, &state, &visit](std::size_t node) {
            if (state[node] == 1U) {
                return true;
            }
            if (state[node] == 2U) {
                return false;
            }
            state[node] = 1U;
            for (const auto next : edges[node]) {
                if (visit(next)) {
                    return true;
                }
            }
            state[node] = 2U;
            return false;
        };

    for (std::size_t index = 0; index < registrations.size(); ++index) {
        if (visit(index)) {
            return true;
        }
    }
    return false;
}

}  // namespace

Result<ModuleRegistry> ModuleRegistry::create(
    std::vector<ModuleRegistration> registrations)
{
    std::ranges::sort(registrations, [](const auto& left, const auto& right) {
        return unsigned_ascii_less(
            left.descriptor.type_id(),
            right.descriptor.type_id());
    });

    for (std::size_t index = 0; index < registrations.size(); ++index) {
        const auto& registration = registrations[index];
        if (index > 0U
            && registrations[index - 1U].descriptor.type_id()
                == registration.descriptor.type_id()) {
            return Result<ModuleRegistry>::failure(registry_error(
                ErrorCode::InvalidArgument,
                "DUPLICATE_MODULE_TYPE",
                "A module type is registered more than once."));
        }
        if (registration.factory
            && registration.factory->module_type_id()
                != registration.descriptor.type_id()) {
            return Result<ModuleRegistry>::failure(registry_error(
                ErrorCode::InvalidArgument,
                "MODULE_IMPLEMENTATION_UNAVAILABLE",
                "Factory identity does not match its descriptor."));
        }
    }

    const auto type_exists = [&registrations](std::string_view typeId) {
        return std::binary_search(
            registrations.begin(),
            registrations.end(),
            typeId,
            [](const auto& left, const auto& right) {
                if constexpr (std::is_same_v<std::remove_cvref_t<decltype(left)>,
                                  ModuleRegistration>) {
                    return unsigned_ascii_less(left.descriptor.type_id(), right);
                } else {
                    return unsigned_ascii_less(left, right.descriptor.type_id());
                }
            });
    };

    for (const auto& registration : registrations) {
        const auto validate_targets =
            [&type_exists](std::span<const std::string> targets) {
                return std::ranges::all_of(targets, type_exists);
            };
        const auto& descriptor = registration.descriptor;
        if (!validate_targets(descriptor.must_precede())
            || !validate_targets(descriptor.must_follow())
            || !validate_targets(descriptor.recommended_before())
            || !validate_targets(descriptor.recommended_after())) {
            return Result<ModuleRegistry>::failure(registry_error(
                ErrorCode::InvalidArgument,
                "MODULE_TYPE_NOT_FOUND",
                "A descriptor order edge references an unregistered type."));
        }
    }
    if (has_hard_cycle(registrations)) {
        return Result<ModuleRegistry>::failure(registry_error(
            ErrorCode::InvalidArgument,
            "MODULE_ORDER_VIOLATION",
            "The descriptor hard-order graph contains a cycle."));
    }

    return Result<ModuleRegistry>::success(ModuleRegistry{std::move(registrations)});
}

Result<ModuleRegistry> ModuleRegistry::create_dsp_package_v1()
{
    std::vector<ModuleRegistration> registrations;
    registrations.reserve(11);
    for (auto& spec : package_v1_specs()) {
        auto descriptor = ModuleDescriptor::create(std::move(spec));
        if (!descriptor) {
            return Result<ModuleRegistry>::failure(*descriptor.error());
        }
        auto canonical_descriptor = std::move(*descriptor.value());
        std::shared_ptr<const IModuleFactory> factory;
        if (canonical_descriptor.type_id() == kGainTypeId) {
            factory = std::make_shared<GainFactory>(canonical_descriptor);
        } else if (canonical_descriptor.type_id() == kEqTypeId) {
            factory = std::make_shared<ParametricEqFactory>(canonical_descriptor);
        } else if (canonical_descriptor.type_id() == kCompressorTypeId) {
            factory = std::make_shared<CompressorFactory>(canonical_descriptor);
        } else if (canonical_descriptor.type_id() == kStereoMsTypeId) {
            factory = std::make_shared<StereoMsFactory>(canonical_descriptor);
        } else if (canonical_descriptor.type_id() == kLimiterTypeId) {
            factory = std::make_shared<TruePeakLimiterFactory>(canonical_descriptor);
        }
        registrations.push_back(ModuleRegistration{
            std::move(canonical_descriptor),
            std::move(factory)});
    }
    return create(std::move(registrations));
}

Result<ModuleRegistry> ModuleRegistry::with_dynamic_eq_offline(
    ModuleRegistry baseline)
{
    // L1 package_v1 already freezes a Dynamic EQ descriptor as a
    // factory-less placeholder. Never add a second registration: that
    // would fail DUPLICATE_MODULE_TYPE and could diverge from the frozen
    // placement/ordering/capability authority.
    auto registrations=std::move(baseline.registrations_);
    const auto iter=std::find_if(
        registrations.begin(),registrations.end(),
        [](const ModuleRegistration& entry) {
            return entry.descriptor.type_id()==kDynamicEqTypeId;
        });
    if(iter==registrations.end())
        return Result<ModuleRegistry>::failure(registry_error(
            ErrorCode::ResourceNotFound,"DYNAMIC_EQ_PLACEHOLDER_MISSING",
            "Frozen package-v1 Dynamic EQ descriptor is absent."));
    if(iter->factory)
        return Result<ModuleRegistry>::failure(registry_error(
            ErrorCode::InvalidState,"DYNAMIC_EQ_ALREADY_ACTIVATED",
            "Opt-in Dynamic EQ implementation is already attached."));
    if(iter->descriptor.algorithm_version()!=std::optional<std::string_view>{"1.0.0"} ||
       iter->descriptor.parameter_schema_id()!=
           std::optional<std::string_view>{"rgsml.dsp.dynamic-eq.parameters/1.0.0"})
        return Result<ModuleRegistry>::failure(registry_error(
            ErrorCode::InvalidState,"DYNAMIC_EQ_FROZEN_IDENTITY_MISMATCH",
            "Existing descriptor does not match the accepted C01 identity."));
    iter->factory=std::make_shared<DynamicEqOfflineFactory>(iter->descriptor);
    return create(std::move(registrations));
}

Result<ModuleRegistry> ModuleRegistry::with_transient_shaper_offline(
    ModuleRegistry baseline)
{
    auto registrations=std::move(baseline.registrations_);
    const auto iter=std::find_if(
        registrations.begin(),registrations.end(),
        [](const ModuleRegistration& entry) {
            return entry.descriptor.type_id()==kTransientTypeId;
        });
    if(iter==registrations.end())
        return Result<ModuleRegistry>::failure(registry_error(
            ErrorCode::ResourceNotFound,"TRANSIENT_SHAPER_PLACEHOLDER_MISSING",
            "Frozen L1 Transient Shaper descriptor is absent."));
    if(iter->factory)
        return Result<ModuleRegistry>::failure(registry_error(
            ErrorCode::InvalidState,"TRANSIENT_SHAPER_ALREADY_ACTIVATED",
            "M03 opt-in factory already installed."));
    if(iter->descriptor.algorithm_version()!=
           std::optional<std::string_view>{"1.0.0"}
       ||iter->descriptor.parameter_schema_id()!=
           std::optional<std::string_view>{
               "rgsml.dsp.transient-shaper.parameters/1.0.0"})
        return Result<ModuleRegistry>::failure(registry_error(
            ErrorCode::InvalidState,"TRANSIENT_SHAPER_FROZEN_IDENTITY_MISMATCH",
            "Existing M03 descriptor identity differs from accepted freeze."));
    iter->factory=std::make_shared<TransientShaperOfflineFactory>(
        iter->descriptor);
    return create(std::move(registrations));
}

Result<ModuleRegistry> ModuleRegistry::with_multiband_eq(ModuleRegistry baseline)
{
    auto descriptor = ModuleDescriptor::create(make_spec(
        kMbeqTypeId, {ModuleCategory::FILTER_EQ}, {ProcessingStage::MASTER},
        {ChainSegment::MANUAL, ChainSegment::REF_LINKED}, true,
        PlacementClass::INLINE_CHAIN, std::nullopt, {}, false, false,
        "1.0.0", "rgsml.dsp.multiband-eq.parameters/1.0.0"));
    if (!descriptor)
        return Result<ModuleRegistry>::failure(*descriptor.error());
    auto registrations = std::move(baseline.registrations_);
    auto value = std::move(*descriptor.value());
    auto factory = std::make_shared<MultiBandEqTypedFactory>(value);
    registrations.push_back(ModuleRegistration{std::move(value), std::move(factory)});
    return create(std::move(registrations));
}

Result<ModuleRegistry> ModuleRegistry::with_streaming_true_peak_preview(
    ModuleRegistry baseline)
{
    auto descriptor = ModuleDescriptor::create(make_spec(
        kStreamingPreviewTypeId,
        {ModuleCategory::DYNAMICS},
        {ProcessingStage::MASTER},
        {ChainSegment::MANUAL},
        false, PlacementClass::INLINE_CHAIN, std::nullopt,
        {}, true, true,
        "0.1.0-preview",
        "rgsml.dsp.streaming-true-peak-limiter.parameters/0.1.0"));
    if (!descriptor) {
        return Result<ModuleRegistry>::failure(*descriptor.error());
    }
    auto value = std::move(*descriptor.value());
    auto factory = std::make_shared<StreamingP2PreviewFactory>(value);
    auto registrations = std::move(baseline.registrations_);
    registrations.push_back(ModuleRegistration{std::move(value), std::move(factory)});
    return create(std::move(registrations));
}

Result<ModuleRegistry> ModuleRegistry::with_streaming_true_peak_automatch(
    ModuleRegistry baseline)
{
    // Reuse the canonical preview registration instead of defining a
    // second algorithm/schema or replacing an unrelated existing factory.
    const auto canonical=with_streaming_true_peak_preview(
        ModuleRegistry{std::vector<ModuleRegistration>{}});
    if(!canonical)return Result<ModuleRegistry>::failure(*canonical.error());
    const auto& expected=canonical.value()->registrations_.front().descriptor;
    auto spec=make_spec(
        kStreamingPreviewTypeId,{ModuleCategory::DYNAMICS},
        {ProcessingStage::MASTER},{ChainSegment::MANUAL,ChainSegment::REF_LINKED},
        false,PlacementClass::INLINE_CHAIN,std::nullopt,{},true,true,
        std::string(*expected.algorithm_version()),
        std::string(*expected.parameter_schema_id()));
    auto descriptor=ModuleDescriptor::create(std::move(spec));
    if(!descriptor)return Result<ModuleRegistry>::failure(*descriptor.error());
    auto registrations=std::move(baseline.registrations_);
    const auto iter=std::find_if(registrations.begin(),registrations.end(),
        [](const ModuleRegistration& entry){return entry.descriptor.type_id()==kStreamingPreviewTypeId;});
    if(iter!=registrations.end()) {
        if(iter->descriptor==*descriptor.value()&&iter->factory)
            return create(std::move(registrations));
        if(iter->descriptor!=expected||!iter->factory)
            return Result<ModuleRegistry>::failure(registry_error(
                ErrorCode::InvalidState,"P2_AUTOMATCH_DESCRIPTOR_MISMATCH",
                "Existing P2 registration differs from the native preview identity."));
        iter->descriptor=*descriptor.value();
        iter->factory=std::make_shared<StreamingP2PreviewFactory>(iter->descriptor);
    } else {
        auto value=std::move(*descriptor.value());
        auto factory=std::make_shared<StreamingP2PreviewFactory>(value);
        registrations.push_back(ModuleRegistration{std::move(value),std::move(factory)});
    }
    return create(std::move(registrations));
}

ModuleRegistry::ModuleRegistry(std::vector<ModuleRegistration> registrations)
    : registrations_(std::move(registrations))
{
    descriptors_.reserve(registrations_.size());
    for (const auto& registration : registrations_) {
        descriptors_.push_back(registration.descriptor);
    }
}

std::span<const ModuleDescriptor> ModuleRegistry::descriptors() const noexcept
{
    return descriptors_;
}

Result<std::reference_wrapper<const ModuleDescriptor>>
ModuleRegistry::find_descriptor(std::string_view type_id) const
{
    const auto iterator = std::lower_bound(
        descriptors_.begin(),
        descriptors_.end(),
        type_id,
        [](const ModuleDescriptor& descriptor, std::string_view value) {
            return unsigned_ascii_less(descriptor.type_id(), value);
        });
    if (iterator == descriptors_.end() || iterator->type_id() != type_id) {
        return Result<std::reference_wrapper<const ModuleDescriptor>>::failure(
            registry_error(
                ErrorCode::ResourceNotFound,
                "MODULE_TYPE_NOT_FOUND",
                "The requested module type is not registered."));
    }
    return Result<std::reference_wrapper<const ModuleDescriptor>>::success(
        std::cref(*iterator));
}

bool ModuleRegistry::has_factory(std::string_view type_id) const noexcept
{
    const auto iterator = std::lower_bound(
        registrations_.begin(),
        registrations_.end(),
        type_id,
        [](const ModuleRegistration& registration, std::string_view value) {
            return unsigned_ascii_less(registration.descriptor.type_id(), value);
        });
    return iterator != registrations_.end()
        && iterator->descriptor.type_id() == type_id
        && static_cast<bool>(iterator->factory);
}

std::size_t ModuleRegistry::factory_count() const noexcept
{
    return static_cast<std::size_t>(std::ranges::count_if(
        registrations_,
        [](const ModuleRegistration& registration) {
            return static_cast<bool>(registration.factory);
        }));
}

Result<std::unique_ptr<IModule>>
ModuleRegistry::create_module(std::string_view type_id) const
{
    const auto iterator = std::lower_bound(
        registrations_.begin(),
        registrations_.end(),
        type_id,
        [](const ModuleRegistration& registration, std::string_view value) {
            return unsigned_ascii_less(registration.descriptor.type_id(), value);
        });
    if (iterator == registrations_.end() || iterator->descriptor.type_id() != type_id) {
        return Result<std::unique_ptr<IModule>>::failure(registry_error(
            ErrorCode::ResourceNotFound,
            "MODULE_TYPE_NOT_FOUND",
            "The requested module type is not registered."));
    }
    if (!iterator->factory) {
        return Result<std::unique_ptr<IModule>>::failure(registry_error(
            ErrorCode::UnsupportedOperation,
            "MODULE_IMPLEMENTATION_UNAVAILABLE",
            "No production implementation is registered for this descriptor."));
    }

    try {
        auto module = iterator->factory->create();
        if (!module) {
            return Result<std::unique_ptr<IModule>>::failure(*module.error());
        }
        if (!*module.value()
            || (*module.value())->descriptor().type_id() != type_id) {
            return Result<std::unique_ptr<IModule>>::failure(registry_error(
                ErrorCode::InvalidState,
                "MODULE_IMPLEMENTATION_UNAVAILABLE",
                "Factory produced a module with a mismatched descriptor."));
        }
        return module;
    } catch (...) {
        return Result<std::unique_ptr<IModule>>::failure(registry_error(
            ErrorCode::InvalidState,
            "MODULE_IMPLEMENTATION_UNAVAILABLE",
            "Module factory threw across its public boundary."));
    }
}

Result<std::unique_ptr<IModule>>
ModuleRegistry::create_module(
    std::string_view type_id,
    const ModuleParameterPayload& payload) const
{
    const auto iterator = std::lower_bound(
        registrations_.begin(),
        registrations_.end(),
        type_id,
        [](const ModuleRegistration& registration, std::string_view value) {
            return unsigned_ascii_less(registration.descriptor.type_id(), value);
        });
    if (iterator == registrations_.end() || iterator->descriptor.type_id() != type_id) {
        return Result<std::unique_ptr<IModule>>::failure(registry_error(
            ErrorCode::ResourceNotFound,
            "MODULE_TYPE_NOT_FOUND",
            "The requested module type is not registered."));
    }
    if (!iterator->factory) {
        return Result<std::unique_ptr<IModule>>::failure(registry_error(
            ErrorCode::UnsupportedOperation,
            "MODULE_IMPLEMENTATION_UNAVAILABLE",
            "No production implementation is registered for this descriptor."));
    }

    try {
        if (type_id == kGainTypeId) {
            const auto* gain_params = std::get_if<GainParameters>(&payload);
            if (gain_params == nullptr) {
                return Result<std::unique_ptr<IModule>>::failure(registry_error(
                    ErrorCode::InvalidArgument,
                    "MODULE_PARAMETER_PAYLOAD_MISMATCH",
                    "Gain module requires GainParameters payload."));
            }
            auto module = GainModule::create(iterator->descriptor, *gain_params);
            if (!module) {
                return Result<std::unique_ptr<IModule>>::failure(*module.error());
            }
            std::unique_ptr<IModule> result = std::move(*module.value());
            return Result<std::unique_ptr<IModule>>::success(std::move(result));
        }

        if (type_id == kMbeqTypeId) {
            const auto* params = std::get_if<MultiBandEqParameters>(&payload);
            if (!params) return Result<std::unique_ptr<IModule>>::failure(registry_error(
                ErrorCode::InvalidArgument, "MODULE_PARAMETER_PAYLOAD_MISMATCH",
                "MBEQ requires MultiBandEqParameters payload."));
            auto module = MultiBandEqModule::create(iterator->descriptor, *params);
            if (!module) return Result<std::unique_ptr<IModule>>::failure(*module.error());
            std::unique_ptr<IModule> result = std::move(*module.value());
            return Result<std::unique_ptr<IModule>>::success(std::move(result));
        }

        if (type_id == kEqTypeId) {
            const auto* eq_params = std::get_if<ParametricEqParameters>(&payload);
            if (eq_params == nullptr) {
                return Result<std::unique_ptr<IModule>>::failure(registry_error(
                    ErrorCode::InvalidArgument,
                    "MODULE_PARAMETER_PAYLOAD_MISMATCH",
                    "Parametric EQ module requires ParametricEqParameters payload."));
            }
            auto module = ParametricEqModule::create(iterator->descriptor, *eq_params);
            if (!module) {
                return Result<std::unique_ptr<IModule>>::failure(*module.error());
            }
            std::unique_ptr<IModule> result = std::move(*module.value());
            return Result<std::unique_ptr<IModule>>::success(std::move(result));
        }

        if (type_id == kDynamicEqTypeId) {
            const auto* parameters=std::get_if<DynamicEqParameters>(&payload);
            if(!parameters) {
                return Result<std::unique_ptr<IModule>>::failure(registry_error(
                    ErrorCode::InvalidArgument,
                    "MODULE_PARAMETER_PAYLOAD_MISMATCH",
                    "Dynamic EQ requires typed DynamicEqParameters."));
            }
            auto module=DynamicEqModule::create(iterator->descriptor,*parameters);
            if(!module)return Result<std::unique_ptr<IModule>>::failure(*module.error());
            std::unique_ptr<IModule> output=std::move(*module.value());
            return Result<std::unique_ptr<IModule>>::success(std::move(output));
        }

        if(type_id==kTransientTypeId) {
            const auto* params=std::get_if<TransientShaperParameters>(&payload);
            if(!params)return Result<std::unique_ptr<IModule>>::failure(
                registry_error(ErrorCode::InvalidArgument,
                    "MODULE_PARAMETER_PAYLOAD_MISMATCH",
                    "Transient Shaper requires two-control typed parameters."));
            auto module=TransientShaperModule::create(iterator->descriptor,*params);
            if(!module)return Result<std::unique_ptr<IModule>>::failure(
                *module.error());
            std::unique_ptr<IModule> output=std::move(*module.value());
            return Result<std::unique_ptr<IModule>>::success(std::move(output));
        }

        if (type_id == kCompressorTypeId) {
            const auto* comp_params = std::get_if<CompressorParameters>(&payload);
            if (comp_params == nullptr) {
                return Result<std::unique_ptr<IModule>>::failure(registry_error(
                    ErrorCode::InvalidArgument,
                    "MODULE_PARAMETER_PAYLOAD_MISMATCH",
                    "Compressor module requires CompressorParameters payload."));
            }
            auto module = CompressorModule::create(iterator->descriptor, *comp_params);
            if (!module) {
                return Result<std::unique_ptr<IModule>>::failure(*module.error());
            }
            std::unique_ptr<IModule> result = std::move(*module.value());
            return Result<std::unique_ptr<IModule>>::success(std::move(result));
        }

        if (type_id == kStereoMsTypeId) {
            const auto* ms_params = std::get_if<StereoMsParameters>(&payload);
            if (ms_params == nullptr) {
                return Result<std::unique_ptr<IModule>>::failure(registry_error(
                    ErrorCode::InvalidArgument,
                    "MODULE_PARAMETER_PAYLOAD_MISMATCH",
                    "Stereo/M-S module requires StereoMsParameters payload."));
            }
            auto module = StereoMsModule::create(iterator->descriptor, *ms_params);
            if (!module) {
                return Result<std::unique_ptr<IModule>>::failure(*module.error());
            }
            std::unique_ptr<IModule> result = std::move(*module.value());
            return Result<std::unique_ptr<IModule>>::success(std::move(result));
        }

        if (type_id == kStreamingPreviewTypeId) {
            const auto* p = std::get_if<StreamingTruePeakLimiterParameters>(&payload);
            if (!p) return Result<std::unique_ptr<IModule>>::failure(registry_error(
                ErrorCode::InvalidArgument, "MODULE_PARAMETER_PAYLOAD_MISMATCH",
                "Streaming P2 requires distinct typed P2 parameters."));
            const double ceiling = p->ceiling_db_tp() == -1.0
                ? 0.8912509381337456
                : std::pow(10.0, p->ceiling_db_tp()/20.0);
            // Typed preview parameters select the same verified batching.
            // No new user parameter or .rgsmaster persistence token.
            const rgsml::research::r1d_p2::Configuration cfg{
                48000,2,p->margin_percent(),ceiling,p->drive_db(),true};
            std::unique_ptr<IModule> result =
                std::make_unique<rgsml::research::r1d_p2::ResearchP2IModule>(
                    iterator->descriptor,cfg,false);
            return Result<std::unique_ptr<IModule>>::success(std::move(result));
        }

        if (type_id == kLimiterTypeId) {
            const auto* limiter_params = std::get_if<TruePeakLimiterParameters>(&payload);
            if (limiter_params == nullptr) {
                return Result<std::unique_ptr<IModule>>::failure(registry_error(
                    ErrorCode::InvalidArgument,
                    "MODULE_PARAMETER_PAYLOAD_MISMATCH",
                    "True Peak Limiter requires TruePeakLimiterParameters payload."));
            }
            auto module = TruePeakLimiterModule::create(iterator->descriptor, *limiter_params);
            if (!module) {
                return Result<std::unique_ptr<IModule>>::failure(*module.error());
            }
            std::unique_ptr<IModule> result = std::move(*module.value());
            return Result<std::unique_ptr<IModule>>::success(std::move(result));
        }

        // Delegate to registered factory for test/custom module types
        auto module = iterator->factory->create();
        if (!module) {
            return Result<std::unique_ptr<IModule>>::failure(*module.error());
        }
        if (!*module.value() || (*module.value())->descriptor().type_id() != type_id) {
            return Result<std::unique_ptr<IModule>>::failure(registry_error(
                ErrorCode::InvalidState,
                "MODULE_IMPLEMENTATION_UNAVAILABLE",
                "Factory produced a module with a mismatched descriptor."));
        }
        return module;
    } catch (...) {
        return Result<std::unique_ptr<IModule>>::failure(registry_error(
            ErrorCode::InvalidState,
            "MODULE_IMPLEMENTATION_UNAVAILABLE",
            "Module creation threw across its public boundary."));
    }
}

}  // namespace rgsml::dsp
