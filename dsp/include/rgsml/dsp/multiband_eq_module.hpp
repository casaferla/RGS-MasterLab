#pragma once
#include <rgsml/dsp/multiband_eq_parameters.hpp>
#include <rgsml/dsp/imodule.hpp>
#include <memory>

namespace rgsml::dsp {
class ParametricEqModule;

// Distinct descriptor, schema and public value type. The implementation
// delegates to the same causal filter runtime, not a second DSP algorithm.
class MultiBandEqModule final : public IModule {
public:
    [[nodiscard]] static core::Result<std::unique_ptr<MultiBandEqModule>> create(
        const ModuleDescriptor& descriptor, MultiBandEqParameters parameters);
    ~MultiBandEqModule() override;
    [[nodiscard]] const MultiBandEqParameters& parameters() const noexcept;
    [[nodiscard]] const ModuleDescriptor& descriptor() const noexcept override;
    [[nodiscard]] core::Result<DspRuntimeRequirements> runtime_requirements(
        const DspProcessSpec& spec) const override;
    [[nodiscard]] core::Status prepare(const DspProcessSpec& spec) override;
    void reset() noexcept override;
    [[nodiscard]] core::Status process(audio::AudioBufferView input,
        audio::MutableAudioBufferView output,const DspProcessContext& context) override;
private:
    explicit MultiBandEqModule(std::unique_ptr<ParametricEqModule> kernel) noexcept;
    std::unique_ptr<ParametricEqModule> kernel_;
};
} // namespace rgsml::dsp
