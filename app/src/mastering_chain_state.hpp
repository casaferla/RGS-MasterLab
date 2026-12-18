#pragma once

#include <rgsml/core/result.hpp>
#include <rgsml/core/uuid.hpp>
#include <rgsml/dsp/compressor_parameters.hpp>
#include <rgsml/dsp/gain_parameters.hpp>
#include <rgsml/dsp/dynamic_eq_parameters.hpp>
#include <rgsml/dsp/transient_shaper_parameters.hpp>
#include <rgsml/dsp/module_execution_binding.hpp>
#include <rgsml/dsp/module_instance.hpp>
#include <rgsml/dsp/module_registry.hpp>
#include <rgsml/dsp/parametric_eq_parameters.hpp>
#include <rgsml/dsp/processing_chain.hpp>
#include <rgsml/dsp/stereo_ms_parameters.hpp>
#include <rgsml/dsp/streaming_true_peak_limiter_parameters.hpp>

#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <thread>
#include <type_traits>
#include <vector>

namespace rgsml::app {

class MasteringChainState final {
public:
    // M18 staging-only injection point, uninstalled in the application.
    // A real Product must share one epoch across every mutator, including
    // Project replacement and the terminal candidate gate. Fail closed.
    using M18MutationAdmission=std::function<core::Status(const char*)>;
    void set_private_m18_chain_mutation_admission(
        M18MutationAdmission gate);
    [[nodiscard]] bool m18_chain_admission_installed() const noexcept {
        return m18MutationAdmission_.callback
            &&static_cast<bool>(*m18MutationAdmission_.callback);
    }
    // Project open has its own preflight epoch admission BEFORE stopping
    // playback / replacing SOURCE. Preserve this runtime guard across the
    // once-authorized replacement of the project DSP snapshot.
    // This is NOT an independent admission; only the ProjectSession
    // transaction may call it, after checking its master epoch.
    void adopt_chain_after_authorized_project_open(
        MasteringChainState replacement);


    [[nodiscard]] static rgsml::core::Result<MasteringChainState> create_default(
        const dsp::ModuleRegistry& registry,
        rgsml::core::Uuid chain_id,
        dsp::ModuleInstanceId gain_id,
        dsp::ModuleInstanceId eq_id,
        dsp::ModuleInstanceId compressor_id);

    [[nodiscard]] static rgsml::core::Result<MasteringChainState> create_default(
        const dsp::ModuleRegistry& registry,
        rgsml::core::Uuid chain_id,
        dsp::ModuleInstanceId gain_id,
        dsp::ModuleInstanceId eq_id);

    // New, unsaved product sessions contain M11 Gain -> M12 EQ -> M14 Compressor
    // -> M15 Stereo/M-S (initial BYPASS_IDENTITY). Historical 2/3-node project
    // restore and the legacy create_default() contract stay unchanged.
    [[nodiscard]] static rgsml::core::Result<MasteringChainState> create_product_default(
        const dsp::ModuleRegistry& registry,
        rgsml::core::Uuid chain_id,
        dsp::ModuleInstanceId gain_id,
        dsp::ModuleInstanceId eq_id,
        dsp::ModuleInstanceId compressor_id,
        dsp::ModuleInstanceId stereo_ms_id);

    // I2 preview-only optional fifth MANUAL DSP, never part of historical
    // project restore or automatic Product default. Fail closed if the
    // caller lacks the P2 opt-in registry or an M18 epoch is already active.
    [[nodiscard]] static core::Result<MasteringChainState>
    with_streaming_true_peak_preview(
        MasteringChainState baseline,
        dsp::ModuleInstanceId p2_id,
        dsp::StreamingTruePeakLimiterParameters parameters,
        bool bypassed);

    // Staged opt-in construction before the Product writer epoch. Requires
    // real C01/C00 factories in the existing immutable registry. Not yet
    // enabled at Product startup or admitted to project serialization.
    [[nodiscard]] static core::Result<MasteringChainState> with_manual_match_dsps(
        MasteringChainState baseline,
        dsp::ModuleInstanceId dynamic_id,
        dsp::DynamicEqParameters dynamic_parameters,
        dsp::ModuleInstanceId transient_id,
        dsp::TransientShaperParameters transient_parameters);

