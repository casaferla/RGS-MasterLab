#include <QCoreApplication>
#include <QGuiApplication>
#include <QLibraryInfo>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QScopedPointer>
#include <QStyleHints>
#include <QTest>
#include <QUrl>

class NumericFocusTest final : public QObject {
    Q_OBJECT
private slots:
    void sharedNumericFocusAndReplacement();
    void eqGraphCoordinatesAgree();
};

void NumericFocusTest::sharedNumericFocusAndReplacement()
{
    QQmlEngine engine;
    engine.addImportPath(QLibraryInfo::path(QLibraryInfo::QmlImportsPath));
    QQmlComponent component{&engine};
    component.setData(R"qml(
import QtQuick
import QtQuick.Window
import Rgsml.Ui 1.0
Window {
    width: 420
    height: 180
    visible: false
    Item {
        id: neutral
        objectName: "neutralFocus"
        focus: true
        StudioNumericField {
            x: 12; y: 10
            width: implicitWidth; height: implicitHeight
            fieldName: "first"
            labelText: "FIRST"
            rawText: "100"
            viewModel: null
        }
        StudioNumericField {
            x: 12; y: 70
            width: implicitWidth; height: implicitHeight
            fieldName: "second"
            labelText: "SECOND"
            rawText: "-12.5"
            viewModel: null
        }
    }
}
)qml",QUrl{QStringLiteral("qrc:/rgsml/tests/numeric-focus.qml")});
    QScopedPointer<QObject> owner{component.create()};
    QVERIFY2(owner,qPrintable(component.errorString()));
    auto* window=qobject_cast<QQuickWindow*>(owner.data());
    QVERIFY(window);
    auto* first=window->findChild<QQuickItem*>(QStringLiteral("firstInput"));
    auto* second=window->findChild<QQuickItem*>(QStringLiteral("secondInput"));
    auto* neutral=window->findChild<QQuickItem*>(QStringLiteral("neutralFocus"));
    QVERIFY(first&&second&&neutral);
    window->show();
    window->requestActivate();
    QTest::qWait(60);
    neutral->forceActiveFocus(Qt::OtherFocusReason);
    const auto centre=[](QQuickItem* item) {
        return item->mapToScene(QPointF(item->width()/2.0,item->height()/2.0)).toPoint();
    };
    const auto fullySelected=[](QQuickItem* item) {
        return item->hasActiveFocus()&&!item->property("text").toString().isEmpty()
            &&item->property("selectedText").toString()==item->property("text").toString();
    };
    // A real first click selects the whole value, including signs and decimals.
    QTest::mouseClick(window,Qt::LeftButton,Qt::NoModifier,centre(first));
    QTRY_VERIFY(fullySelected(first));
    // Actual Tab and Shift+Tab, without invoking selectAll from C++.
    QTest::keyClick(window,Qt::Key_Tab);
    QTRY_VERIFY(fullySelected(second));
    QTest::keyClick(window,Qt::Key_Backtab,Qt::ShiftModifier);
    QTRY_VERIFY(fullySelected(first));
    // Typing replaces rather than appends.
    QTest::keyClick(window,Qt::Key_7);
    QTRY_COMPARE(first->property("text").toString(),QStringLiteral("7"));
    QTest::mouseClick(window,Qt::LeftButton,Qt::NoModifier,centre(second));
    QTRY_VERIFY(fullySelected(second));
    // A second single click within the focused field remains ordinary cursor placement.
    // Do not turn this into a native double click / select-word gesture.
    QTest::qWait(QGuiApplication::styleHints()->mouseDoubleClickInterval()+50);
    QTest::mouseClick(window,Qt::LeftButton,Qt::NoModifier,centre(second));
    QTRY_VERIFY(second->hasActiveFocus()&&second->property("selectedText").toString().isEmpty());
    QTest::keyClick(window,Qt::Key_Backtab,Qt::ShiftModifier);
    QTRY_VERIFY(fullySelected(first));
    QTest::keyClick(window,Qt::Key_Backspace);
    QTRY_VERIFY(first->property("text").toString().isEmpty());
    QTest::keyClick(window,Qt::Key_Tab);
    QTRY_VERIFY(fullySelected(second));
    QTest::keyClick(window,Qt::Key_Delete);
    QTRY_VERIFY(second->property("text").toString().isEmpty());
    window->close();
}

void NumericFocusTest::eqGraphCoordinatesAgree()
{
    QQmlEngine engine;
    engine.addImportPath(QLibraryInfo::path(QLibraryInfo::QmlImportsPath));
    QQmlComponent component{&engine};
    component.setData(R"qml(
import QtQuick
import Rgsml.Ui 1.0
Item {
    id: fixture
    width: 680; height: 160
    property real endpoint: 19845
    QtObject {
        id: model
        property real maximumFrequencyHz: fixture.endpoint
        property var selectedBandResponsePoints: []
        property var combinedResponsePoints: []
        property bool showCombinedResponse: false
        property bool bypass: false
        property int bandCount: 0
        property bool responseSemantics: false
    }
    ParametricEqGraph { id: peq; anchors.fill: parent; viewModel: model }
    DynamicEqGraph { id: deq; anchors.fill: parent; viewModel: model }
    readonly property bool axesAgree: {
        if (peq.plotX !== 52 || peq.plotW !== width - 64
            || peq.plotX !== deq.plotX || peq.plotW !== deq.plotW
            || peq.plotY !== deq.plotY || peq.plotH !== deq.plotH
            || peq.maxFreq !== endpoint || deq.maxFreq !== endpoint) return false
        for (const f of [20, 50, 100, 200, 500, 1000, 2000, 5000, 10000, endpoint]) {
            if (peq.freqToX(f) !== deq.freqToX(f)) return false
        }
        return peq.xToFreq(peq.plotX + peq.plotW) === endpoint
            && deq.xToFreq(deq.plotX + deq.plotW) === endpoint
    }
}
)qml",QUrl{QStringLiteral("qrc:/rgsml/tests/eq-axis.qml")});
    QScopedPointer<QObject> owner{component.create()};
    QVERIFY2(owner,qPrintable(component.errorString()));
    for(const int width:{480,680,992,1800}) {
        QVERIFY(owner->setProperty("width",width));
        for(const double endpoint:{19845.0,20000.0}) {
            QVERIFY(owner->setProperty("endpoint",endpoint));
            QTRY_VERIFY(owner->property("axesAgree").toBool());
        }
    }
}

int main(int argc,char** argv)
{
    QQuickStyle::setStyle(QStringLiteral("Basic"));
    QGuiApplication application(argc,argv);
    NumericFocusTest test;
    return QTest::qExec(&test,argc,argv);
}

#include "test_numeric_focus.moc"
