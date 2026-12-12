#pragma once
// Versioned ordinary primary identity carrier. The graph remains the sole
// source of executable DSP payloads. This extension only identifies which
// persisted instances own the historical primary editor slots.
#include "mastering_chain_state.hpp"
#include <rgsml/project/opaque_json_value.hpp>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStringList>
#include <algorithm>

namespace rgsml::app::l3_automatch::canonical {
inline constexpr auto ordinary_primary_key="rgsml.ordinaryPrimaryIds.v1";
struct OrdinaryPrimaryIdentity final {
    core::Uuid chain_id;
    MasteringChainState::OrdinaryPrimaryIds ids;
};
using OrdinaryPrimaryPreference=std::optional<OrdinaryPrimaryIdentity>;

[[nodiscard]] inline bool valid_ordinary_primary_identity(const OrdinaryPrimaryIdentity& item) {
    if(item.chain_id.is_nil()||
       item.ids.dynamic_eq.has_value()!=item.ids.transient.has_value()||
       (item.ids.p2&&!item.ids.stereo))return false;
    std::vector<core::Uuid> ids{item.chain_id};
    const auto remember=[&](const dsp::ModuleInstanceId& id){
        const auto value=id.uuid();
        if(value.is_nil()||std::find(ids.begin(),ids.end(),value)!=ids.end())return false;
        ids.push_back(value);return true;
    };
    if(!remember(item.ids.gain)||!remember(item.ids.eq)||!remember(item.ids.compressor))return false;
    for(const auto& id:{item.ids.dynamic_eq,item.ids.transient,item.ids.stereo,item.ids.p2,item.ids.native_mbeq})
        if(id&&!remember(*id))return false;
    return true;
}

[[nodiscard]] inline core::Result<OrdinaryPrimaryPreference> read_ordinary_primary_identity(
    const project::OpaqueJsonValue& extensions) {
    using R=core::Result<OrdinaryPrimaryPreference>;
    const auto invalid=[](){return R::failure(core::Error{
        core::ErrorCode::InvalidArgument,"ORDINARY_PRIMARY_IDENTITY_INVALID"});};
    const auto doc=QJsonDocument::fromJson(QByteArray::fromStdString(extensions.canonical_utf8()));
    if(!doc.isObject())return invalid();
    const auto key=QString::fromLatin1(ordinary_primary_key);
    if(!doc.object().contains(key))return R::success(std::nullopt);
    const auto entry=doc.object().value(key);
    if(!entry.isObject())return invalid();
    const auto data=entry.toObject();
    const QStringList allowed{QStringLiteral("chainId"),QStringLiteral("gain"),QStringLiteral("eq"),
        QStringLiteral("compressor"),QStringLiteral("dynamicEq"),QStringLiteral("transient"),
        QStringLiteral("stereo"),QStringLiteral("p2"),QStringLiteral("nativeMbeq")};
    for(const auto& name:data.keys())if(!allowed.contains(name))return invalid();
    const auto uuid=[&](const char* name)->std::optional<core::Uuid>{
        const auto v=data.value(QString::fromLatin1(name));
        if(!v.isString())return {};
        const auto parsed=core::Uuid::parse(v.toString().toStdString());
        if(!parsed||parsed.value()->is_nil())return {};
        return *parsed.value();
    };
    const auto instance=[&](const char* name)->std::optional<dsp::ModuleInstanceId>{
        const auto id=uuid(name);if(!id)return {};
        const auto parsed=dsp::ModuleInstanceId::from_uuid(*id);
        return parsed?std::optional<dsp::ModuleInstanceId>(*parsed.value()):std::nullopt;
    };
    const auto chain=uuid("chainId");
    const auto gain=instance("gain"),eq=instance("eq"),compressor=instance("compressor");
    if(!chain||!gain||!eq||!compressor)return invalid();
    const auto dynamic=instance("dynamicEq"),transient=instance("transient"),
        stereo=instance("stereo"),p2=instance("p2"),mbeq=instance("nativeMbeq");
    if((data.contains(QStringLiteral("dynamicEq"))&&!dynamic)||
       (data.contains(QStringLiteral("transient"))&&!transient)||
       (data.contains(QStringLiteral("stereo"))&&!stereo)||
       (data.contains(QStringLiteral("p2"))&&!p2)||
       (data.contains(QStringLiteral("nativeMbeq"))&&!mbeq))return invalid();
    OrdinaryPrimaryIdentity identity{*chain,{*gain,*eq,*compressor,dynamic,transient,stereo,p2,mbeq}};
    if(!valid_ordinary_primary_identity(identity))return invalid();
    return R::success(OrdinaryPrimaryPreference{std::move(identity)});
}

[[nodiscard]] inline core::Result<project::OpaqueJsonValue> with_ordinary_primary_identity(
    const project::OpaqueJsonValue& extensions,const OrdinaryPrimaryPreference& item) {
    using R=core::Result<project::OpaqueJsonValue>;
    const auto prior=read_ordinary_primary_identity(extensions);
    if(!prior)return R::failure(*prior.error()); // never silently repair a damaged identity
    auto data=QJsonDocument::fromJson(QByteArray::fromStdString(extensions.canonical_utf8())).object();
    const auto key=QString::fromLatin1(ordinary_primary_key);
    if(!item)data.remove(key);
    else{
        if(!valid_ordinary_primary_identity(*item))return R::failure(
            core::Error{core::ErrorCode::InvalidArgument,"ORDINARY_PRIMARY_IDENTITY_INVALID"});
        QJsonObject entry;
        const auto add=[&](const char* name,const core::Uuid& value){
            entry.insert(QString::fromLatin1(name),QString::fromStdString(value.to_string()));
        };
        add("chainId",item->chain_id);add("gain",item->ids.gain.uuid());
        add("eq",item->ids.eq.uuid());add("compressor",item->ids.compressor.uuid());
        if(item->ids.dynamic_eq)add("dynamicEq",item->ids.dynamic_eq->uuid());
        if(item->ids.transient)add("transient",item->ids.transient->uuid());
        if(item->ids.stereo)add("stereo",item->ids.stereo->uuid());
        if(item->ids.p2)add("p2",item->ids.p2->uuid());
        if(item->ids.native_mbeq)add("nativeMbeq",item->ids.native_mbeq->uuid());
        data.insert(key,entry);
    }
    return project::OpaqueJsonValue::parse(QJsonDocument(data).toJson(QJsonDocument::Compact).toStdString());
}
} // namespace rgsml::app::l3_automatch::canonical
