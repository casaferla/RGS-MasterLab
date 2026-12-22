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
#include <QTest>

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
// Use the actual shared editor with the exact native binding. No mock
// decision model and no physical transport. Mouse events target the
// visible QQuick controls, not a direct submitKey invocation.
inline bool live_qml(RpPrivateOfflineRoster& roster,RpPrivateSerialClosure& chain,
    const RpPrivateOfflineRoster::Tap& tap,const std::shared_ptr<const RpPrivateOfflineRoster::Evidence>& evidence,
    RpPrivateOfflineRoster::Key key){
    using Choice=RpPrivateOfflineRoster::Choice;
    RpPrivateOfflineGuiBinding binding{roster,chain,true};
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
    width: 511; height: 340; visible: false
    property var injected: null
    AutoHealEditor {
        anchors.fill: parent
        privateOfflineRosterModel: win.injected
    }
}
)qml",QUrl{QStringLiteral("qrc:/rgsml/tests/private-offline-live.qml")});
    std::unique_ptr<QObject> root{component.create()};
    if(!root){qWarning().noquote()<<component.errorString();return false;}
    auto* window=qobject_cast<QQuickWindow*>(root.get());
    auto* panel=window?visual_child(window->contentItem(),QStringLiteral("autoHealPrivateOfflineRoster")):nullptr;
    if(!window||!panel||!root->setProperty("injected",QVariant::fromValue(static_cast<QObject*>(&binding))))return false;
    window->show();QCoreApplication::processEvents();
    if(!panel->isVisible()||panel->property("visibleCount").toInt()<1)return false;
    const auto target=QString::number(static_cast<qulonglong>(key));
    const auto selected=panel->property("selectedRow").toMap().value(QStringLiteral("key")).toString();
    // selectedRow may be a QJSValue on some Qt builds; the native first
    // row is independently checked rather than relying on conversion.
    if(binding.rows().front().toMap().value(QStringLiteral("key")).toString()!=target||
       (!selected.isEmpty()&&selected!=target))return false;
    const auto click=[&](const char* name){
        auto* button=visual_child(panel,QString::fromLatin1(name));
        if(!button||!button->isVisible()||!button->isEnabled()||button->width()<=0||button->height()<=0)return false;
        const auto pos=button->mapToScene(QPointF(button->width()/2,button->height()/2)).toPoint();
        QTest::mouseClick(window,Qt::LeftButton,Qt::NoModifier,pos);
        QCoreApplication::processEvents();
        return true;
    };
    if(!click("offlineRosterAccept")||roster.current_choice(chain,tap,evidence,key)!=Choice::accept||
       !click("offlineRosterDefer")||roster.current_choice(chain,tap,evidence,key)!=Choice::defer||
       !click("offlineRosterUndo")||roster.current_choice(chain,tap,evidence,key)!=Choice::accept||
       !click("offlineRosterRedo")||roster.current_choice(chain,tap,evidence,key)!=Choice::defer||
       !click("offlineRosterUndo")||!click("offlineRosterUndo")||
       roster.current_choice(chain,tap,evidence,key))return false;
    qInfo("AH_OFFLINE_LIVE_QML_INPUT_PASS");
    return true;
}
inline bool live_decisions(RpPrivateOfflineRoster& roster,RpPrivateSerialClosure& chain,
    const RpPrivateOfflineRoster::Tap& tap,const std::shared_ptr<const RpPrivateOfflineRoster::Evidence>& evidence,
    RpPrivateOfflineRoster::Key key){
    using Choice=RpPrivateOfflineRoster::Choice;
    RpPrivateOfflineGuiBinding binding{roster,chain,true};
    const auto target=QString::number(static_cast<qulonglong>(key));
    const auto initial=binding.revision_key();
    if(initial.isEmpty()||binding.submitKey(QStringLiteral("accept"),initial,target,false)||
       binding.submitKey(QStringLiteral("defer"),initial,QStringLiteral("0"),true)||
       !binding.submitKey(QStringLiteral("accept"),initial,target,true)||
       roster.current_choice(chain,tap,evidence,key)!=Choice::accept||
       binding.submitKey(QStringLiteral("defer"),initial,target,true)||
       !binding.submitKey(QStringLiteral("defer"),binding.revision_key(),target,true)||
       roster.current_choice(chain,tap,evidence,key)!=Choice::defer||
       !binding.submitKey(QStringLiteral("undo"),binding.revision_key(),{},true)||
       roster.current_choice(chain,tap,evidence,key)!=Choice::accept||
       !binding.submitKey(QStringLiteral("undo"),binding.revision_key(),{},true)||
       roster.current_choice(chain,tap,evidence,key))return false;
    if(key==1&&qEnvironmentVariableIsSet("RGSML_AH_QML_WORKER_TEST")&&
       !live_qml(roster,chain,tap,evidence,key)){
        qWarning("AH_OFFLINE_LIVE_QML_INPUT_FAIL");return false;
    }
    qInfo("AH_OFFLINE_GUI_DECISION_PASS family=%d",static_cast<int>(evidence->pin().family()));
    return true;
}
inline bool sequence(RpPrivateOfflineRoster& roster,RpPrivateSerialClosure& chain){
    using Binding=RpPrivateOfflineGuiBinding;
    const auto fail=[](const char* stage){qWarning("AH_OFFLINE_ROSTER_QML_FAIL stage=%s",stage);return false;};
    Binding denied{roster,chain,false};
    if(denied.available()||denied.refresh()||denied.submitKey(QStringLiteral("undo"),{}, {},true))return fail("denied");
    Binding binding{roster,chain,true};
    if(!binding.available()||binding.rows().size()!=15||binding.families().size()!=5||
       binding.can_undo()||!binding.can_redo())return fail("initial-native");
    const auto scope=binding.scope_summary();
    if(scope!=QStringLiteral("DH stage recorded · DC diagnostic only")||
       chain.independent_dehum_identity().expired())return fail("independent-scope");
    const auto scopeRevision=binding.revision_key();
    if(binding.submitKey(QStringLiteral("family"),scopeRevision,QStringLiteral("Dehum"),true)||
       binding.submitKey(QStringLiteral("family"),scopeRevision,QStringLiteral("DC"),true)||
       binding.revision_key()!=scopeRevision||binding.scope_summary()!=scope)
        return fail("independent-scope-no-draft-authority");
    const auto first=binding.rows().front().toMap().value(QStringLiteral("key")).toString();
    const auto family=binding.rows().front().toMap().value(QStringLiteral("family")).toString();
    if(first.isEmpty()||family.isEmpty()||
       binding.submitKey(QStringLiteral("trash"),binding.revision_key(),first,false)||
       binding.submitKey(QStringLiteral("trash"),binding.revision_key(),QStringLiteral("0"),true)||
       binding.submitKey(QStringLiteral("trash"),QStringLiteral("0"),first,true)||
       binding.submitKey(QStringLiteral("accept"),binding.revision_key(),first,true)||
       binding.submitKey(QStringLiteral("defer"),binding.revision_key(),first,true))return fail("native-refusal");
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
    if(!root){qWarning().noquote()<<component.errorString();return fail("component");}
    auto* window=qobject_cast<QQuickWindow*>(root.get());
    auto* panel=window?visual_child(window->contentItem(),QStringLiteral("autoHealPrivateOfflineRoster")):nullptr;
    if(!window||!panel||!root->setProperty("panel",QVariant::fromValue(static_cast<QObject*>(panel))))return fail("composition");
    window->show();QCoreApplication::processEvents();
    if(panel->isVisible())return fail("default-hidden");
    if(!root->setProperty("injected",QVariant::fromValue(static_cast<QObject*>(&binding))))return fail("injection");
    QCoreApplication::processEvents();
    const auto call=[&](const char* method,const QVariant& a,const QVariant& b){
        QVariant result;
        const bool ok=QMetaObject::invokeMethod(root.get(),method,Q_RETURN_ARG(QVariant,result),
            Q_ARG(QVariant,a),Q_ARG(QVariant,b))&&result.toBool();
        QCoreApplication::processEvents();
        return ok;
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
    if(!panel->isVisible()||count()!=15){
        qWarning("AH_OFFLINE_ROSTER_QML_STATE visible=%d count=%d native=%lld",int(panel->isVisible()),count(),
            static_cast<long long>(binding.rows().size()));
        return fail("initial-projection");
    }
    if(panel->property("scopeSummary").toString()!=scope||
       capture(QStringLiteral("family"),QStringLiteral("Dehum"))||
       capture(QStringLiteral("family"),QStringLiteral("DC")))
        return fail("independent-scope-qml");
    qInfo("AH_OFFLINE_INDEPENDENT_SCOPE_QML_PASS");
    const auto* trash=visual_child(panel,QStringLiteral("offlineRosterTrash"));
    const auto* familyButton=visual_child(panel,QStringLiteral("offlineRosterFamily")+family);
    if(!trash||!trash->isEnabled())return fail("individual-control");
    const auto* accept=visual_child(panel,QStringLiteral("offlineRosterAccept"));
    const auto* defer=visual_child(panel,QStringLiteral("offlineRosterDefer"));
    if(!accept||!defer||accept->isEnabled()||defer->isEnabled()||
       capture(QStringLiteral("accept"),first)||capture(QStringLiteral("defer"),first))
        return fail("retired-decision-controls");
    if(!familyButton||!familyButton->isEnabled())return fail("family-control");
    if(!capture(QStringLiteral("swipe"),first))return fail("swipe-capture");
    if(call("swipe",QVariant{12},QVariant{0})||call("swipe",QVariant{50},QVariant{45})||count()!=15)
        return fail("swipe-refusal");
    if(!call("swipe",QVariant{50},QVariant{1})||count()!=14)return fail("swipe-completed");
    if(replay())return fail("stale-replay");
    if(!send(QStringLiteral("undo"))||count()!=15)return fail("individual-undo");
    if(!send(QStringLiteral("redo"))||count()!=14)return fail("individual-redo");
    int familyCount=0;
    for(const auto& row:binding.rows())if(row.toMap().value(QStringLiteral("family")).toString()==family)++familyCount;
    if(familyCount<1||!send(QStringLiteral("family"),family)||count()!=14-familyCount)return fail("family-dismissal");
    if(!send(QStringLiteral("undo"))||count()!=14)return fail("family-undo");
    if(!send(QStringLiteral("undo"))||count()!=15)return fail("full-undo");
    if(!capture(QStringLiteral("trash"),first)||!root->setProperty("recovery",QStringLiteral("blocked"))||
       panel->isVisible()||replay()||count()!=15||
       !root->setProperty("recovery",QStringLiteral("")))return fail("recovery-block");
    if(!panel->isVisible()||replay()||count()!=15)return fail("recovery-replay-after-return");
    if(!capture(QStringLiteral("trash"),first)||
       !root->setProperty("injected",QVariant::fromValue(static_cast<QObject*>(nullptr)))||
       !root->setProperty("injected",QVariant::fromValue(static_cast<QObject*>(&binding)))||
       !panel->isVisible()||replay()||count()!=15)return fail("reattach-replay");
    if(!panel->isVisible()||!send(QStringLiteral("trash"),first)||count()!=14||
       !send(QStringLiteral("undo"))||count()!=15)return fail("trash-and-undo");
    if(!capture(QStringLiteral("trash"),first)||
       !root->setProperty("injected",QVariant::fromValue(static_cast<QObject*>(nullptr)))||
       panel->isVisible()||replay()||binding.rows().size()!=15)return fail("detach-block");
    qInfo("AH_OFFLINE_ROSTER_QML_PASS count=15");
    return true;
}
}
