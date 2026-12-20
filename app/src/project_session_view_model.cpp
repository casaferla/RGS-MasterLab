#include "project_session_view_model.hpp"
#include "internal/rp_project_restore_marker.hpp"
#include "internal/rp_dc_project_carrier.hpp"
#include "internal/rp_dc_reopen_source_dispatch.hpp"
#include "internal/project_external_reference.hpp"
#include "internal/l3_project_p2_draft_preference.hpp"
#include "internal/l3_ordinary_expanded_project_draft.hpp"
#include "internal/l3_canonical_inventory.hpp"
#include "internal/l3_canonical_delta_permissions.hpp"
#include "internal/l3_canonical_clean_session_checkpoint.hpp"
#include "internal/l3_canonical_clean_apply_request.hpp"
#include "internal/l3_canonical_clean_history_cursor.hpp"
#include "internal/l3_canonical_actual_product_readback.hpp"
#include "internal/l3_m12_ref_linked_project_open_gate.hpp"
#include "internal/l3_m12_product_preview_worker_ticket.hpp"
#include "internal/l3_m12_exact_postcommit_readback.hpp"
#include "internal/l3_m12_current_search_transaction.hpp"
#include "internal/l3_m12_product_reopen_preflight.hpp"
#include "internal/l3_m12_owned_controller_suspension.hpp"
#include "internal/l3_manual_match_transfer_project.hpp"
#include "internal/l3_m12_retained_controller.hpp"
#include "internal/l3_m12_stale_rebind.hpp"
#include "internal/l3_m13_actual_native_worker.hpp"

#include "audition_region_view_model.hpp"
#include "dsp_chain_adapter_model.hpp"
#include "eq_view_model.hpp"
#include "gain_view_model.hpp"
#include "gold_selection_view_model.hpp"
#include "mastering_chain_state.hpp"
#include "mastering_preview_controller.hpp"
#include "master_output_rate_state.hpp"
#include "playback_transport_view_model.hpp"
#include "source_selection_view_model.hpp"

#include <rgsml/audio/source_resource.hpp>
#include <rgsml/dsp/module_parameter_codec.hpp>
#include <rgsml/platform/windows/windows_resource_identity.hpp>
#include <rgsml/platform/windows/windows_resource_reader.hpp>
#include <rgsml/platform/windows/windows_resource_writer.hpp>
#include <rgsml/project/project_repository.hpp>
#include <rgsml/project/master_output_rate_preference.hpp>

#include <QFileInfo>
#include <QPointer>
#include <QScopedValueRollback>
#include <QJsonDocument>
#include <QJsonObject>
#include <QThread>
#include <QUuid>

#include <algorithm>
#include <cmath>
#include <string>
#include <string_view>
#include <utility>