    [[nodiscard]] const std::optional<dsp::ModuleInstanceId>& dynamic_eq_instance_id() const noexcept {return dynamic_eq_id_;}
    [[nodiscard]] const std::optional<dsp::ModuleInstanceId>& transient_shaper_instance_id() const noexcept {return transient_shaper_id_;}
    [[nodiscard]] const std::optional<dsp::DynamicEqParameters>& dynamic_eq_parameters() const noexcept {return dynamic_eq_params_;}
    [[nodiscard]] const std::optional<dsp::TransientShaperParameters>& transient_shaper_parameters() const noexcept {return transient_shaper_params_;}
    [[nodiscard]] core::Status set_dynamic_eq_parameters(const dsp::DynamicEqParameters& parameters);
    [[nodiscard]] core::Status set_transient_shaper_parameters(const dsp::TransientShaperParameters& parameters);

    // New-session bootstrap only, before live owner admission. Historical
    // archives retain their exact graph; this is not an implicit migration.
    [[nodiscard]] static core::Result<MasteringChainState> with_native_mbeq(
        MasteringChainState baseline,dsp::ModuleInstanceId id,
        const dsp::MultiBandEqParameters& parameters);
    [[nodiscard]] const std::optional<dsp::ModuleInstanceId>& native_mbeq_instance_id() const noexcept {
        return native_mbeq_id_;
    }

    // Explicit typed construction, also used by the new product-default path.
    [[nodiscard]] static rgsml::core::Result<MasteringChainState> create_with_stereo_ms(
        const dsp::ModuleRegistry& registry,
        rgsml::core::Uuid chain_id,
        dsp::ModuleInstanceId gain_id,
        dsp::ModuleInstanceId eq_id,
        dsp::ModuleInstanceId compressor_id,
        dsp::ModuleInstanceId stereo_ms_id,
        dsp::StereoMsParameters stereo_ms_params,
        bool stereo_ms_bypassed);

    [[nodiscard]] static rgsml::core::Result<MasteringChainState> create(
        const dsp::ModuleRegistry& registry,
        rgsml::core::Uuid chain_id,
        dsp::ModuleInstanceId gain_id,
        dsp::GainParameters gain_params,
        bool gain_bypassed,
        dsp::ModuleInstanceId eq_id,
        dsp::ParametricEqParameters eq_params,
        bool eq_bypassed,
        dsp::ModuleInstanceId compressor_id,
        dsp::CompressorParameters compressor_params,
        bool compressor_bypassed);

    [[nodiscard]] static rgsml::core::Result<MasteringChainState> create(
        const dsp::ModuleRegistry& registry,
        rgsml::core::Uuid chain_id,
        dsp::ModuleInstanceId gain_id,
        dsp::GainParameters gain_params,
        bool gain_bypassed,
        dsp::ModuleInstanceId eq_id,
        dsp::ParametricEqParameters eq_params,
        bool eq_bypassed);

    [[nodiscard]] static rgsml::core::Result<MasteringChainState> restore(
        std::shared_ptr<const dsp::ModuleRegistry> registry,
        rgsml::core::Uuid chain_id,
        dsp::ProcessingChain chain,
        dsp::ModuleInstanceId gain_id,
        dsp::GainParameters gain_params,
        dsp::ModuleInstanceId eq_id,
        dsp::ParametricEqParameters eq_params,
        dsp::ModuleInstanceId compressor_id,
        dsp::CompressorParameters compressor_params,
        // Both absent for legacy chains; both present only for an explicit
        // fourth Stereo/M-S instance, never inferred from defaults.
        std::optional<dsp::ModuleInstanceId> stereo_ms_id = std::nullopt,
        std::optional<dsp::StereoMsParameters> stereo_ms_params = std::nullopt,
        // Additive optional I2 research schema. Legacy callers and saved
        // 3/4-node project graphs are unchanged.
        std::optional<dsp::ModuleInstanceId> streaming_p2_id = std::nullopt,
        std::optional<dsp::StreamingTruePeakLimiterParameters> streaming_p2_params = std::nullopt,
        std::optional<dsp::ModuleInstanceId> dynamic_eq_id = std::nullopt,
        std::optional<dsp::DynamicEqParameters> dynamic_eq_params = std::nullopt,
        std::optional<dsp::ModuleInstanceId> transient_shaper_id = std::nullopt,
        std::optional<dsp::TransientShaperParameters> transient_shaper_params = std::nullopt);

