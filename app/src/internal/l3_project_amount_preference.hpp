#pragma once
#include <rgsml/project/opaque_json_value.hpp>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <array>
#include <optional>
#include <cmath>

namespace rgsml::app::l3_automatch {
using ProjectAmounts=std::array<int,5>;
inline constexpr ProjectAmounts default_project_amounts{100,100,100,100,100};
inline constexpr auto amount_preference_key="rgsml.autoMatchAmounts.v1";
[[nodiscard]] inline bool valid_project_amounts(const ProjectAmounts& amounts) noexcept {
    for(const auto amount:amounts)if(amount<0||amount>100)return false;
    return true;
}
[[nodiscard]] inline core::Result<std::optional<ProjectAmounts>> read_project_amounts(
    const project::OpaqueJsonValue& extensions) {
    using R=core::Result<std::optional<ProjectAmounts>>;
    const auto fail=[] {return R::failure(core::Error{core::ErrorCode::InvalidArgument,
        "L3_PROJECT_AUTOMATCH_AMOUNTS_INVALID"});};
    const auto doc=QJsonDocument::fromJson(QByteArray::fromStdString(extensions.canonical_utf8()));
    if(!doc.isObject())return fail();
    const auto object=doc.object();
    const auto key=QString::fromLatin1(amount_preference_key);
    if(!object.contains(key))return R::success(std::nullopt);
    const auto entry=object.value(key);
    if(!entry.isArray()||entry.toArray().size()!=5)return fail();
    const auto array=entry.toArray();
    ProjectAmounts amounts{};
    for(qsizetype i=0;i<5;++i){
        const auto value=array.at(i);
        const auto n=value.toDouble(-1);
        if(!value.isDouble()||!std::isfinite(n)||n<0||n>100||std::floor(n)!=n)return fail();
        amounts[static_cast<std::size_t>(i)]=static_cast<int>(n);
    }
    return R::success(amounts);
}
[[nodiscard]] inline core::Result<project::OpaqueJsonValue> with_project_amounts(
    const project::OpaqueJsonValue& extensions,const ProjectAmounts& amounts) {
    using R=core::Result<project::OpaqueJsonValue>;
    const auto prior=read_project_amounts(extensions);
    if(!prior)return R::failure(*prior.error());
    if(!valid_project_amounts(amounts))return R::failure(core::Error{
        core::ErrorCode::InvalidArgument,"L3_PROJECT_AUTOMATCH_AMOUNTS_INVALID"});
    auto object=QJsonDocument::fromJson(QByteArray::fromStdString(extensions.canonical_utf8())).object();
    QJsonArray array;
    for(const auto amount:amounts)array.append(amount);
    object.insert(QString::fromLatin1(amount_preference_key),array);
    return project::OpaqueJsonValue::parse(QJsonDocument(object).toJson(QJsonDocument::Compact).toStdString());
}
[[nodiscard]] inline bool only_known_amount_extensions(const project::OpaqueJsonValue& extensions) {
    if(!read_project_amounts(extensions))return false;
    auto object=QJsonDocument::fromJson(QByteArray::fromStdString(extensions.canonical_utf8())).object();
    object.remove(QString::fromLatin1(amount_preference_key));
    return object.isEmpty();
}
} // namespace rgsml::app::l3_automatch
