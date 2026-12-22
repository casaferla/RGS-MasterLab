#pragma once
#include <rgsml/project/project_document.hpp>
#include <QJsonDocument>
#include <QJsonObject>

namespace rgsml::app::internal {
// Do not silently downgrade an experimental repair archive to an
// ordinary RAW-as-PREPARED project. Marker detection precedes mutation,
// even when the prototype recipe itself is invalid.
[[nodiscard]] inline bool rp_has_nonissuing_prototype(const project::ProjectDocument& doc){
    for(const auto& chain:doc.chains)for(const auto& module:chain.modules){
        if(module.typeId!="rgsml.dsp.dc-offset")continue;
        const auto o=QJsonDocument::fromJson(QByteArray::fromStdString(module.parameters.canonical_utf8()));
        if(o.isObject()&&o.object().contains(QStringLiteral("rpDcPrototype")))return true;
    }
    return false;
}
} // namespace rgsml::app::internal
