#pragma once
#include "internal/rp_private_offline_gui_binding.hpp"
#include "internal/rp_private_offline_presentation.hpp"
#include <QCoreApplication>
#include <QDebug>
#include <QGuiApplication>
#include <QLibraryInfo>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QVariant>
#include <QVariantMap>

namespace rgsml::app::internal::offline_gui_witness {
// Repeater delegates belong to the visual sibling tree; their QObject
// ownership is an implementation detail, not a control identity contract.
inline QQuickItem* visual_child(QQuickItem* root,const QString& name){
    if(!root)return nullptr;
    if(root->objectName()==name)return root;
    for(auto* child:root->childItems())
        if(auto* match=visual_child(child,name))return match;
    return nullptr;
}
inline bool sequence(RpPrivateOfflineRoster& roster,RpPrivateSerialClosure& chain){
    using Binding=RpPrivateOfflineGuiBinding;
    Binding denied{roster,chain,false};
    if(denied.available()||denied.refresh()||denied.submitKey(QStringLiteral("undo"),{}, {},true))return false;
    Binding binding{roster,chain,true};
    if(!binding.available()||binding.rows().size()!=15||binding.families().size()!=5||
       binding.can_undo()||!binding.can_redo())return false;
    const auto first=binding.rows().front().toMap().value(QStringLiteral("key")).toString();
    const auto family=binding.rows().front().toMap().value(QStringLiteral("family")).toString();
    if(first.isEmpty()||family.isEmpty()||
       binding.submitKey(QStringLiteral("trash"),binding.revision_key(),first,false)||
       binding.submitKey(QStringLiteral("trash"),binding.revision_key(),QStringLiteral("0"),true)||
       binding.submitKey(QStringLiteral("trash"),QStringLiteral("0"),first,true))return false;
    QQmlEngine engine;
    engine.addImportPath(QLibraryInfo::path(QLibraryInfo::QmlImportsPath));
    QQmlEngine::setObjectOwnership(&binding,QQmlEngine::CppOwnership);
    QQmlComponent component{&engine};
    component.setData(R"qml(
import QtQuick
import QtQuick.Window
import Rgsml.Ui 1.0
Window {
    id: win
    width: 413; height: 340; visible: false
    property var injected: null
    property string recovery: ""
    property var panel: null
    property var saved: null
    function capture(intent,target) { saved=panel.capture(intent,target); return saved!==null }
    function replay() { return panel.dispatch(saved) }
    function swipe(dx,dy) { return panel.completeSwipe(saved,dx,dy) }
    function send(intent,target) { return panel.dispatch(panel.capture(intent,target)) }
    AutoHealEditor {
        anchors.fill: parent
        privateOfflineRosterModel: win.injected
        privateRecoveryKey: win.recovery
    }
}
)qml",QUrl{QStringLiteral("qrc:/rgsml/tests/private-offline-roster.qml")});
    std::unique_ptr<QObject> root{component.create()};
    if(!root){qWarning().noquote()<<component.errorString();return false;}
    auto* window=qobject_cast<QQuickWindow*>(root.get());
    auto* panel=window?visual_child(window->contentItem(),QStringLiteral("autoHealPrivateOfflineRoster")):nullptr;
    if(!window||!panel||!root->setProperty("panel",QVariant::fromValue(static_cast<QObject*>(panel))))return false;
    window->show();QCoreApplication::processEvents();
    if(panel->isVisible())return false;
    if(!root->setProperty("injected",QVariant::fromValue(static_cast<QObject*>(&binding))))return false;
    QCoreApplication::processEvents();
    const auto call=[&](const char* method,const QVariant& a,const QVariant& b){
        QVariant result;
        return QMetaObject::invokeMethod(root.get(),method,Q_RETURN_ARG(QVariant,result),
            Q_ARG(QVariant,a),Q_ARG(QVariant,b))&&result.toBool();
    };
    const auto replay=[&]{
        QVariant result;
        return QMetaObject::invokeMethod(root.get(),"replay",Q_RETURN_ARG(QVariant,result))&&result.toBool();
    };
    const auto count=[&]{return panel->property("visibleCount").toInt();};
    const auto send=[&](const QString& intent,const QString& target=QStringLiteral("")){
        return call("send",QVariant{intent},QVariant{target});
    };
    const auto capture=[&](const QString& intent,const QString& target){
        return call("capture",QVariant{intent},QVariant{target});
    };
    if(!panel->isVisible()||count()!=15||!visual_child(panel,QStringLiteral("offlineRosterTrash"))||
       !visual_child(panel,QStringLiteral("offlineRosterFamily")+family))return false;
    if(!capture(QStringLiteral("swipe"),first)||
       call("swipe",QVariant{12},QVariant{0})||call("swipe",QVariant{50},QVariant{45})||count()!=15||
       !call("swipe",QVariant{50},QVariant{1})||count()!=14||replay())return false;
    if(!send(QStringLiteral("undo"))||count()!=15||!send(QStringLiteral("redo"))||count()!=14)return false;
    int familyCount=0;
    for(const auto& row:binding.rows())if(row.toMap().value(QStringLiteral("family")).toString()==family)++familyCount;
    if(familyCount<1||!send(QStringLiteral("family"),family)||count()!=14-familyCount||
       !send(QStringLiteral("undo"))||count()!=14||!send(QStringLiteral("undo"))||count()!=15)return false;
    if(!capture(QStringLiteral("trash"),first)||!root->setProperty("recovery",QStringLiteral("blocked"))||
       panel->isVisible()||replay()||count()!=15||
       !root->setProperty("recovery",QString{}))return false;
    if(!panel->isVisible()||!send(QStringLiteral("trash"),first)||count()!=14||
       !send(QStringLiteral("undo"))||count()!=15)return false;
    if(!capture(QStringLiteral("trash"),first)||
       !root->setProperty("injected",QVariant::fromValue(static_cast<QObject*>(nullptr)))||
       panel->isVisible()||replay()||binding.rows().size()!=15)return false;
    qInfo("AH_OFFLINE_ROSTER_QML_PASS count=15");
    return true;
}
}
