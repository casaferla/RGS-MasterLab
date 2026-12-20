#pragma once
#include "rp_offline_observation_review.hpp"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>

namespace rgsml::app::internal {
// Diagnostic snapshot only. No PCM, file path, grant, repair or transport authority.
// Integer strings preserve exact native coordinates through JSON consumers.
inline QString rp_offline_observation_report(const RpOfflineObservationReview& review,
    const QString& rawDigest,const QString& revision){
    using Group=RpOfflineObservationReview::Group;
    using Choice=RpOfflineObservationReview::Choice;
    const auto decimal=[](std::uint64_t n){return QString::number(static_cast<qulonglong>(n));};
    const auto groupName=[](Group g){
        switch(g){
        case Group::dc:return QStringLiteral("dc");
        case Group::hum:return QStringLiteral("hum_h1");
        case Group::plateau:return QStringLiteral("equal_run");
        case Group::impulse:return QStringLiteral("curvature");
        case Group::noise:return QStringLiteral("noise");
        case Group::hiss:return QStringLiteral("hiss");
        case Group::crackle:return QStringLiteral("crackle");
        }
        return QString{};
    };
    const auto choiceName=[](Choice c){
        switch(c){
        case Choice::pending:return QStringLiteral("pending");
        case Choice::reviewed:return QStringLiteral("reviewed");
        case Choice::deferred:return QStringLiteral("deferred");
        case Choice::dismissed:return QStringLiteral("dismissed");
        }
        return QString{};
    };
    if(!review.complete()||rawDigest.size()!=64||revision.isEmpty())return {};
    QJsonObject counts;
    for(const auto c:{Choice::pending,Choice::reviewed,Choice::deferred,Choice::dismissed})
        counts.insert(choiceName(c),decimal(review.count_choice(c)));
    QJsonObject coverage;
    for(const auto g:{Group::dc,Group::hum,Group::plateau,Group::impulse,Group::noise,Group::hiss,Group::crackle}){
        const bool measured=(g!=Group::noise&&g!=Group::hiss&&g!=Group::crackle)||review.count_group(g)>0;
        coverage.insert(groupName(g),QJsonObject{
            {QStringLiteral("status"),measured?QStringLiteral("measured"):QStringLiteral("not_measured")},
            {QStringLiteral("retained"),decimal(review.count_group(g))}});
    }
    QJsonArray rows;
    for(const auto& row:review.rows()){
        const bool hum=row.group==Group::hum;
        const auto units=hum?QStringLiteral("FS^2/Hz"):
            row.group==Group::impulse?QStringLiteral("normalized"):
            row.group==Group::noise?QStringLiteral("spectral_flatness_ratio"):
            row.group==Group::hiss?QStringLiteral("energy_fraction_above_8kHz"):
            row.group==Group::crackle?QStringLiteral("curvature_outlier_fraction_8x_rms"):QStringLiteral("FS");
        QJsonObject record{
            {QStringLiteral("id"),decimal(static_cast<std::uint64_t>(rows.size())+1U)},
            {QStringLiteral("group"),groupName(row.group)},
            {QStringLiteral("tap"),hum?QStringLiteral("initial_prepared"):QStringLiteral("raw")},
            {QStringLiteral("channel_index"),decimal(row.channel)},
            {QStringLiteral("begin_frame"),decimal(row.begin)},
            {QStringLiteral("end_frame_exclusive"),decimal(row.begin+row.length)},
            {QStringLiteral("value"),row.value},
            {QStringLiteral("units"),units},
            {QStringLiteral("decision"),choiceName(row.choice)}};
        if(hum){
            record.insert(QStringLiteral("requested_hz"),row.requested_hz);
            record.insert(QStringLiteral("measured_hz"),row.measured_hz);
        }
        rows.append(record);
    }
    QJsonArray humWindows;
    std::uint64_t measuredSupport=0;
    for(const auto& window:review.hum_windows()){
        if(window.empty())return {};
        measuredSupport+=window.front().frame_count;
        QJsonArray channels;
        for(std::size_t ch=0;ch<window.size();++ch){
            const auto& h=window[ch];
            QJsonArray bins;
            for(const auto& b:h.bins)bins.append(QJsonObject{
                {QStringLiteral("requested_hz"),b.requested_hz},
                {QStringLiteral("measured_hz"),b.measured_bin_hz},
                {QStringLiteral("one_sided_psd"),b.one_sided_psd}});
            channels.append(QJsonObject{{QStringLiteral("channel_index"),decimal(ch)},
                {QStringLiteral("bin_spacing_hz"),h.bin_spacing_hz},
                {QStringLiteral("bins"),bins}});
        }
        const auto& h=window.front();
        humWindows.append(QJsonObject{{QStringLiteral("tap"),QStringLiteral("prepared")},
            {QStringLiteral("begin_frame"),decimal(h.absolute_begin)},
            {QStringLiteral("end_frame_exclusive"),decimal(h.absolute_begin+h.frame_count)},
            {QStringLiteral("channels"),channels}});
    }
    const QJsonObject report{
        {QStringLiteral("schema"),QStringLiteral("rgs.autoheal.observation.v1")},
        {QStringLiteral("observation_only"),true},
        {QStringLiteral("repair_authorized"),false},
        {QStringLiteral("raw_native_pcm_sha256"),rawDigest},
        {QStringLiteral("session_revision"),revision},
        {QStringLiteral("sample_rate_hz"),decimal(review.sample_rate_hz())},
        {QStringLiteral("frames_per_channel"),decimal(review.frames())},
        {QStringLiteral("channels"),decimal(review.channels())},
        {QStringLiteral("coverage"),coverage},
        {QStringLiteral("decision_counts"),counts},
        {QStringLiteral("omitted_equal_runs"),decimal(review.omitted_plateaus())},
        {QStringLiteral("omitted_curvature_maxima"),decimal(review.omitted_impulses())},
        {QStringLiteral("hum_windows"),humWindows},
        {QStringLiteral("hum_measured_frames_per_channel"),decimal(measuredSupport)},
        {QStringLiteral("hum_unmeasured_frames_per_channel"),decimal(review.frames()-measuredSupport)},
        {QStringLiteral("rows"),rows}};
    return QString::fromUtf8(QJsonDocument(report).toJson(QJsonDocument::Indented));
}
}