    [[nodiscard]] static rgsml::core::Result<MasteringChainState> restore(
        std::shared_ptr<const dsp::ModuleRegistry> registry,
        rgsml::core::Uuid chain_id,
        dsp::ProcessingChain chain,
        dsp::ModuleInstanceId gain_id,
        dsp::GainParameters gain_params,
        dsp::ModuleInstanceId eq_id,
        dsp::ParametricEqParameters eq_params);

    [[nodiscard]] const rgsml::core::Uuid& chain_id() const noexcept;
    [[nodiscard]] const dsp::ProcessingChain& chain() const noexcept;
    // Capture immutable registry provenance WITH the chain before scheduling
    // a render worker; do not use a separately rebuilt default registry.
    [[nodiscard]] std::shared_ptr<const dsp::ModuleRegistry> registry_snapshot() const noexcept;
    [[nodiscard]] std::span<const dsp::ModuleInstance> instances() const noexcept;
    [[nodiscard]] std::size_t module_count() const noexcept;
    [[nodiscard]] std::span<const dsp::ModuleExecutionBinding> additional_ordinary_bindings() const noexcept {
        return additional_bindings_;
    }

    [[nodiscard]] const dsp::ModuleInstanceId& gain_instance_id() const noexcept;
    [[nodiscard]] const dsp::ModuleInstanceId& eq_instance_id() const noexcept;
    [[nodiscard]] const dsp::ModuleInstanceId& compressor_instance_id() const noexcept;
    [[nodiscard]] const std::optional<dsp::ModuleInstanceId>& stereo_ms_instance_id() const noexcept;
    [[nodiscard]] const std::optional<dsp::ModuleInstanceId>& streaming_p2_preview_instance_id() const noexcept;
    [[nodiscard]] const std::optional<dsp::StreamingTruePeakLimiterParameters>& streaming_p2_preview_parameters() const noexcept;
    // Explicit Product ownership transition; an empty slot is not a DSP.
    [[nodiscard]] core::Status acquire_manual_p2(dsp::ModuleInstanceId id,
        const dsp::StreamingTruePeakLimiterParameters& parameters);
    [[nodiscard]] core::Status release_manual_p2();
    [[nodiscard]] core::Status set_streaming_p2_preview_parameters(
        const dsp::StreamingTruePeakLimiterParameters& parameters);

    [[nodiscard]] rgsml::core::Result<std::reference_wrapper<const dsp::ModuleInstance>> gain_instance() const;
    [[nodiscard]] rgsml::core::Result<std::reference_wrapper<const dsp::ModuleInstance>> eq_instance() const;
    [[nodiscard]] rgsml::core::Result<std::reference_wrapper<const dsp::ModuleInstance>> compressor_instance() const;
    [[nodiscard]] rgsml::core::Result<std::reference_wrapper<const dsp::ModuleInstance>> stereo_ms_instance() const;
    [[nodiscard]] rgsml::core::Result<std::reference_wrapper<const dsp::ModuleDescriptor>> find_descriptor(std::string_view type_id) const;

    [[nodiscard]] const dsp::GainParameters& gain_parameters() const noexcept;
    [[nodiscard]] rgsml::core::Status set_gain_parameters(const dsp::GainParameters& params);

    [[nodiscard]] const dsp::ParametricEqParameters& parametric_eq_parameters() const noexcept;
    [[nodiscard]] rgsml::core::Status set_parametric_eq_parameters(const dsp::ParametricEqParameters& params);

    [[nodiscard]] const dsp::CompressorParameters& compressor_parameters() const noexcept;
    [[nodiscard]] rgsml::core::Status set_compressor_parameters(const dsp::CompressorParameters& params);
    [[nodiscard]] const std::optional<dsp::StereoMsParameters>& stereo_ms_parameters() const noexcept;
    [[nodiscard]] rgsml::core::Status set_stereo_ms_parameters(const dsp::StereoMsParameters& params);

    [[nodiscard]] rgsml::core::Result<bool> is_bypassed(const dsp::ModuleInstanceId& instance_id) const;
    [[nodiscard]] rgsml::core::Status set_user_bypass(const dsp::ModuleInstanceId& instance_id, bool bypassed);

