#pragma once
#include "l3_project_amount_preference.hpp"
#include <rgsml/dsp/module_parameter_codec.hpp>

namespace rgsml::app::l3_automatch {
using ProjectP2Draft=std::optional<dsp::StreamingTruePeakLimiterParameters>;
inline constexpr auto p2_draft_key="rgsml.streamingP2Draft.v1";

// Non-audible editor preference only. It never creates a DSP node,
// grants P2 ownership, changes M16/M17 or certifies any rendered audio.
[[nodiscard]] inline core::Result<ProjectP2Draft> read_project_p2_draft(
    const project::OpaqueJsonValue& extensions) {
    using R=core::Result<ProjectP2Draft>;
    const auto doc=QJsonDocument::fromJson(QByteArray::fromStdString(extensions.canonical_utf8()));
    if(!doc.isObject())return R::failure(core::Error{
        core::ErrorCode::InvalidArgument,"L3_PROJECT_P2_DRAFT_INVALID"});
    const auto key=QString::fromLatin1(p2_draft_key);
    const auto object=doc.object();
    if(!object.contains(key))return R::success(std::nullopt);
    const auto item=object.value(key);
    if(!item.isObject())return R::failure(core::Error{
        core::ErrorCode::InvalidArgument,"L3_PROJECT_P2_DRAFT_INVALID"});
    const auto decoded=dsp::decode_streaming_true_peak_limiter_parameters_json(
        QJsonDocument(item.toObject()).toJson(QJsonDocument::Compact).toStdString());
    if(!decoded)return R::failure(*decoded.error());
    return R::success(ProjectP2Draft{*decoded.value()});
}
[[nodiscard]] inline core::Result<project::OpaqueJsonValue> with_project_p2_draft(
    const project::OpaqueJsonValue& extensions,const ProjectP2Draft& draft) {
    using R=core::Result<project::OpaqueJsonValue>;
    const auto prior=read_project_p2_draft(extensions);
    if(!prior)return R::failure(*prior.error());
    if(*prior.value()==draft)return R::success(extensions);
    auto object=QJsonDocument::fromJson(QByteArray::fromStdString(extensions.canonical_utf8())).object();
    const auto key=QString::fromLatin1(p2_draft_key);
    if(draft) {
        const auto encoded=dsp::encode_streaming_true_peak_limiter_parameters_json(*draft);
        if(!encoded)return R::failure(*encoded.error());
        const auto value=QJsonDocument::fromJson(QByteArray::fromStdString(*encoded.value()));
        if(!value.isObject())return R::failure(core::Error{
            core::ErrorCode::InvalidState,"L3_PROJECT_P2_DRAFT_CODEC"});
        object.insert(key,value.object());
    } else object.remove(key);
    return project::OpaqueJsonValue::parse(QJsonDocument(object).toJson(QJsonDocument::Compact).toStdString());
}
[[nodiscard]] inline bool only_known_presentation_extensions(const project::OpaqueJsonValue& extensions) {
    if(!read_project_amounts(extensions)||!read_project_p2_draft(extensions))return false;
    auto object=QJsonDocument::fromJson(QByteArray::fromStdString(extensions.canonical_utf8())).object();
    object.remove(QString::fromLatin1(amount_preference_key));
    object.remove(QString::fromLatin1(p2_draft_key));
    return object.isEmpty();
}
} // namespace rgsml::app::l3_automatch
