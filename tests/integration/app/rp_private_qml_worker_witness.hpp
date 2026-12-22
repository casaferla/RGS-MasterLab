#pragma once
#include "internal/rp_private_review_gui_binding.hpp"
#include "internal/rp_private_review_main_host.hpp"
#include <QCoreApplication>
#include <QDebug>
#include <QElapsedTimer>
#include <QTest>
#include <QLibraryInfo>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QString>
#include <QVariant>
#include <memory>
#include <algorithm>
#include <cmath>

namespace rgsml::tests {
namespace {
// Test-only composition of the actual shared editor and actual QObject.
// The fixture owns neither native authority nor a physical audio endpoint.
class PrivateQmlWorkerWitness final {
    QQmlEngine engine_;
    std::unique_ptr<QObject> root_;
    QQuickItem* panel_{};
    bool call(const char* method){
        QVariant result;
        return root_&&QMetaObject::invokeMethod(root_.get(),method,Q_RETURN_ARG(QVariant,result))&&result.toBool();
    }
    bool call(const char* method,const QVariant& arg){
        QVariant result;
        return root_&&QMetaObject::invokeMethod(root_.get(),method,Q_RETURN_ARG(QVariant,result),
            Q_ARG(QVariant,arg))&&result.toBool();
    }
public:
    // Wait only on the GUI event loop. No direct refresh or worker advance.
    template<class Predicate> bool awaitProjection(Predicate predicate){
        QElapsedTimer deadline;deadline.start();
        while(!predicate()&&deadline.elapsed()<2000)QTest::qWait(10);
        return predicate();
    }
    bool initialize(){
        engine_.addImportPath(QLibraryInfo::path(QLibraryInfo::QmlImportsPath));
        QQmlComponent component{&engine_};
        component.setData(R"qml(
import QtQuick
import QtQuick.Window
import Rgsml.Ui 1.0
Window {
    id: win
    width: 413; height: 340; visible: false
    property bool testMastering: false
    property bool testMonitor: false
    property bool testPaired: false
    AutoHealPrivateReviewHost {
        id: reviewHost
        masteringWorkspace: win.testMastering
        monitorExclusive: win.testMonitor
        pairedAuditionActive: win.testPaired
    }
    readonly property var privateAutoHealReviewModel: reviewHost.model
    readonly property bool privateAutoHealReviewAttached: reviewHost.attached
    function setPrivateAutoHealReview(model) { return reviewHost.setReview(model) }
    property var panel: null
    property var saved: null
    property var savedClose: null
    function saveClose() { savedClose=panel.captureClose(); return savedClose!==null }
    function sendSavedClose() { return panel.dispatchClose(savedClose) }
    function saveIntent(intent) { saved=panel.capture(intent); return saved!==null }
    function sendSaved() { return panel.dispatch(saved,0) }
    function sendIntent(intent) { return panel.dispatch(panel.capture(intent),0) }
    function switchArm() { return sendIntent(panel.nextArm) }
    function seekOutside(frame) { return panel.dispatch(panel.capture("seek"),frame) }
    function seekFraction(fraction) {
        return panel.dispatch(panel.capture("seek"),panel.seekFrame(fraction))
    }
    AutoHealEditor {
        anchors.fill: parent
        privateReviewModel: win.privateAutoHealReviewModel
    }
}
)qml",QUrl{QStringLiteral("qrc:/rgsml/tests/private-qml-worker.qml")});
        root_.reset(component.create());
        if(!root_){qWarning().noquote()<<component.errorString();return false;}
        auto* window=qobject_cast<QQuickWindow*>(root_.get());
        panel_=root_->findChild<QQuickItem*>(QStringLiteral("autoHealPrivateReview"));
        if(!window||!panel_||!root_->setProperty("panel",QVariant::fromValue(static_cast<QObject*>(panel_))))return false;
        window->show();
        QCoreApplication::processEvents();
        return !panel_->isVisible();
    }
    bool capture(const QString& intent){return call("saveIntent",QVariant{intent});}
    bool replay(){return call("sendSaved");}
    bool captureClose(){return call("saveClose");}
    bool closeCaptured(){return call("sendSavedClose");}
    bool close(){return captureClose()&&closeCaptured();}
    bool send(const QString& intent){return call("sendIntent",QVariant{intent});}
    bool switchArm(){return call("switchArm");}
    bool outside(qlonglong frame){return call("seekOutside",QVariant{static_cast<double>(frame)});}
    bool seekFraction(double fraction){return call("seekFraction",QVariant{fraction});}
    bool matches(const app::internal::RpPrivateReviewGuiBinding& owner)const{
        if(!panel_||panel_->isVisible()!=owner.attached()||
           panel_->property("available").toBool()!=owner.available())return false;
        if(!owner.attached())return true;
        const auto* status=panel_->findChild<QQuickItem*>(QStringLiteral("privateReviewStatus"));
        const auto* play=panel_->findChild<QQuickItem*>(QStringLiteral("privateReviewPlay"));
        const auto* pause=panel_->findChild<QQuickItem*>(QStringLiteral("privateReviewPause"));
        const auto* close=panel_->findChild<QQuickItem*>(QStringLiteral("privateReviewClose"));
        const auto* stop=panel_->findChild<QQuickItem*>(QStringLiteral("privateReviewStop"));
        const auto* arm=panel_->findChild<QQuickItem*>(QStringLiteral("privateReviewArm"));
        const auto* automatic=panel_->findChild<QQuickItem*>(QStringLiteral("privateReviewAutomatic"));
        const auto* time=panel_->findChild<QQuickItem*>(QStringLiteral("privateReviewTime"));
        if(!status||!play||!pause||!close||!stop||!arm||!automatic||!time||!close->isEnabled())return false;
        if(!owner.available())return !play->isEnabled()&&!pause->isEnabled()&&
            !stop->isEnabled()&&!arm->isEnabled()&&!automatic->isEnabled()&&
            status->property("text").toString().contains(QStringLiteral("unavailable"),Qt::CaseInsensitive);
        const auto text=status->property("text").toString();
        return text.contains(owner.family_text())&&text.contains(owner.state_text())&&
            text.contains(QStringLiteral("LAB ONLY"))&&play->isEnabled()==owner.can_play()&&
            pause->isEnabled()==owner.can_pause()&&stop->isEnabled()==owner.can_stop()&&
            arm->isEnabled()==(owner.can_select_a()||owner.can_select_b())&&
            automatic->isEnabled()==owner.can_change_automatic()&&
            automatic->property("text").toString()==(owner.automatic()?QStringLiteral("Auto ON"):QStringLiteral("Auto OFF"))&&
            time->property("text").toString().contains(owner.policy_pending()?QStringLiteral("Pending"):
                QStringLiteral("Consumed ")+(owner.consumed_arm().isEmpty()?QStringLiteral("—"):owner.consumed_arm()))&&
            panel_->property("arm").toString()==
                (owner.protected_loop()?owner.consumed_arm():owner.selected_arm());
    }
    bool cursorMatches(const app::internal::RpPrivateReviewGuiBinding& owner)const{
        if(!panel_||!panel_->property("exactFrames").toBool()||owner.source_frames()<=0)return false;
        const auto* rail=panel_->findChild<QQuickItem*>(QStringLiteral("privateReviewSeekRail"));
        const auto* cursor=panel_->findChild<QQuickItem*>(QStringLiteral("privateReviewCursor"));
        if(!rail||!cursor||!cursor->isVisible()||rail->width()<=cursor->width())return false;
        const auto expected=std::min(rail->width()-cursor->width(),
            rail->width()*static_cast<double>(owner.cursor_frame())/static_cast<double>(owner.source_frames()));
        return std::abs(cursor->x()-expected)<0.001;
    }
    bool refusesBlockedPresentation(app::internal::RpPrivateReviewGuiBinding& owner){
        using Host=app::internal::RpPrivateReviewMainHost;
        if(!root_||Host::current(*root_)!=nullptr||!owner.available())return false;
        if(Host::present(*root_,owner,false))return false;
        for(const auto* flag:{"testMastering","testMonitor","testPaired"}){
            if(!root_->setProperty(flag,true))return false;
            const bool refused=!Host::present(*root_,owner,true)&&
                Host::current(*root_)==nullptr&&!panel_->isVisible()&&owner.available();
            if(!root_->setProperty(flag,false)||!refused)return false;
        }
        return true;
    }
    bool refusesClear(app::internal::RpPrivateReviewGuiBinding& owner){
        using Host=app::internal::RpPrivateReviewMainHost;
        if(!root_||!owner.attached()||Host::current(*root_)!=&owner)return false;
        return !Host::release(*root_,owner,true)&&
            !call("setPrivateAutoHealReview",QVariant::fromValue(static_cast<QObject*>(nullptr)))&&
            Host::current(*root_)==&owner&&root_->property("privateAutoHealReviewAttached").toBool();
    }
    bool release(app::internal::RpPrivateReviewGuiBinding& owner){
        using Host=app::internal::RpPrivateReviewMainHost;
        return root_&&!Host::release(*root_,owner,false)&&Host::release(*root_,owner,true)&&
            !Host::release(*root_,owner,true)&&Host::current(*root_)==nullptr&&!panel_->isVisible();
    }
    bool inject(app::internal::RpPrivateReviewGuiBinding& owner){
        if(!root_||!app::internal::RpPrivateReviewMainHost::present(*root_,owner,true))return false;
        return panel_->isVisible()==owner.attached();
    }
};
}
}