    // Identity-addressed access is required when the same DSP type occurs
    // more than once. Base accessors keep their historical primary IDs.
    [[nodiscard]] std::optional<dsp::ModuleExecutionBinding> execution_binding(
        const dsp::ModuleInstanceId& id) const;
    [[nodiscard]] std::vector<dsp::ModuleExecutionBinding> execution_bindings() const;
    // Borrowed typed access for existing editor ViewModels. Missing or
    // stale identity is null, never a fallback to the primary DSP.
    template<class T>
    [[nodiscard]] const T* parameters_for_instance(const dsp::ModuleInstanceId& id) const noexcept {
        bool current=false;
        for(const auto& node:chain_.instances())
            if(node.instance_id()==id){current=true;break;}
        if(!current)return nullptr;
        if constexpr(std::is_same_v<T,dsp::GainParameters>){
            if(id==gain_id_)return &gain_params_;
        }else if constexpr(std::is_same_v<T,dsp::ParametricEqParameters>){
            if(id==eq_id_)return &eq_params_;
        }else if constexpr(std::is_same_v<T,dsp::CompressorParameters>){
            if(id==compressor_id_)return &compressor_params_;
        }else if constexpr(std::is_same_v<T,dsp::DynamicEqParameters>){
            if(dynamic_eq_id_&&id==*dynamic_eq_id_&&dynamic_eq_params_)return &*dynamic_eq_params_;
        }else if constexpr(std::is_same_v<T,dsp::TransientShaperParameters>){
            if(transient_shaper_id_&&id==*transient_shaper_id_&&transient_shaper_params_)return &*transient_shaper_params_;
        }else if constexpr(std::is_same_v<T,dsp::StereoMsParameters>){
            if(stereo_ms_id_&&id==*stereo_ms_id_&&stereo_ms_params_)return &*stereo_ms_params_;
        }else if constexpr(std::is_same_v<T,dsp::StreamingTruePeakLimiterParameters>){
            if(streaming_p2_preview_id_&&id==*streaming_p2_preview_id_&&streaming_p2_preview_params_)return &*streaming_p2_preview_params_;
        }
        for(const auto& binding:additional_bindings_)
            if(binding.instance_id==id)return std::get_if<T>(&binding.parameters);
        return nullptr;
    }
    // Typed editor mutation for exactly the selected instance, sharing
    // the same M18 owner gate used by primary DSP setters.
    [[nodiscard]] core::Status set_instance_parameters(
        const dsp::ModuleInstanceId& id,const dsp::ModuleParameterPayload& parameters);
    [[nodiscard]] core::Status set_instance_state(
        const dsp::ModuleInstanceId& id,const dsp::ModuleParameterPayload& parameters,
        std::optional<bool> bypass);

    // Explicit primary identities are required when a project contains
    // repeated DSP families. Never infer primary slots from a type alone.
    struct OrdinaryPrimaryIds final {
        dsp::ModuleInstanceId gain,eq,compressor;
        std::optional<dsp::ModuleInstanceId> dynamic_eq,transient,stereo,p2,native_mbeq;
    };
    [[nodiscard]] static core::Result<MasteringChainState> restore_ordinary_instance_graph(
        std::shared_ptr<const dsp::ModuleRegistry> registry,core::Uuid chain_id,
        const dsp::ProcessingChain& graph,std::span<const dsp::ModuleExecutionBinding> bindings,
        const OrdinaryPrimaryIds& primary,std::span<const core::Uuid> protected_project_ids={});

    // Stages an additions-only ordinary graph against this precise base.
    // The returned value is not a Product Apply or project-open authority.
    // Original nodes, identities, bypass and parameters must survive.
    [[nodiscard]] core::Result<MasteringChainState> prepare_ordinary_additions_state(
        const dsp::ProcessingChain& next_chain,
        std::span<const dsp::ModuleExecutionBinding> next_bindings,
        std::span<const core::Uuid> protected_project_ids={}) const;

    // Only an additional ordinary UUID is removable. No primary slot,
    // service, linked or terminal instance is admitted by this predicate.
    [[nodiscard]] bool is_removable_ordinary_addition(const dsp::ModuleInstanceId& id) const noexcept;
    // Private nonpublishing draft: the Project owner must still validate,
    // authorize and journal the topology transaction before adoption.
    [[nodiscard]] core::Result<MasteringChainState> prepare_ordinary_removal_state(
        const dsp::ModuleInstanceId& id) const;
    // Nonpublishing whole-chain reset: retain instance topology and protected
    // terminal payload; use the existing typed draft validator. A chain
    // already at defaults returns its original revision (no history entry).
    [[nodiscard]] core::Result<MasteringChainState> prepare_ordinary_reset_state() const;