namespace rgsml::app {
namespace {

// Only the Qt owner enters a Product-gated Project operation. The local
// scope rejects nested Open/Save commands (including reentrant signals)
// without blocking the event loop or leaking a held Product epoch.
struct M18ScopedProjectOperation final {
    explicit M18ScopedProjectOperation(bool* active) noexcept
        :active_(active) {if(active_)*active_=true;}
    M18ScopedProjectOperation(const M18ScopedProjectOperation&)=delete;
    M18ScopedProjectOperation& operator=(const M18ScopedProjectOperation&)=delete;
    ~M18ScopedProjectOperation() {if(active_)*active_=false;}
private:
    bool* active_;
};

[[nodiscard]] core::Error invalid(std::string_view field)
{
    return core::Error{core::ErrorCode::InvalidArgument,
        "Project operation requires a local .rgsml path", {{"field", std::string(field)}}};
}

[[nodiscard]] core::Result<core::ResourceReference> read_reference(const QUrl& url)
{
    if (!url.isValid() || !url.isLocalFile() ||
        !url.toLocalFile().endsWith(QStringLiteral(".rgsml"), Qt::CaseInsensitive)) {
        return core::Result<core::ResourceReference>::failure(invalid("projectFile"));
    }
    const auto path = url.toLocalFile().toUtf8();
    const auto name = QFileInfo{url.toLocalFile()}.fileName().toUtf8();
    return platform::windows::WindowsResourceReader::make_read_reference(
        {path.constData(), static_cast<std::size_t>(path.size())},
        {name.constData(), static_cast<std::size_t>(name.size())});
}

[[nodiscard]] core::Result<project::ProjectSnapshot> read_local_project_archive(const QUrl& selectedFile)
{
    using R=core::Result<project::ProjectSnapshot>;
    const auto reference=read_reference(selectedFile);
    if(!reference)return R::failure(*reference.error());
    auto reader=platform::windows::WindowsResourceReader::open_read_only(*reference.value());
    if(!reader)return R::failure(*reader.error());
    return project::ProjectRepository::open(std::move(*reader.value()));
}

[[nodiscard]] core::Result<core::ResourceReference> external_reference(
    const project::ProjectDocument& document,core::Uuid id)
{
    return internal::project_external_reference(document,id);
}

[[nodiscard]] core::Result<audio::SourceResource> probe(
    const core::ResourceReference& reference)
{
    auto reader = platform::windows::WindowsResourceReader::open_read_only(reference);
    if (!reader) return core::Result<audio::SourceResource>::failure(*reader.error());
    return audio::SourceResource::probe(std::move(*reader.value()));
}

[[nodiscard]] std::string provenance_to_string(dsp::ModuleProvenance p)
{
    switch (p) {
        case dsp::ModuleProvenance::MANUAL: return "MANUAL";
        case dsp::ModuleProvenance::REFERENCE_MATCH: return "REFERENCE_MATCH";
    }
    return "MANUAL";
}

[[nodiscard]] std::string owner_to_string(dsp::ModuleOwner o)
{
    switch (o) {
        case dsp::ModuleOwner::USER: return "USER";
        case dsp::ModuleOwner::REFERENCE_MATCH: return "REFERENCE_MATCH";
    }
    return "USER";
}

[[nodiscard]] std::string link_state_to_string(dsp::ModuleLinkState l)
{
    switch (l) {
        case dsp::ModuleLinkState::UNLINKED: return "UNLINKED";
        case dsp::ModuleLinkState::REF_LINKED: return "REF_LINKED";
    }
    return "UNLINKED";
}

[[nodiscard]] bool only_known_project_extensions(const project::OpaqueJsonValue& extensions)
{
    namespace can=l3_automatch::canonical;
    const auto primary=can::read_ordinary_primary_identity(extensions);
    if(!primary)return false;
    if(!primary.value()->has_value())
        return l3_automatch::only_known_presentation_extensions(extensions);
    const auto presentation=can::with_ordinary_primary_identity(extensions,std::nullopt);
    return presentation&&l3_automatch::only_known_presentation_extensions(*presentation.value());
}

[[nodiscard]] bool has_future_semantics(const project::ProjectDocument& doc)
{
    const auto metadata=QJsonDocument::fromJson(QByteArray::fromStdString(doc.referenceMatch.canonical_utf8()));
    auto unknown=metadata.object();
    if(l3_automatch::m12_frozen::decode_m12_retained_controller(unknown))
        unknown.remove(QStringLiteral("retainedController"));
    const bool unknownReferenceMatch=!metadata.isObject()||!unknown.isEmpty();
    if (doc.pipeline.repairChainId || doc.pipeline.conditioningChainId ||
        doc.activeProfileApplication ||
        doc.timeSelections.analysisScopes.canonical_utf8() != "[]" ||
        doc.timeSelections.processingRegions.canonical_utf8() != "[]" ||
        doc.analyses.canonical_utf8() != "[]" || doc.plans.canonical_utf8() != "[]" ||
        unknownReferenceMatch ||
        doc.masteringDNA.canonical_utf8() != "{}" ||
        !project::MasterOutputRatePreference::only_known_fields(doc.output) ||
        doc.derivedArtifacts.canonical_utf8() != "[]" ||
        doc.history.canonical_utf8() != "[]" ||
        !only_known_project_extensions(doc.extensions) ||
        doc.timeSelections.auditionRegions.size() > 2U) {
        return true;
    }

    if (doc.chains.size() > 1U) {
        return true;
    }

    return false;
}

// A fully rehydrated native REF_LINKED segment is no longer an
// unsupported "future" processor. Other opaque processing/history
// semantics remain honestly degraded and are never thrown away.
[[nodiscard]] bool has_unsupported_semantics_after_native_m12_reopen(
    const project::ProjectDocument& saved)
{
    auto withoutKnownLinked=saved;
    std::erase_if(withoutKnownLinked.chains,
        [](const project::Chain& chain) {
            return chain.stage=="MASTER"&&chain.segment=="REF_LINKED";
        });
    const auto metadata=QJsonDocument::fromJson(QByteArray::fromStdString(saved.referenceMatch.canonical_utf8()));
    if(!metadata.isObject())return true;
    auto other=metadata.object();
    other.remove(QStringLiteral("materialization"));
    const auto canonical=project::OpaqueJsonValue::parse(QJsonDocument(other).toJson(QJsonDocument::Compact).toStdString());
    if(!canonical)return true;
    withoutKnownLinked.referenceMatch=*canonical.value();
    return has_future_semantics(withoutKnownLinked);
}

struct MasteringChainCandidate final {
    std::optional<MasteringChainState> chainState;
    bool isMaterialized{false};
};

[[nodiscard]] core::Result<MasteringChainCandidate> validate_mastering_chain(
    const project::ProjectDocument& doc,
    const dsp::ModuleRegistry& registry,
    const ProjectSessionViewModel::UuidFactory& uuidFactory)
{
    namespace can=l3_automatch::canonical;
    const auto primary=can::read_ordinary_primary_identity(doc.extensions);
    if(!primary)return core::Result<MasteringChainCandidate>::failure(*primary.error());
    if(primary.value()->has_value()){
        const auto snapshot=project::ProjectSnapshot::create(doc);
        if(!snapshot)return core::Result<MasteringChainCandidate>::failure(*snapshot.error());
        auto state=can::stage_expanded_ordinary_project_restore(*snapshot.value(),
            std::make_shared<const dsp::ModuleRegistry>(registry));
        if(!state||state->additional_ordinary_bindings().empty())
            return core::Result<MasteringChainCandidate>::failure(core::Error{
                core::ErrorCode::InvalidState,"EXPANDED_ORDINARY_PROJECT_RESTORE_INVALID"});
        return core::Result<MasteringChainCandidate>::success(
            MasteringChainCandidate{std::move(*state),true});
    }
    if (!doc.pipeline.masteringChainId.has_value()) {
        if (!doc.chains.empty()) {
            return core::Result<MasteringChainCandidate>::failure(core::Error{
                core::ErrorCode::InvalidArgument,
                "Ambiguous project document: pipeline.masteringChainId is absent but doc.chains is not empty"});
        }
        const auto chainUuid = uuidFactory();
        const auto gainUuid = uuidFactory();
        const auto eqUuid = uuidFactory();
        const auto compUuid = uuidFactory();
        const auto gainId = *dsp::ModuleInstanceId::from_uuid(gainUuid).value();
        const auto eqId = *dsp::ModuleInstanceId::from_uuid(eqUuid).value();
        const auto compId = *dsp::ModuleInstanceId::from_uuid(compUuid).value();

        auto defaultState = MasteringChainState::create_default(registry, chainUuid, gainId, eqId, compId);
        if (!defaultState) {
            return core::Result<MasteringChainCandidate>::failure(*defaultState.error());
        }
        return core::Result<MasteringChainCandidate>::success(
            MasteringChainCandidate{std::move(*defaultState.value()), true});
    }

    if (doc.chains.empty()) {
        return core::Result<MasteringChainCandidate>::failure(core::Error{
            core::ErrorCode::InvalidArgument,
            "Referenced mastering chain is absent from doc.chains",
            {{"field", "pipeline.masteringChainId"}}});
    }

    const auto chainId = *doc.pipeline.masteringChainId;
    const auto chainIt = std::find_if(doc.chains.begin(), doc.chains.end(),
        [chainId](const project::Chain& c) { return c.chainId == chainId; });
    if (chainIt == doc.chains.end()) {
        return core::Result<MasteringChainCandidate>::failure(core::Error{
            core::ErrorCode::InvalidArgument,
            "Referenced mastering chain ID not found in doc.chains",
            {{"field", "pipeline.masteringChainId"}}});
    }

    const auto& chain = *chainIt;
    if (chain.stage != "MASTER" || chain.segment != "MANUAL") {
        return core::Result<MasteringChainCandidate>::failure(core::Error{
            core::ErrorCode::InvalidArgument,
            "Mastering chain must have stage MASTER and segment MANUAL",
            {{"stage", chain.stage}, {"segment", chain.segment}}});
    }

    const bool extended=chain.modules.size()>=5U &&
        chain.modules[2].typeId=="rgsml.dsp.dynamic-eq";
    const std::size_t offset=extended?2U:0U;
    const std::size_t baseCount=chain.modules.size()-offset;
    if (baseCount < 2U || baseCount > 5U || (extended && baseCount<3U)) {
        return core::Result<MasteringChainCandidate>::failure(core::Error{
            core::ErrorCode::InvalidArgument,
            "Supported mastering chain must contain 2/3/4 legacy modules or 5 with typed P2",
            {{"moduleCount", std::to_string(chain.modules.size())}}});
    }

    const auto& m0 = chain.modules[0];
    const auto& m1 = chain.modules[1];

    if (m0.typeId != "rgsml.dsp.gain") {
        return core::Result<MasteringChainCandidate>::failure(core::Error{
            core::ErrorCode::InvalidArgument,
            "Module 0 of supported mastering chain must be rgsml.dsp.gain",
            {{"typeId", m0.typeId}}});
    }

    if (m1.typeId != "rgsml.dsp.parametric-eq") {
        return core::Result<MasteringChainCandidate>::failure(core::Error{
            core::ErrorCode::InvalidArgument,
            "Module 1 of supported mastering chain must be rgsml.dsp.parametric-eq",
            {{"typeId", m1.typeId}}});
    }

    const auto validate_module_metadata = [&](const project::Module& m,
                                              std::string_view expectedTypeId) -> core::Status {
        if (m.provenance != "MANUAL" || m.owner != "USER" ||
            m.linkState != "UNLINKED" || m.semanticNodeId.has_value()) {
            return core::Status::failure(core::Error{
                core::ErrorCode::InvalidArgument,
                "Module structural ownership/link state is incompatible",
                {{"typeId", m.typeId}}});
        }

        auto descRes = registry.find_descriptor(expectedTypeId);
        if (!descRes) {
            return core::Status::failure(*descRes.error());
        }
        const auto& desc = descRes.value()->get();

        if (!desc.algorithm_version() || !m.algorithmVersion ||
            *m.algorithmVersion != *desc.algorithm_version()) {
            return core::Status::failure(core::Error{
                core::ErrorCode::InvalidArgument,
                "Module algorithmVersion missing or does not match authoritative descriptor",
                {{"typeId", m.typeId}}});
        }

        if (!desc.parameter_schema_id() || !m.parameterSchemaId ||
            *m.parameterSchemaId != *desc.parameter_schema_id()) {
            return core::Status::failure(core::Error{
                core::ErrorCode::InvalidArgument,
                "Module parameterSchemaId missing or does not match authoritative descriptor",
                {{"typeId", m.typeId}}});
        }

        return core::Status::success();
    };

    auto v0 = validate_module_metadata(m0, "rgsml.dsp.gain");
    if (!v0) return core::Result<MasteringChainCandidate>::failure(*v0.error());

    auto v1 = validate_module_metadata(m1, "rgsml.dsp.parametric-eq");
    if (!v1) return core::Result<MasteringChainCandidate>::failure(*v1.error());

    auto decodedGain = dsp::decode_gain_parameters_json(m0.parameters.canonical_utf8());
    if (!decodedGain) return core::Result<MasteringChainCandidate>::failure(*decodedGain.error());

    auto decodedEq = dsp::decode_parametric_eq_parameters_json(m1.parameters.canonical_utf8());
    if (!decodedEq) return core::Result<MasteringChainCandidate>::failure(*decodedEq.error());

    const auto gainInstanceId = *dsp::ModuleInstanceId::from_uuid(m0.instanceId).value();
    const auto eqInstanceId = *dsp::ModuleInstanceId::from_uuid(m1.instanceId).value();

    dsp::ModuleInstanceSpec gainSpec{
        .instance_id = gainInstanceId,
        .module_type_id = m0.typeId,
        .enabled = m0.enabled,
        .user_bypass = m0.userBypass,
        .controller_suspended = m0.controllerSuspended,
        .domain_suspended = m0.domainSuspended,
        .provenance = dsp::ModuleProvenance::MANUAL,
        .owner = dsp::ModuleOwner::USER,
        .link_state = dsp::ModuleLinkState::UNLINKED,
        .semantic_node_id = std::nullopt,
        .parameter_state = dsp::ModuleParameterState{}
    };
    auto gainInst = dsp::ModuleInstance::create(std::move(gainSpec));
    if (!gainInst) return core::Result<MasteringChainCandidate>::failure(*gainInst.error());

    dsp::ModuleInstanceSpec eqSpec{
        .instance_id = eqInstanceId,
        .module_type_id = m1.typeId,
        .enabled = m1.enabled,
        .user_bypass = m1.userBypass,
        .controller_suspended = m1.controllerSuspended,
        .domain_suspended = m1.domainSuspended,
        .provenance = dsp::ModuleProvenance::MANUAL,
        .owner = dsp::ModuleOwner::USER,
        .link_state = dsp::ModuleLinkState::UNLINKED,
        .semantic_node_id = std::nullopt,
        .parameter_state = dsp::ModuleParameterState{}
    };
    auto eqInst = dsp::ModuleInstance::create(std::move(eqSpec));
    if (!eqInst) return core::Result<MasteringChainCandidate>::failure(*eqInst.error());

    core::Uuid compUuid;
    dsp::CompressorParameters decodedComp = *dsp::CompressorParameters::create_default().value();
    bool compUserBypass = true;
    bool compEnabled = true;
    bool compCtrlSuspended = false;
    bool compDomainSuspended = false;

    if (baseCount == 2U) {
        // Legacy 2-module load: create one Compressor instance, exact defaults, user bypass = true
        compUuid = uuidFactory();
    } else {
        // 3-module load: validate and restore Module 2 (Compressor)
        const auto& m2 = chain.modules[2+offset];
        if (m2.typeId != "rgsml.dsp.compressor") {
            return core::Result<MasteringChainCandidate>::failure(core::Error{
                core::ErrorCode::InvalidArgument,
                "Module 2 of 3/4-module mastering chain must be rgsml.dsp.compressor",
                {{"typeId", m2.typeId}}});
        }
        auto v2 = validate_module_metadata(m2, "rgsml.dsp.compressor");
        if (!v2) return core::Result<MasteringChainCandidate>::failure(*v2.error());

        auto decodedCompRes = dsp::decode_compressor_parameters_json(m2.parameters.canonical_utf8());
        if (!decodedCompRes) return core::Result<MasteringChainCandidate>::failure(*decodedCompRes.error());

        compUuid = m2.instanceId;
        decodedComp = *decodedCompRes.value();
        compUserBypass = m2.userBypass;
        compEnabled = m2.enabled;
        compCtrlSuspended = m2.controllerSuspended;
        compDomainSuspended = m2.domainSuspended;
    }

    const auto compInstanceId = *dsp::ModuleInstanceId::from_uuid(compUuid).value();

    dsp::ModuleInstanceSpec compSpec{
        .instance_id = compInstanceId,
        .module_type_id = "rgsml.dsp.compressor",
        .enabled = compEnabled,
        .user_bypass = compUserBypass,
        .controller_suspended = compCtrlSuspended,
        .domain_suspended = compDomainSuspended,
        .provenance = dsp::ModuleProvenance::MANUAL,
        .owner = dsp::ModuleOwner::USER,
        .link_state = dsp::ModuleLinkState::UNLINKED,
        .semantic_node_id = std::nullopt,
        .parameter_state = dsp::ModuleParameterState{}
    };
    auto compInst = dsp::ModuleInstance::create(std::move(compSpec));
    if (!compInst) return core::Result<MasteringChainCandidate>::failure(*compInst.error());

    std::vector<dsp::ModuleInstance> restoredModules{
        *gainInst.value(), *eqInst.value()};
    std::optional<dsp::ModuleInstanceId> dynamicId,transientId;
    std::optional<dsp::DynamicEqParameters> decodedDynamic;
    std::optional<dsp::TransientShaperParameters> decodedTransient;
    if(extended) {
        const auto& dynamic=chain.modules[2];
        const auto& transient=chain.modules[3];
        if(transient.typeId!="rgsml.dsp.transient-shaper" ||
           !registry.has_factory(dynamic.typeId) ||
           !registry.has_factory(transient.typeId))
            return core::Result<MasteringChainCandidate>::failure(core::Error{
                core::ErrorCode::InvalidArgument,"MANUAL_MATCH_DSP_RESTORE_REQUIRES_TYPED_PAIR"});
        const auto vd=validate_module_metadata(dynamic,"rgsml.dsp.dynamic-eq");
        if(!vd)return core::Result<MasteringChainCandidate>::failure(*vd.error());
        const auto vt=validate_module_metadata(transient,"rgsml.dsp.transient-shaper");
        if(!vt)return core::Result<MasteringChainCandidate>::failure(*vt.error());
        auto de=dsp::decode_dynamic_eq_parameters_json(dynamic.parameters.canonical_utf8());
        if(!de)return core::Result<MasteringChainCandidate>::failure(*de.error());
        auto ts=dsp::decode_transient_shaper_parameters_json(transient.parameters.canonical_utf8());
        if(!ts)return core::Result<MasteringChainCandidate>::failure(*ts.error());
        const auto make=[](const project::Module& m) -> core::Result<dsp::ModuleInstance> {
            auto id=dsp::ModuleInstanceId::from_uuid(m.instanceId);
            if(!id)return core::Result<dsp::ModuleInstance>::failure(*id.error());
            return dsp::ModuleInstance::create(dsp::ModuleInstanceSpec{
                .instance_id=*id.value(),.module_type_id=m.typeId,
                .enabled=m.enabled,.user_bypass=m.userBypass,
                .controller_suspended=m.controllerSuspended,.domain_suspended=m.domainSuspended,
                .provenance=dsp::ModuleProvenance::MANUAL,.owner=dsp::ModuleOwner::USER,
                .link_state=dsp::ModuleLinkState::UNLINKED,.semantic_node_id=std::nullopt,
                .parameter_state=dsp::ModuleParameterState{}});
        };
        auto di=make(dynamic);
        if(!di)return core::Result<MasteringChainCandidate>::failure(*di.error());
        auto ti=make(transient);
        if(!ti)return core::Result<MasteringChainCandidate>::failure(*ti.error());
        dynamicId=di.value()->instance_id();
        transientId=ti.value()->instance_id();
        decodedDynamic=std::move(*de.value());
        decodedTransient=std::move(*ts.value());
        restoredModules.push_back(std::move(*di.value()));
        restoredModules.push_back(std::move(*ti.value()));
    }
    restoredModules.push_back(std::move(*compInst.value()));
    std::optional<dsp::ModuleInstanceId> stereoMsId;
    std::optional<dsp::StereoMsParameters> decodedStereoMs;
    if (baseCount >= 4U) {
        // A four/five-node document requires an exact typed
        // fourth Stereo/M-S node. Never silently drop or default its fields.
        const auto& ms = chain.modules[3+offset];
        if (ms.typeId != "rgsml.dsp.stereo-ms") {
            return core::Result<MasteringChainCandidate>::failure(core::Error{
                core::ErrorCode::InvalidArgument,
                "Module 3 must be rgsml.dsp.stereo-ms",
                {{"typeId", ms.typeId}}});
        }
        const auto metadata = validate_module_metadata(ms, "rgsml.dsp.stereo-ms");
        if (!metadata) return core::Result<MasteringChainCandidate>::failure(
            *metadata.error());
        auto decoded = dsp::decode_stereo_ms_parameters_json(
            ms.parameters.canonical_utf8());
        if (!decoded) return core::Result<MasteringChainCandidate>::failure(
            *decoded.error());
        stereoMsId = *dsp::ModuleInstanceId::from_uuid(ms.instanceId).value();
        decodedStereoMs = *decoded.value();
        dsp::ModuleInstanceSpec msSpec{
            .instance_id = *stereoMsId,
            .module_type_id = ms.typeId,
            .enabled = ms.enabled,
            .user_bypass = ms.userBypass,
            .controller_suspended = ms.controllerSuspended,
            .domain_suspended = ms.domainSuspended,
            .provenance = dsp::ModuleProvenance::MANUAL,
            .owner = dsp::ModuleOwner::USER,
            .link_state = dsp::ModuleLinkState::UNLINKED,
            .semantic_node_id = std::nullopt,
            .parameter_state = dsp::ModuleParameterState{}
        };
        auto msInstance = dsp::ModuleInstance::create(std::move(msSpec));
        if (!msInstance) return core::Result<MasteringChainCandidate>::failure(
            *msInstance.error());
        restoredModules.push_back(std::move(*msInstance.value()));
    }

    // Additive opt-in P2 fifth module; no schema change to historical 2/3/4.
    // All fields must pass preflight before changing SOURCE, audio or chain.
    std::optional<dsp::ModuleInstanceId> p2Id;
    std::optional<dsp::StreamingTruePeakLimiterParameters> decodedP2;
    if (baseCount == 5U) {
        const auto& p2 = chain.modules[4+offset];
        constexpr std::string_view kP2Type{"rgsml.dsp.streaming-true-peak-limiter"};
        if (p2.typeId != kP2Type) {
            return core::Result<MasteringChainCandidate>::failure(core::Error{
                core::ErrorCode::InvalidArgument,
                "Module 4 must be the exact opt-in Streaming P2 type",
                {{"typeId", p2.typeId}}});
        }
        const auto metadata = validate_module_metadata(p2,kP2Type);
        if (!metadata) return core::Result<MasteringChainCandidate>::failure(
            *metadata.error());
        if (!registry.has_factory(kP2Type)) {
            return core::Result<MasteringChainCandidate>::failure(core::Error{
                core::ErrorCode::UnsupportedOperation,
                "P2 project requires explicitly installed I2 registry"});
        }
        auto decoded = dsp::decode_streaming_true_peak_limiter_parameters_json(
            p2.parameters.canonical_utf8());
        if (!decoded) return core::Result<MasteringChainCandidate>::failure(
            *decoded.error());
        p2Id = *dsp::ModuleInstanceId::from_uuid(p2.instanceId).value();
        decodedP2 = *decoded.value();
        dsp::ModuleInstanceSpec p2Spec{
            .instance_id = *p2Id,
            .module_type_id = p2.typeId,
            .enabled = p2.enabled,
            .user_bypass = p2.userBypass,
            .controller_suspended = p2.controllerSuspended,
            .domain_suspended = p2.domainSuspended,
            .provenance = dsp::ModuleProvenance::MANUAL,
            .owner = dsp::ModuleOwner::USER,
            .link_state = dsp::ModuleLinkState::UNLINKED,
            .semantic_node_id = std::nullopt,
            .parameter_state = dsp::ModuleParameterState{}
        };
        auto p2Instance = dsp::ModuleInstance::create(std::move(p2Spec));
        if (!p2Instance) return core::Result<MasteringChainCandidate>::failure(
            *p2Instance.error());
        restoredModules.push_back(std::move(*p2Instance.value()));
    }

    auto regPtr = std::make_shared<const dsp::ModuleRegistry>(registry);
    auto chainRes = dsp::ProcessingChain::restore(*regPtr,
        {dsp::ProcessingStage::MASTER, dsp::ChainSegment::MANUAL},
        chain.revision, std::move(restoredModules));
    if (!chainRes) return core::Result<MasteringChainCandidate>::failure(*chainRes.error());

    auto stateRes = MasteringChainState::restore(std::move(regPtr),
        chainId,
        std::move(*chainRes.value()),
        gainInstanceId,
        *decodedGain.value(),
        eqInstanceId,
        *decodedEq.value(),
        compInstanceId,
        decodedComp,
        std::move(stereoMsId),
        std::move(decodedStereoMs),
        std::move(p2Id),
        std::move(decodedP2),std::move(dynamicId),std::move(decodedDynamic),
        std::move(transientId),std::move(decodedTransient));
    if (!stateRes) return core::Result<MasteringChainCandidate>::failure(*stateRes.error());

    return core::Result<MasteringChainCandidate>::success(
        MasteringChainCandidate{std::move(*stateRes.value()), true});
}

}  // namespace

ProjectSessionViewModel::ProjectSessionViewModel(
    SourceSelectionViewModel* source, GoldSelectionViewModel* gold,
    AuditionRegionViewModel* region, PlaybackTransportViewModel* playback,
    MasteringChainState* masteringChainState,
    GainViewModel* gainViewModel,
    EqViewModel* eqViewModel,
    MasteringPreviewController* previewController,
    UuidFactory uuidFactory, QObject* parent)
    : ProjectSessionViewModel(source, gold, region, playback,
                              masteringChainState, gainViewModel, eqViewModel,
                              nullptr, previewController, std::move(uuidFactory), parent)
{
}

ProjectSessionViewModel::ProjectSessionViewModel(
    SourceSelectionViewModel* source, GoldSelectionViewModel* gold,
    AuditionRegionViewModel* region, PlaybackTransportViewModel* playback,
    MasteringChainState* masteringChainState,
    GainViewModel* gainViewModel,
    EqViewModel* eqViewModel,
    DspChainAdapterModel* adapterModel,
    MasteringPreviewController* previewController,
    UuidFactory uuidFactory, QObject* parent)
    : QObject(parent), source_(source), gold_(gold), region_(region),
      playback_(playback), masteringChainState_(masteringChainState),
      gainViewModel_(gainViewModel), eqViewModel_(eqViewModel),
      adapterModel_(adapterModel), previewController_(previewController),
      uuidFactory_(std::move(uuidFactory))
{
    if (!uuidFactory_) {
        uuidFactory_ = [] {
            const auto text = QUuid::createUuid().toString(QUuid::WithoutBraces).toLower().toStdString();
            auto parsed = core::Uuid::parse(text);
            return parsed ? *parsed.value() : core::Uuid{};
        };
    }
    connect(source_, &SourceSelectionViewModel::sourceChanged,
            this, &ProjectSessionViewModel::on_source_changed);
    connect(gold_, &GoldSelectionViewModel::changed,
            this, &ProjectSessionViewModel::on_gold_changed);
    connect(region_, &AuditionRegionViewModel::changed,
            this, &ProjectSessionViewModel::on_region_changed);
    if(adapterModel_) {
        const QPointer<ProjectSessionViewModel> owner(this);
        adapterModel_->bindOriginProvider([owner](const QString& id){
            if(!owner||!owner->canonicalHistory_||!owner->masteringChainState_||
               !owner->canonicalHistoryPrepared_||owner->degraded_||
               owner->canonicalHistoryEpoch_!=owner->m12ProductOwnershipEpoch_)return QString{};
            const auto uuid=core::Uuid::parse(id.toStdString());
            if(!uuid)return QString{};
            const auto instance=dsp::ModuleInstanceId::from_uuid(*uuid.value());
            if(!instance)return QString{};
            using Origin=l3_automatch::canonical::CleanHistoryCursor::ModuleOrigin;
            const auto origin=owner->canonicalHistory_->module_origin(*owner->masteringChainState_,*instance.value());
            if(origin==Origin::automatch)return QStringLiteral("AutoMatch");
            if(origin==Origin::subsequently_edited)return QStringLiteral("AutoMatch · Edited");
            return QString{};
        });
        adapterModel_->bindOrdinaryRemovalHandler(
            [owner](const dsp::ModuleInstanceId& id){
                if(!owner)return core::Status::failure(core::Error{
                    core::ErrorCode::InvalidState,"ORDINARY_REMOVE_OWNER_DESTROYED"});
                return owner->remove_ordinary_dsp(id);
            },[owner]{return owner&&owner->ordinary_topology_edit_available();},
            [owner](bool redo){return owner&&owner->ordinary_removal_history_available(redo);},
            [owner](bool redo){
                if(!owner)return core::Status::failure(core::Error{
                    core::ErrorCode::InvalidState,"ORDINARY_REMOVE_OWNER_DESTROYED"});
                return owner->change_ordinary_removal_history(redo);
            });
        adapterModel_->bindOrdinaryResetHandler(
            [owner]{return owner&&owner->ordinary_topology_edit_available(true);},
            [owner]{return owner?owner->prepare_ordinary_reset_confirmation():QString{};},
            [owner](const QString& token){if(owner)owner->cancel_ordinary_reset_confirmation(token);},
            [owner](const QString& token){
                if(!owner)return core::Status::failure(core::Error{
                    core::ErrorCode::InvalidState,"ORDINARY_RESET_OWNER_DESTROYED"});
                return owner->reset_ordinary_dsp_chain(token);
            },[owner]{return owner&&owner->ordinary_reset_history_kind();});
        // Availability follows owner and transport, not only adapter rebuild.
        connect(this,&ProjectSessionViewModel::changed,adapterModel_,
            &DspChainAdapterModel::ordinaryRemovalAvailabilityChanged);
        if(playback_)connect(playback_,&PlaybackTransportViewModel::playbackChanged,
            adapterModel_,&DspChainAdapterModel::ordinaryRemovalAvailabilityChanged);
    }
    if(previewController_) {
        const QPointer<ProjectSessionViewModel> owner(this);
        previewController_->set_private_transferred_parameter_editor(
            [owner](const dsp::ModuleInstanceId& id,const dsp::ModuleParameterPayload& payload,std::optional<bool> bypass){
                if(!owner)return core::Status::failure(core::Error{core::ErrorCode::InvalidState,
                    "MANUAL_FINE_TUNE_PROJECT_OWNER_DESTROYED"});
                return owner->apply_private_transferred_manual_parameter_edit(id,payload,bypass);
            });
        previewController_->set_private_transferred_edit_history(
            [owner](bool redo){
                return owner&&(redo?owner->can_redo_private_transferred_manual_edit():
                    owner->can_undo_private_transferred_manual_edit());
            },[owner](bool redo){
                if(!owner)return core::Status::failure(core::Error{core::ErrorCode::InvalidState,
                    "MANUAL_FINE_TUNE_PROJECT_OWNER_DESTROYED"});
                return redo?owner->redo_private_transferred_manual_edit():
                    owner->undo_private_transferred_manual_edit();
            });
        // A newly installed/revoked M12 ticket changes whether SaveAs
        // can persist the actual audible graph. Qt/QML must re-evaluate
        // canSaveProject immediately, even with unchanged SOURCE.
        connect(previewController_,&MasteringPreviewController::changed,
                this,&ProjectSessionViewModel::changed);
    }
}

void ProjectSessionViewModel::set_reference_region_view_model(
    AuditionRegionViewModel* region)
{
    if(!region ||referenceRegion_ ||QThread::currentThread()!=thread()
       ||m18ProjectOperationActive_||isCommittingProjectOpen_)return;
    referenceRegion_=region;
    connect(referenceRegion_,&AuditionRegionViewModel::changed,
            this,&ProjectSessionViewModel::on_reference_region_changed);
}

bool ProjectSessionViewModel::private_rp_prepared_replacement_available(
    const std::shared_ptr<const render::RenderResult>& predecessor) const
{
    return private_rp_replacement_preflight(predecessor,false);
}

bool ProjectSessionViewModel::private_rp_replacement_preflight(
    const std::shared_ptr<const render::RenderResult>& predecessor,
    bool requireRuntimeRestoration) const
{
    return private_rp_replacement_state_preflight(predecessor,requireRuntimeRestoration)&&
        previewController_->private_rp_can_replace_prepared(predecessor);
}

bool ProjectSessionViewModel::private_rp_replacement_state_preflight(
    const std::shared_ptr<const render::RenderResult>& predecessor,
    bool requireRuntimeRestoration) const
{
    if(QThread::currentThread()!=thread()||m18ProjectOperationActive_||
       isCommittingProjectOpen_||degraded_||!source_||!source_->source_resource()||
       !previewController_||!masteringChainState_||!playback_||
       !predecessor||predecessor->runtime_restore_candidate()!=requireRuntimeRestoration||
       !m18ProjectOpenBatchBegin_||!m18ProjectSaveBatchBegin_||
       !m18CanonicalEpochProbe_||
       manualTransferHistory_||m12RetiredReplayIdentity_||
       !m12UndoHistory_.empty()||!m12RedoHistory_.empty()||
       !manualEditUndo_.empty()||!manualEditRedo_.empty()||
       m12ProductOwnershipEpoch_==(std::numeric_limits<std::uint64_t>::max)())
        return false;
    if(opened_&&(!sessionChainMaterialized_||
       l3_automatch::m12_frozen::assess_current_product_ref_linked_open_safety(
           opened_->document())!=l3_automatch::m12_frozen::ProjectOpenLinkedSafety::
               ordinary_project_without_ref_linked||
       opened_->document().referenceMatch!=project::OpaqueJsonValue::empty_object()))
        return false;
    const auto transport=playback_->playback_snapshot();
    return transport&&transport.value()->state==core::PlaybackState::NO_SOURCE&&
        transport.value()->audibleRealization.phase==core::AudibleHandoffPhase::UNAVAILABLE&&
        !transport.value()->audibleRealization.realizationId;
}

bool ProjectSessionViewModel::can_save_project() const
{
    if(rpReopenQuarantined_||(opened_&&internal::rp_has_nonissuing_prototype(opened_->document())))return false;
    // A runtime repair changes the source-derived PCM, not the original
    // file. Until its exact recipe is serializable, refuse SaveAs rather
    // than create a project that reopens with different audio.
    if(previewController_&&previewController_->snapshot_provider()){
        const auto prepared=previewController_->snapshot_provider()();
        if(prepared&&prepared->runtime_restore_candidate())return false;
    }
    // The I2 fifth MANUAL module now has a distinct typed JSON codec and
    // opt-in restore path. SaveAs preflights the exact complete chain before
    // any on-disk project publication; legacy sessions remain unchanged.
    // A persisted calculated Project cannot be re-exported as an
    // ordinary MANUAL snapshot just because a private preview ticket
    // was revoked. Detect both native REF nodes and orphaned / damaged
    // materialization metadata; opening such a Project is separately
    // gated until full REF replay is installed.
    const bool persistedLinked=opened_ &&
        l3_automatch::m12_frozen::
        assess_current_product_ref_linked_open_safety(
            opened_->document())!=
            l3_automatch::m12_frozen::ProjectOpenLinkedSafety::
                ordinary_project_without_ref_linked;
    const auto ticket=previewController_
        ?previewController_->private_m12_product_preview_ticket()
        :nullptr;
    const auto transfer=previewController_
        ?previewController_->private_manual_transfer_preview_ticket():nullptr;
    if(transfer) {
        return !ticket&&persistedLinked&&source_&&source_->source_resource()&&
            opened_&&masteringChainState_&&
            previewController_->private_manual_transfer_owner_matches(*masteringChainState_)&&
            transfer->matches_project(*opened_);
    }
    if(persistedLinked||ticket) {
        // A native draft / orphaned read-only Project never grants SaveAs.
        // The actual Product M12 model publication and receipt are required.
        if(!source_||!source_->source_resource()||!opened_||
           !ticket||!ticket->replay||!previewController_||
           !masteringChainState_)return false;
        const bool receiptFromThisSession=
            !m12UndoHistory_.empty()&&
            m12UndoHistory_.back().receipt.has_value()&&
            m12UndoHistory_.back().afterTicket==ticket&&
            l3_automatch::m12_frozen::m12_exact_project_snapshot_equal(
                *opened_,m12UndoHistory_.back().after);
        const bool importedWithExactReadback=
            m12ExactReplayReadback_.has_value()&&
            l3_automatch::m12_frozen::m12_exact_project_snapshot_equal(
                *opened_,*m12ExactReplayReadback_);
        if(!receiptFromThisSession&&!importedWithExactReadback)
            return false;
        const auto& persisted=opened_->document();
        if(ticket->replay->project_id!=persisted.projectId||
           ticket->replay->source_id!=persisted.sourceResourceId||
           !persisted.references.activeReferenceId||
           ticket->replay->reference_id!=
               *persisted.references.activeReferenceId)
            return false;
        const auto& provider=previewController_->snapshot_provider();
        const auto& chain=masteringChainState_->chain();
        const auto nodes=chain.instances();
        return provider&&provider()==ticket->exact_prepared_owner&&
            chain.revision()==ticket->exact_manual_chain_revision&&
            nodes.size()==ticket->exact_manual_nodes.size()&&
            std::equal(nodes.begin(),nodes.end(),
                       ticket->exact_manual_nodes.begin())&&
            masteringChainState_->execution_bindings()==
                ticket->exact_manual_bindings;
    }
    return source_&&source_->source_resource();
}

core::Uuid ProjectSessionViewModel::next_id() { return uuidFactory_(); }

void ProjectSessionViewModel::publish_error(const core::Error& error)
{
    errorMessage_ = QString::fromStdString(error.message());
    if (errorMessage_.isEmpty()) errorMessage_ = QStringLiteral("Project operation failed.");
    emit changed();
}

void ProjectSessionViewModel::clear_error()
{
    errorMessage_.clear();
    emit changed();
}

bool ProjectSessionViewModel::chooseM18WavEncoding(int index)
{
    // A format change is an OUTPUT preference, not permission to write
    // a file or to reuse an old M17 MASTER. Keep uint64 seed entirely
    // in native C++; QML never conveys it as an imprecise JS Number.
    if(QThread::currentThread()!=thread()||m18ProjectOperationActive_
       ||(index!=0 &&index!=1))return false;
    project::M18MasterWavPreference next{
        index==0?project::M18MasterWavEncoding::PCM24_TPDF
                :project::M18MasterWavEncoding::IEEE_FLOAT32,
        index==0
            ?std::optional<std::uint64_t>{m18_pcm24_seed()}
            :std::nullopt};
    if(m18OutputPreference_&&*m18OutputPreference_==next)return true;
    m18OutputPreference_=next;
    // M12 imported proof binds the entire OUTPUT/project content.
    m12ExactReplayReadback_.reset();
    emit changed();
    return true;
}

QVariantList ProjectSessionViewModel::auto_match_amounts() const
{
    QVariantList values;
    for(const auto amount:autoMatchAmounts_.value_or(l3_automatch::default_project_amounts))values.append(amount);
    return values;
}

bool ProjectSessionViewModel::setAutoMatchAmounts(const QVariantList& values)
{
    if(QThread::currentThread()!=thread()||m18ProjectOperationActive_||isCommittingProjectOpen_||values.size()!=5)return false;
    l3_automatch::ProjectAmounts next{};
    for(qsizetype i=0;i<5;++i){
        bool ok=false;
        const auto& value=values.at(i);
        if(value.typeId()!=QMetaType::Int&&value.typeId()!=QMetaType::Double&&
           value.typeId()!=QMetaType::UInt&&value.typeId()!=QMetaType::LongLong&&
           value.typeId()!=QMetaType::ULongLong)return false;
        const auto n=value.toDouble(&ok);
        if(!ok||!std::isfinite(n)||n<0||n>100||std::floor(n)!=n)return false;
        next[static_cast<std::size_t>(i)]=static_cast<int>(n);
    }
    if(autoMatchAmounts_&&*autoMatchAmounts_==next)return true;
    autoMatchAmounts_=next;
    emit autoMatchAmountsChanged();
    return true;
}

void ProjectSessionViewModel::invalidate_private_canonical_history() noexcept
{
    ordinaryTopologyHistory_.reset();
    ordinaryResetConfirmation_.reset();
    canonicalHistory_.reset();
    canonicalHistoryPrepared_.reset();
    canonicalHistoryEpoch_=0U;
}

bool ProjectSessionViewModel::ordinary_topology_edit_available(bool allowUnsavedReset) const
{
    if(QThread::currentThread()!=thread()||m18ProjectOperationActive_||
       isCommittingProjectOpen_||degraded_||
       (!allowUnsavedReset&&(!opened_||!projectId_||!sourceId_))||
       (opened_&&!sessionChainMaterialized_)||
       !masteringChainState_||!previewController_||
       !adapterModel_||!playback_||!source_||!source_->source_resource()||
       !m18ProjectSaveBatchBegin_||!masteringChainState_->m18_chain_admission_installed()||
       manualTransferHistory_||m12RetiredReplayIdentity_||
       !m12UndoHistory_.empty()||!m12RedoHistory_.empty()||
       previewController_->private_m12_product_preview_ticket()||
       previewController_->private_manual_transfer_preview_ticket()||
       (opened_&&opened_->document().referenceMatch!=project::OpaqueJsonValue::empty_object())||
       m12ProductOwnershipEpoch_==(std::numeric_limits<std::uint64_t>::max)())return false;
    const auto transport=playback_->playback_snapshot();
    const auto& provider=previewController_->snapshot_provider();
    return transport&&transport.value()->state==core::PlaybackState::STOPPED&&
        provider&&provider()!=nullptr;
}

QString ProjectSessionViewModel::prepare_ordinary_reset_confirmation()
{
    if(QThread::currentThread()!=thread())return {};
    ordinaryResetConfirmation_.reset();
    if(!ordinary_topology_edit_available(true)||
       ordinaryResetSerial_==(std::numeric_limits<std::uint64_t>::max)())return {};
    const auto& provider=previewController_->snapshot_provider();
    const auto prepared=provider();
    const auto token=QString::number(static_cast<qulonglong>(++ordinaryResetSerial_));
    ordinaryResetConfirmation_=OrdinaryResetConfirmation{token,
        std::make_shared<const MasteringChainState>(*masteringChainState_),prepared,
        m12ProductOwnershipEpoch_,projectId_,sourceId_};
    return token;
}

void ProjectSessionViewModel::cancel_ordinary_reset_confirmation(const QString& token)
{
    if(QThread::currentThread()==thread()&&ordinaryResetConfirmation_&&
       ordinaryResetConfirmation_->token==token)ordinaryResetConfirmation_.reset();
}

core::Status ProjectSessionViewModel::reset_ordinary_dsp_chain(const QString& token)
{
    const auto fail=[](const char* reason){return core::Status::failure(core::Error{
        core::ErrorCode::InvalidState,reason});};
    if(QThread::currentThread()!=thread()||!ordinaryResetConfirmation_||token.isEmpty()||
       ordinaryResetConfirmation_->token!=token)return fail("ORDINARY_RESET_CONFIRMATION_REQUIRED");
    auto confirmed=std::move(*ordinaryResetConfirmation_);
    ordinaryResetConfirmation_.reset();
    if(!ordinary_topology_edit_available(true)||!confirmed.graph||
       confirmed.epoch!=m12ProductOwnershipEpoch_||confirmed.projectId!=projectId_||
       confirmed.sourceId!=sourceId_)return fail("ORDINARY_RESET_CONFIRMATION_STALE");
    const auto prepared=confirmed.prepared.lock();
    const auto& live=*masteringChainState_;
    const auto registry=live.registry_snapshot();
    if(!prepared||previewController_->snapshot_provider()()!=prepared||!registry||
       confirmed.graph->registry_snapshot()!=registry||
       confirmed.graph->chain_id()!=live.chain_id()||
       confirmed.graph->chain().revision()!=live.chain().revision())
        return fail("ORDINARY_RESET_CONFIRMATION_STALE");
    namespace m=l3_automatch::m10_frozen;
    const auto current=m::exact_native_graph_content(live.chain(),live.execution_bindings(),*registry);
    const auto expected=m::exact_native_graph_content(confirmed.graph->chain(),
        confirmed.graph->execution_bindings(),*registry);
    if(!current||!expected||*current!=*expected)return fail("ORDINARY_RESET_CONFIRMATION_STALE");
    auto staged=live.prepare_ordinary_reset_state();
    if(!staged)return core::Status::failure(*staged.error());
    // An already-default chain neither consumes a Product mutation lease
    // nor replaces an unrelated genuine Undo/Redo entry.
    if(staged.value()->chain().revision()==live.chain().revision())
        return core::Status::success();
    return commit_ordinary_topology_change(std::move(*staged.value()),false,false,
        OrdinaryTopologyChange::reset);
}

bool ProjectSessionViewModel::ordinary_reset_history_kind() const noexcept
{
    return QThread::currentThread()==thread()&&ordinaryTopologyHistory_&&
        ordinaryTopologyHistory_->kind==OrdinaryTopologyChange::reset;
}

bool ProjectSessionViewModel::ordinary_removal_history_available(bool redo) const
{
    if(!ordinary_topology_edit_available()||!ordinaryTopologyHistory_)return false;
    const auto& h=*ordinaryTopologyHistory_;
    if(redo==h.applied||h.epoch!=m12ProductOwnershipEpoch_||
       !h.expected||!opened_||
       !l3_automatch::m12_frozen::m12_exact_project_snapshot_equal(h.expectedProject,*opened_))
        return false;
    const auto& provider=previewController_->snapshot_provider();
    const auto registry=masteringChainState_->registry_snapshot();
    if(!provider||provider()!=h.prepared||registry!=h.expected->registry_snapshot()||
       masteringChainState_->chain().revision()!=h.expected->chain().revision())return false;
    namespace m=l3_automatch::m10_frozen;
    const auto actual=m::exact_native_graph_content(masteringChainState_->chain(),
        masteringChainState_->execution_bindings(),*registry);
    const auto expected=m::exact_native_graph_content(h.expected->chain(),
        h.expected->execution_bindings(),*registry);
    return actual&&expected&&*actual==*expected;
}

core::Status ProjectSessionViewModel::remove_ordinary_dsp(const dsp::ModuleInstanceId& id)
{
    if(!ordinary_topology_edit_available())return core::Status::failure(core::Error{
        core::ErrorCode::InvalidState,"ORDINARY_REMOVE_REQUIRES_STOPPED_CURRENT_PROJECT"});
    auto staged=masteringChainState_->prepare_ordinary_removal_state(id);
    if(!staged)return core::Status::failure(*staged.error());
    return commit_ordinary_topology_change(std::move(*staged.value()),false,false);
}

core::Status ProjectSessionViewModel::change_ordinary_removal_history(bool redo)
{
    if(!ordinary_removal_history_available(redo))return core::Status::failure(core::Error{
        core::ErrorCode::InvalidState,"ORDINARY_REMOVE_HISTORY_STALE"});
    const auto& h=*ordinaryTopologyHistory_;
    const auto target=redo?h.after:h.before;
    const auto registry=masteringChainState_->registry_snapshot();
    const auto revision=masteringChainState_->chain().revision();
    if(!target||!registry||revision==(std::numeric_limits<std::uint64_t>::max)())
        return core::Status::failure(core::Error{core::ErrorCode::InvalidState,
            "ORDINARY_REMOVE_HISTORY_REVISION_EXHAUSTED"});
    const auto nodes=target->chain().instances();
    auto graph=dsp::ProcessingChain::restore(*registry,target->chain().context(),
        revision+1U,{nodes.begin(),nodes.end()});
    if(!graph)return core::Status::failure(*graph.error());
    const auto primary=l3_automatch::canonical::ordinary_primary_identity_of(*target);
    auto staged=h.kind==OrdinaryTopologyChange::reset
        ?masteringChainState_->prepare_explicit_manual_preset_state(*graph.value(),target->execution_bindings())
        :MasteringChainState::restore_ordinary_instance_graph(registry,target->chain_id(),
            *graph.value(),target->execution_bindings(),primary.ids);
    if(!staged)return core::Status::failure(*staged.error());
    return commit_ordinary_topology_change(std::move(*staged.value()),true,redo,h.kind);
}

core::Status ProjectSessionViewModel::commit_ordinary_topology_change(
    MasteringChainState replacement,bool history_step,bool redo,OrdinaryTopologyChange kind)
{
    namespace can=l3_automatch::canonical;
    namespace m=l3_automatch::m12_frozen;
    const auto fail=[](const char* reason){return core::Status::failure(core::Error{
        core::ErrorCode::InvalidState,reason});};
    const bool reset=kind==OrdinaryTopologyChange::reset;
    if(!ordinary_topology_edit_available(reset)||
       (history_step&&(!ordinary_removal_history_available(redo)||
           !ordinaryTopologyHistory_||ordinaryTopologyHistory_->kind!=kind)))
        return fail("ORDINARY_TOPOLOGY_STALE_OWNER");
    const auto before=std::make_shared<const MasteringChainState>(*masteringChainState_);
    const auto registry=before->registry_snapshot();
    const auto prior_revision=before->chain().revision();
    if(!registry||prior_revision==(std::numeric_limits<std::uint64_t>::max)()||
       replacement.registry_snapshot()!=registry||
       replacement.chain().revision()!=prior_revision+1U||
       !can::ordinary_primary_identity_equal(can::ordinary_primary_identity_of(*before),
           can::ordinary_primary_identity_of(replacement)))return fail("ORDINARY_REMOVE_PRIMARY_CHANGED");
    // Protected P2 is outside reset authority, even when active. Check
    // the whole retained terminal node and payload before acquiring a lease.
    if(reset&&before->streaming_p2_preview_instance_id()){
        const auto id=*before->streaming_p2_preview_instance_id();
        const auto priorTerminal=before->chain().find_instance(id);
        const auto nextTerminal=replacement.chain().find_instance(id);
        if(!priorTerminal||!nextTerminal||
           priorTerminal.value()->get()!=nextTerminal.value()->get()||
           before->execution_binding(id)!=replacement.execution_binding(id))
            return fail("ORDINARY_RESET_PROTECTED_TERMINAL_CHANGED");
    }
    const auto priorGraph=l3_automatch::m10_frozen::exact_native_graph_content(before->chain(),
        before->execution_bindings(),*registry);
    const auto nextGraph=l3_automatch::m10_frozen::exact_native_graph_content(replacement.chain(),
        replacement.execution_bindings(),*registry);
    if(!priorGraph||!nextGraph)return fail("ORDINARY_REMOVE_GRAPH_INVALID");
    const auto& provider=previewController_->snapshot_provider();
    const auto prepared=provider();
    const auto transport=playback_->playback_snapshot();
    const auto oldHistory=ordinaryTopologyHistory_;
    const auto beforeOpened=opened_;
    const auto beforeMaterialized=sessionChainMaterialized_;
    auto stem=opened_?QString::fromStdString(opened_->document().displayName):
        QFileInfo(source_->display_name()).completeBaseName();
    if(stem.isEmpty())stem=QStringLiteral("Untitled");
    const auto epoch=m12ProductOwnershipEpoch_;
    {
        M18ScopedProjectOperation operation{&m18ProjectOperationActive_};
        const auto lease=begin_m18_project_save();
        if(!lease||!*lease.value())return fail("ORDINARY_REMOVE_OWNER_BUSY");
        const auto held=*lease.value();
        Q_UNUSED(held);
        // current_snapshot may first allocate unsaved Project identities.
        // Leave those identities unchanged if staging/readback is denied.
        QScopedValueRollback projectIdentity(projectId_);
        QScopedValueRollback sourceIdentity(sourceId_);
        QScopedValueRollback goldIdentity(goldId_);
        QScopedValueRollback referenceIdentity(referenceId_);
        QScopedValueRollback regionIdentity(regionId_);
        QScopedValueRollback referenceRegionIdentity(referenceRegionId_);
        const auto now=playback_->playback_snapshot();
        const auto live=current_snapshot(stem);
        const auto actual=l3_automatch::m10_frozen::exact_native_graph_content(
            masteringChainState_->chain(),masteringChainState_->execution_bindings(),*registry);
        if(!transport||!now||*transport.value()!=*now.value()||provider()!=prepared||
           epoch!=m12ProductOwnershipEpoch_||!live||
           live.value()->document().referenceMatch!=project::OpaqueJsonValue::empty_object()||
           !actual||*actual!=*priorGraph||
           masteringChainState_->chain().revision()!=prior_revision||
           (history_step&&(!oldHistory||!m::m12_exact_project_snapshot_equal(
               oldHistory->expectedProject,*live.value()))))
            return fail("ORDINARY_REMOVE_PREFLIGHT_STALE");
        masteringChainState_->adopt_chain_after_authorized_project_open(std::move(replacement));
        auto after=current_snapshot(stem);
        const auto installed=l3_automatch::m10_frozen::exact_native_graph_content(
            masteringChainState_->chain(),masteringChainState_->execution_bindings(),*registry);
        const auto afterTransport=playback_->playback_snapshot();
        // Reset has identical topology. Independently compare every other
        // persisted field (including terminal services and unknown entries)
        // by substituting only the original MANUAL mastering chain.
        bool preserved=true;
        if(reset&&after){
            auto normalized=after.value()->document();
            const auto priorChain=std::find_if(live.value()->document().chains.begin(),
                live.value()->document().chains.end(),[&](const auto& entry){
                    return entry.chainId==before->chain_id();});
            const auto newChain=std::find_if(normalized.chains.begin(),normalized.chains.end(),
                [&](const auto& entry){return entry.chainId==before->chain_id();});
            if(priorChain==live.value()->document().chains.end()||newChain==normalized.chains.end())
                preserved=false;
            else{
                *newChain=*priorChain;
                const auto check=project::ProjectSnapshot::create(std::move(normalized),after.value()->optional_entries());
                preserved=check&&m::m12_exact_project_snapshot_equal(*check.value(),*live.value());
            }
        }
        if(!after||!installed||*installed!=*nextGraph||provider()!=prepared||
           !afterTransport||*afterTransport.value()!=*transport.value()||!preserved) {
            masteringChainState_->adopt_chain_after_authorized_project_open(*before);
            opened_=beforeOpened;
            sessionChainMaterialized_=beforeMaterialized;
            return fail("ORDINARY_TOPOLOGY_READBACK_ROLLED_BACK");
        }
        // The disk archive changes only on explicit Save. The live project
        // carrier and exact graph are published together under the same lease.
        opened_=*after.value();
        sessionChainMaterialized_=true;
        projectIdentity.commit();sourceIdentity.commit();goldIdentity.commit();
        referenceIdentity.commit();regionIdentity.commit();referenceRegionIdentity.commit();
        ++m12ProductOwnershipEpoch_;
        invalidate_private_canonical_history();
        m12ExactReplayReadback_.reset();
        auto expected=std::make_shared<const MasteringChainState>(*masteringChainState_);
        if(history_step)ordinaryTopologyHistory_=OrdinaryTopologyHistory{
            oldHistory->before,oldHistory->after,expected,*opened_,prepared,
            m12ProductOwnershipEpoch_,redo,kind};
        else ordinaryTopologyHistory_=OrdinaryTopologyHistory{
            before,expected,expected,*opened_,prepared,m12ProductOwnershipEpoch_,true,kind};
    }
    // Rebuild outside the lease, then request the actual authoritative PCM.
    // The old editor pointer is no longer used by the initiating QML row.
    adapterModel_->refreshFromAuthority();
    previewController_->request_preview();
    statusText_=reset?(history_step?(redo?QStringLiteral("DSP chain reset redone"):
        QStringLiteral("DSP chain reset undone")):QStringLiteral("DSP chain reset")):
        (history_step?(redo?QStringLiteral("DSP removal redone"):QStringLiteral("DSP removal undone")):
            QStringLiteral("DSP module removed"));
    clear_error();
    return core::Status::success();
}

void ProjectSessionViewModel::on_source_changed()
{
    const auto* source = source_->source_resource();
    // A presentation-only change on the SAME original is not a new
    // source epoch. Revoke a linked ticket only when the actual
    // immutable audio owner differs (or disappears).
    const bool resourceChanged=source
        ?(!lastSource_||
          !lastSource_->same_resource_identity(source->reference()))
        :lastSource_.has_value();
    if(resourceChanged&&previewController_ &&
       (previewController_->has_private_m12_product_preview_ticket()||
        previewController_->private_manual_transfer_preview_ticket())) {
        if(!isCommittingProjectOpen_&&opened_) {
            const auto prior=previewController_->private_m12_product_preview_ticket();
            if(prior&&prior->replay&&l3_automatch::m12_frozen::
                m12_reopened_persisted_replay_matches_exact_ticket(opened_->document(),*prior->replay))
                m12RetiredReplayIdentity_=prior->replay;
        }
        previewController_->set_private_m12_product_preview_ticket({});
    }
    if(resourceChanged) {
        invalidate_private_canonical_history();
        ++m12ProductOwnershipEpoch_;
        m12UndoHistory_.clear();
        m12RedoHistory_.clear();
        manualTransferHistory_.reset();
        manualEditUndo_.clear();
        manualEditRedo_.clear();
        manualTransferHistoryEpoch_=0U;
        manualTransferHistoryApplied_=false;
        // Persisted REF replay is tied to the exact original owners,
        // not merely to the same displayed Source/Reference names.
        m12ExactReplayReadback_.reset();
    }
    if (source && lastSource_ &&
        !lastSource_->same_resource_identity(source->reference())) sourceId_.reset();
    if (source) lastSource_ = source->reference();
    emit changed();
}

void ProjectSessionViewModel::on_gold_changed()
{
    const auto* gold = gold_->gold_resource();
    const bool resourceChanged=gold
        ?(!lastGold_||
          !lastGold_->same_resource_identity(gold->reference()))
        :lastGold_.has_value();
    if(resourceChanged&&previewController_ &&
       (previewController_->has_private_m12_product_preview_ticket()||
        previewController_->private_manual_transfer_preview_ticket())) {
        if(!isCommittingProjectOpen_&&opened_) {
            const auto prior=previewController_->private_m12_product_preview_ticket();
            if(prior&&prior->replay&&l3_automatch::m12_frozen::
                m12_reopened_persisted_replay_matches_exact_ticket(opened_->document(),*prior->replay))
                m12RetiredReplayIdentity_=prior->replay;
        }
        previewController_->set_private_m12_product_preview_ticket({});
    }
    if(resourceChanged) {
        invalidate_private_canonical_history();
        ++m12ProductOwnershipEpoch_;
        m12UndoHistory_.clear();
        m12RedoHistory_.clear();
        manualTransferHistory_.reset();
        manualEditUndo_.clear();
        manualEditRedo_.clear();
        manualTransferHistoryEpoch_=0U;
        manualTransferHistoryApplied_=false;
        // Persisted REF replay is tied to the exact original owners,
        // not merely to the same displayed Source/Reference names.
        m12ExactReplayReadback_.reset();
    }
    if (!gold) {
        goldId_.reset(); referenceId_.reset();
        referenceRegionId_.reset(); lastGold_.reset();
    }
    else {
        if (lastGold_ && !lastGold_->same_resource_identity(gold->reference())) {
            goldId_.reset(); referenceId_.reset();
            referenceRegionId_.reset();
        }
        lastGold_ = gold->reference();
    }
    emit changed();
}

void ProjectSessionViewModel::on_region_changed()
{
    if(!isCommittingProjectOpen_)m12ExactReplayReadback_.reset();
    if (!region_->region() && regionId_) {
        clearedRegionId_ = regionId_;
        regionId_.reset();
    }
    emit changed();
}

void ProjectSessionViewModel::on_reference_region_changed()
{
    if(!isCommittingProjectOpen_)m12ExactReplayReadback_.reset();
    if(referenceRegion_ &&!referenceRegion_->region())
        referenceRegionId_.reset();
    emit changed();
}

core::Result<project::ProjectSnapshot> ProjectSessionViewModel::current_snapshot(
    const QString& destinationStem)
{
    const auto* source = source_->source_resource();
    if (!source) return core::Result<project::ProjectSnapshot>::failure(
        invalid("source"));
    if (!projectId_) projectId_ = next_id();
    if (!sourceId_) sourceId_ = next_id();
    project::ProjectDocument doc;
    std::vector<project::OptionalEntry> optional;
    bool expandedOrdinary=false;
    if (opened_) { doc = opened_->document(); optional = opened_->optional_entries(); }
    if (opened_ && doc.sourceResourceId != *sourceId_ && !sessionChainMaterialized_ && has_future_semantics(doc)) {
        return core::Result<project::ProjectSnapshot>::failure(core::Error{
            core::ErrorCode::UnsupportedOperation,
            "Cannot replace Source while preserved future project semantics refer to it"});
    }
    if (opened_ && doc.sourceResourceId != *sourceId_)
        doc.timeSelections.auditionRegions.clear();
    if (clearedRegionId_) {
        std::erase_if(doc.timeSelections.auditionRegions,
            [this](const project::AuditionRegion& item) {
                return item.regionId == *clearedRegionId_;
            });
    }
    doc.projectId = *projectId_;
    if (!opened_) doc.displayName = destinationStem.toUtf8().toStdString();
    doc.sourceResourceId = *sourceId_;
    const auto upsert_resource = [&](core::Uuid id, const core::ResourceReference& ref) {
        const auto found = std::find_if(doc.resources.begin(), doc.resources.end(),
            [id](const project::Resource& item) { return item.resourceId == id; });
        project::LocatorHint hint{ref.provider_id(), ref.locator(), ref.display_name()};
        if (found == doc.resources.end())
            doc.resources.push_back({id, "AUDIO", {std::move(hint)}, std::nullopt});
        else found->locatorHints = {std::move(hint)};
    };
    upsert_resource(*sourceId_, source->reference());
    const auto* gold = gold_->gold_resource();
    if (gold) {
        if (!goldId_) goldId_ = next_id();
        if (!referenceId_) referenceId_ = next_id();
        upsert_resource(*goldId_, gold->reference());
        const auto found = std::find_if(doc.references.items.begin(), doc.references.items.end(),
            [this](const project::Reference& item) { return item.referenceId == *referenceId_; });
        if (found == doc.references.items.end())
            doc.references.items.push_back({*referenceId_, "GOLD", *goldId_});
        else found->resourceId = *goldId_;
        doc.references.activeReferenceId = *referenceId_;
    } else doc.references.activeReferenceId.reset();
    const auto region = region_->region();
    if (region) {
        if (!regionId_) regionId_ = next_id();
        const auto found = std::find_if(doc.timeSelections.auditionRegions.begin(),
            doc.timeSelections.auditionRegions.end(),
            [this](const project::AuditionRegion& item) { return item.regionId == *regionId_; });
        project::AuditionRegion value{*regionId_, *sourceId_, "SOURCE",
            region->begin().value(), region->end().value(),
            region_->loop_enabled()};
        if (found == doc.timeSelections.auditionRegions.end())
            doc.timeSelections.auditionRegions.push_back(std::move(value));
        else *found = std::move(value);
    }

    // REFERENCE is a distinct original file and frame clock. No recorded
    // REFERENCE interval may survive a removed/replaced reference resource.
    std::erase_if(doc.timeSelections.auditionRegions,
        [](const project::AuditionRegion& item) {
            return item.frameDomain=="REFERENCE";
        });
    if(gold &&goldId_ &&referenceRegion_ &&referenceRegion_->region()) {
        const auto refRange=*referenceRegion_->region();
        if(!referenceRegionId_)referenceRegionId_=next_id();
        doc.timeSelections.auditionRegions.push_back({
            *referenceRegionId_,*goldId_,"REFERENCE",
            refRange.begin().value(),refRange.end().value(),
            referenceRegion_->loop_enabled()});
    }

    if (masteringChainState_ && (!opened_ || sessionChainMaterialized_)) {
        const auto chainId = masteringChainState_->chain_id();
        doc.pipeline.masteringChainId = chainId;

        project::Chain masteringChain;
        masteringChain.chainId = chainId;
        masteringChain.stage = "MASTER";
        masteringChain.segment = "MANUAL";
        masteringChain.revision = masteringChainState_->chain().revision();

        namespace can=l3_automatch::canonical;
        const auto primary=can::read_ordinary_primary_identity(doc.extensions);
        if(!primary)return core::Result<project::ProjectSnapshot>::failure(*primary.error());
        expandedOrdinary=!masteringChainState_->additional_ordinary_bindings().empty();
        if(expandedOrdinary){
            const auto registry=masteringChainState_->registry_snapshot();
            if(!registry||!adapterModel_||
               !adapterModel_->supports_expanded_ordinary_editors(*masteringChainState_,previewController_))
                return core::Result<project::ProjectSnapshot>::failure(core::Error{
                    core::ErrorCode::UnsupportedOperation,"EXPANDED_ORDINARY_SAVE_REQUIRES_ALL_WRITABLE_EDITORS"});
            const auto carrier=can::encode_instance_graph_carrier(chainId,masteringChainState_->chain(),
                masteringChainState_->execution_bindings(),*registry);
            if(!carrier)return core::Result<project::ProjectSnapshot>::failure(core::Error{
                core::ErrorCode::InvalidState,"EXPANDED_ORDINARY_SAVE_CARRIER_INVALID"});
            const auto ext=can::with_ordinary_primary_identity(doc.extensions,
                can::ordinary_primary_identity_of(*masteringChainState_));
            if(!ext)return core::Result<project::ProjectSnapshot>::failure(*ext.error());
            masteringChain=*carrier;
            doc.extensions=*ext.value();
        }else{
        // A live ordinary graph without additions has no expanded identity
        // record. Preserve every unrelated extension, including unknown ones.
        if(primary.value()->has_value()){
            const auto ext=can::with_ordinary_primary_identity(doc.extensions,std::nullopt);
            if(!ext)return core::Result<project::ProjectSnapshot>::failure(*ext.error());
            doc.extensions=*ext.value();
        }
        // Fail-closed helper for Module serialization
        const auto serialize_module = [&](const std::string_view typeId,
                                           const std::string_view expectedParameterSchemaId,
                                           const auto& instanceResult,
                                           const auto& jsonCodecResult) -> core::Result<project::Module> {
            if (!instanceResult) {
                return core::Result<project::Module>::failure(core::Error{
                    core::ErrorCode::InvalidArgument,
                    "Failed to obtain module instance for mastering chain serialization",
                    {{"typeId", std::string(typeId)}}});
            }
            const auto descResult = masteringChainState_->find_descriptor(typeId);
            if (!descResult) {
                return core::Result<project::Module>::failure(core::Error{
                    core::ErrorCode::InvalidArgument,
                    "Failed to obtain module descriptor for mastering chain serialization",
                    {{"typeId", std::string(typeId)}}});
            }
            if (!jsonCodecResult) {
                return core::Result<project::Module>::failure(core::Error{
                    core::ErrorCode::InvalidArgument,
                    "Failed to encode module parameters to JSON for mastering chain serialization",
                    {{"typeId", std::string(typeId)}}});
            }

            const auto& inst = instanceResult.value()->get();
            const auto& desc = descResult.value()->get();

            if (inst.module_type_id() != typeId) {
                return core::Result<project::Module>::failure(core::Error{
                    core::ErrorCode::InvalidArgument,
                    "Module instance type ID mismatch during mastering chain serialization",
                    {{"typeId", std::string(typeId)}}});
            }

            if (desc.type_id() != typeId) {
                return core::Result<project::Module>::failure(core::Error{
                    core::ErrorCode::InvalidArgument,
                    "Module descriptor type ID mismatch during mastering chain serialization",
                    {{"typeId", std::string(typeId)}}});
            }

            const std::string_view expectedAlgorithmVersion =
                typeId == "rgsml.dsp.streaming-true-peak-limiter"
                    ? std::string_view{"0.1.0-preview"} : std::string_view{"1.0.0"};
            if (!desc.algorithm_version() || *desc.algorithm_version() != expectedAlgorithmVersion) {
                return core::Result<project::Module>::failure(core::Error{
                    core::ErrorCode::InvalidArgument,
                    "Module descriptor algorithmVersion is inconsistent with the frozen v1 contract",
                    {{"typeId", std::string(typeId)}}});
            }

            if (!desc.parameter_schema_id() || *desc.parameter_schema_id() != expectedParameterSchemaId) {
                return core::Result<project::Module>::failure(core::Error{
                    core::ErrorCode::InvalidArgument,
                    "Module descriptor parameterSchemaId is inconsistent with the frozen v1 contract",
                    {{"typeId", std::string(typeId)}}});
            }

            auto opaqueJson = project::OpaqueJsonValue::parse(*jsonCodecResult.value());
            if (!opaqueJson) {
                return core::Result<project::Module>::failure(core::Error{
                    core::ErrorCode::InvalidArgument,
                    "Failed to parse OpaqueJsonValue for module parameters during mastering chain serialization",
                    {{"typeId", std::string(typeId)}}});
            }

            project::Module m;
            m.instanceId = inst.instance_id().uuid();
            m.typeId = std::string(inst.module_type_id());
            m.enabled = inst.enabled();
            m.userBypass = inst.user_bypass();
            m.controllerSuspended = inst.controller_suspended();
            m.domainSuspended = inst.domain_suspended();
            m.provenance = provenance_to_string(inst.provenance());
            m.owner = owner_to_string(inst.owner());
            m.linkState = link_state_to_string(inst.link_state());
            m.semanticNodeId = inst.semantic_node_id();
            m.algorithmVersion = std::string(*desc.algorithm_version());
            m.parameterSchemaId = std::string(*desc.parameter_schema_id());
            m.parameters = std::move(*opaqueJson.value());
            return core::Result<project::Module>::success(std::move(m));
        };

        // Module 0: Input Gain
        auto m0 = serialize_module("rgsml.dsp.gain",
            "rgsml.dsp.gain.parameters/1.0.0",
            masteringChainState_->gain_instance(),
            dsp::encode_gain_parameters_json(masteringChainState_->gain_parameters()));
        if (!m0) return core::Result<project::ProjectSnapshot>::failure(*m0.error());
        masteringChain.modules.push_back(std::move(*m0.value()));

        // Module 1: Parametric EQ
        auto m1 = serialize_module("rgsml.dsp.parametric-eq",
            "rgsml.dsp.parametric-eq.parameters/1.0.0",
            masteringChainState_->eq_instance(),
            dsp::encode_parametric_eq_parameters_json(masteringChainState_->parametric_eq_parameters()));
        if (!m1) return core::Result<project::ProjectSnapshot>::failure(*m1.error());
        masteringChain.modules.push_back(std::move(*m1.value()));

        // A complete typed pair is serialized in its actual MANUAL order.
        const auto& dynamicId=masteringChainState_->dynamic_eq_instance_id();
        const auto& dynamicParams=masteringChainState_->dynamic_eq_parameters();
        const auto& transientId=masteringChainState_->transient_shaper_instance_id();
        const auto& transientParams=masteringChainState_->transient_shaper_parameters();
        const bool extended=dynamicId.has_value();
        if(extended!=dynamicParams.has_value() || extended!=transientId.has_value()
            || extended!=transientParams.has_value())
            return core::Result<project::ProjectSnapshot>::failure(core::Error{
                core::ErrorCode::InvalidState,"MANUAL_MATCH_DSP_INCOMPLETE_SAVE"});
        if(extended) {
            auto dynamic=serialize_module("rgsml.dsp.dynamic-eq",
                "rgsml.dsp.dynamic-eq.parameters/1.0.0",
                masteringChainState_->chain().find_instance(*dynamicId),
                dsp::encode_dynamic_eq_parameters_json(*dynamicParams));
            if(!dynamic)return core::Result<project::ProjectSnapshot>::failure(*dynamic.error());
            auto transient=serialize_module("rgsml.dsp.transient-shaper",
                "rgsml.dsp.transient-shaper.parameters/1.0.0",
                masteringChainState_->chain().find_instance(*transientId),
                dsp::encode_transient_shaper_parameters_json(*transientParams));
            if(!transient)return core::Result<project::ProjectSnapshot>::failure(*transient.error());
            masteringChain.modules.push_back(std::move(*dynamic.value()));
            masteringChain.modules.push_back(std::move(*transient.value()));
        }

        // Compressor
        auto m2 = serialize_module("rgsml.dsp.compressor",
            "rgsml.dsp.compressor.parameters/1.0.0",
            masteringChainState_->compressor_instance(),
            dsp::encode_compressor_parameters_json(masteringChainState_->compressor_parameters()));
        if (!m2) return core::Result<project::ProjectSnapshot>::failure(*m2.error());
        masteringChain.modules.push_back(std::move(*m2.value()));

        // Only an explicitly opted-in fourth M/S module is serialized.
        // Preserve all six canonical parameters and the instance's bypass
        // and structural flags; historical 3-node projects remain 3-node.
        if (masteringChainState_->stereo_ms_instance_id()) {
            const auto& params = masteringChainState_->stereo_ms_parameters();
            if (!params) {
                return core::Result<project::ProjectSnapshot>::failure(core::Error{
                    core::ErrorCode::InvalidState,
                    "Stereo/M-S instance exists without typed parameters"});
            }
            auto m3 = serialize_module("rgsml.dsp.stereo-ms",
                "rgsml.dsp.stereo-ms.parameters/1.0.0",
                masteringChainState_->stereo_ms_instance(),
                dsp::encode_stereo_ms_parameters_json(*params));
            if (!m3) return core::Result<project::ProjectSnapshot>::failure(
                *m3.error());
            masteringChain.modules.push_back(std::move(*m3.value()));
        } else if (masteringChainState_->stereo_ms_parameters()) {
            return core::Result<project::ProjectSnapshot>::failure(core::Error{
                core::ErrorCode::InvalidState,
                "Stereo/M-S parameters exist without a module instance"});
        }

        // Persist P2 only when the actual Product chain has the fifth
        // typed, executable MANUAL instance. Never serialize a decorative
        // editor or silently drop opt-in DSP audio from a saved Project.
        const auto& p2Id = masteringChainState_->streaming_p2_preview_instance_id();
        const auto& p2Params = masteringChainState_->streaming_p2_preview_parameters();
        if (p2Id || p2Params) {
            if (!p2Id || !p2Params ||
                !masteringChainState_->stereo_ms_instance_id() ||
                masteringChainState_->module_count()!=(extended?7U:5U)) {
                return core::Result<project::ProjectSnapshot>::failure(core::Error{
                    core::ErrorCode::InvalidState,
                    "Streaming P2 project state requires complete fifth-module identity"});
            }
            auto p2 = serialize_module("rgsml.dsp.streaming-true-peak-limiter",
                "rgsml.dsp.streaming-true-peak-limiter.parameters/0.1.0",
                masteringChainState_->chain().find_instance(*p2Id),
                dsp::encode_streaming_true_peak_limiter_parameters_json(*p2Params));
            if (!p2) return core::Result<project::ProjectSnapshot>::failure(
                *p2.error());
            masteringChain.modules.push_back(std::move(*p2.value()));
        }

        } // legacy fixed-slot codec
        if(masteringChain.modules.size()!=masteringChainState_->module_count())
            return core::Result<project::ProjectSnapshot>::failure(core::Error{
                core::ErrorCode::InvalidState,"MANUAL_DSP_SAVE_TOPOLOGY_MISMATCH"});
        auto chainIt = std::find_if(doc.chains.begin(), doc.chains.end(),
            [chainId](const project::Chain& c) { return c.chainId == chainId; });
        if (chainIt == doc.chains.end()) {
            doc.chains.push_back(std::move(masteringChain));
        } else {
            *chainIt = std::move(masteringChain);
        }
    }
    // Persistent Project/Render preference. Preserve independently unknown
    // output keys; do not convert current playback DEVICE into master rate.
    if (masterOutputRateState_) {
        if (masterOutputRateState_->has_supported_master_rate()) {
            auto updated = project::MasterOutputRatePreference::with_target(
                doc.output, masterOutputRateState_->master_rate_hz());
            if (!updated)
                return core::Result<project::ProjectSnapshot>::failure(*updated.error());
            doc.output = std::move(*updated.value());
        } else {
            auto persisted = project::MasterOutputRatePreference::read(doc.output);
            if (!persisted || persisted.value()->has_value())
                return core::Result<project::ProjectSnapshot>::failure(
                    invalid("output.targetMasterOutputRateHz/source"));
        }
    }
    // User-chosen M18 WAV settings are a canonical Project OUTPUT
    // preference, not proof of a completed WAV delivery. Legacy projects
    // without an explicit choice remain unchanged on ordinary SaveAs.
    if(m18OutputPreference_) {
        auto updated=project::M18MasterWavPreferenceCodec::with_choice(
            doc.output,*m18OutputPreference_);
        if(!updated)
            return core::Result<project::ProjectSnapshot>::failure(
                *updated.error());
        doc.output=std::move(*updated.value());
    }
    auto snapshot=project::ProjectSnapshot::create(std::move(doc),std::move(optional));
    if(!snapshot||!expandedOrdinary)return snapshot;
    namespace can=l3_automatch::canonical;
    const auto restored=can::stage_expanded_ordinary_project_restore(*snapshot.value(),
        masteringChainState_->registry_snapshot());
    if(!restored||!can::ordinary_primary_identity_equal(can::ordinary_primary_identity_of(*restored),
        can::ordinary_primary_identity_of(*masteringChainState_))||
        restored->execution_bindings()!=masteringChainState_->execution_bindings())
        return core::Result<project::ProjectSnapshot>::failure(core::Error{
            core::ErrorCode::InvalidState,"EXPANDED_ORDINARY_SAVE_INDEPENDENT_READBACK_MISMATCH"});
    return snapshot;
}

core::Status ProjectSessionViewModel::admit_m18_project_mutation(
    const char* operation) const
{
    if(!m18ProjectMutationAdmission_)return core::Status::success();
    if(QThread::currentThread()!=thread())
        return core::Status::failure(core::Error{
            core::ErrorCode::InvalidState,
            "M18_PROJECT_MUTATION_REQUIRES_QT_OWNER_THREAD"});
    try{return m18ProjectMutationAdmission_(operation);}
    catch(...){return core::Status::failure(core::Error{
        core::ErrorCode::InvalidState,
        "M18_PROJECT_MUTATION_ADMISSION_THROWN"});}
}

core::Result<std::shared_ptr<const void>>
ProjectSessionViewModel::begin_m18_project_save() const
{
    using R=core::Result<std::shared_ptr<const void>>;
    // The future Product must keep a real exclusive epoch through the
    // entire .rgsml publication, not just grant a one-shot status.
    if(m18ProjectSaveBatchBegin_) {
        if(m18ProjectSaveAdmission_||m18ProjectMutationAdmission_)
            return R::failure(core::Error{
                core::ErrorCode::InvalidState,
                "M18_PROJECT_SAVE_BATCH_ADMISSION_AMBIGUOUS"});
        if(QThread::currentThread()!=thread())
            return R::failure(core::Error{
                core::ErrorCode::InvalidState,
                "M18_PROJECT_SAVE_BATCH_WRONG_OWNER_THREAD"});
        try {
            auto lease=m18ProjectSaveBatchBegin_();
            if(!lease)return lease;
            if(!*lease.value())
                return R::failure(core::Error{
                    core::ErrorCode::InvalidState,
                    "M18_PROJECT_SAVE_BATCH_NO_EXCLUSIVE_LEASE"});
            return lease;
        }catch(...){
            return R::failure(core::Error{
                core::ErrorCode::InvalidState,
                "M18_PROJECT_SAVE_BATCH_ADMISSION_THROWN"});
        }
    }
    // Installing a Product batch for Open forbids status-only SaveAs:
    // the worker might commit after admission but before SaveAs finishes.
    if(m18ProjectOpenBatchBegin_)
        return R::failure(core::Error{
            core::ErrorCode::InvalidState,
            "M18_PROJECT_SAVE_REQUIRES_EXCLUSIVE_BATCH"});
    if(m18ProjectSaveAdmission_ &&m18ProjectMutationAdmission_)
        return R::failure(core::Error{
            core::ErrorCode::InvalidState,
            "M18_PROJECT_SAVE_ADMISSION_MODES_AMBIGUOUS"});
    const auto admit=[&]()->core::Status {
        if(!m18ProjectSaveAdmission_)
            return admit_m18_project_mutation("save_project_as");
        if(QThread::currentThread()!=thread())
            return core::Status::failure(core::Error{
                core::ErrorCode::InvalidState,
                "M18_PROJECT_SAVE_REQUIRES_QT_OWNER_THREAD"});
        try{return m18ProjectSaveAdmission_("save_project_as");}
        catch(...){return core::Status::failure(core::Error{
            core::ErrorCode::InvalidState,
            "M18_PROJECT_SAVE_ADMISSION_THROWN"});}
    }();
    if(!admit)return R::failure(*admit.error());
    // No M18 Product registration is installed today. Legacy M17 stays
    // unchanged; this empty token is never permission for async export.
    return R::success(std::shared_ptr<const void>{});
}

core::Result<std::shared_ptr<const project::ProjectSnapshot>>
ProjectSessionViewModel::capture_private_rp_reopen_archive(const QUrl& selectedFile)
{
    using R=core::Result<std::shared_ptr<const project::ProjectSnapshot>>;
    if(QThread::currentThread()!=thread()||m18ProjectOperationActive_||
       isCommittingProjectOpen_||!m18ProjectOpenBatchBegin_||
       m18ProjectMutationAdmission_||!m18ProjectSaveBatchBegin_)
        return R::failure(core::Error{core::ErrorCode::InvalidState,
            "RP_REOPEN_PROJECT_CAPTURE_OWNER"});
    M18ScopedProjectOperation operation{&m18ProjectOperationActive_};
    auto opened=read_local_project_archive(selectedFile);
    if(!opened)return R::failure(*opened.error());
    const auto& doc=opened.value()->document();
    // Bound the development route to the known prototype alone. Do not
    // accidentally claim support for REF_LINKED or an opaque repair recipe.
    const auto ordinary=internal::RpDcProjectCarrier::ordinary_preflight_document(doc);
    if(!ordinary)return R::failure(*ordinary.error());
    if(doc.referenceMatch!=project::OpaqueJsonValue::empty_object())
        return R::failure(core::Error{core::ErrorCode::UnsupportedOperation,
            "RP_REOPEN_PROJECT_CAPTURE_REFERENCE_MATCH"});
    if(has_future_semantics(*ordinary.value()))
        return R::failure(core::Error{core::ErrorCode::UnsupportedOperation,
            "RP_REOPEN_PROJECT_CAPTURE_UNSUPPORTED_SEMANTICS"});
    try {
        return R::success(std::make_shared<const project::ProjectSnapshot>(
            std::move(*opened.value())));
    }catch(...){
        return R::failure(core::Error{core::ErrorCode::InvalidState,
            "RP_REOPEN_PROJECT_CAPTURE_ALLOCATION"});
    }
}

core::Status ProjectSessionViewModel::adopt_project_source(audio::SourceResource candidate,
    const std::shared_ptr<const void>& projectBatch,
    internal::RpDcReopenSourceDispatch* reopen)
{
    if(reopen&&(QThread::currentThread()!=thread()||!m18ProjectOperationActive_||
       !isCommittingProjectOpen_||!m18ProjectOpenBatchBegin_||!projectBatch||
       rpReopenSourceDispatch_||!source_->m18_source_batch_installed()||
       !source_->m18_checked_source_committed_installed()))
        return core::Status::failure(core::Error{core::ErrorCode::InvalidState,
            "RP_REOPEN_PROJECT_SOURCE_SCOPE"});
    struct ScopedOffer final {
        internal::RpDcReopenSourceDispatch*& slot;
        explicit ScopedOffer(internal::RpDcReopenSourceDispatch*& target,
            internal::RpDcReopenSourceDispatch* offer):slot(target){slot=offer;}
        ~ScopedOffer(){slot=nullptr;}
        ScopedOffer(const ScopedOffer&)=delete;
        ScopedOffer& operator=(const ScopedOffer&)=delete;
    } offerScope{rpReopenSourceDispatch_,reopen};
    (void)offerScope;
    return source_->adopt_probed_source(std::move(candidate));
}

void ProjectSessionViewModel::openProject(const QUrl& selectedFile)
{
    // With any M18 Product policy, even invalid-file diagnostics must
    // remain on the owning Qt thread. Never probe disk or emit errors
    // from a foreign worker before an eventual epoch admission.
    const bool m18Guarded=static_cast<bool>(m18ProjectOpenBatchBegin_
        ||m18ProjectMutationAdmission_||m18ProjectSaveAdmission_
        ||m18ProjectSaveBatchBegin_);
    if(m18Guarded &&QThread::currentThread()!=thread())return;
    if(m18Guarded &&m18ProjectOperationActive_)return;
    M18ScopedProjectOperation singleWriter{
        m18Guarded?&m18ProjectOperationActive_:nullptr};
    Q_UNUSED(singleWriter);
    // A Product that installed only the SaveAs epoch cannot permit an
    // unguarded Open Project to retire SOURCE/MASTER during M18 export.
    if((m18ProjectSaveAdmission_||m18ProjectSaveBatchBegin_)
       &&!m18ProjectOpenBatchBegin_&&!m18ProjectMutationAdmission_) {
        publish_error(core::Error{
            core::ErrorCode::InvalidState,
            "M18_PROJECT_OPEN_REQUIRES_OWN_MUTATION_ADMISSION"});
        return;
    }
    auto opened=read_local_project_archive(selectedFile);
    if(!opened){publish_error(*opened.error());return;}
    (void)open_loaded_ordinary_project(opened.value());
}

bool ProjectSessionViewModel::preflight_private_rp_reopen(
    internal::RpDcReopenSourceDispatch& offer,std::uint64_t epoch)
{
    if(!private_rp_reopen_epoch_current(epoch)||!offer.belongs_to_project(*this,epoch)||
       offer.source_!=source_||!offer.archive_||!offer.selector_)
        return false;
    M18ScopedProjectOperation operation{&m18ProjectOperationActive_};
    // Borrow the exact immutable archive, including optional entries.
    // No additional archive or PCM copy is needed for preflight.
    return open_loaded_ordinary_project(nullptr,&offer,true);
}

bool ProjectSessionViewModel::commit_private_rp_reopen(
    internal::RpDcReopenSourceDispatch& offer,std::uint64_t epoch,bool explicitOwnerChoice)
{
    if(!explicitOwnerChoice||!private_rp_reopen_epoch_current(epoch)||
       !offer.belongs_to_project(*this,epoch)||offer.source_!=source_||
       !offer.archive_||!offer.selector_||!previewController_||
       !previewController_->snapshot_provider()||!masteringChainState_||!playback_||
       source_->has_source()||opened_||offer.selector_->prepared_available()||
       offer.selector_->gold_available()||gold_->has_gold()||rpReopenQuarantined_||
       previewController_->snapshot_provider()()||
       previewController_->has_private_m12_product_preview_ticket()||
       previewController_->private_manual_transfer_preview_ticket()||
       !source_->m18_source_batch_installed()||!source_->m18_checked_source_committed_installed())
        return false;
    // The first native witness deliberately excludes replacing an existing
    // project and restoring independent REFERENCE. Do not claim rollback
    // across existing Product consumers before they are qualified.
    if(offer.archive_->document().references.activeReferenceId)return false;
    M18ScopedProjectOperation operation{&m18ProjectOperationActive_};
    try {
        return open_loaded_ordinary_project(nullptr,&offer,false);
    }catch(...){
        isCommittingProjectOpen_=false;
        publish_error(core::Error{core::ErrorCode::InvalidState,"RP_REOPEN_PROJECT_TRANSACTION_THROWN"});
        return false;
    }
}

bool ProjectSessionViewModel::open_loaded_ordinary_project(project::ProjectSnapshot* ordinary,
    internal::RpDcReopenSourceDispatch* reopen,bool preflightOnly)
{
    if((ordinary!=nullptr)==(reopen!=nullptr)||(reopen&&!reopen->archive_))return false;
    const auto& opened=reopen?*reopen->archive_:*ordinary;
    std::optional<project::ProjectDocument> ordinaryProjection;
    if(reopen){
        auto projection=internal::RpDcProjectCarrier::ordinary_preflight_document(opened.document());
        if(!projection||has_future_semantics(*projection.value()))return false;
        ordinaryProjection.emplace(std::move(*projection.value()));
    }
    const auto& doc=ordinaryProjection?*ordinaryProjection:opened.document();
    if(internal::rp_has_nonissuing_prototype(doc)){
        publish_error(core::Error{core::ErrorCode::UnsupportedOperation,
            "RP_PROTOTYPE_ARCHIVE_NOT_ADMITTED"});
        return false;
    }
    // A saved REF_LINKED plan may be reopened only with a live Product
    // owner, a physical exclusive Project batch and the real PCM Preview
    // controller. All native DSP schemas and factories are preflighted
    // before stopping transport or touching SOURCE/GOLD/MANUAL.
    const bool linkedRequested=
        l3_automatch::m12_frozen::
        assess_current_product_ref_linked_open_safety(doc)!=
        l3_automatch::m12_frozen::ProjectOpenLinkedSafety::
            ordinary_project_without_ref_linked;
    const auto matchMetadata=QJsonDocument::fromJson(
        QByteArray::fromStdString(doc.referenceMatch.canonical_utf8()));
    const bool transferRequested=matchMetadata.isObject()&&
        matchMetadata.object().contains(QStringLiteral("manualTransferCandidate"));
    if(linkedRequested&&(!m18ProjectOpenBatchBegin_||
        !m18ProjectSaveBatchBegin_||!previewController_||
        !masteringChainState_)) {
        publish_error(core::Error{
            core::ErrorCode::InvalidState,
            "L3_M12_PROJECT_OPEN_REQUIRES_EXCLUSIVE_PRODUCT_REPLAY"});
        return false;
    }
    // Fail-closed preflight before transport/Source/chain mutation.
    auto rate = project::MasterOutputRatePreference::read(doc.output);
    if (!rate) { publish_error(*rate.error()); return false; }
    // A malformed or partially persisted M18 format/seed is a Project
    // preflight error, BEFORE any source, playback or DSP mutation.
    auto m18Choice=project::M18MasterWavPreferenceCodec::read(doc.output);
    if(!m18Choice) {publish_error(*m18Choice.error());return false;}
    auto amountChoice=l3_automatch::read_project_amounts(doc.extensions);
    if(!amountChoice){publish_error(*amountChoice.error());return false;}
    auto p2DraftChoice=l3_automatch::read_project_p2_draft(doc.extensions);
    if(!p2DraftChoice){publish_error(*p2DraftChoice.error());return false;}
    // An installed MANUAL terminal has one authoritative payload. An
    // archive cannot ambiguously supply a second dormant payload for it.
    if(p2DraftChoice.value()->has_value()&&std::any_of(doc.chains.begin(),doc.chains.end(),
        [](const project::Chain& chain){
            return chain.stage=="MASTER"&&chain.segment=="MANUAL"&&
                std::any_of(chain.modules.begin(),chain.modules.end(),[](const project::Module& module){
                    return module.typeId=="rgsml.dsp.streaming-true-peak-limiter";
                });
        })) {
        publish_error(core::Error{core::ErrorCode::InvalidArgument,"L3_PROJECT_P2_DRAFT_CONFLICT"});
        return false;
    }
    auto sourceRef = external_reference(doc, doc.sourceResourceId);
    if (!sourceRef) { publish_error(*sourceRef.error()); return false; }
    auto sourceCandidate = probe(*sourceRef.value());
    if (!sourceCandidate) { publish_error(*sourceCandidate.error()); return false; }
    if (rate.value()->has_value() &&
        !MasterOutputRateState::supported(
            sourceCandidate.value()->wav_info().audio_format().sample_rate().value())) {
        publish_error(invalid("output.targetMasterOutputRateHz/source")); return false;
    }
    std::optional<audio::SourceResource> goldCandidate;
    std::optional<core::Uuid> goldResourceId;
    if (doc.references.activeReferenceId) {
        const auto ref = std::find_if(doc.references.items.begin(), doc.references.items.end(),
            [&](const project::Reference& item) {
                return item.referenceId == *doc.references.activeReferenceId;
            });
        if (ref == doc.references.items.end()) { publish_error(invalid("references")); return false; }
        goldResourceId = ref->resourceId;
        auto goldRef = external_reference(doc, *goldResourceId);
        if (!goldRef) { publish_error(*goldRef.error()); return false; }
        auto distinct = platform::windows::same_underlying_local_file(
            *sourceRef.value(), *goldRef.value());
        if (!distinct) { publish_error(*distinct.error()); return false; }
        if (*distinct.value()) { publish_error(invalid("sameFileSourceGold")); return false; }
        auto candidate = probe(*goldRef.value());
        if (!candidate) { publish_error(*candidate.error()); return false; }
        goldCandidate.emplace(std::move(*candidate.value()));
    }
    std::optional<core::FrameRange> regionCandidate;
    std::optional<core::FrameRange> referenceRegionCandidate;
    bool sourceLoop=false;
    bool referenceLoop=false;
    std::optional<core::Uuid> persistedSourceRegionId;
    std::optional<core::Uuid> persistedReferenceRegionId;
    // Resolve BOTH frame domains before the first destructive source or
    // Product epoch mutation. Wrong clock, reference or missing controller
    // rejects the entire open without touching the prior session.
    for (const auto& persisted : doc.timeSelections.auditionRegions) {
        const auto range = core::FrameRange::create(
            core::FrameIndex{persisted.startFrame},
            core::FrameIndex{persisted.endFrameExclusive});
        if(!range) {publish_error(*range.error());return false;}
        if(persisted.frameDomain=="SOURCE") {
            if(persisted.resourceId!=doc.sourceResourceId
               ||persisted.endFrameExclusive>
                   sourceCandidate.value()->wav_info().frame_count().value()) {
                publish_error(invalid("timeSelections.auditionRegions"));return false;
            }
            regionCandidate=*range.value();
            persistedSourceRegionId=persisted.regionId;
            sourceLoop=persisted.loopEnabled;
        } else if(persisted.frameDomain=="REFERENCE") {
            if(!referenceRegion_ ||!goldCandidate ||!goldResourceId
               ||persisted.resourceId!=*goldResourceId
               ||persisted.endFrameExclusive>
                   goldCandidate->wav_info().frame_count().value()) {
                publish_error(invalid("timeSelections.auditionRegions"));return false;
            }
            referenceRegionCandidate=*range.value();
            persistedReferenceRegionId=persisted.regionId;
            referenceLoop=persisted.loopEnabled;
        } else {publish_error(invalid("timeSelections.auditionRegions"));return false;}
    }

    auto registryRes = dsp::ModuleRegistry::create_dsp_package_v1();
    if (!registryRes) { publish_error(*registryRes.error()); return false; }
    // A saved P2 project can be opened only in an explicitly opted-in I2
    // session. The original v1 registry never silently admits P2.
    const dsp::ModuleRegistry* restoreRegistry = &*registryRes.value();
    if (masteringChainState_ && masteringChainState_->registry_snapshot() &&
        masteringChainState_->registry_snapshot()->has_factory("rgsml.dsp.streaming-true-peak-limiter")) {
        const auto optInRegistry = masteringChainState_->registry_snapshot();
        if (!optInRegistry ||
            !optInRegistry->has_factory("rgsml.dsp.streaming-true-peak-limiter")) {
            publish_error(core::Error{
                core::ErrorCode::InvalidState,
                "P2 restore requires the active opt-in Product registry"});
            return false;
        }
        restoreRegistry = optInRegistry.get();
    }
    // Admit C01/C00 only through their canonical typed factories. Keep
    // the registry for a saved P2 graph intact and never mutate it in place.
    // Preserve explicit opt-in factory capability across a legacy open,
    // without adding nodes to the historical persisted chain.
    const auto manualOptInRegistry=masteringChainState_
        ?masteringChainState_->registry_snapshot():nullptr;
    if(manualOptInRegistry &&
       manualOptInRegistry->has_factory("rgsml.dsp.dynamic-eq") &&
       manualOptInRegistry->has_factory("rgsml.dsp.transient-shaper"))
        restoreRegistry=manualOptInRegistry.get();
    // Preserve the actual owner's typed MBEQ capability across every
    // ordinary project open, including legacy projects without MBEQ.
    // A session lacking this capability must still fail closed.
    if(manualOptInRegistry&&manualOptInRegistry->has_factory("rgsml.dsp.multiband-eq"))
        restoreRegistry=manualOptInRegistry.get();
    std::optional<dsp::ModuleRegistry> extendedRegistry;
    const bool needsMatchFactories=std::any_of(doc.chains.begin(),doc.chains.end(),
        [](const project::Chain& chain) {
            return chain.stage=="MASTER" && chain.segment=="MANUAL" &&
                std::any_of(chain.modules.begin(),chain.modules.end(),
                    [](const project::Module& m) {
                        return m.typeId=="rgsml.dsp.dynamic-eq" || m.typeId=="rgsml.dsp.transient-shaper";
                    });
        });
    if(needsMatchFactories) {
        // Until the Product installs both real manual editors, do not open
        // a project whose audible processors would be invisible in the UI.
        const auto currentRegistry=masteringChainState_
            ?masteringChainState_->registry_snapshot():nullptr;
        if(!currentRegistry || !currentRegistry->has_factory("rgsml.dsp.dynamic-eq")
           || !currentRegistry->has_factory("rgsml.dsp.transient-shaper")) {
            publish_error(core::Error{core::ErrorCode::UnsupportedOperation,
                "Manual Dynamic EQ / Transient Shaper requires the enabled Product integration"});
            return false;
        }
        extendedRegistry=*restoreRegistry;
        if(!extendedRegistry->has_factory("rgsml.dsp.dynamic-eq")) {
            auto next=dsp::ModuleRegistry::with_dynamic_eq_offline(std::move(*extendedRegistry));
            if(!next){publish_error(*next.error());return false;}
            extendedRegistry=std::move(*next.value());
        }
        if(!extendedRegistry->has_factory("rgsml.dsp.transient-shaper")) {
            auto next=dsp::ModuleRegistry::with_transient_shaper_offline(std::move(*extendedRegistry));
            if(!next){publish_error(*next.error());return false;}
            extendedRegistry=std::move(*next.value());
        }
        restoreRegistry=&*extendedRegistry;
    }
    auto chainCandidate = validate_mastering_chain(doc, *restoreRegistry, uuidFactory_);
    if (!chainCandidate) { publish_error(*chainCandidate.error()); return false; }
    if(chainCandidate.value()->chainState&&
       !chainCandidate.value()->chainState->additional_ordinary_bindings().empty()&&
       (!masteringChainState_||!adapterModel_||
        !adapterModel_->supports_expanded_ordinary_editors(*chainCandidate.value()->chainState,previewController_))){
        publish_error(core::Error{core::ErrorCode::UnsupportedOperation,
            "EXPANDED_ORDINARY_PROJECT_REQUIRES_ALL_WRITABLE_EDITORS"});
        return false;
    }

    // The development AutoHeal preflight deliberately ends BEFORE the
    // physical Project lease. It neither consumes the offer nor permits
    // SOURCE/DEVICE/MASTER or Project publication. Use the same parsed
    // output preferences, region checks and MASTER factories as ordinary Open.
    std::optional<project::ProjectSnapshot> repairPublication;
    if(reopen){
        if(linkedRequested||transferRequested||
           !reopen->ready_for_project(*reopen->selector_,*source_,reopen->archive_,*sourceCandidate.value()))
            return false;
        if(preflightOnly)return true;
        // Allocate the retained project snapshot before the physical lease.
        // Never publish the repair-stripped validation projection.
        repairPublication.emplace(opened);
        if(!m18CanonicalEpochProbe_||!m18CanonicalEpochProbe_(reopen->epoch_)||
           !reopen->belongs_to_project(*this,reopen->epoch_))return false;
    }

    // Source/Gold/MASTER/chain/project identity all change below this
    // boundary. Product epoch admission must happen BEFORE stopping any
    // current sink or adopting the newly opened Project.
    // If a future Product supplies a genuine cross-controller batch,
    // keep its RAII owner through ALL the source/rate/Gold/chain writes,
    // including early error returns. A worker must not acquire commit
    // authority halfway through the Project replacement.
    std::shared_ptr<const void> projectMutationBatch;
    if(m18ProjectOpenBatchBegin_) {
        if(m18ProjectMutationAdmission_
           ||QThread::currentThread()!=thread()) {
            publish_error(core::Error{
                core::ErrorCode::InvalidState,
                "M18_PROJECT_BATCH_AMBIGUOUS_OR_WRONG_OWNER_THREAD"});
            return false;
        }
        try {
            auto token=m18ProjectOpenBatchBegin_();
            if(!token) {publish_error(*token.error());return false;}
            if(!*token.value()) {
                publish_error(core::Error{
                    core::ErrorCode::InvalidState,
                    "M18_PROJECT_BATCH_MISSING_EXCLUSIVE_LEASE"});
                return false;
            }
            projectMutationBatch=std::move(*token.value());
        } catch(...) {
            publish_error(core::Error{
                core::ErrorCode::InvalidState,
                "M18_PROJECT_BATCH_ADMISSION_THROWN"});
            return false;
        }
    } else {
        const auto admission=admit_m18_project_mutation("open_project");
        if(!admission) {publish_error(*admission.error());return false;}
    }
    Q_UNUSED(projectMutationBatch); // RAII lifetime extends to function exit.
    std::shared_ptr<const
        l3_automatch::m12_frozen::RestoredM12NativeReplayPlan>
        reopeningReplay;
    std::optional<l3_automatch::ManualMatchTransferReopenPreflight> reopeningTransfer;
    if(linkedRequested) {
        if(!projectMutationBatch||!chainCandidate.value()->chainState) {
            publish_error(core::Error{core::ErrorCode::InvalidState,
                "L3_M12_PROJECT_OPEN_NO_REAL_OWNER_OR_MANUAL_CHAIN"});
            return false;
        }
        if(transferRequested) {
            auto base=l3_automatch::recover_transferred_manual_edit_base(opened);
            if(!base){publish_error(*base.error());return false;}
            auto recovered=l3_automatch::recover_manual_match_transfer_before(*base.value());
            if(!recovered){publish_error(*recovered.error());return false;}
            auto prior=validate_mastering_chain(recovered.value()->document(),*restoreRegistry,uuidFactory_);
            if(!prior){publish_error(*prior.error());return false;}
            if(!prior.value()->chainState){
                publish_error(core::Error{core::ErrorCode::InvalidState,"MANUAL_MATCH_REOPEN_PRIOR_CHAIN_ABSENT"});return false;
            }
            auto preflight=l3_automatch::prepare_manual_match_transfer_reopen(
                opened,*prior.value()->chainState,*chainCandidate.value()->chainState);
            if(!preflight){publish_error(*preflight.error());return false;}
            reopeningTransfer.emplace(std::move(*preflight.value()));
        } else {
            auto preflight=l3_automatch::m12_frozen::
                prepare_m12_product_reopen_preflight(
                    doc,*chainCandidate.value()->chainState,true);
            if(!preflight) {publish_error(*preflight.error());return false;}
            reopeningReplay=std::move(preflight.value()->replay);
        }
    }
    // A native repair transaction that reaches destructive mutation is
    // quarantined until the complete Project publication succeeds.
    // The ordinary recovery path can replace this state; no rollback claim.
    struct RepairFailureScope final {
        bool enabled;
        bool& quarantined;
        bool& committing;
        PlaybackTransportViewModel* transport;
        ~RepairFailureScope(){
            if(enabled&&quarantined){
                committing=false;
                try{(void)transport->stop_and_clear();}catch(...){}
            }
        }
    } repairFailure{reopen!=nullptr,rpReopenQuarantined_,isCommittingProjectOpen_,playback_};
    if(reopen)rpReopenQuarantined_=true;
    isCommittingProjectOpen_ = true;
    auto stopped = playback_->stop_and_clear();
    if (!stopped) {
        isCommittingProjectOpen_ = false;
        publish_error(*stopped.error());
        return false;
    }
    // An already accepted calculated master belongs to the PREVIOUS
    // Project identity. An ordinary Project pointing to the SAME SOURCE
    // and REFERENCE still cannot retain its older REF_LINKED ticket.
    // Revoke only AFTER transport-stop success and the M18 Project lease;
    // rejected preflights and failed stop requests preserve the prior owner.
    if(previewController_ &&
       (previewController_->has_private_m12_product_preview_ticket()||
        previewController_->private_manual_transfer_preview_ticket()))
        previewController_->set_private_m12_product_preview_ticket({});

    const auto adoptedSource=
        adopt_project_source(std::move(*sourceCandidate.value()),projectMutationBatch,reopen);
    if(!adoptedSource) {
        isCommittingProjectOpen_=false;
        publish_error(*adoptedSource.error());
        return false;
    }
    if(reopen&&(!reopen->installed()||!reopen->installed_pair_current())){
        isCommittingProjectOpen_=false;
        (void)playback_->stop_and_clear();
        publish_error(core::Error{core::ErrorCode::InvalidState,"RP_REOPEN_PROJECT_PAIR_NOT_INSTALLED"});
        return false;
    }
    if (masterOutputRateState_) {
        // The production SOURCE callback reset the authority on commit.
        // Standalone ProjectSession clients may have no such callback.
        if (masterOutputRateState_->source_rate_hz()
            !=source_->sample_rate_hz()) {
            // The old void SOURCE-rate setter deliberately fails closed
            // once M18 admission is installed. Project Open already owns
            // the shared exclusive mutation batch, so use the explicit
            // status-bearing child API, never bypass the Product epoch.
            const bool committed=
                masterOutputRateState_->m18_rate_mutation_admission_installed()
                ?masterOutputRateState_->try_source_committed_for_m18(
                    source_->sample_rate_hz())
                :(masterOutputRateState_->source_committed(
                    source_->sample_rate_hz()),true);
            if(!committed) {
                isCommittingProjectOpen_=false;
                publish_error(core::Error{
                    core::ErrorCode::InvalidState,
                    "PROJECT_SOURCE_RATE_EPOCH_MUTATION_REFUSED"});
                return false;
            }
        }
        if (rate.value()->has_value()) {
            const bool accepted = masterOutputRateState_->choose_master_rate(
                rate.value()->value());
            // M18 Product epoch admission is allowed to refuse the
            // requested MASTER rate while a worker owns a commit lease.
            // Never assert/crash in a debug build or silently continue a
            // partially restored Project in a release build. The outer
            // Project batch remains consent-revoked on every error path.
            if(!accepted) {
                isCommittingProjectOpen_=false;
                publish_error(core::Error{
                    core::ErrorCode::InvalidState,
                    "PROJECT_MASTER_RATE_MUTATION_REFUSED"});
                return false;
            }
        }
    }
    if (goldCandidate) {
        auto accepted = gold_->adopt_probed_gold(std::move(*goldCandidate));
        if (!accepted) {
            isCommittingProjectOpen_ = false;
            publish_error(*accepted.error());
            return false;
        }
    } else if (gold_->has_gold()) {
        gold_->clearGold();
    }

    if (regionCandidate) {
        auto accepted = region_->set_region(*regionCandidate);
        if (!accepted) {
            isCommittingProjectOpen_ = false;
            publish_error(*accepted.error());
            return false;
        }
        accepted=region_->restore_project_loop_preference(sourceLoop);
        if(!accepted) {
            isCommittingProjectOpen_=false;
            publish_error(*accepted.error());
            return false;
        }
    }
    if(referenceRegionCandidate) {
        auto accepted=referenceRegion_->set_region(*referenceRegionCandidate);
        if(!accepted) {
            isCommittingProjectOpen_=false;
            publish_error(*accepted.error());
            return false;
        }
        accepted=referenceRegion_->restore_project_loop_preference(referenceLoop);
        if(!accepted) {
            isCommittingProjectOpen_=false;
            publish_error(*accepted.error());
            return false;
        }
    }

    if (masteringChainState_ && chainCandidate.value()->chainState) {
        // This Project open was pre-admitted before all destructive changes.
        // Retain the Product's M18 epoch gate; ordinary assignment would
        // silently erase it with the newly deserialized chain snapshot.
        masteringChainState_->adopt_chain_after_authorized_project_open(
            std::move(*chainCandidate.value()->chainState));
    }

    if (adapterModel_) {
        adapterModel_->resetProductP2DraftForProjectOpen(*p2DraftChoice.value());
        adapterModel_->refreshFromAuthority();
    } else {
        if (gainViewModel_) {
            gainViewModel_->refreshFromAuthority();
        }
        if (eqViewModel_) {
            eqViewModel_->refreshFromAuthority();
        }
    }
    if(linkedRequested) {
        // SOURCE adoption has synchronously published its new PREPARED
        // realization through the Product's real source-committed path.
        // Do not reuse PCM captured before the Project identity switch.
        const auto& provider=previewController_->snapshot_provider();
        const auto currentPrepared=provider?provider():
            std::shared_ptr<const render::RenderResult>{};
        if(reopeningTransfer) {
            auto ticket=l3_automatch::bind_manual_match_transfer_reopen(
                *reopeningTransfer,currentPrepared,m12ProductOwnershipEpoch_+1U);
            if(!ticket||!previewController_->set_private_manual_transfer_preview_ticket(
                ticket?std::make_shared<const l3_automatch::ManualMatchTransferPreviewTicket>(
                    std::move(*ticket.value())):nullptr)) {
                previewController_->set_private_m12_product_preview_ticket(
                    std::make_shared<const l3_automatch::m12_frozen::M12ImmutableProductPreviewTicket>());
                isCommittingProjectOpen_=false;
                publish_error(core::Error{core::ErrorCode::InvalidState,
                    "MANUAL_MATCH_REOPEN_PREPARED_BIND_FAILED"});
                return false;
            }
        } else {
        auto ticket=currentPrepared
            ?l3_automatch::m12_frozen::
                prepare_m12_immutable_product_preview_ticket(
                    reopeningReplay,currentPrepared,
                    masteringChainState_->chain(),
                    masteringChainState_->execution_bindings())
            :core::Result<
                l3_automatch::m12_frozen::M12ImmutableProductPreviewTicket>::
                failure(core::Error{
                    core::ErrorCode::InvalidState,
                    "L3_M12_PROJECT_OPEN_PREPARED_NOT_OWNED"});
        if(!ticket) {
            // A completed source handoff must NEVER fall back to a
            // MANUAL-only PROCESSED audition. A deliberately invalid
            // private linked ticket holds the replay path fail-closed
            // until a later valid Project transaction replaces it.
            previewController_->set_private_m12_product_preview_ticket(
                std::make_shared<const l3_automatch::m12_frozen::
                    M12ImmutableProductPreviewTicket>());
            isCommittingProjectOpen_=false;
            publish_error(*ticket.error());
            return false;
        }
        previewController_->set_private_m12_product_preview_ticket(
            std::make_shared<const l3_automatch::m12_frozen::
                M12ImmutableProductPreviewTicket>(
                    std::move(*ticket.value())));
        }
    }
    if(reopen&&(!reopen->installed_pair_current()||
       previewController_->snapshot_provider()()!=reopen->selector_->prepared_realization_snapshot())){
        publish_error(core::Error{core::ErrorCode::InvalidState,"RP_REOPEN_PROJECT_FINAL_PAIR_MISMATCH"});
        return false;
    }
    if (previewController_&&!reopen) {
        previewController_->request_preview();
    }

    isCommittingProjectOpen_ = false;

    const auto persistedProjectId = doc.projectId;
    const auto persistedSourceId = doc.sourceResourceId;
    const auto persistedReferenceId = doc.references.activeReferenceId;
    // Exact IDs are captured by frame domain, not vector order.
    const auto persistedRegionId=persistedSourceRegionId;
    const auto persistedName = doc.displayName;
    const bool isDegraded = reopeningTransfer
        ?has_unsupported_semantics_after_native_m12_reopen(reopeningTransfer->project.before.document())
        :linkedRequested?has_unsupported_semantics_after_native_m12_reopen(doc)
        :has_future_semantics(doc);
    // Publish the validated WAV preference only after the entire
    // Project/source/chain commit succeeded under the M18 physical lease.
    m18OutputPreference_=std::move(*m18Choice.value());
    if(reopen)opened_.emplace(std::move(*repairPublication));
    else opened_.emplace(std::move(*ordinary));
    // The previous controller's Undo/Redo must never be applicable
    // across a different Project Open, even with identical SOURCE WAV.
    m12UndoHistory_.clear();
    m12RedoHistory_.clear();
    manualTransferHistory_.reset();
        manualEditUndo_.clear();
        manualEditRedo_.clear();
    manualTransferHistoryEpoch_=0U;
    manualTransferHistoryApplied_=false;
    m12ExactReplayReadback_.reset();
    m12RetiredReplayIdentity_.reset();
    invalidate_private_canonical_history();
    sessionChainMaterialized_ = chainCandidate.value()->isMaterialized;
    projectId_ = persistedProjectId;
    sourceId_ = persistedSourceId;
    referenceId_ = persistedReferenceId;
    goldId_ = goldResourceId;
    regionId_ = persistedRegionId;
    referenceRegionId_=persistedReferenceRegionId;
    clearedRegionId_.reset();
    lastSource_ = source_->source_resource()->reference();
    lastGold_ = gold_->gold_resource() ?
        std::optional{gold_->gold_resource()->reference()} : std::nullopt;
    degraded_ = isDegraded;
    projectDisplayName_ = QString::fromUtf8(persistedName.data(),
        static_cast<qsizetype>(persistedName.size()));
    if(reopeningTransfer) {
        const auto readback=current_snapshot(QString::fromStdString(persistedName));
        const auto ticket=previewController_->private_manual_transfer_preview_ticket();
        if(!readback||!ticket||!ticket->matches_project(*readback.value())||
           !ticket->matches_project(*opened_)) {
            previewController_->set_private_m12_product_preview_ticket(
                std::make_shared<const l3_automatch::m12_frozen::M12ImmutableProductPreviewTicket>());
            publish_error(core::Error{core::ErrorCode::InvalidState,
                "MANUAL_MATCH_REOPEN_READBACK_MISMATCH"});
            return false;
        }
        statusText_=QStringLiteral("Project reopened: MANUAL TRANSFER / NOT_VERIFIED.");
    } else if(linkedRequested) {
        // This is a REAL owner projection after Source, Gold, MANUAL and
        // the immutable REF replay ticket were installed. Reopening a
        // persisted MATERIALIZED plan creates NO NEW receipt.
        const auto readback=current_snapshot(
            QString::fromStdString(persistedName));
        if(!readback||
           !l3_automatch::m12_frozen::m12_exact_project_snapshot_equal(
               *readback.value(),*opened_)||
           !previewController_||
           !previewController_->has_private_m12_product_preview_ticket()) {
            m12ExactReplayReadback_.reset();
            previewController_->set_private_m12_product_preview_ticket(
                std::make_shared<const l3_automatch::m12_frozen::
                    M12ImmutableProductPreviewTicket>());
            statusText_=QStringLiteral(
                "REF_LINKED reopen quarantined: Product readback mismatch.");
            publish_error(core::Error{core::ErrorCode::InvalidState,
                "L3_M12_PROJECT_OPEN_REF_LINKED_READBACK_MISMATCH"});
            return false;
        }
        m12ExactReplayReadback_=std::move(*readback.value());
        statusText_=QStringLiteral(
            "Project reopened: REF_LINKED MATERIALIZED / NOT_VERIFIED.");
    } else {
        statusText_ = degraded_ ?QStringLiteral(
            "Project opened in degraded mode; unsupported processing is not active.")
            :QStringLiteral("Project opened.");
    }
    if(reopen)statusText_=QStringLiteral("AutoHeal reopened (native development; saving disabled).");
    rpReopenQuarantined_=false;
    autoMatchAmounts_=std::move(*amountChoice.value());
    ++m12ProductOwnershipEpoch_;
    emit autoMatchAmountsChanged();
    emit autoMatchAmountsRestored();
    clear_error();
    return true;
}

core::Result<std::shared_ptr<const l3_automatch::canonical::CleanSessionCheckpoint>>
ProjectSessionViewModel::capture_private_canonical_clean_checkpoint(
    const l3_automatch::canonical::CleanApplyTransaction& transaction,
    const l3_automatch::m10_frozen::P2NativeProductWorkerScope& owners)
{
    namespace canonical=l3_automatch::canonical;
    using R=core::Result<std::shared_ptr<const canonical::CleanSessionCheckpoint>>;
    const auto fail=[](const char* code){return R::failure(core::Error{core::ErrorCode::InvalidState,code});};
    // Refuse to allocate project/resource IDs as a side effect of a
    // checkpoint; the ordinary search-baseline owner already owns them.
    if(QThread::currentThread()!=thread()||m18ProjectOperationActive_||
       isCommittingProjectOpen_||degraded_||(opened_&&!sessionChainMaterialized_)||
       !m18ProjectOpenBatchBegin_||!m18ProjectSaveBatchBegin_||
       !m18CanonicalEpochProbe_||
       !projectId_||!sourceId_||!referenceId_||!goldId_||
       !source_||!source_->source_resource()||!gold_||!gold_->gold_resource()||
       !region_||(region_->region()&&!regionId_)||
       (referenceRegion_&&referenceRegion_->region()&&!referenceRegionId_)||
       !masteringChainState_||!previewController_||!playback_)
        return fail("L3_CANONICAL_CHECKPOINT_NO_CURRENT_OWNER");
    M18ScopedProjectOperation operation{&m18ProjectOperationActive_};
    // SaveAs would advance the physical epoch and invalidate this
    // candidate. A nonpublishing checkpoint must leave it untouched.
    const auto physicalEpoch=owners.current_owner.m18_owner_epoch;
    if(!m18CanonicalEpochProbe_(physicalEpoch))
        return fail("L3_CANONICAL_CHECKPOINT_PHYSICAL_EPOCH_STALE");
    const auto& provider=previewController_->snapshot_provider();
    if(!provider||provider()!=owners.current_prepared||
       previewController_->private_m12_product_preview_ticket()||manualTransferHistory_||
       m12RetiredReplayIdentity_)
        return fail("L3_CANONICAL_CHECKPOINT_LEGACY_OR_PREPARED_OWNER");
    const auto epoch=m12ProductOwnershipEpoch_;
    const auto transport=playback_->playback_snapshot();
    if(!transport)return fail("L3_CANONICAL_CHECKPOINT_TRANSPORT_UNAVAILABLE");
    const auto stem=QString::fromStdString(transaction.project().prior().document().displayName);
    const auto live=current_snapshot(stem);
    if(!live||live.value()->document().projectId!=*projectId_||
       live.value()->document().sourceResourceId!=*sourceId_||
       live.value()->document().references.activeReferenceId!=referenceId_)
        return fail("L3_CANONICAL_CHECKPOINT_PROJECT_STALE");
    const auto& preview=transaction.typed().graphs().preview();
    if(preview.uses_instance_graph()&&(!adapterModel_||!adapterModel_->supports_expanded_ordinary_editors(
        transaction.typed().staged_ordinary(),previewController_)))
        return fail("L3_CANONICAL_CHECKPOINT_EXPANDED_EDITOR_UNAVAILABLE");
    if(!canonical::product_delta_permitted(preview.rollback_ordinary(),preview.ordinary(),transaction.permissions()))
        return fail("L3_CANONICAL_CHECKPOINT_DSP_DELTA_NOT_PERMITTED");
    const auto& linked=preview.legacy().previous;
    if(!linked.instances().empty())return fail("L3_CANONICAL_CHECKPOINT_NONEMPTY_LINKED");
    auto checkpoint=canonical::CleanSessionCheckpoint::capture(transaction,*live.value(),
        *masteringChainState_,linked,{},owners,epoch,*transport.value());
    const auto readback=current_snapshot(stem);
    const auto secondTransport=playback_->playback_snapshot();
    if(!checkpoint||!readback||!secondTransport||provider()!=owners.current_prepared||
       !m18CanonicalEpochProbe_(physicalEpoch)||
       previewController_->private_m12_product_preview_ticket()||
       !checkpoint->matches(*readback.value(),*masteringChainState_,linked,{},owners,
           m12ProductOwnershipEpoch_,*secondTransport.value()))
        return fail("L3_CANONICAL_CHECKPOINT_STALE_OR_TRANSPORT_ACTIVE");
    // No mutation lease acquired, no DSP mutation and no receipt.
    // Future publication must acquire an epoch-bound exclusive lease.
    return R::success(std::make_shared<const canonical::CleanSessionCheckpoint>(std::move(*checkpoint)));
}

core::Status ProjectSessionViewModel::apply_private_canonical_clean_for_qualification(
    const l3_automatch::canonical::CleanApplyRequest& request)
{
    namespace canonical=l3_automatch::canonical;
    const auto fail=[](const char* code){return core::Status::failure(core::Error{core::ErrorCode::InvalidState,code});};
    if(!request.explicitly_confirmed||QThread::currentThread()!=thread()||
       m18ProjectOperationActive_||isCommittingProjectOpen_||degraded_||
       !m18CanonicalEpochProbe_||!masteringChainState_||!previewController_||!playback_||
       m12ProductOwnershipEpoch_==(std::numeric_limits<std::uint64_t>::max)()||
       !m12UndoHistory_.empty()||!m12RedoHistory_.empty()||manualTransferHistory_)
        return fail("L3_CANONICAL_APPLY_NO_EXPLICIT_CLEAN_OWNER");
    const auto& checkpoint=request.checkpoint;
    const auto& transaction=checkpoint.transaction();
    const auto& preview=transaction.typed().graphs().preview();
    if(!canonical::product_delta_permitted(preview.rollback_ordinary(),preview.ordinary(),request.permissions))
        return fail("L3_CANONICAL_APPLY_DSP_DELTA_NOT_PERMITTED");
    const auto& linked=preview.legacy().previous;
    const auto& afterLinked=transaction.typed().graphs().preview().legacy().proposed;
    const auto epoch=request.owners.current_owner.m18_owner_epoch;
    // The read-only checkpoint validates all actual owner dependencies
    // and may be repeated without consuming the physical mutation epoch.
    const auto fresh=capture_private_canonical_clean_checkpoint(transaction,request.owners);
    if(!fresh||!m18CanonicalEpochProbe_(epoch))
        return fail("L3_CANONICAL_APPLY_PREFLIGHT_STALE");
    auto cursor=canonical::CleanHistoryCursor::begin(transaction);
    if(!cursor)return fail("L3_CANONICAL_APPLY_HISTORY_STAGE_FAILED");
    auto history=std::make_shared<const canonical::CleanHistoryCursor>(std::move(*cursor));
    auto beforeManual=*masteringChainState_;
    auto afterManual=transaction.typed().staged_ordinary();
    auto beforeOpened=opened_;
    auto afterOpened=transaction.project().proposed();
    const auto beforeMaterialized=sessionChainMaterialized_;
    const auto stem=QString::fromStdString(transaction.project().prior().document().displayName);
    const auto& provider=previewController_->snapshot_provider();
    {
        M18ScopedProjectOperation operation{&m18ProjectOperationActive_};
        // Check the actual physical epoch immediately before the existing
        // exclusive batch acquisition, on the same thread, without signals.
        if(!m18CanonicalEpochProbe_(epoch))
            return fail("L3_CANONICAL_APPLY_PHYSICAL_EPOCH_STALE");
        const auto lease=begin_m18_project_save();
        if(!lease||!*lease.value())return fail("L3_CANONICAL_APPLY_EPOCH_UNAVAILABLE");
        const auto held=*lease.value();
        Q_UNUSED(held);
        const auto live=current_snapshot(stem);
        const auto transport=playback_->playback_snapshot();
        if(!live||!transport||!provider||provider()!=request.owners.current_prepared||
           previewController_->private_m12_product_preview_ticket()||
           !checkpoint.matches(*live.value(),*masteringChainState_,linked,{},request.owners,
               m12ProductOwnershipEpoch_,*transport.value())||
           !transaction.still_current(*live.value(),*masteringChainState_,linked,{},request.owners,
               request.fixed,request.generation,request.amount,request.requested,request.ceiling,request.permissions))
            return fail("L3_CANONICAL_APPLY_RECHECK_FAILED");
        // Both value replacements happen before any visible notification.
        // No individual DSP setter, linked insertion or registry swap.
        masteringChainState_->adopt_chain_after_authorized_project_open(std::move(afterManual));
        opened_.emplace(std::move(afterOpened));
        sessionChainMaterialized_=true;
        const auto readback=current_snapshot(stem);
        const auto afterTransport=playback_->playback_snapshot();
        if(!readback||!afterTransport||*afterTransport.value()!=*transport.value()||
           provider()!=request.owners.current_prepared||
           previewController_->private_m12_product_preview_ticket()||
           !transaction.staged_after_matches(*readback.value(),*masteringChainState_,afterLinked,{})) {
            masteringChainState_->adopt_chain_after_authorized_project_open(std::move(beforeManual));
            opened_=std::move(beforeOpened);
            sessionChainMaterialized_=beforeMaterialized;
            return fail("L3_CANONICAL_APPLY_READBACK_REJECTED_ROLLED_BACK");
        }
        ++m12ProductOwnershipEpoch_;
        canonicalHistory_=std::move(history);
        canonicalHistoryEpoch_=m12ProductOwnershipEpoch_;
        canonicalHistoryPrepared_=request.owners.current_prepared;
    }
    // This private integration-only command does not claim verification.
    // The test must reconcile the physical owner and request an independent
    // real Product preview before comparing the actual published PCM.
    if(adapterModel_)adapterModel_->refreshFromAuthority();
    else {
        if(gainViewModel_)gainViewModel_->refreshFromAuthority();
        if(eqViewModel_)eqViewModel_->refreshFromAuthority();
    }
    statusText_=QStringLiteral("CANONICAL APPLIED / NOT_VERIFIED");
    clear_error();
    return core::Status::success();
}

bool ProjectSessionViewModel::private_canonical_clean_route_available(bool expanded_ordinary) const
{
    namespace canonical=l3_automatch::canonical;
    if(QThread::currentThread()!=thread()||m18ProjectOperationActive_||
       isCommittingProjectOpen_||degraded_||(opened_&&!sessionChainMaterialized_)||
       !m18ProjectOpenBatchBegin_||!m18ProjectSaveBatchBegin_||!m18CanonicalEpochProbe_||
       !masteringChainState_||!previewController_||!playback_||
       !source_||!source_->source_resource()||!gold_||!gold_->gold_resource()||
       !m12UndoHistory_.empty()||!m12RedoHistory_.empty()||
       manualTransferHistory_||m12RetiredReplayIdentity_||
       previewController_->private_m12_product_preview_ticket()||
       previewController_->private_manual_transfer_preview_ticket()||
       (opened_&&opened_->document().referenceMatch!=project::OpaqueJsonValue::empty_object()))
        return false;
    const auto& provider=previewController_->snapshot_provider();
    const auto transport=playback_->playback_snapshot();
    if(!provider||!provider()||!transport||transport.value()->state!=core::PlaybackState::STOPPED)
        return false;
    const auto inventory=canonical::inspect(masteringChainState_->chain(),
        masteringChainState_->execution_bindings());
    // CI133 qualified the protected terminal on the actual owner, including
    // Apply/M13/Undo/Redo/archive. Do not grant the solver P2 edit authority.
    if(inventory.usable())return true;
    // The singleton solver must not see an expanded graph. The explicit
    // ordinary recovery route may use a live expanded graph as new Fixed,
    // including before the first SaveAs. The subsequent leased baseline
    // capture serializes this identity and independently restores it.
    if((!expanded_ordinary&&qEnvironmentVariableIntValue("RGSML_L3_LEGACY_ORDINARY_RECOVERY")!=1)||
       !adapterModel_||masteringChainState_->additional_ordinary_bindings().empty()||
       !adapterModel_->supports_expanded_ordinary_editors(*masteringChainState_,previewController_))return false;
    const auto livePrimary=canonical::ordinary_primary_identity_of(*masteringChainState_);
    if(!canonical::valid_ordinary_primary_identity(livePrimary))return false;
    // A persisted identity must still own all installed primary slots.
    // The existing ordinary identity contract admits filling an absent P2
    // slot through the authorized live editor. The next leased snapshot
    // writes and independently restores that exact identity; no archive
    // is silently repaired, and no existing primary can be substituted.
    if(opened_){
        const auto primary=canonical::read_ordinary_primary_identity(opened_->document().extensions);
        if(!primary||!primary.value()->has_value()||
           !canonical::ordinary_primary_identity_preserved(primary.value()->value(),livePrimary))return false;
    }
    const auto& ids=livePrimary.ids;
    return canonical::capture_additive_baseline(masteringChainState_->registry_snapshot(),
        masteringChainState_->chain(),masteringChainState_->execution_bindings(),
        {ids.gain,ids.eq,ids.dynamic_eq,ids.transient,ids.compressor,ids.stereo,ids.p2},ids.native_mbeq).has_value();
}

bool ProjectSessionViewModel::can_change_private_canonical_history(bool redo,std::uint64_t physicalEpoch) const
{
    if(QThread::currentThread()!=thread()||m18ProjectOperationActive_||
       isCommittingProjectOpen_||degraded_||!opened_||!sessionChainMaterialized_||
       !m18ProjectOpenBatchBegin_||!m18ProjectSaveBatchBegin_||
       !physicalEpoch||!m18CanonicalEpochProbe_||!m18CanonicalEpochProbe_(physicalEpoch)||
       !masteringChainState_||!previewController_||!playback_||
       !canonicalHistory_||!canonicalHistoryPrepared_||
       canonicalHistoryEpoch_!=m12ProductOwnershipEpoch_||
       m12ProductOwnershipEpoch_==(std::numeric_limits<std::uint64_t>::max)()||
       redo==canonicalHistory_->applied()||manualTransferHistory_||
       previewController_->private_m12_product_preview_ticket()||
       previewController_->private_manual_transfer_preview_ticket()||
       !m12UndoHistory_.empty()||!m12RedoHistory_.empty())return false;
    const auto& provider=previewController_->snapshot_provider();
    const auto transport=playback_->playback_snapshot();
    return provider&&provider()==canonicalHistoryPrepared_&&transport&&
        transport.value()->state==core::PlaybackState::STOPPED&&
        canonicalHistory_->matches(*opened_,*masteringChainState_,canonicalHistory_->linked_graph(),{});
}

core::Status ProjectSessionViewModel::change_private_canonical_history_for_qualification(
    bool redo,std::uint64_t physicalEpoch)
{
    namespace canonical=l3_automatch::canonical;
    const auto fail=[](const char* code){return core::Status::failure(core::Error{core::ErrorCode::InvalidState,code});};
    if(!can_change_private_canonical_history(redo,physicalEpoch))
        return fail("L3_CANONICAL_HISTORY_NO_CURRENT_OWNER");
    const auto history=canonicalHistory_;
    const auto& provider=previewController_->snapshot_provider();
    if(!provider||provider()!=canonicalHistoryPrepared_)
        return fail("L3_CANONICAL_HISTORY_PREPARED_CHANGED");
    const auto stem=QString::fromStdString(history->snapshot().document().displayName);
    const auto initialTransport=playback_->playback_snapshot();
    if(!initialTransport||initialTransport.value()->state!=core::PlaybackState::STOPPED)
        return fail("L3_CANONICAL_HISTORY_TRANSPORT_ACTIVE");
    {
        M18ScopedProjectOperation operation{&m18ProjectOperationActive_};
        if(!m18CanonicalEpochProbe_(physicalEpoch))
            return fail("L3_CANONICAL_HISTORY_PHYSICAL_EPOCH_STALE");
        const auto lease=begin_m18_project_save();
        if(!lease||!*lease.value())return fail("L3_CANONICAL_HISTORY_EPOCH_UNAVAILABLE");
        const auto held=*lease.value();
        Q_UNUSED(held);
        const auto live=current_snapshot(stem);
        const auto transport=playback_->playback_snapshot();
        if(!live||!transport||*transport.value()!=*initialTransport.value()||
           provider()!=canonicalHistoryPrepared_||
           canonicalHistoryEpoch_!=m12ProductOwnershipEpoch_||canonicalHistory_!=history||
           !history->matches(*live.value(),*masteringChainState_,history->linked_graph(),{}))
            return fail("L3_CANONICAL_HISTORY_EXACT_BEFORE_STALE");
        auto staged=history->step(redo,*live.value(),*masteringChainState_,history->linked_graph(),{});
        if(!staged)return fail("L3_CANONICAL_HISTORY_STAGE_FAILED");
        auto next=std::make_shared<const canonical::CleanHistoryCursor>(std::move(*staged));
        auto beforeManual=*masteringChainState_;
        auto afterManual=next->ordinary();
        auto beforeOpened=opened_;
        auto afterOpened=next->snapshot();
        masteringChainState_->adopt_chain_after_authorized_project_open(std::move(afterManual));
        opened_.emplace(std::move(afterOpened));
        const auto readback=current_snapshot(stem);
        const auto afterTransport=playback_->playback_snapshot();
        if(!readback||!afterTransport||*afterTransport.value()!=*transport.value()||
           provider()!=canonicalHistoryPrepared_||
           previewController_->private_m12_product_preview_ticket()||
           !next->matches(*readback.value(),*masteringChainState_,next->linked_graph(),{})) {
            masteringChainState_->adopt_chain_after_authorized_project_open(std::move(beforeManual));
            opened_=std::move(beforeOpened);
            return fail("L3_CANONICAL_HISTORY_READBACK_ROLLED_BACK");
        }
        ++m12ProductOwnershipEpoch_;
        canonicalHistory_=std::move(next);
        canonicalHistoryEpoch_=m12ProductOwnershipEpoch_;
    }
    if(adapterModel_)adapterModel_->refreshFromAuthority();
    else {
        if(gainViewModel_)gainViewModel_->refreshFromAuthority();
        if(eqViewModel_)eqViewModel_->refreshFromAuthority();
    }
    statusText_=redo?QStringLiteral("CANONICAL REDO / NOT_VERIFIED"):
        QStringLiteral("CANONICAL UNDO / NOT_VERIFIED");
    clear_error();
    return core::Status::success();
}

core::Result<project::ProjectSnapshot>
ProjectSessionViewModel::capture_private_m12_search_baseline(bool require_owned_replacement)
{
    using R=core::Result<project::ProjectSnapshot>;
    const auto fail=[](const char* code){
        return R::failure(core::Error{core::ErrorCode::InvalidState,code});
    };
    if(QThread::currentThread()!=thread()||m18ProjectOperationActive_||
       isCommittingProjectOpen_||degraded_||
       !m18ProjectOpenBatchBegin_||!m18ProjectSaveBatchBegin_||
       (opened_&&!sessionChainMaterialized_)||
       !masteringChainState_||!previewController_||
       !source_||!source_->source_resource()||!gold_||!gold_->gold_resource())
        return fail("L3_M12_BASELINE_NO_CURRENT_PRODUCT_OWNER");
    M18ScopedProjectOperation operation{&m18ProjectOperationActive_};
    const auto lease=begin_m18_project_save();
    if(!lease||!*lease.value())return fail("L3_M12_BASELINE_EPOCH_UNAVAILABLE");
    const auto heldLease=*lease.value();
    Q_UNUSED(heldLease);
    auto stem=opened_?QString::fromStdString(opened_->document().displayName):
        QFileInfo(source_->display_name()).completeBaseName();
    if(stem.isEmpty())stem=QStringLiteral("Untitled");
    auto live=current_snapshot(stem);
    if(!live||!require_owned_replacement)return live;
    namespace m=l3_automatch::m12_frozen;
    const auto linked=m::assess_current_product_ref_linked_open_safety(live.value()->document());
    if(linked==m::ProjectOpenLinkedSafety::ordinary_project_without_ref_linked)return live;
    // Exact live receipt OR an independently rehydrated Project readback
    // can be replaced. Reopen alone never creates a new receipt or history.
    const auto ticket=previewController_->private_m12_product_preview_ticket();
    const bool currentReceipt=!m12UndoHistory_.empty()&&m12UndoHistory_.back().receipt&&
        m12UndoHistory_.back().afterTicket==ticket&&
        m::m12_exact_project_snapshot_equal(m12UndoHistory_.back().after,*live.value());
    const bool exactReopen=m12UndoHistory_.empty()&&m12ExactReplayReadback_&&
        m::m12_exact_project_snapshot_equal(*m12ExactReplayReadback_,*live.value());
    if(opened_&&ticket&&ticket->replay&&(currentReceipt||exactReopen)&&
       m::m12_exact_project_snapshot_equal(*opened_,*live.value())&&
       m::m12_reopened_persisted_replay_matches_exact_ticket(live.value()->document(),*ticket->replay))
        return live;
    // Dependency replacement is not controller retirement. Under the
    // same physical M18 owner lease preserve the previous exact graph
    // as suspended/STALE, then admit a NEW search against the new Fixed.
    const auto retired=ticket&&ticket->replay?ticket->replay:m12RetiredReplayIdentity_;
    const auto& provider=previewController_->snapshot_provider();
    const auto prepared=provider?provider():nullptr;
    if(!opened_||!retired||!prepared)
        return fail("L3_M12_BASELINE_PRIOR_OWNER_NOT_CURRENT");
    auto rebound=m::prepare_m12_stale_rebind(*opened_,*live.value(),*retired,
        *masteringChainState_,prepared);
    if(!rebound)return R::failure(*rebound.error());
    const auto previous=*opened_;
    const auto& newTicket=rebound.value()->ticket;
    opened_.emplace(rebound.value()->suspended);
    previewController_->set_private_m12_product_preview_ticket(newTicket);
    auto readback=current_snapshot(stem);
    if(!readback||!m::m12_exact_project_snapshot_equal(*readback.value(),*opened_)||
       previewController_->private_m12_product_preview_ticket()!=newTicket||
       !provider||provider()!=prepared||
       masteringChainState_->chain().revision()!=newTicket->exact_manual_chain_revision||
       masteringChainState_->execution_bindings()!=newTicket->exact_manual_bindings) {
        opened_.emplace(previous);
        previewController_->set_private_m12_product_preview_ticket(ticket);
        return fail("L3_M12_STALE_REBIND_READBACK_ROLLED_BACK");
    }
    m12UndoHistory_.clear();m12RedoHistory_.clear();
    m12RetiredReplayIdentity_.reset();
    m12ExactReplayReadback_.emplace(*readback.value());
    ++m12ProductOwnershipEpoch_;
    statusText_=QStringLiteral("STALE MATCH / SUSPENDED");
    clear_error();
    return readback;
}

core::Result<l3_automatch::m12_frozen::M12ProductMaterializationReceipt>
ProjectSessionViewModel::apply_private_m12_current_native_search(
    const l3_automatch::NativeAutoMatchWorkerResult& worker,
    const l3_automatch::m12_frozen::AcceptedPlanAndOwner& accepted,
    const l3_automatch::m10_frozen::P2NativeProductWorkerScope& owners,
    const std::string& exactGeneration,
    const project::ProjectSnapshot& preSearchProject,
    core::Uuid linkedChainId,
    const l3_automatch::m12_frozen::M12ProjectTransactionExpected& expected)
{
    namespace m=l3_automatch::m12_frozen;
    using R=core::Result<m::M12ProductMaterializationReceipt>;
    if(QThread::currentThread()!=thread()||m18ProjectOperationActive_||
       isCommittingProjectOpen_||degraded_||
       !gold_||gold_->selection_revision()!=owners.current_owner.reference_selection_revision)
        return R::failure(core::Error{core::ErrorCode::InvalidState,
            "L3_M12_PRODUCT_SEARCH_HANDOFF_STALE"});
    auto draft=m::prepare_current_native_search_transaction(worker,accepted,owners,
        exactGeneration,preSearchProject,linkedChainId,expected);
    if(!draft)return R::failure(*draft.error());
    // Existing M12 exclusively leases, rechecks the real current Project
    // and PREPARED owner, publishes atomically, then independently reads back.
    return apply_private_m12_materialization(*draft.value(),
        owners.frozen_registry,owners.current_prepared);
}

core::Result<l3_automatch::m12_frozen::M12ProductMaterializationReceipt>
ProjectSessionViewModel::apply_private_m12_materialization(
    const l3_automatch::m12_frozen::M12PreparedProjectTransaction& draft,
    std::shared_ptr<const dsp::ModuleRegistry> executionRegistry,
    std::shared_ptr<const render::RenderResult> preparedOwner)
{
    namespace m=l3_automatch::m12_frozen;
    using R=core::Result<m::M12ProductMaterializationReceipt>;
    const auto fail=[](const char* code) {
        return R::failure(core::Error{core::ErrorCode::InvalidState,code});
    };
    // A caller-held "accepted" boolean is never an exclusive epoch.
    // Reuse the already installed real Product Open+Save single-writer
    // fanout. No physical lease => no model publication, no receipt.
    if(QThread::currentThread()!=thread()||
       m18ProjectOperationActive_||isCommittingProjectOpen_||
       !m18ProjectOpenBatchBegin_||!m18ProjectSaveBatchBegin_||
       degraded_||(opened_&&!sessionChainMaterialized_)||
       !draft.exact_precommit_project||
       !previewController_||!masteringChainState_||
       !source_||!source_->source_resource()||
       !gold_||!gold_->gold_resource()||
       !projectId_||!sourceId_||!referenceId_||
       !executionRegistry||!preparedOwner)
        return fail("L3_M12_PRODUCT_COMMIT_NO_EXCLUSIVE_CURRENT_OWNER");
    M18ScopedProjectOperation operation{&m18ProjectOperationActive_};
    const auto lease=begin_m18_project_save();
    if(!lease||!*lease.value())
        return fail("L3_M12_PRODUCT_COMMIT_EPOCH_UNAVAILABLE");
    // The physical Product M18 lease must stay alive through actual
    // memory installation, fresh readback, receipt and history adoption.
    const auto heldLease=*lease.value();
    Q_UNUSED(heldLease);
    const auto stem=QString::fromStdString(
        draft.exact_precommit_project->document().displayName);
    auto live=current_snapshot(stem);
    if(!live||
       live.value()->document().projectId!=*projectId_||
       live.value()->document().sourceResourceId!=*sourceId_||
       live.value()->document().references.activeReferenceId!=referenceId_||
       !draft.matches_exact_precommit(*live.value()))
        return fail("L3_M12_PRODUCT_COMMIT_PRECOMMIT_PROJECT_STALE");
    const auto& snapshotProvider=previewController_->snapshot_provider();
    if(!snapshotProvider||snapshotProvider()!=preparedOwner)
        return fail("L3_M12_PRODUCT_COMMIT_PREPARED_OWNER_CHANGED");
    const auto beforeTicket=
        previewController_->private_m12_product_preview_ticket();
    const bool beforeHasLinked=m::assess_current_product_ref_linked_open_safety(
        live.value()->document())!=
        m::ProjectOpenLinkedSafety::ordinary_project_without_ref_linked;
    if(beforeHasLinked) {
        // Existing live receipt or exact independently rehydrated replay;
        // arbitrary imported/foreign or modified REF graphs still fail.
        const bool currentReceipt=!m12UndoHistory_.empty()&&m12UndoHistory_.back().receipt&&
            m12UndoHistory_.back().afterTicket==beforeTicket&&
            m::m12_exact_project_snapshot_equal(m12UndoHistory_.back().after,*live.value());
        const bool exactReopen=m12UndoHistory_.empty()&&m12ExactReplayReadback_&&
            m::m12_exact_project_snapshot_equal(*m12ExactReplayReadback_,*live.value());
        if(!opened_||!m::m12_exact_project_snapshot_equal(*opened_,*live.value())||
           !beforeTicket||!beforeTicket->replay||
           (!currentReceipt&&!exactReopen)||
           !m::m12_reopened_persisted_replay_matches_exact_ticket(live.value()->document(),*beforeTicket->replay))
            return fail("L3_M12_PRODUCT_COMMIT_PRIOR_OWNER_NOT_CURRENT");
    } else if(beforeTicket)
        return fail("L3_M12_PRODUCT_COMMIT_ORPHANED_PREVIEW_OWNER");
    const auto bindings=masteringChainState_->execution_bindings();
    auto ticket=m::prepare_m12_product_prepublication_preview_ticket(
        *live.value(),draft,std::move(executionRegistry),
        masteringChainState_->chain_id(),masteringChainState_->chain(),
        bindings,preparedOwner,true);
    if(!ticket)return R::failure(*ticket.error());
    auto afterTicket=std::make_shared<const m::M12ImmutableProductPreviewTicket>(
        std::move(*ticket.value()));
    M12MaterializationHistoryEntry entry{
        *live.value(),draft.candidate_not_yet_committed,
        beforeTicket,afterTicket,std::nullopt};
    // Allocate history capacity before the one coherent publication.
    // A failed allocation may never leave half of REF in the Product.
    m12UndoHistory_.reserve(m12UndoHistory_.size()+1U);
    // Recheck the exact owner and source metadata IMMEDIATELY before
    // publication, not merely at the start of the review/preflight.
    auto second=current_snapshot(stem);
    if(!second||!m::m12_exact_project_snapshot_equal(
        *second.value(),entry.before)||
       previewController_->private_m12_product_preview_ticket()!=
           beforeTicket||
       !snapshotProvider||snapshotProvider()!=preparedOwner||
       masteringChainState_->execution_bindings()!=bindings)
        return fail("L3_M12_PRODUCT_COMMIT_RACED_BEFORE_PUBLICATION");

    // Preserve the exact previous in-memory carrier (including absence
    // for an unsaved session) until physical publication/readback passes.
    auto beforeOpened=opened_;
    const bool beforeMaterialized=sessionChainMaterialized_;
    // Atomic Qt owner state: one complete ProjectDocument replaces the
    // previous snapshot. No in-place REF node insertion or manual merge.
    opened_.emplace(entry.after);
    sessionChainMaterialized_=true;
    previewController_->set_private_m12_product_preview_ticket(afterTicket);
    // Read back via the ACTUAL Product projection. Merely inspecting the
    // caller's draft or the preview ticket would be false positive proof.
    auto readback=current_snapshot(stem);
    const auto audited=readback
        ?m::audit_exact_m12_postcommit_project_readback(
            entry.before,draft,*readback.value(),true)
        :m::M12PostCommitReadbackAudit{};
    if(!audited.exact_after_state_observed()||
       previewController_->private_m12_product_preview_ticket()!=
           afterTicket||
       !snapshotProvider||snapshotProvider()!=preparedOwner||
       !m::m12_exact_project_snapshot_equal(
           *opened_,entry.after)) {
        // Readback failure cannot emit a successful materialization.
        // Recover the entire prior Project and its exact preview owner.
        opened_=std::move(beforeOpened);
        sessionChainMaterialized_=beforeMaterialized;
        previewController_->set_private_m12_product_preview_ticket(
            beforeTicket);
        return fail("L3_M12_PRODUCT_COMMIT_READBACK_REJECTED_ROLLED_BACK");
    }
    const auto& adopted=opened_->document();
    if(!adopted.references.activeReferenceId) {
        opened_=std::move(beforeOpened);
        sessionChainMaterialized_=beforeMaterialized;
        previewController_->set_private_m12_product_preview_ticket(
            beforeTicket);
        return fail("L3_M12_PRODUCT_COMMIT_REFERENCE_LOST");
    }
    m::M12ProductMaterializationReceipt receipt{
        adopted.projectId,adopted.sourceResourceId,
        *adopted.references.activeReferenceId,draft.plan_id,
        draft.controller_id,draft.ref_linked_chain_id,
        draft.accepted_plan_checksum};
    entry.receipt.emplace(receipt);
    m12RedoHistory_.clear();
    m12UndoHistory_.push_back(std::move(entry));
    ++m12ProductOwnershipEpoch_;
    statusText_=QStringLiteral("MATERIALIZED / NOT_VERIFIED");
    clear_error();
    return R::success(std::move(receipt));
}

core::Result<l3_automatch::m13_frozen::
    M13ImmutableProductFreshProbeRequest>
ProjectSessionViewModel::capture_private_m13_fresh_postmaterialization_probe(
    double independent_m16_safety_ceiling_db_tp)
{
    namespace m12=l3_automatch::m12_frozen;
    namespace m13=l3_automatch::m13_frozen;
    using R=core::Result<m13::M13ImmutableProductFreshProbeRequest>;
    const auto fail=[](const char* why){
        return R::failure(core::Error{core::ErrorCode::InvalidState,why});
    };
    if(QThread::currentThread()!=thread()||m18ProjectOperationActive_||
       isCommittingProjectOpen_||!m18ProjectOpenBatchBegin_||
       !m18ProjectSaveBatchBegin_||!opened_||
       !previewController_||!masteringChainState_||
       !source_||!source_->source_resource()||
       !gold_||!gold_->gold_resource()||
       !projectId_||!sourceId_||!referenceId_||
       !std::isfinite(independent_m16_safety_ceiling_db_tp))
        return fail("L3_M13_PRODUCT_FRESH_NO_CURRENT_M12_OWNER");
    if(private_m12_match_state()!=M12CurrentMatchState::active)
        return fail("L3_M13_PRODUCT_FRESH_MATCH_NOT_ACTIVE");
    M18ScopedProjectOperation operation{&m18ProjectOperationActive_};
    // A read-only capture must also respect an active M18 worker's
    // physical Project mutation epoch. The lease ends with this method;
    // the numerical worker owns only frozen PCM and DSP snapshots.
    auto lease=begin_m18_project_save();
    if(!lease||!*lease.value())
        return fail("L3_M13_PRODUCT_FRESH_EPOCH_UNAVAILABLE");
    const auto exclusiveOwner=*lease.value();
    Q_UNUSED(exclusiveOwner);
    const auto ticket=
        previewController_->private_m12_product_preview_ticket();
    if(!ticket||!ticket->replay||!ticket->exact_prepared_owner)
        return fail("L3_M13_PRODUCT_FRESH_LINKED_REPLAY_ABSENT");
    const auto receiptFromCurrentSession=
        !m12UndoHistory_.empty()&&
        m12UndoHistory_.back().receipt.has_value()&&
        m12UndoHistory_.back().afterTicket==ticket&&
        m12::m12_exact_project_snapshot_equal(
            *opened_,m12UndoHistory_.back().after);
    const auto reopenedWithExactOwner=
        m12ExactReplayReadback_&&
        m12::m12_exact_project_snapshot_equal(
            *opened_,*m12ExactReplayReadback_);
    if(!receiptFromCurrentSession&&!reopenedWithExactOwner)
        return fail("L3_M13_PRODUCT_FRESH_NO_M12_RECEIPT_OR_REOPEN_PROOF");
    const auto& doc=opened_->document();
    if(doc.projectId!=*projectId_||
       doc.sourceResourceId!=*sourceId_||
       doc.references.activeReferenceId!=referenceId_||
       !m12::m12_reopened_persisted_replay_matches_exact_ticket(
           doc,*ticket->replay))
        return fail("L3_M13_PRODUCT_FRESH_PERSISTED_REF_OWNER_STALE");
    const auto& provider=previewController_->snapshot_provider();
    if(!provider||provider()!=ticket->exact_prepared_owner)
        return fail("L3_M13_PRODUCT_FRESH_PREPARED_OWNER_CHANGED");
    const auto& actualChain=masteringChainState_->chain();
    const auto actualBindings=masteringChainState_->execution_bindings();
    const auto accepted=m12::prepare_m12_immutable_product_preview_ticket(
        ticket->replay,ticket->exact_prepared_owner,
        actualChain,actualBindings);
    if(!accepted||
       accepted.value()->exact_manual_chain_revision!=
           ticket->exact_manual_chain_revision||
       accepted.value()->exact_manual_nodes!=ticket->exact_manual_nodes||
       accepted.value()->exact_manual_bindings!=
           ticket->exact_manual_bindings)
        return fail("L3_M13_PRODUCT_FRESH_PROTECTED_MANUAL_CHANGED");
    const auto stem=QString::fromStdString(doc.displayName);
    const auto live=current_snapshot(stem);
    if(!live||!m12::m12_exact_project_snapshot_equal(
        *live.value(),*opened_)||
       previewController_->private_m12_product_preview_ticket()!=
           ticket||!provider||
       provider()!=ticket->exact_prepared_owner||
       masteringChainState_->execution_bindings()!=actualBindings)
        return fail("L3_M13_PRODUCT_FRESH_EPOCH_RACED");
    return R::success(m13::M13ImmutableProductFreshProbeRequest{
        ticket,independent_m16_safety_ceiling_db_tp,
        m12ProductOwnershipEpoch_});
}

bool ProjectSessionViewModel::private_m13_fresh_probe_still_current(
    const l3_automatch::m13_frozen::
        M13ImmutableProductFreshProbeRequest& completed_request)
{
    namespace m12=l3_automatch::m12_frozen;
    if(QThread::currentThread()!=thread()||m18ProjectOperationActive_||
       isCommittingProjectOpen_||!m18ProjectOpenBatchBegin_||
       !m18ProjectSaveBatchBegin_||!opened_||
       !source_||!source_->source_resource()||
       !gold_||!gold_->gold_resource()||
       !previewController_||!masteringChainState_||
       !std::isfinite(completed_request.ceilingDbTp_)||
       private_m12_match_state()!=M12CurrentMatchState::active)
        return false;
    M18ScopedProjectOperation operation{&m18ProjectOperationActive_};
    const auto lease=begin_m18_project_save();
    if(!lease||!*lease.value())return false;
    const auto held=*lease.value();
    Q_UNUSED(held);
    const auto ticket=previewController_->
        private_m12_product_preview_ticket();
    if(!ticket||ticket!=completed_request.ticket_||
       completed_request.exactProductEpoch_!=
           m12ProductOwnershipEpoch_||
       !ticket->replay||!ticket->exact_prepared_owner)
        return false;
    const auto committedHere=!m12UndoHistory_.empty()&&
        m12UndoHistory_.back().receipt.has_value()&&
        m12UndoHistory_.back().afterTicket==ticket&&
        m12::m12_exact_project_snapshot_equal(
            *opened_,m12UndoHistory_.back().after);
    const auto reopenedCurrent=m12ExactReplayReadback_&&
        m12::m12_exact_project_snapshot_equal(
            *opened_,*m12ExactReplayReadback_);
    if(!committedHere&&!reopenedCurrent)return false;
    const auto& doc=opened_->document();
    if(!projectId_||!sourceId_||!referenceId_||
       doc.projectId!=*projectId_||
       doc.sourceResourceId!=*sourceId_||
       doc.references.activeReferenceId!=referenceId_||
       !m12::m12_reopened_persisted_replay_matches_exact_ticket(
           doc,*ticket->replay))
        return false;
    const auto& provider=previewController_->snapshot_provider();
    const auto& chain=masteringChainState_->chain();
    const auto instances=chain.instances();
    if(!provider||provider()!=ticket->exact_prepared_owner||
       instances.size()!=ticket->exact_manual_nodes.size()||
       chain.revision()!=ticket->exact_manual_chain_revision||
       !std::equal(instances.begin(),instances.end(),
                   ticket->exact_manual_nodes.begin())||
       masteringChainState_->execution_bindings()!=
           ticket->exact_manual_bindings)
        return false;
    const auto stem=QString::fromStdString(doc.displayName);
    auto live=current_snapshot(stem);
    return live&&m12::m12_exact_project_snapshot_equal(
        *live.value(),*opened_)&&
        previewController_->private_m12_product_preview_ticket()==
            ticket&&provider&&provider()==ticket->exact_prepared_owner;
}

l3_automatch::m13_frozen::M13ProvisionalAssessment
ProjectSessionViewModel::assess_private_m13_completed_fresh_worker(
    const l3_automatch::m13_frozen::
        M13ImmutableProductFreshProbeRequest& request,
    const l3_automatch::m13_frozen::M13FreshProductMasterProbe& result,
    const l3_automatch::m13_frozen::M13TwentySevenConformance& native,
    const l3_automatch::m13_frozen::FullM08Comparison& proximity,
    bool independent_reference_and_scopes_current,
    l3_automatch::m13_frozen::MandatoryHardPredicate m11_protected,
    l3_automatch::m13_frozen::MandatoryHardPredicate other_hard_safety)
{
    // Revalidate on the REAL Product owner, after the worker finished.
    // If Undo->Redo reproduces the original PCM, the independent M12
    // publication epoch still marks the worker as STALE (no ABA).
    const bool current=private_m13_fresh_probe_still_current(request);
    return l3_automatch::m13_frozen::
        assess_provisional_m13_product_fresh_evidence(
            request,result,native,proximity,current,
            independent_reference_and_scopes_current,
            m11_protected,other_hard_safety);
}

core::Result<l3_automatch::m13_frozen::
    M13ProvisionalDiagnosticEnvelope>
ProjectSessionViewModel::seal_private_m13_provisional_diagnostic(
    const l3_automatch::m13_frozen::
        M13ImmutableProductFreshProbeRequest& request,
    const l3_automatch::m13_frozen::M13FreshProductMasterProbe& result,
    const l3_automatch::m13_frozen::M13TwentySevenConformance& native,
    const l3_automatch::m13_frozen::FullM08Comparison& proximity,
    bool independent_reference_and_scopes_current,
    l3_automatch::m13_frozen::MandatoryHardPredicate m11_protected,
    l3_automatch::m13_frozen::MandatoryHardPredicate other_hard_safety)
{
    namespace m13=l3_automatch::m13_frozen;
    using R=core::Result<m13::M13ProvisionalDiagnosticEnvelope>;
    if(!private_m13_fresh_probe_still_current(request))
        return R::failure(core::Error{core::ErrorCode::InvalidState,
            "L3_M13_DIAGNOSTIC_NO_CURRENT_PRODUCT_OWNER"});
    // A report may truthfully show analysis or profile UNAVAILABLE.
    // It cannot be issued for an expired M12 Materialization epoch.
    const auto diagnosis=m13::assess_provisional_m13_product_fresh_evidence(
        request,result,native,proximity,true,
        independent_reference_and_scopes_current,
        m11_protected,other_hard_safety);
    if(diagnosis.state==m13::VerificationState::stale)
        return R::failure(core::Error{core::ErrorCode::InvalidState,
            "L3_M13_DIAGNOSTIC_STALE_PRODUCT_OWNER"});
    const auto id=next_id();
    return m13::encode_m13_provisional_diagnostic(
        request,result,diagnosis,id);
}

core::Result<l3_automatch::m13_frozen::M13ProvisionalDiagnosticEnvelope>
ProjectSessionViewModel::seal_private_m13_actual_native_completion(
    const l3_automatch::m13_frozen::M13ActualNativeWorkerCompletion& completion)
{
    namespace m13=l3_automatch::m13_frozen;
    using R=core::Result<m13::M13ProvisionalDiagnosticEnvelope>;
    const auto fail=[](const char* why) {
        return R::failure(core::Error{core::ErrorCode::InvalidState,why});
    };
    const auto& fresh=completion.fresh();
    const auto& request=fresh.executed_request;
    if(!private_m13_fresh_probe_still_current(request))
        return fail("L3_M13_ACTUAL_COMPLETION_STALE_PRODUCT");
    const auto& owner=completion.source_reference_owner();
    const auto& p=source_->source_resource()->reference();
    const auto& g=gold_->gold_resource()->reference();
    if(!owner.populated()||
       owner.source_provider_id!=p.provider_id()||
       owner.source_locator!=p.locator()||
       owner.reference_provider_id!=g.provider_id()||
       owner.reference_locator!=g.locator()||
       owner.reference_selection_revision!=gold_->selection_revision())
        return fail("L3_M13_ACTUAL_COMPLETION_STALE_REFERENCE");
    if(completion.assessment().state==m13::VerificationState::stale)
        return fail("L3_M13_ACTUAL_COMPLETION_STALE_EVIDENCE");
    return m13::encode_m13_provisional_diagnostic(
        request,fresh,completion.assessment(),next_id());
}

core::Status ProjectSessionViewModel::apply_private_m12_fixed_only_match(
    const project::ProjectSnapshot& expected,core::Uuid controller_id,
    core::Uuid linked_id,const std::shared_ptr<const render::RenderResult>& prepared,
    bool suspend_for_zero_amount)
{
    namespace m=l3_automatch::m12_frozen;
    const auto fail=[](const char* code){return core::Status::failure(
        core::Error{core::ErrorCode::InvalidState,code});};
    if(QThread::currentThread()!=thread()||m18ProjectOperationActive_||
       isCommittingProjectOpen_||degraded_||!opened_||!sessionChainMaterialized_||
       !m18ProjectOpenBatchBegin_||!m18ProjectSaveBatchBegin_||
       !previewController_||!masteringChainState_||!prepared)
        return fail("L3_M12_CLEAR_NO_EXCLUSIVE_OWNER");
    M18ScopedProjectOperation operation{&m18ProjectOperationActive_};
    auto lease=begin_m18_project_save();
    if(!lease||!*lease.value())return fail("L3_M12_CLEAR_EPOCH_UNAVAILABLE");
    const auto held=*lease.value();
    Q_UNUSED(held);
    auto live=current_snapshot(QString::fromStdString(expected.document().displayName));
    const auto ticket=previewController_->private_m12_product_preview_ticket();
    const auto& provider=previewController_->snapshot_provider();
    const bool receipt=live&&!m12UndoHistory_.empty()&&m12UndoHistory_.back().receipt&&
        m12UndoHistory_.back().afterTicket==ticket&&
        m::m12_exact_project_snapshot_equal(m12UndoHistory_.back().after,*live.value());
    const bool reopened=live&&m12UndoHistory_.empty()&&m12ExactReplayReadback_&&
        m::m12_exact_project_snapshot_equal(*m12ExactReplayReadback_,*live.value());
    if(!live||!ticket||!ticket->replay||!provider||provider()!=prepared||
       ticket->exact_prepared_owner!=prepared||
       (!receipt&&!reopened)||ticket->replay->controller_id!=controller_id||
       ticket->replay->linked_chain_id!=linked_id||
       !m::m12_exact_project_snapshot_equal(*live.value(),expected)||
       !m::m12_exact_project_snapshot_equal(*opened_,expected)||
       !m::m12_reopened_persisted_replay_matches_exact_ticket(live.value()->document(),*ticket->replay))
        return fail("L3_M12_CLEAR_PRIOR_OWNER_STALE");
    // Stage the complete new owner, then publish through the same exact
    // rollback and history path as explicit positive no-correction.
    std::optional<project::ProjectSnapshot> staged;
    std::shared_ptr<const m::M12ImmutableProductPreviewTicket> afterTicket;
    if(suspend_for_zero_amount) {
        auto draft=m::prepare_m12_owned_controller_suspension(*live.value(),
            controller_id,linked_id,m::ControllerSuspensionCause::amount_zero,true);
        if(!draft)return core::Status::failure(*draft.error());
        staged.emplace(std::move(draft.value()->updated_project_not_committed));
        const auto decoded=m::decode_exact_m12_ref_linked_product_state(
            staged->document(),ticket->replay->registry_owner);
        if(!decoded)return core::Status::failure(*decoded.error());
        const auto bindings=masteringChainState_->execution_bindings();
        auto replay=m::prepare_restored_m12_native_replay_plan(staged->document(),
            *decoded.value(),masteringChainState_->chain_id(),
            masteringChainState_->chain(),bindings,true);
        if(!replay)return core::Status::failure(*replay.error());
        const auto next=m::prepare_m12_immutable_product_preview_ticket(
            std::make_shared<const m::RestoredM12NativeReplayPlan>(std::move(*replay.value())),
            prepared,masteringChainState_->chain(),bindings);
        if(!next)return core::Status::failure(*next.error());
        afterTicket=std::make_shared<const m::M12ImmutableProductPreviewTicket>(*next.value());
        // Never claim a suspended graph has fresh verification or remove
        // a stored DSP as a side effect of Amount zero.
        const auto beforeNodes=ticket->replay->reference_linked.instances();
        const auto afterNodes=afterTicket->replay->reference_linked.instances();
        if(beforeNodes.size()!=afterNodes.size()||
           ticket->replay->reference_bindings!=afterTicket->replay->reference_bindings||
           std::any_of(afterNodes.begin(),afterNodes.end(),[](const auto& node){
               return !node.controller_suspended()||node.active();
           }))
            return fail("L3_M12_SUSPEND_STORED_GRAPH_CHANGED");
    } else {
    auto doc=live.value()->document();
    const auto removed=std::erase_if(doc.chains,[&](const auto& chain){
        return chain.stage=="MASTER"&&chain.segment=="REF_LINKED"&&chain.chainId==linked_id;
    });
    if(removed!=1U)return fail("L3_M12_CLEAR_LINKED_ID_MISMATCH");
    auto metadata=QJsonDocument::fromJson(QByteArray::fromStdString(doc.referenceMatch.canonical_utf8()));
    if(!metadata.isObject())return fail("L3_M12_CLEAR_METADATA_INVALID");
    auto object=metadata.object();
    const auto retained=m::decode_m12_retained_controller(object);
    if(object.contains(QStringLiteral("retainedController"))&&
       (!retained||retained->controller_id!=controller_id||retained->linked_chain_id!=linked_id||
        retained->last_removed_revision>=ticket->replay->reference_linked.revision()))
        return fail("L3_M12_CLEAR_RETAINED_CONTROLLER_CONFLICT");
    object.insert(QStringLiteral("retainedController"),m::encode_m12_retained_controller(
        {controller_id,linked_id,ticket->replay->reference_linked.revision()}));
    object.remove(QStringLiteral("materialization"));
    auto canonical=project::OpaqueJsonValue::parse(QJsonDocument(object).toJson(QJsonDocument::Compact).toStdString());
    if(!canonical)return core::Status::failure(*canonical.error());
    doc.referenceMatch=*canonical.value();
    auto after=project::ProjectSnapshot::create(std::move(doc),
        {live.value()->optional_entries().begin(),live.value()->optional_entries().end()});
    if(!after)return core::Status::failure(*after.error());
    if(m::assess_current_product_ref_linked_open_safety(after.value()->document())!=
       m::ProjectOpenLinkedSafety::ordinary_project_without_ref_linked)
        return fail("L3_M12_CLEAR_FOREIGN_LINKED_CONTENT");
    staged.emplace(std::move(*after.value()));
    }
    M12MaterializationHistoryEntry entry{*live.value(),*staged,ticket,afterTicket,std::nullopt};
    m12UndoHistory_.reserve(m12UndoHistory_.size()+1U);
    const auto bindings=masteringChainState_->execution_bindings();
    opened_.emplace(entry.after);
    previewController_->set_private_m12_product_preview_ticket(afterTicket);
    const auto readback=current_snapshot(QString::fromStdString(expected.document().displayName));
    if(!readback||!m::m12_exact_project_snapshot_equal(*readback.value(),entry.after)||
       previewController_->private_m12_product_preview_ticket()!=afterTicket||provider()!=prepared||
       masteringChainState_->execution_bindings()!=bindings) {
        opened_.emplace(entry.before);
        previewController_->set_private_m12_product_preview_ticket(ticket);
        return fail("L3_M12_CLEAR_READBACK_ROLLED_BACK");
    }
    if(afterTicket) {
        const auto& replay=*afterTicket->replay;
        // A receipt attests actual publication/readback, not a new
        // calculated plan or a VERIFIED result. Suspension retains plan.
        m::M12ProductMaterializationReceipt suspensionReceipt{replay.project_id,replay.source_id,
            replay.reference_id,replay.plan_id,replay.controller_id,replay.linked_chain_id,
            replay.exact_plan_checksum};
        entry.receipt.emplace(std::move(suspensionReceipt));
    }
    m12UndoHistory_.push_back(std::move(entry));
    m12RedoHistory_.clear();
    ++m12ProductOwnershipEpoch_;
    statusText_=suspend_for_zero_amount?QStringLiteral("MATCH SUSPENDED / NOT_VERIFIED"):
        QStringLiteral("NO CORRECTION / MANUAL");
    clear_error();
    return core::Status::success();
}

core::Result<std::shared_ptr<const l3_automatch::ManualMatchTransferCapture>>
ProjectSessionViewModel::capture_private_manual_match_transfer(const core::Uuid& linked_instance)
{
    namespace a=l3_automatch;
    namespace m=a::m12_frozen;
    using R=core::Result<std::shared_ptr<const a::ManualMatchTransferCapture>>;
    const auto fail=[](const char* why){return R::failure(core::Error{core::ErrorCode::InvalidState,why});};
    if(linked_instance.is_nil()||QThread::currentThread()!=thread()||
       m18ProjectOperationActive_||isCommittingProjectOpen_||degraded_||
       !opened_||!sessionChainMaterialized_||!m18ProjectOpenBatchBegin_||
       !m18ProjectSaveBatchBegin_||!previewController_||!masteringChainState_||
       private_m12_match_state()!=M12CurrentMatchState::active)
        return fail("MANUAL_MATCH_TRANSFER_NO_CURRENT_PRODUCT_OWNER");
    M18ScopedProjectOperation operation{&m18ProjectOperationActive_};
    const auto lease=begin_m18_project_save();
    if(!lease||!*lease.value())return fail("MANUAL_MATCH_TRANSFER_EPOCH_UNAVAILABLE");
    const auto held=*lease.value();
    Q_UNUSED(held);
    const auto capturedEpoch=m12ProductOwnershipEpoch_;
    const auto ticket=previewController_->private_m12_product_preview_ticket();
    const auto& provider=previewController_->snapshot_provider();
    const auto registry=masteringChainState_->registry_snapshot();
    if(!ticket||!ticket->replay||!registry||!provider||
       provider()!=ticket->exact_prepared_owner||
       !previewController_->private_m12_linked_editor_owner_matches(*masteringChainState_))
        return fail("MANUAL_MATCH_TRANSFER_PRODUCT_OWNER_STALE");
    const auto live=current_snapshot(QString::fromStdString(opened_->document().displayName));
    const bool receipt=live&&!m12UndoHistory_.empty()&&m12UndoHistory_.back().receipt&&
        m12UndoHistory_.back().afterTicket==ticket&&
        m::m12_exact_project_snapshot_equal(m12UndoHistory_.back().after,*live.value());
    const bool reopened=live&&m12ExactReplayReadback_&&
        m::m12_exact_project_snapshot_equal(*m12ExactReplayReadback_,*live.value());
    if(!live||(!receipt&&!reopened)||
       !m::m12_exact_project_snapshot_equal(*opened_,*live.value()))
        return fail("MANUAL_MATCH_TRANSFER_PROJECT_NOT_CURRENT");
    const auto id=dsp::ModuleInstanceId::from_uuid(linked_instance);
    if(!id)return R::failure(*id.error());
    const auto bindings=masteringChainState_->execution_bindings();
    auto draft=a::prepare_manual_match_transfer(ticket,masteringChainState_->chain(),
        bindings,*registry,*id.value());
    if(!draft)return R::failure(*draft.error());
    auto projectDraft=a::prepare_manual_match_transfer_project(*live.value(),*draft.value());
    if(!projectDraft)return R::failure(*projectDraft.error());
    if(previewController_->private_m12_product_preview_ticket()!=ticket||
       provider()!=ticket->exact_prepared_owner||
       masteringChainState_->execution_bindings()!=bindings||
       masteringChainState_->chain().revision()!=ticket->exact_manual_chain_revision||
       m12ProductOwnershipEpoch_!=capturedEpoch)
        return fail("MANUAL_MATCH_TRANSFER_CAPTURE_RACED");
    return R::success(std::make_shared<const a::ManualMatchTransferCapture>(
        a::ManualMatchTransferCapture{capturedEpoch,
            std::move(*draft.value()),std::move(*projectDraft.value())}));
}

bool ProjectSessionViewModel::private_manual_match_transfer_owner_current(
    const l3_automatch::ManualMatchTransferCapture& capture) const
{
    if(QThread::currentThread()!=thread()||!opened_||!previewController_||
       !masteringChainState_||capture.product_epoch!=m12ProductOwnershipEpoch_||
       !capture.project.matches_before(*opened_))return false;
    const auto& prior=capture.native.exact_prior_owner;
    const auto& provider=previewController_->snapshot_provider();
    const auto nodes=masteringChainState_->instances();
    return prior&&provider&&provider()==prior->exact_prepared_owner&&
       previewController_->private_m12_product_preview_ticket()==prior&&
       previewController_->private_m12_linked_editor_owner_matches(*masteringChainState_)&&
       masteringChainState_->chain().revision()==prior->exact_manual_chain_revision&&
       std::equal(nodes.begin(),nodes.end(),prior->exact_manual_nodes.begin(),prior->exact_manual_nodes.end())&&
       masteringChainState_->execution_bindings()==prior->exact_manual_bindings;
}

bool ProjectSessionViewModel::private_manual_match_transfer_still_current(
    const l3_automatch::ManualMatchTransferCapture& capture)
{
    if(QThread::currentThread()!=thread()||capture.product_epoch!=m12ProductOwnershipEpoch_)
        return false;
    const auto fresh=capture_private_manual_match_transfer(capture.native.linked_instance.uuid());
    if(!fresh)return false;
    const auto& now=**fresh.value();
    return m12ProductOwnershipEpoch_==capture.product_epoch&&
        now.product_epoch==capture.product_epoch&&
        now.native.exact_prior_owner==capture.native.exact_prior_owner&&
        now.project.identity.sha256==capture.project.identity.sha256&&
        now.project.identity.canonical_content==capture.project.identity.canonical_content&&
        now.project.matches_before(capture.project.before)&&
        now.project.matches_after(capture.project.after);
}

core::Result<std::shared_ptr<const l3_automatch::ManualMatchTransferAdoptionDraft>>
ProjectSessionViewModel::prepare_private_manual_match_transfer_adoption(
    std::shared_ptr<const l3_automatch::ManualMatchTransferAudition> audition,
    const l3_automatch::ManualMatchTransferConfirmation& confirmation)
{
    namespace a=l3_automatch;
    using R=core::Result<std::shared_ptr<const a::ManualMatchTransferAdoptionDraft>>;
    const auto fail=[](const char* why){return R::failure(core::Error{
        core::ErrorCode::InvalidState,why});};
    if(!audition||QThread::currentThread()!=thread()||
       !a::manual_match_transfer_confirmation_matches(*audition,confirmation)||
       !private_manual_match_transfer_still_current(audition->capture()))
        return fail("MANUAL_MATCH_ADOPTION_CONFIRMATION_OR_OWNER_STALE");
    if(!opened_||!masteringChainState_||!previewController_)
        return fail("MANUAL_MATCH_ADOPTION_OWNER_ABSENT");
    M18ScopedProjectOperation operation{&m18ProjectOperationActive_};
    const auto lease=begin_m18_project_save();
    if(!lease||!*lease.value())return fail("MANUAL_MATCH_ADOPTION_EPOCH_UNAVAILABLE");
    const auto held=*lease.value();
    Q_UNUSED(held);
    const auto& capture=audition->capture();
    const auto& provider=previewController_->snapshot_provider();
    const auto ticket=capture.native.exact_prior_owner;
    const auto current=[&](){
        return ticket&&provider&&provider()==ticket->exact_prepared_owner&&
            capture.product_epoch==m12ProductOwnershipEpoch_&&
            previewController_->private_m12_product_preview_ticket()==ticket&&
            previewController_->private_m12_linked_editor_owner_matches(*masteringChainState_);
    };
    if(!current())return fail("MANUAL_MATCH_ADOPTION_OWNER_CHANGED");
    auto live=current_snapshot(QString::fromStdString(opened_->document().displayName));
    if(!live||!capture.project.matches_before(*opened_))
        return fail("MANUAL_MATCH_ADOPTION_PROJECT_CHANGED");
    auto draft=a::prepare_manual_match_transfer_adoption(
        *live.value(),*masteringChainState_,audition,confirmation);
    if(!draft)return R::failure(*draft.error());
    if(!current()||masteringChainState_->execution_bindings()!=ticket->exact_manual_bindings)
        return fail("MANUAL_MATCH_ADOPTION_STAGING_RACED");
    return R::success(std::make_shared<const a::ManualMatchTransferAdoptionDraft>(
        std::move(*draft.value())));
}

core::Status ProjectSessionViewModel::apply_private_manual_match_transfer(
    std::shared_ptr<const l3_automatch::ManualMatchTransferAudition> audition,
    const l3_automatch::ManualMatchTransferConfirmation& confirmation)
{
    namespace a=l3_automatch;
    const auto fail=[](const char* why){return core::Status::failure(core::Error{
        core::ErrorCode::InvalidState,why});};
    auto staged=prepare_private_manual_match_transfer_adoption(audition,confirmation);
    if(!staged)return core::Status::failure(*staged.error());
    // A preflight is not a mutation capability. Reacquire and hold the
    // real exclusive lease through both model replacements and readback.
    if(QThread::currentThread()!=thread()||m18ProjectOperationActive_||
       !opened_||!masteringChainState_||!previewController_)
        return fail("MANUAL_MATCH_COMMIT_NO_EXCLUSIVE_OWNER");
    M18ScopedProjectOperation operation{&m18ProjectOperationActive_};
    const auto lease=begin_m18_project_save();
    if(!lease||!*lease.value())return fail("MANUAL_MATCH_COMMIT_EPOCH_UNAVAILABLE");
    const auto held=*lease.value();
    Q_UNUSED(held);
    const auto& capture=audition->capture();
    const auto prior=capture.native.exact_prior_owner;
    const auto& provider=previewController_->snapshot_provider();
    const auto current=[&](){
        return prior&&provider&&provider()==prior->exact_prepared_owner&&
            capture.product_epoch==m12ProductOwnershipEpoch_&&
            previewController_->private_m12_product_preview_ticket()==prior&&
            previewController_->private_m12_linked_editor_owner_matches(*masteringChainState_);
    };
    if(!current()||!capture.project.matches_before(*opened_))
        return fail("MANUAL_MATCH_COMMIT_OWNER_STALE");
    const auto stem=QString::fromStdString(opened_->document().displayName);
    auto live=current_snapshot(stem);
    if(!live)return core::Status::failure(*live.error());
    auto draft=a::prepare_manual_match_transfer_adoption(
        *live.value(),*masteringChainState_,audition,confirmation);
    if(!draft)return core::Status::failure(*draft.error());
    auto candidate=a::ManualMatchTransferPreviewTicket::create(
        std::make_shared<const a::ManualMatchTransferCapture>(capture));
    if(!candidate)return core::Status::failure(*candidate.error());
    auto ticket=std::make_shared<const a::ManualMatchTransferPreviewTicket>(
        std::move(*candidate.value()));
    auto history=std::make_shared<const a::ManualMatchTransferHistory>(
        a::ManualMatchTransferHistory{*masteringChainState_,
            std::move(draft.value()->manual_after),ticket});
    // Prepare all value copies before any live publication.
    auto beforeManual=history->before_manual;
    auto afterManual=history->after_manual;
    auto beforeProject=capture.project.before;
    auto afterProject=capture.project.after;
    auto second=current_snapshot(stem);
    if(!second||!capture.project.matches_before(*second.value())||!current()||
       masteringChainState_->execution_bindings()!=prior->exact_manual_bindings)
        return fail("MANUAL_MATCH_COMMIT_RACED");
    masteringChainState_->adopt_chain_after_authorized_project_open(std::move(afterManual));
    opened_.emplace(std::move(afterProject));
    const bool installed=previewController_->set_private_manual_transfer_preview_ticket(ticket);
    auto readback=current_snapshot(stem);
    if(!installed||!readback||!ticket->matches_project(*readback.value())||
       !previewController_->private_manual_transfer_owner_matches(*masteringChainState_)) {
        masteringChainState_->adopt_chain_after_authorized_project_open(std::move(beforeManual));
        opened_.emplace(std::move(beforeProject));
        previewController_->set_private_m12_product_preview_ticket(prior);
        previewController_->request_preview();
        return fail("MANUAL_MATCH_COMMIT_READBACK_ROLLED_BACK");
    }
    ++m12ProductOwnershipEpoch_;
    manualEditUndo_.clear();
    manualEditRedo_.clear();
    manualTransferHistory_=std::move(history);
    manualTransferHistoryEpoch_=m12ProductOwnershipEpoch_;
    manualTransferHistoryApplied_=true;
    if(adapterModel_)adapterModel_->refreshFromAuthority();
    else {
        if(gainViewModel_)gainViewModel_->refreshFromAuthority();
        if(eqViewModel_)eqViewModel_->refreshFromAuthority();
    }
    previewController_->request_preview();
    statusText_=QStringLiteral("MANUAL TRANSFER / NOT_VERIFIED");
    clear_error();
    return core::Status::success();
}

core::Status ProjectSessionViewModel::apply_private_transferred_manual_parameter_edit(
    const dsp::ModuleInstanceId& instance,const dsp::ModuleParameterPayload& replacement,
    std::optional<bool> userBypass)
{
    namespace a=l3_automatch;
    const auto fail=[](const char* why){return core::Status::failure(core::Error{
        core::ErrorCode::InvalidState,why});};
    if(QThread::currentThread()!=thread()||m18ProjectOperationActive_||
       isCommittingProjectOpen_||degraded_||!opened_||!sessionChainMaterialized_||
       !m18ProjectSaveBatchBegin_||!m18ProjectOpenBatchBegin_||
       !previewController_||!masteringChainState_)
        return fail("MANUAL_FINE_TUNE_NO_CURRENT_PRODUCT");
    const auto old=previewController_->private_manual_transfer_preview_ticket();
    if(!old||!previewController_->private_manual_transfer_owner_matches(*masteringChainState_)||
       !old->matches_project(*opened_))return fail("MANUAL_FINE_TUNE_OWNER_STALE");
    M18ScopedProjectOperation operation{&m18ProjectOperationActive_};
    const auto lease=begin_m18_project_save();
    if(!lease||!*lease.value())return fail("MANUAL_FINE_TUNE_EPOCH_UNAVAILABLE");
    const auto held=*lease.value();
    Q_UNUSED(held);
    const auto stem=QString::fromStdString(opened_->document().displayName);
    const auto live=current_snapshot(stem);
    if(!live)return core::Status::failure(*live.error());
    const auto& provider=previewController_->snapshot_provider();
    const auto epoch=m12ProductOwnershipEpoch_;
    const auto bindings=masteringChainState_->execution_bindings();
    auto draft=a::prepare_transferred_manual_edit_project(
        *old,*live.value(),masteringChainState_->chain(),bindings,
        provider?provider():nullptr,instance,replacement,userBypass);
    if(!draft)return core::Status::failure(*draft.error());
    auto next=a::ManualMatchTransferPreviewTicket::create_edited(
        old->capture_owner(),draft.value()->after);
    if(!next)return core::Status::failure(*next.error());
    auto staged=masteringChainState_->prepare_explicit_manual_preset_state(
        draft.value()->staged.proposed_manual_chain,draft.value()->staged.proposed_bindings);
    if(!staged)return core::Status::failure(*staged.error());
    if(!next.value()->matches_manual(staged.value()->chain(),staged.value()->execution_bindings()))
        return fail("MANUAL_FINE_TUNE_STAGED_GRAPH_MISMATCH");
    auto ticket=std::make_shared<const a::ManualMatchTransferPreviewTicket>(std::move(*next.value()));
    auto beforeManual=*masteringChainState_;
    auto beforeProject=*opened_;
    auto afterProject=draft.value()->after;
    auto history=std::make_shared<const a::TransferredManualEditHistory>(
        a::TransferredManualEditHistory{beforeManual,*staged.value(),old,ticket});
    manualEditUndo_.reserve(manualEditUndo_.size()+1U);
    if(epoch!=m12ProductOwnershipEpoch_||
       previewController_->private_manual_transfer_preview_ticket()!=old||
       !previewController_->private_manual_transfer_owner_matches(*masteringChainState_)||
       !old->matches_project(*opened_))
        return fail("MANUAL_FINE_TUNE_OWNER_RACED");
    masteringChainState_->adopt_chain_after_authorized_project_open(std::move(*staged.value()));
    opened_.emplace(std::move(afterProject));
    const bool installed=previewController_->set_private_manual_transfer_preview_ticket(ticket);
    const auto readback=current_snapshot(stem);
    if(!installed||!readback||!ticket->matches_project(*readback.value())||
       !previewController_->private_manual_transfer_owner_matches(*masteringChainState_)) {
        masteringChainState_->adopt_chain_after_authorized_project_open(std::move(beforeManual));
        opened_.emplace(std::move(beforeProject));
        static_cast<void>(previewController_->set_private_manual_transfer_preview_ticket(old));
        previewController_->request_preview();
        return fail("MANUAL_FINE_TUNE_READBACK_ROLLED_BACK");
    }
    ++m12ProductOwnershipEpoch_;
    manualEditUndo_.push_back(std::move(history));
    manualEditRedo_.clear();
    previewController_->request_preview();
    statusText_=QStringLiteral("MANUAL FINE-TUNE / NOT_VERIFIED");
    clear_error();
    return core::Status::success();
}

bool ProjectSessionViewModel::private_transferred_manual_edit_history_current(bool redo) const
{
    if(QThread::currentThread()!=thread()||m18ProjectOperationActive_||
       isCommittingProjectOpen_||degraded_||!opened_||!sessionChainMaterialized_||
       !m18ProjectSaveBatchBegin_||!m18ProjectOpenBatchBegin_||
       !previewController_||!masteringChainState_)return false;
    const auto& entries=redo?manualEditRedo_:manualEditUndo_;
    if(entries.empty())return false;
    const auto& entry=*entries.back();
    const auto& expected=redo?entry.before_ticket:entry.after_ticket;
    return expected&&previewController_->private_manual_transfer_preview_ticket()==expected&&
        previewController_->private_manual_transfer_owner_matches(*masteringChainState_)&&
        expected->matches_project(*opened_);
}
bool ProjectSessionViewModel::can_undo_private_transferred_manual_edit() const
{return private_transferred_manual_edit_history_current(false);}
bool ProjectSessionViewModel::can_redo_private_transferred_manual_edit() const
{return private_transferred_manual_edit_history_current(true);}
core::Status ProjectSessionViewModel::undo_private_transferred_manual_edit()
{return change_private_transferred_manual_edit_history(false);}
core::Status ProjectSessionViewModel::redo_private_transferred_manual_edit()
{return change_private_transferred_manual_edit_history(true);}
core::Status ProjectSessionViewModel::change_private_transferred_manual_edit_history(bool redo)
{
    const auto fail=[](const char* why){return core::Status::failure(core::Error{
        core::ErrorCode::InvalidState,why});};
    if(!private_transferred_manual_edit_history_current(redo))
        return fail("MANUAL_FINE_TUNE_HISTORY_NOT_CURRENT");
    auto& from=redo?manualEditRedo_:manualEditUndo_;
    auto& to=redo?manualEditUndo_:manualEditRedo_;
    const auto entry=from.back();
    const auto& old=redo?entry->before_ticket:entry->after_ticket;
    const auto& next=redo?entry->after_ticket:entry->before_ticket;
    M18ScopedProjectOperation operation{&m18ProjectOperationActive_};
    const auto lease=begin_m18_project_save();
    if(!lease||!*lease.value())return fail("MANUAL_FINE_TUNE_HISTORY_EPOCH_UNAVAILABLE");
    const auto held=*lease.value();
    Q_UNUSED(held);
    const auto stem=QString::fromStdString(opened_->document().displayName);
    auto live=current_snapshot(stem);
    if(!live||!old->matches_project(*live.value())||!old->matches_project(*opened_)||
       previewController_->private_manual_transfer_preview_ticket()!=old||
       !previewController_->private_manual_transfer_owner_matches(*masteringChainState_))
        return fail("MANUAL_FINE_TUNE_HISTORY_OWNER_STALE");
    auto beforeManual=*masteringChainState_;
    auto beforeProject=*opened_;
    auto afterManual=redo?entry->after_manual:entry->before_manual;
    auto afterProject=next->project_state();
    to.reserve(to.size()+1U);
    if(!next->matches_manual(afterManual.chain(),afterManual.execution_bindings()))
        return fail("MANUAL_FINE_TUNE_HISTORY_GRAPH_MISMATCH");
    masteringChainState_->adopt_chain_after_authorized_project_open(std::move(afterManual));
    opened_.emplace(std::move(afterProject));
    const bool installed=previewController_->set_private_manual_transfer_preview_ticket(next);
    const auto readback=current_snapshot(stem);
    if(!installed||!readback||!next->matches_project(*readback.value())||
       !previewController_->private_manual_transfer_owner_matches(*masteringChainState_)) {
        masteringChainState_->adopt_chain_after_authorized_project_open(std::move(beforeManual));
        opened_.emplace(std::move(beforeProject));
        static_cast<void>(previewController_->set_private_manual_transfer_preview_ticket(old));
        previewController_->request_preview();
        return fail("MANUAL_FINE_TUNE_HISTORY_READBACK_ROLLED_BACK");
    }
    ++m12ProductOwnershipEpoch_;
    if(manualTransferHistory_&&next==manualTransferHistory_->after_ticket)
        manualTransferHistoryEpoch_=m12ProductOwnershipEpoch_;
    from.pop_back();
    to.push_back(entry);
    previewController_->request_preview();
    statusText_=QStringLiteral("MANUAL TRANSFER / NOT_VERIFIED");
    clear_error();
    return core::Status::success();
}

bool ProjectSessionViewModel::private_manual_match_transfer_history_current(bool applied) const
{
    if(QThread::currentThread()!=thread()||m18ProjectOperationActive_||
       isCommittingProjectOpen_||degraded_||!opened_||!sessionChainMaterialized_||
       !m18ProjectSaveBatchBegin_||!m18ProjectOpenBatchBegin_||
       !previewController_||!masteringChainState_||!manualTransferHistory_||
       manualTransferHistoryEpoch_!=m12ProductOwnershipEpoch_||
       manualTransferHistoryApplied_!=applied)return false;
    const auto& history=*manualTransferHistory_;
    const auto& after=history.after_ticket;
    if(!after)return false;
    const auto& capture=after->capture();
    if(applied)
        return previewController_->private_manual_transfer_preview_ticket()==after&&
            previewController_->private_manual_transfer_owner_matches(*masteringChainState_)&&
            after->matches_project(*opened_);
    const auto prior=capture.native.exact_prior_owner;
    const auto& provider=previewController_->snapshot_provider();
    const auto nodes=masteringChainState_->instances();
    return prior&&provider&&provider()==prior->exact_prepared_owner&&
        previewController_->private_m12_product_preview_ticket()==prior&&
        previewController_->private_m12_linked_editor_owner_matches(*masteringChainState_)&&
        capture.project.matches_before(*opened_)&&
        masteringChainState_->chain().revision()==prior->exact_manual_chain_revision&&
        std::equal(nodes.begin(),nodes.end(),prior->exact_manual_nodes.begin(),prior->exact_manual_nodes.end())&&
        masteringChainState_->execution_bindings()==prior->exact_manual_bindings;
}

bool ProjectSessionViewModel::can_undo_private_manual_match_transfer() const
{return private_manual_match_transfer_history_current(true);}

bool ProjectSessionViewModel::can_redo_private_manual_match_transfer() const
{return private_manual_match_transfer_history_current(false);}

core::Status ProjectSessionViewModel::undo_private_manual_match_transfer()
{return change_private_manual_match_transfer_history(false);}

core::Status ProjectSessionViewModel::redo_private_manual_match_transfer()
{return change_private_manual_match_transfer_history(true);}

core::Status ProjectSessionViewModel::change_private_manual_match_transfer_history(bool apply)
{
    namespace a=l3_automatch;
    namespace m=a::m12_frozen;
    const auto fail=[](const char* why){return core::Status::failure(core::Error{
        core::ErrorCode::InvalidState,why});};
    if(!private_manual_match_transfer_history_current(!apply))
        return fail("MANUAL_MATCH_HISTORY_NOT_CURRENT");
    const auto history=manualTransferHistory_;
    M18ScopedProjectOperation operation{&m18ProjectOperationActive_};
    const auto lease=begin_m18_project_save();
    if(!lease||!*lease.value())return fail("MANUAL_MATCH_HISTORY_EPOCH_UNAVAILABLE");
    const auto held=*lease.value();
    Q_UNUSED(held);
    const auto after=history->after_ticket;
    const auto& capture=after->capture();
    const auto prior=capture.native.exact_prior_owner;
    const auto& provider=previewController_->snapshot_provider();
    const auto& beforeSnapshot=apply?capture.project.before:capture.project.after;
    const auto& afterSnapshot=apply?capture.project.after:capture.project.before;
    const auto& beforeState=apply?history->before_manual:history->after_manual;
    const auto& afterState=apply?history->after_manual:history->before_manual;
    const auto matchesState=[&](const MasteringChainState& expected){
        const auto actual=masteringChainState_->instances();
        const auto nodes=expected.instances();
        return masteringChainState_->registry_snapshot()==expected.registry_snapshot()&&
            masteringChainState_->chain_id()==expected.chain_id()&&
            masteringChainState_->chain().revision()==expected.chain().revision()&&
            std::equal(actual.begin(),actual.end(),nodes.begin(),nodes.end())&&
            masteringChainState_->execution_bindings()==expected.execution_bindings();
    };
    const auto ownerMatches=[&](bool transferred){
        return prior&&provider&&provider()==prior->exact_prepared_owner&&
            (transferred
                ?previewController_->private_manual_transfer_preview_ticket()==after&&
                 previewController_->private_manual_transfer_owner_matches(*masteringChainState_)
                :previewController_->private_m12_product_preview_ticket()==prior&&
                 previewController_->private_m12_linked_editor_owner_matches(*masteringChainState_));
    };
    const auto stem=QString::fromStdString(beforeSnapshot.document().displayName);
    auto live=current_snapshot(stem);
    if(!live||!opened_||!m::m12_exact_project_snapshot_equal(*live.value(),beforeSnapshot)||
       !m::m12_exact_project_snapshot_equal(*opened_,beforeSnapshot)||
       !ownerMatches(!apply)||!matchesState(beforeState)||
       manualTransferHistory_!=history||manualTransferHistoryEpoch_!=m12ProductOwnershipEpoch_)
        return fail("MANUAL_MATCH_HISTORY_OWNER_STALE");
    auto rollbackManual=beforeState;
    auto nextManual=afterState;
    auto rollbackProject=beforeSnapshot;
    auto nextProject=afterSnapshot;
    masteringChainState_->adopt_chain_after_authorized_project_open(std::move(nextManual));
    opened_.emplace(std::move(nextProject));
    const auto install=[&](bool transferred){
        if(transferred)return previewController_->set_private_manual_transfer_preview_ticket(after);
        previewController_->set_private_m12_product_preview_ticket(prior);
        return previewController_->private_m12_product_preview_ticket()==prior;
    };
    const bool installed=install(apply);
    auto readback=current_snapshot(stem);
    if(!installed||!readback||!m::m12_exact_project_snapshot_equal(*readback.value(),afterSnapshot)||
       !ownerMatches(apply)||!matchesState(afterState)) {
        masteringChainState_->adopt_chain_after_authorized_project_open(std::move(rollbackManual));
        opened_.emplace(std::move(rollbackProject));
        static_cast<void>(install(!apply));
        previewController_->request_preview();
        return fail("MANUAL_MATCH_HISTORY_READBACK_ROLLED_BACK");
    }
    ++m12ProductOwnershipEpoch_;
    manualTransferHistoryEpoch_=m12ProductOwnershipEpoch_;
    manualTransferHistoryApplied_=apply;
    if(adapterModel_)adapterModel_->refreshFromAuthority();
    else {
        if(gainViewModel_)gainViewModel_->refreshFromAuthority();
        if(eqViewModel_)eqViewModel_->refreshFromAuthority();
    }
    previewController_->request_preview();
    statusText_=apply?QStringLiteral("MANUAL TRANSFER / NOT_VERIFIED"):
        QStringLiteral("MATERIALIZED / NOT_VERIFIED");
    clear_error();
    return core::Status::success();
}

void ProjectSessionViewModel::request_private_m12_audition_refresh()
{
    if(QThread::currentThread()!=thread()||!previewController_||
       !previewController_->has_processed_publisher())return;
    previewController_->request_preview();
}
ProjectSessionViewModel::M12AuditionPublication
ProjectSessionViewModel::private_m12_audition_publication() const
{
    using P=M12AuditionPublication;
    if(QThread::currentThread()!=thread())return P::failed;
    if(!previewController_||!previewController_->has_processed_publisher())return P::not_connected;
    if(previewController_->preview_status()==QStringLiteral("RENDERING"))return P::pending;
    if(previewController_->preview_status()==QStringLiteral("READY")&&
       previewController_->published_preview_matches_current_bindings())return P::ready;
    return P::failed;
}

QString ProjectSessionViewModel::private_m12_audition_publication_detail() const
{
    if(QThread::currentThread()!=thread())return QStringLiteral("WRONG_OWNER_THREAD");
    if(!previewController_||!previewController_->has_processed_publisher())
        return QStringLiteral("PREVIEW_PUBLISHER_NOT_CONNECTED");
    return QStringLiteral("preview=%1; generation=%2; exact_bindings=%3; error=%4")
        .arg(previewController_->preview_status())
        .arg(static_cast<qulonglong>(previewController_->preview_generation()))
        .arg(previewController_->published_preview_matches_current_bindings()?QStringLiteral("yes"):QStringLiteral("no"))
        .arg(previewController_->preview_error());
}

core::Result<project::ProjectSnapshot> ProjectSessionViewModel::capture_private_canonical_current_project(
    const l3_automatch::canonical::ActualProductReadback& readback)
{
    using R=core::Result<project::ProjectSnapshot>;
    const auto& evidenceEpochProbe=m18CanonicalReadbackEpochProbe_?
        m18CanonicalReadbackEpochProbe_:m18CanonicalEpochProbe_;
    const auto fail=[] {return R::failure(core::Error{core::ErrorCode::InvalidState,
        "L3_CANONICAL_ACTUAL_PROJECT_READBACK_STALE"});};
    if(QThread::currentThread()!=thread()||m18ProjectOperationActive_||
       isCommittingProjectOpen_||degraded_||!opened_||!sessionChainMaterialized_||
       !projectId_||!sourceId_||!referenceId_||!goldId_||
       !region_||(region_->region()&&!regionId_)||
       (referenceRegion_&&referenceRegion_->region()&&!referenceRegionId_)||
       !masteringChainState_||!previewController_||
       !canonicalHistory_||!canonicalHistory_->applied()||
       canonicalHistoryEpoch_!=m12ProductOwnershipEpoch_||
       !evidenceEpochProbe||!evidenceEpochProbe(readback.publication_epoch())||
       previewController_->private_m12_product_preview_ticket()||
       previewController_->private_manual_transfer_preview_ticket()||
       !previewController_->snapshot_provider()||
       previewController_->snapshot_provider()()!=canonicalHistoryPrepared_||
       !private_m21_processed_scope_current(readback.actual()))return fail();
    const auto stem=QString::fromStdString(readback.transaction().project().proposed().document().displayName);
    auto snapshot=current_snapshot(stem);
    if(!snapshot||!readback.transaction().staged_after_matches(*snapshot.value(),*masteringChainState_,
        canonicalHistory_->linked_graph(),{})||
        !canonicalHistory_->matches(*snapshot.value(),*masteringChainState_,canonicalHistory_->linked_graph(),{})||
        !evidenceEpochProbe(readback.publication_epoch())||
        !private_m21_processed_scope_current(readback.actual()))return fail();
    return snapshot;
}

bool ProjectSessionViewModel::private_canonical_actual_readback_current(
    const l3_automatch::canonical::ActualProductReadback& readback)
{
    return static_cast<bool>(capture_private_canonical_current_project(readback));
}

bool ProjectSessionViewModel::private_m21_processed_scope_current(
    const std::shared_ptr<const render::RenderResult>& owner) const
{
    if(QThread::currentThread()!=thread()||!owner||!masteringChainState_)return false;
    if(previewController_) {
        const auto linked=previewController_->private_m12_product_preview_ticket();
        const auto transfer=previewController_->private_manual_transfer_preview_ticket();
        // Connected Product always needs exact published ownership,
        // even after a linked ticket is revoked. Only standalone MANUAL
        // fixtures without a preview publisher retain the revision gate.
        if(linked||transfer||previewController_->has_processed_publisher())
            return (!linked||static_cast<bool>(linked->replay))&&
                previewController_->published_preview_is_exact_owner(owner);
    }
    // Preserve the established standalone MANUAL measurement contract.
    // The real app coordinator additionally checks its published owner.
    return owner->chain_revision()==masteringChainState_->chain().revision();
}

QString ProjectSessionViewModel::private_current_linked_pcm_sha256(
    const std::shared_ptr<const render::RenderResult>& owner) const
{
    if(QThread::currentThread()!=thread()||!previewController_)return {};
    return previewController_->published_linked_pcm_sha256(owner);
}

ProjectSessionViewModel::M12CurrentMatchState ProjectSessionViewModel::private_m12_match_state() const
{
    namespace m=l3_automatch::m12_frozen;
    using S=M12CurrentMatchState;
    if(QThread::currentThread()!=thread())return S::stale;
    const auto ticket=previewController_?previewController_->private_m12_product_preview_ticket():nullptr;
    const bool persisted=opened_&&m::assess_current_product_ref_linked_open_safety(opened_->document())!=
        m::ProjectOpenLinkedSafety::ordinary_project_without_ref_linked;
    if(previewController_&&previewController_->private_manual_transfer_preview_ticket())
        return can_save_project()?S::manual_transfer:S::stale;
    if(!persisted&&!ticket)return S::none;
    if(!ticket||!ticket->replay||!persisted||!can_save_project())return S::stale;
    const auto meta=QJsonDocument::fromJson(QByteArray::fromStdString(
        opened_->document().referenceMatch.canonical_utf8()));
    if(!meta.isObject())return S::stale;
    const auto freshness=meta.object().value(QStringLiteral("materialization")).toObject()
        .value(QStringLiteral("freshnessState"));
    if(!freshness.isUndefined()&&freshness.toString()!=QStringLiteral("CURRENT"))return S::stale;
    const auto nodes=ticket->replay->reference_linked.instances();
    return !nodes.empty()&&std::all_of(nodes.begin(),nodes.end(),
        [](const auto& node){return node.controller_suspended();})?S::suspended:S::active;
}

bool ProjectSessionViewModel::can_undo_private_m12_materialization() const
{
    namespace m=l3_automatch::m12_frozen;
    if(QThread::currentThread()!=thread()||m18ProjectOperationActive_||
       isCommittingProjectOpen_||degraded_||!opened_||
       !m18ProjectSaveBatchBegin_||!m18ProjectOpenBatchBegin_||
       !previewController_||!masteringChainState_||m12UndoHistory_.empty())return false;
    const auto& last=m12UndoHistory_.back();
    const auto witness=last.afterTicket?last.afterTicket:last.beforeTicket;
    const auto& provider=previewController_->snapshot_provider();
    const auto& chain=masteringChainState_->chain();
    return witness&&witness->replay&&provider&&provider()==witness->exact_prepared_owner&&
        previewController_->private_m12_product_preview_ticket()==last.afterTicket&&
        m::m12_exact_project_snapshot_equal(*opened_,last.after)&&
        chain.revision()==witness->exact_manual_chain_revision&&
        std::equal(chain.instances().begin(),chain.instances().end(),
            witness->exact_manual_nodes.begin(),witness->exact_manual_nodes.end())&&
        masteringChainState_->execution_bindings()==witness->exact_manual_bindings;
}

bool ProjectSessionViewModel::can_redo_private_m12_materialization() const
{
    namespace m=l3_automatch::m12_frozen;
    if(QThread::currentThread()!=thread()||m18ProjectOperationActive_||
       isCommittingProjectOpen_||degraded_||!opened_||
       !m18ProjectSaveBatchBegin_||!m18ProjectOpenBatchBegin_||
       !previewController_||!masteringChainState_||m12RedoHistory_.empty())return false;
    const auto& next=m12RedoHistory_.back();
    const auto witness=next.afterTicket?next.afterTicket:next.beforeTicket;
    const auto& provider=previewController_->snapshot_provider();
    const auto& chain=masteringChainState_->chain();
    return witness&&witness->replay&&provider&&provider()==witness->exact_prepared_owner&&
        previewController_->private_m12_product_preview_ticket()==next.beforeTicket&&
        m::m12_exact_project_snapshot_equal(*opened_,next.before)&&
        chain.revision()==witness->exact_manual_chain_revision&&
        std::equal(chain.instances().begin(),chain.instances().end(),
            witness->exact_manual_nodes.begin(),witness->exact_manual_nodes.end())&&
        masteringChainState_->execution_bindings()==witness->exact_manual_bindings;
}

bool ProjectSessionViewModel::can_resume_private_m12_suspension() const
{
    namespace m=l3_automatch::m12_frozen;
    if(private_m12_match_state()!=M12CurrentMatchState::suspended||
       !can_undo_private_m12_materialization())return false;
    const auto& entry=m12UndoHistory_.back();
    if(!entry.beforeTicket||!entry.beforeTicket->replay||!entry.afterTicket||
       !entry.afterTicket->replay)return false;
    const auto& prior=*entry.beforeTicket->replay;
    const auto old=prior.reference_linked.instances();
    if(old.empty()||std::none_of(old.begin(),old.end(),
        [](const auto& node){return node.active();}))return false;
    const auto meta=QJsonDocument::fromJson(QByteArray::fromStdString(
        entry.before.document().referenceMatch.canonical_utf8()));
    if(!meta.isObject())return false;
    const auto freshness=meta.object().value(QStringLiteral("materialization")).toObject()
        .value(QStringLiteral("freshnessState"));
    if(!freshness.isUndefined()&&freshness.toString()!=QStringLiteral("CURRENT"))return false;
    const auto suspended=m::prepare_m12_owned_controller_suspension(entry.before,
        prior.controller_id,prior.linked_chain_id,m::ControllerSuspensionCause::amount_zero,true);
    return suspended&&m::m12_exact_project_snapshot_equal(
        suspended.value()->updated_project_not_committed,entry.after);
}
core::Status ProjectSessionViewModel::resume_private_m12_suspension()
{
    // This is precisely Undo of the last accepted state-only suspension,
    // not a new positive Amount or an assertion of fresh M13 evidence.
    if(!can_resume_private_m12_suspension())
        return core::Status::failure(core::Error{core::ErrorCode::InvalidState,
            "L3_M12_RESUME_REQUIRES_EXACT_CURRENT_SUSPENSION_HISTORY"});
    return undo_private_m12_materialization();
}

core::Status ProjectSessionViewModel::undo_private_m12_materialization()
{
    namespace m=l3_automatch::m12_frozen;
    const auto fail=[](const char* why) {
        return core::Status::failure(
            core::Error{core::ErrorCode::InvalidState,why});
    };
    if(!can_undo_private_m12_materialization())
        return fail("L3_M12_UNDO_NO_EXCLUSIVE_OWNER_OR_HISTORY");
    M18ScopedProjectOperation operation{&m18ProjectOperationActive_};
    auto lease=begin_m18_project_save();
    if(!lease||!*lease.value())
        return fail("L3_M12_UNDO_EPOCH_UNAVAILABLE");
    const auto heldLease=*lease.value();
    Q_UNUSED(heldLease);
    const auto& last=m12UndoHistory_.back();
    const auto witness=last.afterTicket?last.afterTicket:last.beforeTicket;
    auto live=current_snapshot(
        QString::fromStdString(last.after.document().displayName));
    const auto& provider=previewController_->snapshot_provider();
    if(!live||!m::m12_exact_project_snapshot_equal(
        *live.value(),last.after)||
       !m::m12_exact_project_snapshot_equal(*opened_,last.after)||
       previewController_->private_m12_product_preview_ticket()!=
           last.afterTicket||
       !witness||!provider||
       provider()!=witness->exact_prepared_owner)
        return fail("L3_M12_UNDO_CURRENT_PRODUCT_STATE_STALE");
    m12RedoHistory_.reserve(m12RedoHistory_.size()+1U);
    // Commit a FULL prior snapshot. A former linked controller's
    // binding is restored only from its exact historical ticket, never
    // inferred from a matching module name/type.
    opened_.emplace(last.before);
    previewController_->set_private_m12_product_preview_ticket(
        last.beforeTicket);
    auto readback=current_snapshot(
        QString::fromStdString(last.before.document().displayName));
    if(!readback||
       previewController_->private_m12_product_preview_ticket()!=
           last.beforeTicket||
       !provider||provider()!=witness->exact_prepared_owner||
       !m::m12_exact_project_snapshot_equal(
           *readback.value(),last.before)) {
        opened_.emplace(last.after);
        previewController_->set_private_m12_product_preview_ticket(
            last.afterTicket);
        return fail("L3_M12_UNDO_READBACK_FAILED_ROLLED_BACK");
    }
    m12RedoHistory_.push_back(std::move(m12UndoHistory_.back()));
    m12UndoHistory_.pop_back();
    ++m12ProductOwnershipEpoch_;
    statusText_=m12RedoHistory_.back().beforeTicket
        ?QStringLiteral("MATERIALIZED / NOT_VERIFIED")
        :QStringLiteral("M12 UNDO / MANUAL");
    clear_error();
    return core::Status::success();
}

core::Status ProjectSessionViewModel::redo_private_m12_materialization()
{
    namespace m=l3_automatch::m12_frozen;
    const auto fail=[](const char* why) {
        return core::Status::failure(
            core::Error{core::ErrorCode::InvalidState,why});
    };
    if(!can_redo_private_m12_materialization())
        return fail("L3_M12_REDO_NO_EXCLUSIVE_OWNER_OR_HISTORY");
    M18ScopedProjectOperation operation{&m18ProjectOperationActive_};
    auto lease=begin_m18_project_save();
    if(!lease||!*lease.value())
        return fail("L3_M12_REDO_EPOCH_UNAVAILABLE");
    const auto heldLease=*lease.value();
    Q_UNUSED(heldLease);
    const auto& next=m12RedoHistory_.back();
    const auto witness=next.afterTicket?next.afterTicket:next.beforeTicket;
    auto live=current_snapshot(
        QString::fromStdString(next.before.document().displayName));
    const auto& provider=previewController_->snapshot_provider();
    if(!live||!m::m12_exact_project_snapshot_equal(
        *live.value(),next.before)||
       !m::m12_exact_project_snapshot_equal(*opened_,next.before)||
       previewController_->private_m12_product_preview_ticket()!=
           next.beforeTicket||
       !witness||!witness->replay||!provider||
       provider()!=witness->exact_prepared_owner)
        return fail("L3_M12_REDO_CURRENT_PRODUCT_STATE_STALE");
    const auto bindings=masteringChainState_->execution_bindings();
    const auto replay=m::prepare_m12_immutable_product_preview_ticket(
        witness->replay,
        witness->exact_prepared_owner,
        masteringChainState_->chain(),bindings);
    if(!replay||
       replay.value()->exact_manual_nodes!=
           witness->exact_manual_nodes||
       replay.value()->exact_manual_bindings!=
           witness->exact_manual_bindings)
        return fail("L3_M12_REDO_MANUAL_OR_PREPARED_OWNER_STALE");
    m12UndoHistory_.reserve(m12UndoHistory_.size()+1U);
    opened_.emplace(next.after);
    previewController_->set_private_m12_product_preview_ticket(
        next.afterTicket);
    auto readback=current_snapshot(
        QString::fromStdString(next.after.document().displayName));
    if(!readback||
       previewController_->private_m12_product_preview_ticket()!=
           next.afterTicket||
       !provider||provider()!=witness->exact_prepared_owner||
       !m::m12_exact_project_snapshot_equal(
           *readback.value(),next.after)) {
        opened_.emplace(next.before);
        previewController_->set_private_m12_product_preview_ticket(
            next.beforeTicket);
        return fail("L3_M12_REDO_READBACK_FAILED_ROLLED_BACK");
    }
    m12UndoHistory_.push_back(std::move(m12RedoHistory_.back()));
    m12RedoHistory_.pop_back();
    ++m12ProductOwnershipEpoch_;
    statusText_=m12UndoHistory_.back().afterTicket
        ?QStringLiteral("MATERIALIZED / NOT_VERIFIED")
        :QStringLiteral("NO CORRECTION / MANUAL");
    clear_error();
    return core::Status::success();
}

void ProjectSessionViewModel::saveProjectAs(const QUrl& selectedFile)
{
    const bool m18Guarded=static_cast<bool>(m18ProjectOpenBatchBegin_
        ||m18ProjectMutationAdmission_||m18ProjectSaveAdmission_
        ||m18ProjectSaveBatchBegin_);
    if(m18Guarded &&QThread::currentThread()!=thread())return;
    if(m18Guarded &&m18ProjectOperationActive_)return;
    M18ScopedProjectOperation singleWriter{
        m18Guarded?&m18ProjectOperationActive_:nullptr};
    Q_UNUSED(singleWriter);
    if(rpReopenQuarantined_||(opened_&&internal::rp_has_nonissuing_prototype(opened_->document()))){
        publish_error(core::Error{core::ErrorCode::UnsupportedOperation,"RP_PROTOTYPE_ARCHIVE_NOT_ISSUING"});
        return;
    }
    if(previewController_&&previewController_->snapshot_provider()){
        const auto prepared=previewController_->snapshot_provider()();
        if(prepared&&prepared->runtime_restore_candidate()){
            publish_error(core::Error{core::ErrorCode::UnsupportedOperation,
                "RP_RUNTIME_RESTORE_REQUIRES_PROJECT_PERSISTENCE"});
            return;
        }
    }
    // The fifth P2 DSP is now serialized by current_snapshot with strict
    // typed algorithm/schema identity, under the existing M18 SaveAs batch.
    // A malformed, absent or incoherent P2 module fails before file creation.
    // M12's calculated REF_LINKED ticket is a distinct audible DSP owner.
    // Until an atomic REF_LINKED Project serializer is installed, writing
    // only MANUAL here would irreversibly misrepresent the sound. Reject
    // BEFORE file creation or any SaveAs epoch/acquisition.
    namespace m=l3_automatch::m12_frozen;
    const auto linkedTicket=previewController_
        ?previewController_->private_m12_product_preview_ticket()
        :nullptr;
    const bool persistedLinked=opened_ &&
        m::assess_current_product_ref_linked_open_safety(
            opened_->document())!=
            m::ProjectOpenLinkedSafety::ordinary_project_without_ref_linked;
    const auto transfer=previewController_
        ?previewController_->private_manual_transfer_preview_ticket():nullptr;
    if(transfer&&(!can_save_project()||linkedTicket)) {
        publish_error(core::Error{core::ErrorCode::InvalidState,
            "MANUAL_MATCH_TRANSFER_SAVE_OWNER_STALE"});
        return;
    }
    const auto* materialized=(!m12UndoHistory_.empty()&&
        m12UndoHistory_.back().receipt.has_value()&&
        m12UndoHistory_.back().afterTicket==linkedTicket&&
        linkedTicket)
        ?&m12UndoHistory_.back():nullptr;
    // An imported Project may have a persisted MATERIALIZED record and
    // a complete rehydrated native REF replay, but it must not be given
    // a fresh receipt or an invented Undo entry by Project Open.
    const bool imported=(opened_&&m12ExactReplayReadback_&&linkedTicket&&
        linkedTicket->replay&&
        m::m12_exact_project_snapshot_equal(
            *opened_,*m12ExactReplayReadback_));
    if(!transfer&&(linkedTicket||persistedLinked)&&
       (!opened_||(!materialized&&!imported)||
        (materialized&&
         !m::m12_exact_project_snapshot_equal(
            *opened_,materialized->after)))) {
        publish_error(core::Error{core::ErrorCode::InvalidState,
            "L3_M12_PROJECT_SAVE_REF_LINKED_SERIALIZER_NOT_YET_INTEGRATED"});
        return;
    }
    if (!selectedFile.isValid() || !selectedFile.isLocalFile() ||
        !selectedFile.toLocalFile().endsWith(QStringLiteral(".rgsml"), Qt::CaseInsensitive)) {
        publish_error(invalid("destination")); return;
    }
    // Before reading even the draft Project snapshot, refuse an M18
    // worker-owned epoch. This also covers an Open-batch-only policy,
    // which otherwise could allow an unguarded Project SaveAs.
    auto saveBatch=begin_m18_project_save();
    if(!saveBatch) {publish_error(*saveBatch.error());return;}
    // The opaque Product lease remains alive across physical output write,
    // checksum/readback and final in-memory Project metadata publication.
    std::shared_ptr<const void> heldSaveBatch=std::move(*saveBatch.value());
    Q_UNUSED(heldSaveBatch);
    const QFileInfo file{selectedFile.toLocalFile()};
    auto snapshot = current_snapshot(file.completeBaseName());
    if (!snapshot) { publish_error(*snapshot.error()); return; }
    if(transfer) {
        if(!masteringChainState_||
           previewController_->private_manual_transfer_preview_ticket()!=transfer||
           !previewController_->private_manual_transfer_owner_matches(*masteringChainState_)||
           !transfer->matches_project(*snapshot.value())) {
            publish_error(core::Error{core::ErrorCode::InvalidState,
                "MANUAL_MATCH_TRANSFER_SAVE_PROJECT_STALE"});
            return;
        }
    } else if(materialized||imported) {
        // The native carrier is already in the Project model. Serialize
        // precisely that graph, never a MANUAL-only stand-in and never a
        // stale REF snapshot after a Source / DSP / parameter edit.
        const auto& provider=previewController_->snapshot_provider();
        const auto& ticket=materialized
            ?*materialized->afterTicket:*linkedTicket;
        const auto& expected=materialized
            ?materialized->after:*m12ExactReplayReadback_;
        const auto currentBindings=masteringChainState_
            ?masteringChainState_->execution_bindings()
            :std::vector<dsp::ModuleExecutionBinding>{};
        if(!m::m12_exact_project_snapshot_equal(
                *snapshot.value(),expected)||
           !provider||provider()!=ticket.exact_prepared_owner||
           !masteringChainState_||
           masteringChainState_->chain().revision()!=
               ticket.exact_manual_chain_revision||
           masteringChainState_->execution_bindings()!=
               ticket.exact_manual_bindings||
           currentBindings!=ticket.exact_manual_bindings||
           !ticket.replay||
           !m::m12_reopened_persisted_replay_matches_exact_ticket(
               snapshot.value()->document(),*ticket.replay)||
           masteringChainState_->chain().instances().size()!=
               ticket.exact_manual_nodes.size()||
           !std::equal(masteringChainState_->chain().instances().begin(),
                       masteringChainState_->chain().instances().end(),
                       ticket.exact_manual_nodes.begin())) {
            publish_error(core::Error{core::ErrorCode::InvalidState,
                "L3_M12_PROJECT_SAVE_CURRENT_REF_LINKED_OWNER_STALE"});
            return;
        }
    }
    // The five knobs are presentation preferences, not processing identity.
    // Overlay only after the strict live processing/receipt gates above.
    // Keep the authoritative in-memory transaction/history snapshot intact;
    // the repository verifies the actual archive including the new preference.
    auto archiveSnapshot=*snapshot.value();
    if(autoMatchAmounts_){
        auto archiveDocument=archiveSnapshot.document();
        auto extensions=l3_automatch::with_project_amounts(archiveDocument.extensions,*autoMatchAmounts_);
        if(!extensions){publish_error(*extensions.error());return;}
        archiveDocument.extensions=std::move(*extensions.value());
        auto updated=project::ProjectSnapshot::create(std::move(archiveDocument),archiveSnapshot.optional_entries());
        if(!updated){publish_error(*updated.error());return;}
        archiveSnapshot=std::move(*updated.value());
    }
    // Like Requested Amounts, dormant P2 is UI preference only. Overlay
    // it after the processing receipt gates. An active terminal retains
    // only its ordinary typed DSP payload. Legacy sessions without the
    // Product slot preserve the existing extension without reinterpreting it.
    if(adapterModel_&&adapterModel_->has_product_p2_slot()){
        auto archiveDocument=archiveSnapshot.document();
        auto extensions=l3_automatch::with_project_p2_draft(
            archiveDocument.extensions,adapterModel_->product_p2_draft_for_save());
        if(!extensions){publish_error(*extensions.error());return;}
        if(archiveDocument.extensions!=*extensions.value()){
            archiveDocument.extensions=std::move(*extensions.value());
            auto updated=project::ProjectSnapshot::create(std::move(archiveDocument),archiveSnapshot.optional_entries());
            if(!updated){publish_error(*updated.error());return;}
            archiveSnapshot=std::move(*updated.value());
        }
    }
    const auto path = selectedFile.toLocalFile().toUtf8().toStdString();
    const auto name = file.fileName().toUtf8().toStdString();
    auto writeRef = platform::windows::WindowsResourceWriter::make_write_reference(path, name);
    if (!writeRef) { publish_error(*writeRef.error()); return; }
    auto writer = platform::windows::WindowsResourceWriter::open_create_new(
        std::move(*writeRef.value()));
    if (!writer) { publish_error(*writer.error()); return; }
    auto result = project::ProjectRepository::save_create_new(archiveSnapshot,
        std::move(*writer.value()), [path, name]() {
            auto ref = platform::windows::WindowsResourceReader::make_read_reference(path, name);
            if (!ref) return core::Result<std::unique_ptr<core::IResourceReader>>::failure(*ref.error());
            auto reader = platform::windows::WindowsResourceReader::open_read_only(
                std::move(*ref.value()));
            if (!reader) return core::Result<std::unique_ptr<core::IResourceReader>>::failure(*reader.error());
            return core::Result<std::unique_ptr<core::IResourceReader>>::success(
                std::move(*reader.value()));
        });
    if (!result) { publish_error(*result.error()); return; }
    const bool wasNewSession = !opened_;
    opened_.emplace(std::move(*snapshot.value()));
    if (wasNewSession || sessionChainMaterialized_) {
        sessionChainMaterialized_ = true;
    }
    clearedRegionId_.reset();
    projectDisplayName_ = QString::fromUtf8(opened_->document().displayName.data(),
        static_cast<qsizetype>(opened_->document().displayName.size()));
    statusText_ = degraded_ ? QStringLiteral("Project saved; unsupported processing remains inactive.") :
        transfer?QStringLiteral("Project saved: MANUAL TRANSFER / NOT_VERIFIED."):
                 QStringLiteral("Project saved and verified.");
    clear_error();
}

void ProjectSessionViewModel::cancelProjectOpen() noexcept {}
void ProjectSessionViewModel::cancelProjectSave() noexcept {}

}  // namespace rgsml::app
