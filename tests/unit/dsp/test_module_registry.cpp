#include "test_support.hpp"

#include <rgsml/core/error.hpp>
#include <rgsml/core/uuid.hpp>
#include <rgsml/dsp/compressor_parameters.hpp>
#include <rgsml/dsp/gain_parameters.hpp>
#include <rgsml/dsp/module_registry.hpp>
#include <rgsml/dsp/parametric_eq_parameters.hpp>
#include <rgsml/dsp/stereo_ms_parameters.hpp>
#include <rgsml/dsp/stereo_ms_module.hpp>
#include <rgsml/dsp/true_peak_limiter_module.hpp>
#include <rgsml/dsp/true_peak_limiter_parameters.hpp>

#include <QtTest/QTest>

#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <cmath>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace rgsml::tests {
namespace {

using namespace rgsml::dsp;
using dsp_support::error_category;
using dsp_support::make_descriptor;

class FakeModule final : public IModule {
public:
    explicit FakeModule(std::shared_ptr<const ModuleDescriptor> descriptor)
        : descriptor_(std::move(descriptor))
    {
    }

    const ModuleDescriptor& descriptor() const noexcept override
    {
        return *descriptor_;
    }
    rgsml::core::Result<DspRuntimeRequirements>
    runtime_requirements(const DspProcessSpec&) const override
    {
        return rgsml::core::Result<DspRuntimeRequirements>::failure(
            rgsml::core::Error{
                rgsml::core::ErrorCode::UnsupportedOperation,
                "Test fake has no processing implementation."});
    }
    rgsml::core::Status prepare(const DspProcessSpec&) override
    {
        return rgsml::core::Status::failure(
            rgsml::core::Error{
                rgsml::core::ErrorCode::UnsupportedOperation,
                "Test fake has no processing implementation."});
    }
    void reset() noexcept override {}
    rgsml::core::Status process(
        rgsml::audio::AudioBufferView,
        rgsml::audio::MutableAudioBufferView,
        const DspProcessContext&) override
    {
        return rgsml::core::Status::failure(
            rgsml::core::Error{
                rgsml::core::ErrorCode::UnsupportedOperation,
                "Test fake has no processing implementation."});
    }

private:
    std::shared_ptr<const ModuleDescriptor> descriptor_;
};

class FakeFactory final : public IModuleFactory {
public:
    FakeFactory(
        std::string claimed_type_id,
        std::shared_ptr<const ModuleDescriptor> produced_descriptor)
        : claimed_type_id_(std::move(claimed_type_id))
        , produced_descriptor_(std::move(produced_descriptor))
    {
    }

