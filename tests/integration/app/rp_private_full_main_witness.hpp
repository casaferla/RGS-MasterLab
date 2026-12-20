#pragma once
#include "internal/rp_private_review_main_host.hpp"
#include "internal/rp_private_review_product_port.hpp"
#include "internal/rp_private_offline_pilot.hpp"
#include "waveform_presentation.hpp"
#include <QCoreApplication>
#include <QDebug>
#include <QElapsedTimer>
#include <QLibraryInfo>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QPointer>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTest>
#include <QVariant>
#include <memory>

namespace rgsml::tests {
namespace {
// The real Main.qml component, in the existing controlled ProjectSession
// fixture. No new permission, endpoint, or Product launch switch.
class PrivateFullMainWitness final {
    app::internal::RpPrivateReviewProductPort port_;
    ui::WaveformPresentation sourceWaveform_,referenceWaveform_,healWaveform_;
    QQmlEngine engine_;
    std::unique_ptr<QObject> root_;
    std::unique_ptr<QObject> refusingHost_;
    QPointer<QQuickWindow> window_;
    QPointer<QQuickItem> editor_,panel_;
    using Binding=app::internal::RpPrivateReviewGuiBinding;
    using Host=app::internal::RpPrivateReviewMainHost;
    template<class P> static bool await(P predicate){
        QElapsedTimer clock;clock.start();
        while(!predicate()&&clock.elapsed()<3000)QTest::qWait(10);
        return predicate();
    }
    bool workspace(const QString& mode){
        QVariant result;
        return root_&&QMetaObject::invokeMethod(root_.get(),"requestWorkspaceMode",
            Q_RETURN_ARG(QVariant,result),Q_ARG(QVariant,QVariant{mode}))&&result.toBool();
    }
public:
    using OfflinePilot=app::internal::RpPrivateOfflinePilot;
    bool presentOffline(OfflinePilot& pilot){
        if(!root_||!editor_||!window_||pilot.present(*root_,false))return false;
        QQmlEngine::setObjectOwnership(&pilot.binding(),QQmlEngine::CppOwnership);
        if(!pilot.present(*root_,true))return false;
        return await([&]{
            const auto* panel=editor_->findChild<QQuickItem*>(QStringLiteral("autoHealPrivateOfflineRoster"));
            return panel&&panel->isVisible()&&panel->property("available").toBool()&&
                editor_->property("privateOfflineRosterModel").value<QObject*>()==&pilot.binding()&&
                !root_->property("privateAutoHealReviewBlocked").toBool();
        });
    }
    bool matchesObservationReview(QObject* model,int expectedCount){
        if(!editor_||!model)return false;
        const auto* panel=editor_->findChild<QQuickItem*>(QStringLiteral("autoHealPrivateOfflineRoster"));
        return panel&&await([&]{
            return panel->isVisible()&&panel->property("observationOnly").toBool()&&
                panel->property("visibleCount").toInt()==expectedCount&&
                editor_->property("privateOfflineRosterModel").value<QObject*>()==model;
        });
    }
    bool observationGesture(const QString& intent,const QString& target){
        if(!editor_)return false;
        auto* panel=editor_->findChild<QQuickItem*>(QStringLiteral("autoHealPrivateOfflineRoster"));
        if(!panel||!panel->isVisible()||!panel->property("observationOnly").toBool())return false;
        QVariant gesture,result;
        return QMetaObject::invokeMethod(panel,"capture",Q_RETURN_ARG(QVariant,gesture),
            Q_ARG(QVariant,QVariant{intent}),Q_ARG(QVariant,QVariant{target}))&&
            QMetaObject::invokeMethod(panel,"dispatch",Q_RETURN_ARG(QVariant,result),
                Q_ARG(QVariant,gesture))&&result.toBool();
    }
    bool observationReviewHidden(){
        if(!editor_)return false;
        const auto* panel=editor_->findChild<QQuickItem*>(QStringLiteral("autoHealPrivateOfflineRoster"));
        return panel&&await([&]{return !panel->isVisible()&&
            editor_->property("privateOfflineRosterModel").value<QObject*>()==nullptr;});
    }
    bool matchesOfflineShape(const QString& expected){
        if(!root_)return false;
        const auto* label=root_->findChild<QQuickItem*>(QStringLiteral("rpOfflineScanStatus"));
        return label&&await([&]{
            const auto v=label->property("shapeSummary");
            return label->isVisible()&&v.isValid()&&v.toString()==expected;
        });
    }
    bool dispatchOfflineScan(const QString& expectedText){
        if(!root_||!window_){qWarning("AH_SCAN_MAIN_ROOT_MISSING");return false;}
        const bool scan=expectedText==QStringLiteral("Scan AH");
        auto* button=root_->findChild<QQuickItem*>(scan?QStringLiteral("autoHealStart"):QStringLiteral("autoMatchDirectCancel"));
        auto* surface=root_->findChild<QQuickItem*>(QStringLiteral("adaptiveContextWorkspace"));
        if(!button||!surface){qWarning("AH_SCAN_MAIN_CONTROL_MISSING");return false;}
        // Text bindings can update before Qt Quick's next layout polish.
        // Await the complete predicate; retain the exact bounds check.
        const auto contained=[&]{
            const auto pos=button->mapToItem(surface,QPointF{0,0});
            return button->width()>0&&button->height()>0&&
                pos.x()>=0&&pos.y()>=0&&pos.x()+button->width()<=surface->width()+.5&&
                pos.y()+button->height()<=surface->height()+.5;
        };
        if(!await([&]{
            return button->isVisible()&&button->isEnabled()&&
                (scan?button->property("actionAvailable").toBool():button->property("text").toString()==QStringLiteral("Cancel"))&&contained();
        })){
            const auto pos=button->mapToItem(surface,QPointF{0,0});
            qWarning().noquote()<<"AH_SCAN_MAIN_NOT_READY expected="<<expectedText
                <<"actual="<<button->property("text").toString()
                <<"visible="<<button->isVisible()<<"enabled="<<button->isEnabled()
                <<"position="<<pos<<"size="<<button->width()<<button->height()
                <<"surface="<<surface->width()<<surface->height();
            return false;
        }
        QVariant started;
        const bool dispatched=scan?QMetaObject::invokeMethod(button,"requestAction",Qt::DirectConnection,Q_RETURN_ARG(QVariant,started))&&started.toBool():QMetaObject::invokeMethod(button,"clicked",Qt::DirectConnection);
        if(!dispatched)qWarning("AH_SCAN_MAIN_DISPATCH_FAILED");
        return dispatched;
    }
    bool acceptOffline(OfflinePilot& pilot,OfflinePilot::Key key){
        if(!editor_||!root_||editor_->property("privateOfflineRosterModel").value<QObject*>()!=&pilot.binding())return false;
        auto* panel=editor_->findChild<QQuickItem*>(QStringLiteral("autoHealPrivateOfflineRoster"));
        if(!panel||!panel->isVisible())return false;
        QVariant gesture,result;
        const auto target=QString::number(static_cast<qulonglong>(key));
        return QMetaObject::invokeMethod(panel,"capture",Q_RETURN_ARG(QVariant,gesture),
            Q_ARG(QVariant,QVariant{QStringLiteral("accept")}),Q_ARG(QVariant,QVariant{target}))&&
            QMetaObject::invokeMethod(panel,"dispatch",Q_RETURN_ARG(QVariant,result),
                Q_ARG(QVariant,gesture))&&result.toBool();
    }
    bool withdrawOffline(OfflinePilot& pilot){
        if(!root_||pilot.withdraw(*root_,false)||!pilot.withdraw(*root_,true))return false;
        return await([&]{
            const auto* panel=editor_->findChild<QQuickItem*>(QStringLiteral("autoHealPrivateOfflineRoster"));
            return panel&&!panel->isVisible()&&
                root_->property("privateAutoHealOfflineRosterModel").value<QObject*>()==nullptr;
        });
    }
    bool matches(const Binding& owner)const{
        if(!root_||!editor_||!panel_||Host::current(*root_)!=&owner||
           editor_->property("privateReviewModel").value<QObject*>()!=&owner||
           root_->property("privateAutoHealReviewAttached").toBool()!=owner.attached()||
           panel_->isVisible()!=owner.attached()||panel_->property("available").toBool()!=owner.available())return false;
        if(!owner.attached())return true;
        const auto* status=panel_->findChild<QQuickItem*>(QStringLiteral("privateReviewStatus"));
        return status&&status->property("text").toString().contains(owner.available()?
            QStringLiteral("LAB ONLY"):QStringLiteral("unavailable"),Qt::CaseInsensitive);
    }
    bool present(const std::shared_ptr<app::internal::RpPrivateWindowsStoppedReview>& review,
        const std::shared_ptr<Binding>& owner){
        if(!root_||!review||!owner||!owner->qualification_only()||!owner->observation_active()||
           !port_.ready()||port_.retained()||port_.present_admitted(review,owner,false)||
           port_.present_admitted(review,std::make_shared<Binding>(),true)||
           !port_.present_admitted(review,owner,true))return false;
        return port_.retained()&&!port_.ready()&&!port_.release_retired(true)&&
            !port_.present_admitted(review,owner,true)&&
            root_->property("privateAutoHealReviewBlocked").toBool()&&
            await([&]{return matches(*owner);});
    }
    bool dockRoundTrip(Binding& owner){
        if(!matches(owner)||!window_||editor_->window()!=window_.data())return false;
        const auto key=owner.binding_key(),revision=owner.revision_key();
        if(!QMetaObject::invokeMethod(root_.get(),"detachAutoHealEditor")||
           !await([&]{return editor_&&editor_->window()&&editor_->window()!=window_.data()&&
               panel_&&panel_->window()==editor_->window()&&editor_->window()->isVisible();}))return false;
        QPointer<QQuickWindow> floating=editor_->window();
        if(!floating||floating->objectName()!=QStringLiteral("autoHealFloatingWindow")||
           !matches(owner)||owner.binding_key()!=key||owner.revision_key()!=revision)return false;
        floating->close();
        return await([&]{return editor_&&panel_&&editor_->window()==window_.data()&&
            panel_->window()==window_.data()&&floating&&!floating->isVisible()&&matches(owner);})&&
            owner.binding_key()==key&&owner.revision_key()==revision;
    }
    bool excludes(Binding& owner){
        if(!matches(owner)||!owner.attached())return false;
        const auto disabled=[&](const char* name){
            const auto* item=root_->findChild<QQuickItem*>(QString::fromLatin1(name));
            return item&&!item->isEnabled();
        };
        QVariant result;
        const bool refused=QMetaObject::invokeMethod(root_.get(),"requestAuditionTarget",
            Q_RETURN_ARG(QVariant,result),Q_ARG(QVariant,QVariant{QStringLiteral("PREPARED")}))&&!result.toBool();
        return refused&&port_.retained()&&!port_.release_retired(true)&&!port_.close(false)&&
            root_->property("privateAutoHealReviewBlocked").toBool()&&
            !workspace(QStringLiteral("GOLD_AUTOMATCH"))&&!Host::release(*root_,owner,true)&&
            disabled("sourceOpenButton")&&disabled("playPauseButton")&&disabled("stopButton")&&
            !window_->close()&&window_->isVisible()&&matches(owner);
    }
    bool send(const QString& intent,qlonglong frame=0){
        if(!panel_)return false;
        QVariant gesture,result;
        if(!QMetaObject::invokeMethod(panel_.data(),"capture",Q_RETURN_ARG(QVariant,gesture),
            Q_ARG(QVariant,QVariant{intent})))return false;
        return QMetaObject::invokeMethod(panel_.data(),"dispatch",Q_RETURN_ARG(QVariant,result),
            Q_ARG(QVariant,gesture),Q_ARG(QVariant,QVariant{static_cast<double>(frame)}))&&result.toBool();
    }
    bool retryRetainedClose(){return port_.retained()&&port_.close(true);}
    bool refusePresentation(const std::shared_ptr<app::internal::RpPrivateWindowsStoppedReview>& review,
        const std::shared_ptr<Binding>& binding,bool expectRetained){
        if(!refusingHost_||!port_.ready()||!port_.recovery_key().isEmpty()||
           port_.present_admitted(review,binding,true))return false;
        if(expectRetained){
            if(!port_.retained()||port_.ready()||port_.recovery_key().isEmpty()||
               !review->active()||!review->revoked()||!binding->attached()||binding->available())return false;
            return await([&]{
                const auto* recovery=editor_->findChild<QQuickItem*>(QStringLiteral("autoHealPrivateRecovery"));
                const auto* action=editor_->findChild<QQuickItem*>(QStringLiteral("autoHealPrivateRecoveryClose"));
                const auto* source=root_->findChild<QQuickItem*>(QStringLiteral("sourceOpenButton"));
                return recovery&&recovery->isVisible()&&action&&action->isEnabled()&&
                    source&&!source->isEnabled()&&root_->property("privateAutoHealReviewBlocked").toBool()&&
                    !panel_->isVisible()&&Host::current(*root_)==nullptr;
            })&&!workspace(QStringLiteral("GOLD_AUTOMATCH"));
        }
        return !review->active()&&!binding->attached()&&!port_.retained()&&port_.ready()&&
            port_.recovery_key().isEmpty()&&!root_->property("privateAutoHealReviewBlocked").toBool();
    }
    QString recoveryKey()const{return port_.recovery_key();}
    bool recoveryClose(const QString& key,bool explicitChoice){
        if(!explicitChoice)return port_.closeRetainedKey(key,false);
        QVariant result;
        return root_&&QMetaObject::invokeMethod(root_.get(),"closePrivateReviewRecovery",
            Q_RETURN_ARG(QVariant,result),Q_ARG(QVariant,QVariant{key}))&&result.toBool();
    }
    bool recoveryReleased()const{
        return !port_.retained()&&port_.recovery_key().isEmpty()&&port_.ready()&&
            !root_->property("privateAutoHealReviewBlocked").toBool()&&
            !editor_->property("privateRecoveryPending").toBool();
    }
    bool closeReview(){
        if(!panel_)return false;
        QVariant gesture,result;
        if(!QMetaObject::invokeMethod(panel_.data(),"captureClose",Q_RETURN_ARG(QVariant,gesture)))return false;
        return QMetaObject::invokeMethod(panel_.data(),"dispatchClose",Q_RETURN_ARG(QVariant,result),
            Q_ARG(QVariant,gesture))&&result.toBool();
    }
    bool release(Binding& owner){
        if(owner.attached()||owner.available()||!port_.release_retired(true)||port_.retained()||
           Host::current(*root_)!=nullptr||root_->property("privateAutoHealReviewBlocked").toBool())return false;
        return workspace(QStringLiteral("GOLD_AUTOMATCH"))&&await([&]{
            const auto* source=root_->findChild<QQuickItem*>(QStringLiteral("sourceOpenButton"));
            return root_->property("masteringWorkspace").toBool()&&panel_&&!panel_->isVisible()&&
                !root_->property("privateAutoHealReviewAttached").toBool()&&source&&source->isEnabled();
        });
    }
    // Use real Main as the recovery view but a deliberately refusing
    // presentation boundary for the port. The native worker/binding are
    // real; no forged authority or available presentation is injected.
    template<class Session> bool initialize(Session& session,bool refusePresentation=false,QObject* scanModel=nullptr){
        engine_.addImportPath(QLibraryInfo::path(QLibraryInfo::QmlImportsPath));
        auto* ctx=engine_.rootContext();
        ctx->setContextProperty(QStringLiteral("privateReviewProductPort"),&port_);
        if(scanModel){
            QQmlEngine::setObjectOwnership(scanModel,QQmlEngine::CppOwnership);
            ctx->setContextProperty(QStringLiteral("rpOfflineScanViewModel"),scanModel);
        }
        ctx->setContextProperty(QStringLiteral("sourceSelection"),&session.source);
        ctx->setContextProperty(QStringLiteral("playbackTransport"),&session.transport);
        ctx->setContextProperty(QStringLiteral("auditionSelector"),&session.selector);
        ctx->setContextProperty(QStringLiteral("goldSelection"),&session.gold);
        ctx->setContextProperty(QStringLiteral("auditionRegion"),&session.region);
        ctx->setContextProperty(QStringLiteral("referenceRegion"),&session.referenceRegion);
        ctx->setContextProperty(QStringLiteral("projectSession"),&session.project);
        ctx->setContextProperty(QStringLiteral("dspChainAdapterModel"),session.adapterModel.get());
        ctx->setContextProperty(QStringLiteral("gainViewModel"),session.gainViewModel.get());
        ctx->setContextProperty(QStringLiteral("eqViewModel"),session.eqViewModel.get());
        ctx->setContextProperty(QStringLiteral("compressorViewModel"),session.compViewModel.get());
        ctx->setContextProperty(QStringLiteral("sourceWaveform"),&sourceWaveform_);
        ctx->setContextProperty(QStringLiteral("referenceWaveform"),&referenceWaveform_);
        ctx->setContextProperty(QStringLiteral("autoHealWaveform"),&healWaveform_);
        QQmlComponent component{&engine_};
        component.loadFromModule(QStringLiteral("Rgsml.Ui"),QStringLiteral("Main"));
        root_.reset(component.create());
        if(!root_){qWarning().noquote()<<component.errorString();return false;}
        window_=qobject_cast<QQuickWindow*>(root_.get());
        editor_=root_->findChild<QQuickItem*>(QStringLiteral("autoHealUnifiedEditor"));
        panel_=editor_?editor_->findChild<QQuickItem*>(QStringLiteral("autoHealPrivateReview")):nullptr;
        if(!window_||!editor_||!panel_)return false;
        if(refusePresentation){
            QQmlComponent refused{&engine_};
            refused.setData(R"qml(
import QtQml
QtObject {
    readonly property bool masteringWorkspace: false
    readonly property bool monitorExclusive: false
    readonly property bool pairedAuditionActive: false
    readonly property bool privateAutoHealReviewAttached: false
    readonly property var privateAutoHealReviewModel: null
    function setPrivateAutoHealReview(candidate) { return false }
}
)qml",QUrl{QStringLiteral("qrc:/rgsml/tests/refusing-private-host.qml")});
            refusingHost_.reset(refused.create());
            if(!refusingHost_||!port_.set_root(*refusingHost_))return false;
        }else if(!port_.set_root(*root_))return false;
        window_->show();
        return workspace(QStringLiteral("PREPARE_RESTORATION"))&&await([&]{
            return window_&&window_->isVisible()&&editor_&&editor_->isVisible()&&panel_&&
                !panel_->isVisible()&&!root_->property("masteringWorkspace").toBool()&&
                Host::current(*root_)==nullptr&&port_.ready()&&!port_.retained();
        });
    }
};
}
}