    // User-requested MANUAL preset restoration: one actual owner-gated
    // transaction, never an L3 automatic replacement or M12 receipt.
    // A complete, current, validated draft must be staged beforehand.
    // Nonpublishing typed staging for an already validated MANUAL delta.
    // The resulting state does not authorize replacement of the live owner.
    [[nodiscard]] core::Result<MasteringChainState> prepare_explicit_manual_preset_state(
        const dsp::ProcessingChain& validated_after_chain,
        std::span<const dsp::ModuleExecutionBinding> validated_after_bindings) const;
    [[nodiscard]] core::Status apply_explicit_manual_preset_draft(
        const dsp::ProcessingChain& validated_after_chain,
        std::span<const dsp::ModuleExecutionBinding> validated_after_bindings);


    friend bool operator==(const MasteringChainState&, const MasteringChainState&) = default;

private:
    friend class MasteringPreviewController;
    // Temporary fail-closed interlock while the provisional graph has
    // no admitted follow-on edit transaction. Only the owning preview
    // controller changes this runtime flag, not a GUI or preset caller.
    void set_private_transfer_mutation_frozen(bool frozen) noexcept {
        m18MutationAdmission_.transferFrozen=frozen;
    }
    [[nodiscard]] core::Status admit_m18_chain_mutation(
        const char* operation) const;
    [[nodiscard]] bool store_instance_parameters(
        const dsp::ModuleInstanceId& id,const dsp::ModuleParameterPayload& parameters);
    [[nodiscard]] bool additional_band_ids_current() const;
    MasteringChainState(
        std::shared_ptr<const dsp::ModuleRegistry> registry,
        rgsml::core::Uuid chain_id,
        dsp::ProcessingChain chain,
        dsp::ModuleInstanceId gain_id,
        dsp::GainParameters gain_params,
        dsp::ModuleInstanceId eq_id,
        dsp::ParametricEqParameters eq_params,
        dsp::ModuleInstanceId compressor_id,
        dsp::CompressorParameters compressor_params) noexcept;

    std::shared_ptr<const dsp::ModuleRegistry> registry_;
    rgsml::core::Uuid chain_id_;
    dsp::ProcessingChain chain_;
    dsp::ModuleInstanceId gain_id_;
    dsp::GainParameters gain_params_;
    dsp::ModuleInstanceId eq_id_;
    dsp::ParametricEqParameters eq_params_;
    dsp::ModuleInstanceId compressor_id_;
    dsp::CompressorParameters compressor_params_;
    std::optional<dsp::ModuleInstanceId> dynamic_eq_id_;
    std::optional<dsp::DynamicEqParameters> dynamic_eq_params_;
    std::optional<dsp::ModuleInstanceId> transient_shaper_id_;
    std::optional<dsp::TransientShaperParameters> transient_shaper_params_;
    std::optional<dsp::ModuleInstanceId> stereo_ms_id_;
    std::optional<dsp::StereoMsParameters> stereo_ms_params_;
    // Ephemeral only; no project persistence/schema admission in I2 preview.
    std::optional<dsp::ModuleInstanceId> streaming_p2_preview_id_;
    std::optional<dsp::StreamingTruePeakLimiterParameters> streaming_p2_preview_params_;
    // Additional ordinary bindings belong to this same owner. No shadow
    // REF_LINKED chain and no type-keyed overwriting of primary payloads.
    std::vector<dsp::ModuleExecutionBinding> additional_bindings_;
    // Native identity is orthogonal to the common typed binding storage.
    std::optional<dsp::ModuleInstanceId> native_mbeq_id_;
    struct M18RuntimeGuard final {
        std::shared_ptr<M18MutationAdmission> callback;
        std::thread::id ownerThread{};
        mutable bool admitting{false};
        bool transferFrozen{false};
        // This guard is an ephemeral authorizer, NOT DSP/project content.
        // Preserve the original value equality semantics of the state.
        friend bool operator==(const M18RuntimeGuard&,
                               const M18RuntimeGuard&) noexcept {return true;}
    };
    M18RuntimeGuard m18MutationAdmission_;
};

}  // namespace rgsml::app
