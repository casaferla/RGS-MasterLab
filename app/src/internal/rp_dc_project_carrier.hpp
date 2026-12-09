#pragma once
#include "rp_dc_persistence_recipe.hpp"
#include <rgsml/project/project_snapshot.hpp>
#include <algorithm>

namespace rgsml::app::internal {
// Non-issuing archive prototype using existing descriptor and pipeline
// vocabulary. No registry factory, schema migration or SaveAs admission.
// Explicit prototype marker must never be treated as an applied repair.
class RpDcProjectCarrier final {
public:
    using Recipe=RpDcPersistenceRecipe;
    static constexpr std::string_view type_id="rgsml.dsp.dc-offset";
    [[nodiscard]] static bool has_prototype(const project::ProjectDocument& doc){
        for(const auto& chain:doc.chains)for(const auto& module:chain.modules){
            if(module.typeId!=type_id)continue;
            const auto o=QJsonDocument::fromJson(QByteArray::fromStdString(module.parameters.canonical_utf8()));
            if(o.isObject()&&o.object().contains(QStringLiteral("rpDcPrototype")))return true;
        }
        return false;
    }
    [[nodiscard]] static core::Result<project::ProjectSnapshot> encode_prototype(
        const project::ProjectSnapshot& prior,core::Uuid chainId,core::Uuid instanceId,const Recipe& recipe){
        using Out=core::Result<project::ProjectSnapshot>;
        const auto refuse=[](const char* reason){return Out::failure(core::Error{core::ErrorCode::InvalidArgument,reason});};
        auto doc=prior.document();
        if(chainId.is_nil()||instanceId.is_nil()||doc.sourceResourceId.is_nil()||
           doc.pipeline.repairChainId||doc.pipeline.conditioningChainId||has_prototype(doc)||
           std::any_of(doc.chains.begin(),doc.chains.end(),[](const auto& c){return c.stage=="RESTORE_PREP";}))
            return refuse("RP_DC_ARCHIVE_REPAIR_SLOT_OCCUPIED");
        const auto value=recipe.encode();
        if(!value)return Out::failure(*value.error());
        const auto object=QJsonDocument::fromJson(QByteArray::fromStdString(value.value()->canonical_utf8()));
        if(!object.isObject())return refuse("RP_DC_ARCHIVE_RECIPE");
        QJsonObject wrapper{
            {QStringLiteral("rpDcPrototype"),object.object()},
            {QStringLiteral("sourceResourceId"),QString::fromStdString(doc.sourceResourceId.to_string())}};
        const auto encoded=project::OpaqueJsonValue::parse(QJsonDocument(wrapper).toJson(QJsonDocument::Compact).toStdString());
        if(!encoded)return Out::failure(*encoded.error());
        project::Module module;
        module.instanceId=instanceId;module.typeId=std::string(type_id);
        module.parameters=*encoded.value();
        // Descriptor-only: no new persistent registry algorithm/schema IDs.
        project::Chain chain;
        chain.chainId=chainId;chain.stage="RESTORE_PREP";chain.segment="REPAIR";
        chain.revision=1;chain.modules.push_back(std::move(module));
        doc.pipeline.repairChainId=chainId;
        doc.chains.push_back(std::move(chain));
        return project::ProjectSnapshot::create(std::move(doc),prior.optional_entries());
    }
    [[nodiscard]] static Recipe::R decode_prototype(const project::ProjectDocument& doc){
        const auto refuse=[](const char* reason){return Recipe::R::failure(core::Error{core::ErrorCode::InvalidArgument,reason});};
        if(!doc.pipeline.repairChainId||doc.pipeline.conditioningChainId||doc.sourceResourceId.is_nil())
            return refuse("RP_DC_ARCHIVE_REPAIR_SLOT");
        const project::Chain* repair=nullptr;
        for(const auto& chain:doc.chains){
            if(chain.stage!="RESTORE_PREP"&&chain.chainId!=*doc.pipeline.repairChainId)continue;
            if(repair||chain.chainId!=*doc.pipeline.repairChainId||chain.stage!="RESTORE_PREP"||
               chain.segment!="REPAIR"||chain.revision!=1||chain.modules.size()!=1)
                return refuse("RP_DC_ARCHIVE_CHAIN");
            repair=&chain;
        }
        if(!repair)return refuse("RP_DC_ARCHIVE_CHAIN");
        const auto& module=repair->modules.front();
        if(module.typeId!=type_id||module.instanceId.is_nil()||!module.enabled||
           module.userBypass||module.controllerSuspended||module.domainSuspended||
           module.owner!="USER"||module.provenance!="MANUAL"||module.linkState!="UNLINKED"||
           module.semanticNodeId||module.algorithmVersion||module.parameterSchemaId)
            return refuse("RP_DC_ARCHIVE_MODULE");
        const auto parsed=QJsonDocument::fromJson(QByteArray::fromStdString(module.parameters.canonical_utf8()));
        if(!parsed.isObject())return refuse("RP_DC_ARCHIVE_OBJECT");
        const auto o=parsed.object();
        if(o.size()!=2||o.value(QStringLiteral("sourceResourceId")).toString()!=QString::fromStdString(doc.sourceResourceId.to_string())||
           !o.value(QStringLiteral("rpDcPrototype")).isObject())
            return refuse("RP_DC_ARCHIVE_SOURCE_BINDING");
        const auto opaque=project::OpaqueJsonValue::parse(
            QJsonDocument(o.value(QStringLiteral("rpDcPrototype")).toObject()).toJson(QJsonDocument::Compact).toStdString());
        if(!opaque)return Recipe::R::failure(*opaque.error());
        return Recipe::decode(*opaque.value());
    }
};
} // namespace rgsml::app::internal
