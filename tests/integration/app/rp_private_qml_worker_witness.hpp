#pragma once
#include "internal/rp_private_review_gui_binding.hpp"
#include <QCoreApplication>
#include <QDebug>
#include <QLibraryInfo>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QString>
#include <QVariant>
#include <memory>

namespace rgsml::tests {
namespace {
// Test-only composition of the actual shared editor and actual QObject.
// The fixture owns neither native authority nor a physical audio endpoint.
class PrivateQmlWorkerWitness final {
    QQmlEngine engine_;
    std::unique_ptr<QObject> root_;
    QQuickItem* panel_{};
public:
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
    property var nativeOwner: null
    property var panel: null
    AutoHealEditor {
        anchors.fill: parent
        privateReviewModel: win.nativeOwner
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
    bool inject(app::internal::RpPrivateReviewGuiBinding& owner){
        if(!root_||!root_->setProperty("nativeOwner",QVariant::fromValue(static_cast<QObject*>(&owner))))return false;
        return panel_->isVisible()==owner.attached();
    }
};
}
}