    std::string_view module_type_id() const noexcept override
    {
        return claimed_type_id_;
    }
    rgsml::core::Result<std::unique_ptr<IModule>> create() const override
    {
        return rgsml::core::Result<std::unique_ptr<IModule>>::success(
            std::make_unique<FakeModule>(produced_descriptor_));
    }

private:
    std::string claimed_type_id_;
    std::shared_ptr<const ModuleDescriptor> produced_descriptor_;
};

[[nodiscard]] std::vector<std::string> ids(const ModuleRegistry& registry)
{
    std::vector<std::string> values;
    for (const auto& descriptor : registry.descriptors()) {
        values.emplace_back(descriptor.type_id());
    }
    return values;
}

class ModuleRegistryTest final : public QObject {
    Q_OBJECT

private slots:
    void emptyLookupAndUnavailableCatalog();
    void deterministicConstructionAndDuplicates();
    void validatesOrderGraphAndFactoryIdentity();
    void testOnlyFactoryResolution();
    void configuredModuleCreation();
    void multibandEqExplicitTypedRegistration();
};

void ModuleRegistryTest::emptyLookupAndUnavailableCatalog()
{
    auto empty = ModuleRegistry::create({});
    QVERIFY(empty.value() != nullptr);
    QVERIFY(empty.value()->descriptors().empty());
    QCOMPARE(empty.value()->factory_count(), std::size_t{0});
    auto missing = empty.value()->find_descriptor("rgsml.dsp.missing");
    QVERIFY(missing.error() != nullptr);
    QCOMPARE(error_category(*missing.error()), std::string_view{"MODULE_TYPE_NOT_FOUND"});

    auto catalog = ModuleRegistry::create_dsp_package_v1();
    QVERIFY(catalog.value() != nullptr);
    QCOMPARE(catalog.value()->factory_count(), std::size_t{5});
    for (const auto& descriptor : catalog.value()->descriptors()) {
        const auto hasProdFactory = descriptor.type_id() == "rgsml.dsp.gain"
            || descriptor.type_id() == "rgsml.dsp.parametric-eq"
            || descriptor.type_id() == "rgsml.dsp.compressor"
            || descriptor.type_id() == "rgsml.dsp.stereo-ms"
            || descriptor.type_id() == "rgsml.dsp.true-peak-limiter";
        QCOMPARE(catalog.value()->has_factory(descriptor.type_id()), hasProdFactory);
        auto module = catalog.value()->create_module(descriptor.type_id());
        if (hasProdFactory) {
            QVERIFY(module.value() != nullptr);
            QCOMPARE((*module.value())->descriptor().type_id(), descriptor.type_id());
        } else {
            QVERIFY(module.error() != nullptr);
            QCOMPARE(
                error_category(*module.error()),
                std::string_view{"MODULE_IMPLEMENTATION_UNAVAILABLE"});
        }
    }
    // The M15 schema is real, but an implementation is not fabricated.
    const auto stereo_desc = catalog.value()->find_descriptor("rgsml.dsp.stereo-ms");
    QVERIFY(stereo_desc);
    QCOMPARE(stereo_desc.value()->get().algorithm_version(),
             std::optional<std::string_view>{"1.0.0"});
    QCOMPARE(stereo_desc.value()->get().parameter_schema_id(),
             std::optional<std::string_view>{
                 "rgsml.dsp.stereo-ms.parameters/1.0.0"});
    QVERIFY(catalog.value()->has_factory("rgsml.dsp.stereo-ms"));
    const auto stereo_defaults = StereoMsParameters::create_default();
    QVERIFY(stereo_defaults);
    const ModuleParameterPayload stereo_payload{*stereo_defaults.value()};
    const auto stereo_available = catalog.value()->create_module(
        "rgsml.dsp.stereo-ms", stereo_payload);
    QVERIFY(stereo_available);
    QCOMPARE((*stereo_available.value())->descriptor().type_id(),
             std::string_view{"rgsml.dsp.stereo-ms"});

    auto unknown = catalog.value()->create_module("rgsml.dsp.unknown");
    QVERIFY(unknown.error() != nullptr);
    QCOMPARE(error_category(*unknown.error()), std::string_view{"MODULE_TYPE_NOT_FOUND"});
}

void ModuleRegistryTest::deterministicConstructionAndDuplicates()
{
    std::vector<ModuleRegistration> forward{
        {make_descriptor("rgsml.dsp.zeta"), nullptr},
        {make_descriptor("rgsml.dsp.alpha"), nullptr},
        {make_descriptor("rgsml.dsp.middle"), nullptr}};
    auto reverse = forward;
    std::ranges::reverse(reverse);

    auto first = ModuleRegistry::create(std::move(forward));
    auto second = ModuleRegistry::create(std::move(reverse));
    QVERIFY(first.value() != nullptr);
    QVERIFY(second.value() != nullptr);
    QCOMPARE(ids(*first.value()), ids(*second.value()));
    QCOMPARE(
        ids(*first.value()),
        std::vector<std::string>({
            "rgsml.dsp.alpha",
            "rgsml.dsp.middle",
            "rgsml.dsp.zeta"}));

    auto duplicate = ModuleRegistry::create({
        {make_descriptor("rgsml.dsp.same"), nullptr},
        {make_descriptor("rgsml.dsp.same"), nullptr}});
    QVERIFY(duplicate.error() != nullptr);
    QCOMPARE(
        error_category(*duplicate.error()),
        std::string_view{"DUPLICATE_MODULE_TYPE"});
}

void ModuleRegistryTest::validatesOrderGraphAndFactoryIdentity()
{
    auto cycle = ModuleRegistry::create({
        {make_descriptor(
             "rgsml.dsp.alpha",
             ProcessingStage::MASTER,
             ChainSegment::MANUAL,
             true,
             true,
             false,
             {"rgsml.dsp.beta"}),
         nullptr},
        {make_descriptor(
             "rgsml.dsp.beta",
             ProcessingStage::MASTER,
             ChainSegment::MANUAL,
             true,
             true,
             false,
             {"rgsml.dsp.alpha"}),
         nullptr}});
    QVERIFY(cycle.error() != nullptr);
    QCOMPARE(error_category(*cycle.error()), std::string_view{"MODULE_ORDER_VIOLATION"});

    auto unknownEdge = ModuleRegistry::create({
        {make_descriptor(
             "rgsml.dsp.alpha",
             ProcessingStage::MASTER,
             ChainSegment::MANUAL,
             true,
             true,
             false,
             {"rgsml.dsp.absent"}),
         nullptr}});
    QVERIFY(unknownEdge.error() != nullptr);
    QCOMPARE(
        error_category(*unknownEdge.error()),
        std::string_view{"MODULE_TYPE_NOT_FOUND"});

    auto descriptor = make_descriptor("rgsml.dsp.alpha");
    const auto produced =
        std::make_shared<const ModuleDescriptor>(descriptor);
    auto mismatchFactory = std::make_shared<const FakeFactory>(
        "rgsml.dsp.beta",
        produced);
    auto mismatch = ModuleRegistry::create({
        {std::move(descriptor), std::move(mismatchFactory)}});
    QVERIFY(mismatch.error() != nullptr);
    QCOMPARE(
        error_category(*mismatch.error()),
        std::string_view{"MODULE_IMPLEMENTATION_UNAVAILABLE"});

    auto recommendationsMayCycle = ModuleRegistry::create({
        {make_descriptor(
             "rgsml.dsp.alpha",
             ProcessingStage::MASTER,
             ChainSegment::MANUAL,
             true,
             true,
             false,
             {},
             {},
             {"rgsml.dsp.beta"}),
         nullptr},
        {make_descriptor(
             "rgsml.dsp.beta",
             ProcessingStage::MASTER,
             ChainSegment::MANUAL,
             true,
             true,
             false,
             {},
             {},
             {"rgsml.dsp.alpha"}),
         nullptr}});
    QVERIFY(recommendationsMayCycle.value() != nullptr);
}

void ModuleRegistryTest::testOnlyFactoryResolution()
{
    auto descriptor = make_descriptor("rgsml.dsp.fake");
    const auto matching =
        std::make_shared<const ModuleDescriptor>(descriptor);
    auto factory = std::make_shared<const FakeFactory>(
        "rgsml.dsp.fake",
        matching);
    auto registry = ModuleRegistry::create({
        {std::move(descriptor), std::move(factory)}});
    QVERIFY(registry.value() != nullptr);
    QCOMPARE(registry.value()->factory_count(), std::size_t{1});
    auto module = registry.value()->create_module("rgsml.dsp.fake");
    QVERIFY(module.value() != nullptr);
    QVERIFY(*module.value() != nullptr);
    QCOMPARE((*module.value())->descriptor().type_id(), std::string_view{"rgsml.dsp.fake"});

    auto expected = make_descriptor("rgsml.dsp.expected");
    auto produced = std::make_shared<const ModuleDescriptor>(
        make_descriptor("rgsml.dsp.different"));
    auto badFactory = std::make_shared<const FakeFactory>(
        "rgsml.dsp.expected",
        produced);
    auto badRegistry = ModuleRegistry::create({
        {std::move(expected), std::move(badFactory)}});
    QVERIFY(badRegistry.value() != nullptr);
    auto rejected = badRegistry.value()->create_module("rgsml.dsp.expected");
    QVERIFY(rejected.error() != nullptr);
    QCOMPARE(
        error_category(*rejected.error()),
        std::string_view{"MODULE_IMPLEMENTATION_UNAVAILABLE"});
}

void ModuleRegistryTest::multibandEqExplicitTypedRegistration()
{
    const std::string_view type = "rgsml.dsp.multiband-eq";
    auto baseline = ModuleRegistry::create_dsp_package_v1();
    QVERIFY(baseline);
    QVERIFY(!baseline.value()->find_descriptor(type));
    const auto count = baseline.value()->factory_count();
    auto extended = ModuleRegistry::with_multiband_eq(*baseline.value());
    QVERIFY(extended);
    QVERIFY(!baseline.value()->find_descriptor(type));
    QCOMPARE(extended.value()->factory_count(), count + 1U);
    const auto descriptor = extended.value()->find_descriptor(type);
    QVERIFY(descriptor);
    QCOMPARE(descriptor.value()->get().parameter_schema_id(),
             std::optional<std::string_view>{"rgsml.dsp.multiband-eq.parameters/1.0.0"});
    QVERIFY(!extended.value()->create_module(type));
    const auto id = core::Uuid::parse("00000000-0000-4000-8000-000000000033");
    QVERIFY(id);
    const auto band = EqBandParameters::create(*id.value(), true,
        EqFilterType::BELL, EqRouting::STEREO, BellPayload{1000.0, -1.0, 1.0});
    QVERIFY(band);
    const auto params = MultiBandEqParameters::create({*band.value()});
    QVERIFY(params);
    const ModuleParameterPayload payload{*params.value()};
    auto module = extended.value()->create_module(type, payload);
    QVERIFY(module);
    QCOMPARE((*module.value())->descriptor().type_id(), type);
    QVERIFY(!baseline.value()->create_module(type, payload));
    QVERIFY(!extended.value()->create_module("rgsml.dsp.parametric-eq", payload));
    const auto peq = ParametricEqParameters::create({*band.value()});
    QVERIFY(peq);
    QVERIFY(!extended.value()->create_module(type, ModuleParameterPayload{*peq.value()}));
    QVERIFY(!ModuleRegistry::with_multiband_eq(*extended.value()));
}

void ModuleRegistryTest::configuredModuleCreation()
{
    auto catalog = ModuleRegistry::create_dsp_package_v1();
    QVERIFY(catalog.value() != nullptr);

    // Gain creation
    auto gain_params = GainParameters::create(6.0);
    QVERIFY(gain_params.value() != nullptr);
    ModuleParameterPayload gain_payload{*gain_params.value()};
    auto gain_mod = catalog.value()->create_module("rgsml.dsp.gain", gain_payload);
    QVERIFY(gain_mod.value() != nullptr);
    QCOMPARE((*gain_mod.value())->descriptor().type_id(), std::string_view{"rgsml.dsp.gain"});

    // Parametric EQ creation
    auto eq_params = ParametricEqParameters::create_legacy_default();
    QVERIFY(eq_params.value() != nullptr);
    ModuleParameterPayload eq_payload{*eq_params.value()};
    auto eq_mod = catalog.value()->create_module("rgsml.dsp.parametric-eq", eq_payload);
    QVERIFY(eq_mod.value() != nullptr);
    QCOMPARE((*eq_mod.value())->descriptor().type_id(), std::string_view{"rgsml.dsp.parametric-eq"});

    // Compressor creation
    auto compressor_params = CompressorParameters::create_default();
    QVERIFY(compressor_params.value() != nullptr);
    ModuleParameterPayload compressor_payload{*compressor_params.value()};
    auto compressor = catalog.value()->create_module(
        "rgsml.dsp.compressor", compressor_payload);
    QVERIFY(compressor.value() != nullptr);
    QCOMPARE(
        (*compressor.value())->descriptor().type_id(),
        std::string_view{"rgsml.dsp.compressor"});

    // Stereo/M-S must instantiate both with immutable default factory
    // parameters and with the user's exact typed (non-default) payload.
    const auto ms_default = catalog.value()->create_module("rgsml.dsp.stereo-ms");
    QVERIFY(ms_default);
    QCOMPARE((*ms_default.value())->descriptor().type_id(),
             std::string_view{"rgsml.dsp.stereo-ms"});
    const auto* default_ms = dynamic_cast<const StereoMsModule*>(
        ms_default.value()->get());
    QVERIFY(default_ms != nullptr);
    const auto canonical_default = StereoMsParameters::create_default();
    QVERIFY(canonical_default);
    QVERIFY(default_ms->parameters() == *canonical_default.value());

    auto ms_params = StereoMsParameters::create(
        -3.0, 8.0, false, MonoBassMode::LR24, 300.0, 25.0);
    QVERIFY(ms_params);
    ModuleParameterPayload ms_payload{*ms_params.value()};
    auto ms = catalog.value()->create_module("rgsml.dsp.stereo-ms", ms_payload);
    QVERIFY(ms);
    QCOMPARE((*ms.value())->descriptor().type_id(),
             std::string_view{"rgsml.dsp.stereo-ms"});
    const auto* configured_ms = dynamic_cast<const StereoMsModule*>(
        ms.value()->get());
    QVERIFY(configured_ms != nullptr);
    QVERIFY(configured_ms->parameters() == *ms_params.value());


    auto wrong_ms_payload =
        catalog.value()->create_module("rgsml.dsp.stereo-ms", gain_payload);
    QVERIFY(!wrong_ms_payload);
    QCOMPARE(error_category(*wrong_ms_payload.error()),
             std::string_view{"MODULE_PARAMETER_PAYLOAD_MISMATCH"});

    auto ms_to_gain =
        catalog.value()->create_module("rgsml.dsp.gain", ms_payload);
    QVERIFY(!ms_to_gain);
    QCOMPARE(error_category(*ms_to_gain.error()),
             std::string_view{"MODULE_PARAMETER_PAYLOAD_MISMATCH"});

    // M17 v1.0 has a REAL terminal-only module, not a placeholder or
    // fallback that discards the exact nondefault typed Ceiling.
    constexpr std::string_view kLimiter="rgsml.dsp.true-peak-limiter";
    const auto limiterDescriptor=catalog.value()->find_descriptor(kLimiter);
    QVERIFY(limiterDescriptor);
    QCOMPARE(limiterDescriptor.value()->get().algorithm_version(),
        std::optional<std::string_view>{"1.0.0"});
    QCOMPARE(limiterDescriptor.value()->get().parameter_schema_id(),
        std::optional<std::string_view>{
            "rgsml.dsp.true-peak-limiter.parameters/1.0.0"});
    QVERIFY(catalog.value()->has_factory(kLimiter));
    const auto defaultLimiter=catalog.value()->create_module(kLimiter);
    QVERIFY(defaultLimiter);
    const auto* defaultInstance=dynamic_cast<const TruePeakLimiterModule*>(
        defaultLimiter.value()->get());
    QVERIFY(defaultInstance!=nullptr);
    QCOMPARE(defaultInstance->parameters().ceiling_db_tp(),-1.0);

    for(const double ceiling:{-12.0,-6.0,-1.0,
            std::nextafter(-1.0,0.0),0.0}) {
        const auto params=TruePeakLimiterParameters::create(ceiling);
        QVERIFY(params);
        const ModuleParameterPayload payload{*params.value()};
        const auto typed=catalog.value()->create_module(kLimiter,payload);
        QVERIFY(typed);
        const auto* limiter=dynamic_cast<const TruePeakLimiterModule*>(
            typed.value()->get());
        QVERIFY(limiter!=nullptr);
        QCOMPARE(std::bit_cast<std::uint64_t>(limiter->parameters().ceiling_db_tp()),
            std::bit_cast<std::uint64_t>(ceiling));
        QCOMPARE(limiter->descriptor().terminal_slot(),
            std::optional{TerminalSlot::FINAL_TRUE_PEAK_LIMITER});
    }
    for(const auto& invalidPayload:
        std::array<ModuleParameterPayload,3>{
            gain_payload,eq_payload,ms_payload}) {
        const auto wrong=catalog.value()->create_module(kLimiter,invalidPayload);
        QVERIFY(!wrong);
        QCOMPARE(error_category(*wrong.error()),
            std::string_view{"MODULE_PARAMETER_PAYLOAD_MISMATCH"});
    }
    const auto wrongGain=catalog.value()->create_module(
        "rgsml.dsp.gain",
        ModuleParameterPayload{*TruePeakLimiterParameters::create(-6.0).value()});
    QVERIFY(!wrongGain);
    QCOMPARE(error_category(*wrongGain.error()),
        std::string_view{"MODULE_PARAMETER_PAYLOAD_MISMATCH"});

    // Payload mismatch remains rejected deterministically.
    auto mismatch = catalog.value()->create_module("rgsml.dsp.gain", eq_payload);
    QVERIFY(mismatch.error() != nullptr);
    QCOMPARE(
        error_category(*mismatch.error()),
        std::string_view{"MODULE_PARAMETER_PAYLOAD_MISMATCH"});

    auto compressor_mismatch =
        catalog.value()->create_module("rgsml.dsp.compressor", gain_payload);
    QVERIFY(compressor_mismatch.error() != nullptr);
    QCOMPARE(
        error_category(*compressor_mismatch.error()),
        std::string_view{"MODULE_PARAMETER_PAYLOAD_MISMATCH"});
}

}  // namespace
}  // namespace rgsml::tests

QTEST_APPLESS_MAIN(rgsml::tests::ModuleRegistryTest)

#include "test_module_registry.moc"
