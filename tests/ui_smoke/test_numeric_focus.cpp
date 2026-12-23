#include "../../app/src/internal/ah_insight_projection.hpp"
#include "../../app/src/internal/ah_review_history.hpp"
#include "../../app/src/internal/ah_alternating_loop_clock.hpp"
#include "../../app/src/internal/ah_audition_selector_projection.hpp"
#include <QColor>
#include <QCoreApplication>
#include <QGuiApplication>
#include <QLibraryInfo>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QScopedPointer>
#include <QSet>
#include <QStyleHints>
#include <QStringList>
#include <QTest>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>

class NumericFocusTest final : public QObject {
    Q_OBJECT
private slots:
    void sharedNumericFocusAndReplacement();
    void eqGraphCoordinatesAgree();
    void autoMatchGlowTracksRolesWithoutSelectingRows();
    void extraDspRemovalControlKeepsStatusGeometryAndRequiresConfirmation();
    void directAutoMatchPushHasNoRotaryOrToggleMutation();
    void autoHealTypedProjectionRetainsOnlySignificantInstances();
    void autoHealAuditionPlanUsesAuthoritativeFrames();
    void autoHealAlternatingLoopClockUsesGeneratedAndConsumedFrames();
    void autoHealAuditionSelectorReflectsNativeArmOnly();
    void autoHealPrivateReviewQmlUsesExactOwnerGestures();
    void autoHealTypeGroupsAndTotalFollowRetainedInstances();
    void autoHealBulkVetoRequiresCompleteCurrentNativeReceipt();
    void autoHealFamilyTrashSharedGeometryAndEligibility();
    void autoHealBulkConfirmationRejectsChangedSnapshot();
    void autoHealNativeConfirmationReceiptIsSingleUseAndScoped();
    void autoHealReviewHistoryPlansOriginalOrderAndAtomicDecisions();
    void autoHealReviewTrashKeepsAuthoritativeSelection();
    void autoHealInsightTapeRetainsPreviousDiagram();
    void autoHealInsightTapeNativeProjectionLayout();
    void autoHealMathInsightIdentityStaleAndDc02();
    void autoHealOverviewHighlightExtendedSpanAvoidsDimming();
    void autoHealEventRibbonConfirmedRemoval();
    void autoHealDiagramResponsiveReviewBoundary();
    void autoHealDc02NativeReceiptScene();
    void autoHealV2DynamicSceneCoversAll80SchemasAndRealEvents();
    void autoHealNativeVariantListInteropAndValidation();
    void permanentAuditionSlotsProjectSignalRoles();
    void sharedEditorPopupGeometryAndClose();
    void vectorMatchIdentityDoesNotImplyActivity();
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

void NumericFocusTest::autoMatchGlowTracksRolesWithoutSelectingRows()
{
    QQmlEngine engine;
    engine.addImportPath(QLibraryInfo::path(QLibraryInfo::QmlImportsPath));
    QQmlComponent component{&engine};
    component.setData(R"qml(
import QtQuick
import QtQuick.Window
import Rgsml.Ui 1.0
Window {
    id: win
    width: 220
    height: 240
    visible: false
    property var evaluating: []
    property real sharedPhase: 0.42
    property int domainMask: 0
    property bool matching: false
    SequentialAnimation on sharedPhase {
        running: win.matching
        loops: Animation.Infinite
        NumberAnimation { from: 0.42; to: 1.0; duration: 1400; easing.type: Easing.InOutSine }
        NumberAnimation { from: 1.0; to: 0.42; duration: 1400; easing.type: Easing.InOutSine }
    }
    QtObject {
        id: activity
        property var evaluatingDspTypes: win.evaluating
    }
    QtObject {
        id: gain
        property string instanceId: "gain"
        property string typeId: "rgsml.dsp.gain"
        property string editorContentKey: "INPUT_GAIN"
        property string displayName: "Module"
        property string configurationState: "Default"
        property string stateText: "Default"
        property string familyAccent: "#6683A1"
        property bool bypassSupported: true
        property bool bypass: true
        property bool nonProcessingService: false
        property bool hasError: false
    }
    QtObject {
        id: eq
        property string instanceId: "eq"
        property string typeId: "rgsml.dsp.parametric-eq"
        property string editorContentKey: "PARAMETRIC_EQ"
        property string displayName: "Module"
        property string configurationState: "Default"
        property string stateText: "Default"
        property string familyAccent: "#6683A1"
        property bool bypassSupported: true
        property bool bypass: true
        property bool nonProcessingService: false
        property bool hasError: false
    }
    QtObject {
        id: service
        property string instanceId: "service"
        property string typeId: "rgsml.dsp.gain"
        property string editorContentKey: "MASTER_MONITOR"
        property string displayName: "Module"
        property string configurationState: "Default"
        property string stateText: "Default"
        property string familyAccent: "#6683A1"
        property bool bypassSupported: true
        property bool bypass: true
        property bool nonProcessingService: true
        property bool hasError: false
    }
    QtObject {
        id: chain
        property var modules: [gain, eq, service]
        property int selectedIndex: 0
        property string selectedInstanceId: "gain"
        function selectModuleByInstanceId(value) { selectedInstanceId = value }
    }
    DspChainSelector {
        id: selector
        anchors.fill: parent
        adapterModel: chain
        autoMatchModel: activity
        breathingPhase: win.sharedPhase
        presetController: null
    }
    // Real knob component, same phase binding and domain gating as Main.
    StudioMatchKnob {
        id: tonalKnob
        x: 8; y: 180; width: 42; height: width
        value: 80
        breathingEnabled: win.matching && (win.domainMask & 1) !== 0
        breathingPhase: win.sharedPhase
    }
    StudioMatchKnob {
        id: stereoKnob
        x: 58; y: 180; width: 42; height: width
        value: 95
        breathingEnabled: win.matching && (win.domainMask & 4) !== 0
        breathingPhase: win.sharedPhase
    }
    StudioMatchKnob {
        id: zeroKnob
        x: 108; y: 180; width: 42; height: width
        value: 0
        breathingEnabled: win.matching
        breathingPhase: win.sharedPhase
    }
    readonly property bool tonalArc: tonalKnob.breathingArcActive
    readonly property bool stereoArc: stereoKnob.breathingArcActive
    readonly property bool zeroArc: zeroKnob.breathingArcActive
    readonly property real tonalGlow: tonalKnob.breathingArcOpacity
    readonly property real stereoGlow: stereoKnob.breathingArcOpacity
    readonly property real zeroGlow: zeroKnob.breathingArcOpacity
    readonly property real tonalValue: tonalKnob.value
    readonly property real stereoValue: stereoKnob.value
    readonly property bool rowsReady: selector.rowGeneration >= 3 && !!selector.rowAt(0) && !!selector.rowAt(1) && !!selector.rowAt(2)
    readonly property bool gainLit: rowsReady && selector.rowAt(0).candidateEvaluating
    readonly property bool eqLit: rowsReady && selector.rowAt(1).candidateEvaluating
    readonly property bool serviceLit: rowsReady && selector.rowAt(2).candidateEvaluating
    readonly property string selectedId: chain.selectedInstanceId
    readonly property real eqGlowOpacity: rowsReady ? selector.rowAt(1).candidateGlowOpacity : 0
    readonly property real eqBreathOpacity: rowsReady ? selector.rowAt(1).candidateBreathOpacity : 0
    readonly property bool eqBypassed: eq.bypass
}
)qml",QUrl{QStringLiteral("qrc:/rgsml/tests/automatch-glow.qml")});
    QScopedPointer<QObject> owner{component.create()};
    QVERIFY2(owner,qPrintable(component.errorString()));
    auto* window=qobject_cast<QQuickWindow*>(owner.data());
    QVERIFY(window);
    window->show();
    QTRY_VERIFY(owner->property("rowsReady").toBool());
    QVERIFY(!owner->property("gainLit").toBool()&&!owner->property("eqLit").toBool());
    QCOMPARE(owner->property("eqGlowOpacity").toDouble(),0.0);
    QVERIFY(owner->setProperty("matching",true));
    QVERIFY(owner->setProperty("domainMask",1));
    QVERIFY(owner->setProperty("evaluating",QStringList{QStringLiteral("rgsml.dsp.parametric-eq")}));
    QTRY_VERIFY(owner->property("eqLit").toBool());
    QTRY_VERIFY(owner->property("eqGlowOpacity").toDouble()>0.95);
    QTRY_VERIFY(owner->property("tonalArc").toBool());
    QVERIFY(!owner->property("stereoArc").toBool()&&!owner->property("zeroArc").toBool());
    QTRY_VERIFY(qAbs(owner->property("tonalGlow").toDouble()-owner->property("eqBreathOpacity").toDouble())<0.02);
    const auto pulse=owner->property("eqBreathOpacity").toDouble();
    QTRY_VERIFY(qAbs(owner->property("eqBreathOpacity").toDouble()-pulse)>0.08);
    QVERIFY(!owner->property("gainLit").toBool()&&!owner->property("serviceLit").toBool());
    QVERIFY(owner->setProperty("domainMask",4));
    QTRY_VERIFY(!owner->property("tonalArc").toBool()&&owner->property("stereoArc").toBool());
    QTRY_VERIFY(owner->property("tonalGlow").toDouble()<0.01);
    QTRY_VERIFY(qAbs(owner->property("stereoGlow").toDouble()-owner->property("eqBreathOpacity").toDouble())<0.02);
    QVERIFY(owner->setProperty("domainMask",5));
    QTRY_VERIFY(owner->property("tonalArc").toBool()&&owner->property("stereoArc").toBool());
    QVERIFY(!owner->property("zeroArc").toBool());
    QCOMPARE(owner->property("zeroGlow").toDouble(),0.0);
    QVERIFY(owner->setProperty("evaluating",QStringList{QStringLiteral("rgsml.dsp.gain"),QStringLiteral("rgsml.dsp.parametric-eq")}));
    QTRY_VERIFY(owner->property("gainLit").toBool()&&owner->property("eqLit").toBool());
    QVERIFY(!owner->property("serviceLit").toBool());
    QCOMPARE(owner->property("selectedId").toString(),QStringLiteral("gain"));
    QVERIFY(owner->setProperty("evaluating",QStringList{}));
    QTRY_VERIFY(!owner->property("gainLit").toBool()&&!owner->property("eqLit").toBool());
    QTRY_VERIFY(owner->property("eqGlowOpacity").toDouble()<0.01);
    QVERIFY(owner->property("eqBypassed").toBool());
    QVERIFY(owner->setProperty("matching",false));
    QTRY_VERIFY(owner->property("tonalGlow").toDouble()<0.01&&owner->property("stereoGlow").toDouble()<0.01);
    QCOMPARE(owner->property("tonalValue").toDouble(),80.0);
    QCOMPARE(owner->property("stereoValue").toDouble(),95.0);
}

void NumericFocusTest::extraDspRemovalControlKeepsStatusGeometryAndRequiresConfirmation()
{
    QQmlEngine engine;
    engine.addImportPath(QLibraryInfo::path(QLibraryInfo::QmlImportsPath));
    QQmlComponent component{&engine};
    component.setData(R"qml(
import QtQuick
import QtQuick.Window
import Rgsml.Ui 1.0
Window {
    id: win
    width: 580; height: 320
    visible: false
    property bool removalAvailable: true
    property int removalCalls: 0
    property string removedId: ""
    property string selectedId: "extra"
    QtObject {
        id: primary
        property string instanceId: "primary"
        property string typeId: "rgsml.dsp.parametric-eq"
        property string editorContentKey: "PARAMETRIC_EQ"
        property string displayName: "Parametric EQ"
        property string configurationState: "Manual"
        property string stateText: "Manual Edit"
        property string familyAccent: "#6683A1"
        property bool bypassSupported: true
        property bool bypass: true
        property bool nonProcessingService: false
        property bool hasError: false
    }
    QtObject {
        id: extra
        property string instanceId: "extra"
        property string typeId: "rgsml.dsp.multiband-eq"
        property string editorContentKey: "PARAMETRIC_EQ"
        property string displayName: "Multi-Band EQ"
        property string configurationState: "Manual"
        property string stateText: "Manual Edit"
        property string familyAccent: "#6683A1"
        property bool bypassSupported: true
        property bool bypass: true
        property bool nonProcessingService: false
        property bool hasError: false
    }
    QtObject {
        id: chain
        property var modules: [primary, extra]
        property int selectedIndex: win.selectedId === "extra" ? 1 : 0
        property string selectedInstanceId: win.selectedId
        signal changed()
        signal ordinaryRemovalAvailabilityChanged()
        signal ordinaryRemovalRejected(string reason)
        function isOrdinaryRemovalTarget(id) { return id === "extra" }
        function canRemoveOrdinaryModule(id) { return isOrdinaryRemovalTarget(id) && win.removalAvailable }
        function requestRemoveOrdinaryModule(id) {
            win.removalCalls += 1
            win.removedId = id
            return true
        }
        function selectModuleByInstanceId(id) { win.selectedId = id }
        function canChangeOrdinaryRemovalHistory(redo) { return false }
    }
    onRemovalAvailableChanged: chain.ordinaryRemovalAvailabilityChanged()
    DspChainSelector {
        id: selector
        width: 180; anchors.top: parent.top; anchors.bottom: parent.bottom
        adapterModel: chain
        presetController: null
    }
    readonly property bool rowsReady: selector.rowGeneration >= 2 && !!selector.rowAt(0) && !!selector.rowAt(1)
    readonly property Item primaryRow: rowsReady ? selector.rowAt(0) : null
    readonly property Item extraRow: rowsReady ? selector.rowAt(1) : null
    readonly property Item chainSelector: selector
}
)qml",QUrl{QStringLiteral("qrc:/rgsml/tests/extra-dsp-removal.qml")});
    QScopedPointer<QObject> owner{component.create()};
    QVERIFY2(owner,qPrintable(component.errorString()));
    auto* window=qobject_cast<QQuickWindow*>(owner.data());QVERIFY(window);
    window->show();window->requestActivate();
    QTRY_VERIFY(owner->property("rowsReady").toBool());
    // Repeater delegates belong to the visual tree, not necessarily the
    // window's QObject ownership tree. Start at the authoritative rowAt()
    // handles and walk childItems(), retaining the actual production controls.
    auto* primaryRow=owner->property("primaryRow").value<QQuickItem*>();
    auto* extraRow=owner->property("extraRow").value<QQuickItem*>();
    auto* selector=owner->property("chainSelector").value<QQuickItem*>();
    QVERIFY(primaryRow);
    QVERIFY(extraRow);
    QVERIFY(selector);
    const auto visualFind=[](auto&& self,QQuickItem* root,const QString& name)->QQuickItem* {
        if (!root) return nullptr;
        if (root->objectName()==name) return root;
        for (auto* child:root->childItems())
            if (auto* found=self(self,child,name)) return found;
        return nullptr;
    };
    auto* originalIcon=visualFind(visualFind,primaryRow,QStringLiteral("dspChainModuleIcon_0"));
    auto* extraIcon=visualFind(visualFind,extraRow,QStringLiteral("dspChainModuleIcon_1"));
    QVERIFY(originalIcon&&extraIcon);
    QCOMPARE(originalIcon->property("kind").toString(),QStringLiteral("module-eq"));
    QCOMPARE(extraIcon->property("kind").toString(),QStringLiteral("module-multiband-eq"));
    QCOMPARE(originalIcon->width(),16.0);
    QCOMPARE(extraIcon->width(),16.0);
    auto* originalButton=visualFind(visualFind,primaryRow,QStringLiteral("dspChainRemoveButton_0"));
    auto* button=visualFind(visualFind,extraRow,QStringLiteral("dspChainRemoveButton_1"));
    auto* state=visualFind(visualFind,extraRow,QStringLiteral("dspChainStateText_1"));
    auto* originalState=visualFind(visualFind,primaryRow,QStringLiteral("dspChainStateText_0"));
    auto* title=visualFind(visualFind,extraRow,QStringLiteral("dspChainModuleTitle_1"));
    auto* dialog=selector->findChild<QObject*>(QStringLiteral("dspChainRemoveConfirmation"));
    if (!dialog) dialog=window->findChild<QObject*>(QStringLiteral("dspChainRemoveConfirmation"));
    QVERIFY2(originalButton,"primary remove control missing");
    QVERIFY2(button,"extra remove control missing");
    QVERIFY2(state,"extra status missing");
    QVERIFY2(originalState,"primary status missing");
    QVERIFY2(title,"extra title missing");
    QVERIFY2(dialog,"confirmation dialog missing");
    QTRY_VERIFY(button->isVisible()&&button->isEnabled());
    QVERIFY(!originalButton->isVisible());
    QCOMPARE(state->property("text").toString(),QStringLiteral("Bypass · Manual"));
    QCOMPARE(originalState->property("text").toString(),QStringLiteral("Bypass · Manual Edit"));
    QCOMPARE(button->width(),24.0);
    QCOMPARE(button->height(),24.0);
    QCOMPARE(button->parentItem(),extraRow);
    QCOMPARE(extraRow->width()-button->x()-button->width(),1.0);
    QCOMPARE(extraRow->height()-button->y()-button->height(),1.0);
    const auto width=state->width();
    const auto titleWidth=title->width();
    QVERIFY(width>0.0);
    const auto statusRight=state->mapToItem(extraRow,QPointF(width,0.0)).x();
    QVERIFY(statusRight<=button->x()+0.01);
    QVERIFY(button->x()-statusRight<=1.01);
    QVERIFY(owner->setProperty("removalAvailable",false));
    QTRY_VERIFY(!button->isEnabled());
    QCOMPARE(state->width(),width);
    QCOMPARE(title->width(),titleWidth);
    QVERIFY(owner->setProperty("removalAvailable",true));
    QTRY_VERIFY(button->isEnabled());
    const auto centre=[button]{return button->mapToScene(QPointF(button->width()/2.0,button->height()/2.0)).toPoint();};
    QTest::mouseClick(window,Qt::LeftButton,Qt::NoModifier,centre());
    QTRY_VERIFY(dialog->property("visible").toBool());
    QCOMPARE(owner->property("removalCalls").toInt(),0);
    QVERIFY(QMetaObject::invokeMethod(dialog,"reject"));
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QCOMPARE(owner->property("removalCalls").toInt(),0);
    QTest::mouseClick(window,Qt::LeftButton,Qt::NoModifier,centre());
    QTRY_VERIFY(dialog->property("visible").toBool());
    QVERIFY(QMetaObject::invokeMethod(dialog,"accept"));
    QTRY_COMPARE(owner->property("removalCalls").toInt(),1);
    QCOMPARE(owner->property("removedId").toString(),QStringLiteral("extra"));
    QCOMPARE(owner->property("selectedId").toString(),QStringLiteral("extra"));
}

void NumericFocusTest::directAutoMatchPushHasNoRotaryOrToggleMutation()
{
    QQmlEngine engine;
    engine.addImportPath(QLibraryInfo::path(QLibraryInfo::QmlImportsPath));
    QQmlComponent component{&engine};
    component.setData(R"qml(
import QtQuick
import QtQuick.Window
import Rgsml.Ui 1.0
Window {
    id: win
    width: 180; height: 140
    visible: false
    property int commands: 0
    property int toggles: 0
    property int edits: 0
    StudioMatchKnob {
        id: push
        objectName: "directPush"
        x: 50; y: 30
        width: 66; height: width
        directEndpoint: true
        // Explicit direct push mode must not depend on toggle mode.
        selectionMode: false
        value: 81
        endpointAvailable: true
        endpointValue: 37.2
        onDirectActivated: ++win.commands
        onSelectionToggled: ++win.toggles
        onValueEdited: ++win.edits
    }
    readonly property bool reliefValid: push.directReliefValid()
}
)qml",QUrl{QStringLiteral("qrc:/rgsml/tests/direct-push.qml")});
    QScopedPointer<QObject> owner{component.create()};
    QVERIFY2(owner,qPrintable(component.errorString()));
    auto* window=qobject_cast<QQuickWindow*>(owner.data());
    QVERIFY(window);
    auto* push=window->findChild<QQuickItem*>(QStringLiteral("directPush"));
    auto* face=window->findChild<QQuickItem*>(QStringLiteral("autoMatchDirectFace"));
    auto* readout=window->findChild<QQuickItem*>(QStringLiteral("autoMatchCenterReadout"));
    QVERIFY(push&&face&&readout);
    window->show();
    window->requestActivate();
    QTRY_VERIFY(owner->property("reliefValid").toBool());
    QVERIFY(!push->property("rotaryPointerVisible").toBool());
    QVERIFY(readout->isVisible());
    QCOMPARE(readout->property("text").toString(),QStringLiteral("37%"));
    // The shared direct endpoint follows its accent, including Total.
    // Test all domain hues plus the fixture's original accent.
    const auto originalAccent=push->property("accentColor").value<QColor>();
    for(const auto& hue:{originalAccent,QColor("#E5BC55"),QColor("#AA76E8"),
                          QColor("#40B9E8"),QColor("#5ACB78")}) {
        QVERIFY(push->setProperty("accentColor",hue));
        QTRY_COMPARE(readout->property("color").value<QColor>(),hue);
        QVERIFY(push->setProperty("endpointValue",0.0));
        QTRY_COMPARE(readout->property("text").toString(),QStringLiteral("0%"));
        QCOMPARE(readout->property("color").value<QColor>(),hue);
        QVERIFY(push->setProperty("endpointValue",-4.7));
        QTRY_COMPARE(readout->property("text").toString(),QStringLiteral("-5%"));
        QCOMPARE(readout->property("color").value<QColor>(),hue);
        QVERIFY(push->setProperty("endpointValue",37.2));
    }
    const QPoint centre=push->mapToScene(QPointF(33,33)).toPoint();
    QTest::mousePress(window,Qt::LeftButton,Qt::NoModifier,centre);
    QTRY_VERIFY(push->property("directDown").toBool());
    QTRY_VERIFY(face->y()>=2.0);
    QCOMPARE(readout->property("color").value<QColor>(),push->property("accentColor").value<QColor>());
    QCOMPARE(owner->property("commands").toInt(),0);
    QTest::mouseRelease(window,Qt::LeftButton,Qt::NoModifier,centre);
    QTRY_COMPARE(owner->property("commands").toInt(),1);
    QTRY_VERIFY(qAbs(face->y())<0.01);
    push->forceActiveFocus();
    QTest::keyPress(window,Qt::Key_Space);
    QTRY_VERIFY(push->property("directDown").toBool());
    QCOMPARE(owner->property("commands").toInt(),1);
    QTest::keyRelease(window,Qt::Key_Space);
    QTRY_COMPARE(owner->property("commands").toInt(),2);
    QTest::keyClick(window,Qt::Key_Return);
    QTRY_COMPARE(owner->property("commands").toInt(),3);
    QTest::keyClick(window,Qt::Key_Up);
    QTest::keyClick(window,Qt::Key_Home);
    QTest::keyClick(window,Qt::Key_End);
    QCOMPARE(push->property("value").toDouble(),81.0);
    QCOMPARE(owner->property("toggles").toInt(),0);
    QCOMPARE(owner->property("edits").toInt(),0);
    QCOMPARE(owner->property("commands").toInt(),3);
    QVERIFY(push->setProperty("endpointValue",-4.7));
    QTRY_COMPARE(readout->property("text").toString(),QStringLiteral("-5%"));
    QCOMPARE(push->property("fraction").toDouble(),0.0);
    QVERIFY(push->setProperty("endpointAvailable",false));
    QTRY_COMPARE(readout->property("text").toString(),QStringLiteral("—"));
    QVERIFY(push->setProperty("editable",false));
    QTest::mouseClick(window,Qt::LeftButton,Qt::NoModifier,centre);
    QCOMPARE(owner->property("commands").toInt(),3);
    QCOMPARE(owner->property("toggles").toInt(),0);
    QCOMPARE(owner->property("edits").toInt(),0);
    window->close();
}

void NumericFocusTest::autoHealReviewTrashKeepsAuthoritativeSelection()
{
    QQmlEngine engine;
    engine.addImportPath(QLibraryInfo::path(QLibraryInfo::QmlImportsPath));
    QQmlComponent component{&engine};
    component.setData(R"qml(
import QtQuick
import QtQuick.Window
import Rgsml.Ui 1.0
Window {
    id: fixture
    width: 413; height: 352; visible: false
    property int selections: 0
    property int restores: 0
    property int auditions: 0
    property string lastIdentity: ""
    AutoHealReviewTrash {
        id: trash
        objectName: "reviewTrashFixture"
        anchors.fill: parent
        onSelectionRequested: (owner,instanceId) => {
            fixture.selections++
            fixture.lastIdentity=owner+"/"+instanceId
        }
        onRestoreRequested: (owner,instanceId) => {
            fixture.restores++
            fixture.lastIdentity=owner+"/"+instanceId
        }
        onAuditionRequested: (owner,instanceId) => {
            fixture.auditions++
            fixture.lastIdentity=owner+"/"+instanceId
        }
    }
    property string markerOwner: "12:1"
    property bool markerReady: true
    AutoHealOverviewHighlight {
        objectName: "reviewHighlightFixture"
        width: fixture.width; height: 25
        ownerKey: fixture.markerOwner
        fullSourceReady: fixture.markerReady
        selection: trash.selectedHighlight
    }
    function row(id,pending) {
        return {instanceId:id,diagramId:"fixture-diagram",titleText:"Fixture",
                moduleText:"Fixture module",scopeText:"Local fixture",
                restoreAllowed:true,auditionAllowed:true,pending:pending,
                highlight:{scope:"local",first:0.25,end:0.5}}
    }
    function seed() {
        return trash.setSnapshot("12:1",[row("9007199254740993",false),row("9007199254740994",true)])
    }
    function selectFirst() { return trash.selectInstance("9007199254740993") }
    function selectSecond() { return trash.selectInstance("9007199254740994") }
    function restore() { return trash.requestRestore() }
    function audition() { return trash.requestAudition() }
    function duplicate() { return trash.setSnapshot("12:1",[row("x",false),row("x",false)]) }
    function reorder() {
        return trash.setSnapshot("12:1",[row("9007199254740994",true),row("9007199254740993",false)])
    }
    function replaceOwner() { return trash.setSnapshot("12:2",[row("9007199254740993",false)]) }
}
)qml",QUrl{QStringLiteral("qrc:/rgsml/tests/autoheal-review-trash.qml")});
    QScopedPointer<QObject> owner{component.create()};
    QVERIFY2(owner,qPrintable(component.errorString()));
    auto* window=qobject_cast<QQuickWindow*>(owner.data());
    QVERIFY(window);
    auto* trash=window->findChild<QQuickItem*>(QStringLiteral("reviewTrashFixture"));
    auto* highlight=window->findChild<QQuickItem*>(QStringLiteral("reviewHighlightFixture"));
    QVERIFY(trash&&highlight);
    const auto call=[&](const char* method) {
        QVariant result;
        return QMetaObject::invokeMethod(window,method,Q_RETURN_ARG(QVariant,result))&&result.toBool();
    };
    window->show();
    QVERIFY(call("seed"));
    QCOMPARE(trash->property("entryCount").toInt(),2);
    QVERIFY(!call("restore"));
    QVERIFY(call("selectFirst"));
    QCOMPARE(window->property("selections").toInt(),1);
    QTRY_VERIFY(highlight->property("validSelection").toBool());
    QVERIFY(qAbs(highlight->property("firstX").toDouble()-highlight->width()*0.25)<0.001);
    QVERIFY(qAbs(highlight->property("endX").toDouble()-highlight->width()*0.5)<0.001);
    window->resize(511,352);
    QTRY_VERIFY(qAbs(highlight->property("firstX").toDouble()-127.75)<0.001);
    QVERIFY(window->setProperty("markerOwner",QStringLiteral("12:2")));
    QTRY_VERIFY(!highlight->property("validSelection").toBool());
    QVERIFY(window->setProperty("markerOwner",QStringLiteral("12:1")));
    QTRY_VERIFY(highlight->property("validSelection").toBool());
    QVERIFY(window->setProperty("markerReady",false));
    QTRY_VERIFY(!highlight->property("validSelection").toBool());
    QVERIFY(window->setProperty("markerReady",true));
    QTRY_VERIFY(highlight->property("validSelection").toBool());
    QCOMPARE(window->property("restores").toInt(),0);
    QCOMPARE(window->property("auditions").toInt(),0);
    QVERIFY(call("audition"));
    QVERIFY(call("restore"));
    QCOMPARE(window->property("lastIdentity").toString(),QStringLiteral("12:1/9007199254740993"));
    QCOMPARE(window->property("restores").toInt(),1);
    QCOMPARE(window->property("auditions").toInt(),1);
    QCOMPARE(trash->property("entryCount").toInt(),2); // no optimistic removal
    QVERIFY(!call("duplicate"));
    QVERIFY(call("reorder"));
    QCOMPARE(trash->property("selectedId").toString(),QStringLiteral("9007199254740993"));
    QVERIFY(call("selectSecond"));
    QVERIFY(!call("restore"));
    QVERIFY(!call("audition"));
    QVERIFY(call("replaceOwner"));
    QVERIFY(trash->property("selectedId").toString().isEmpty());
    QVERIFY(!call("restore"));
    window->close();
}

void NumericFocusTest::autoHealReviewHistoryPlansOriginalOrderAndAtomicDecisions()
{
    using namespace rgsml::app::ah_insight;
    const RunKey run{31,1};
    const Mapping click{"click","repair"};
    const Mapping hum{"hum","repair-hum"};
    const Region first{10,20,1};
    const Region second{15,25,1};
    const Region third{30,40,1};
    Projection p;
    QVERIFY(p.begin(run,{click,hum}));
    const auto event=[&](Id seq,Id id,Stage stage) {
        return Event{run,seq,id,id==2?hum:click,stage,
            id==1?first:id==2?second:third};
    };
    QVERIFY(p.ingest(event(1,1,Stage::candidate_started)));
    QVERIFY(p.ingest(event(2,1,Stage::intervention_applied)));
    QVERIFY(p.ingest(event(3,2,Stage::candidate_started)));
    QVERIFY(p.ingest(event(4,2,Stage::intervention_applied)));
    QVERIFY(p.ingest(event(5,3,Stage::candidate_started)));
    QVERIFY(p.ingest(event(6,3,Stage::intervention_applied)));
    ReviewHistory history(p,run);
    QVERIFY(history.current());
    QVERIFY(!history.undo());
    QVERIFY(!history.redo());
    const auto selection=p.bulk_review_selection(run,{click});
    QVERIFY(selection.has_value());
    const auto veto=history.veto(*selection);
    QVERIFY(veto.has_value());
    QVERIFY(veto->retained_in_original_order==std::vector<Id>{2});
    const auto oldTrace=p.trace();
    QVERIFY(!history.acknowledge(*veto,{event(7,1,Stage::review_veto_committed)}));
    QVERIFY(p.trace()==oldTrace);
    QCOMPARE(history.undo_count(),std::size_t(0));
    auto forged=*veto;
    forged.retained_in_original_order.clear();
    QVERIFY(!history.acknowledge(forged,{event(7,1,Stage::review_veto_committed),
        event(8,3,Stage::review_veto_committed)}));
    auto prepared=history.prepare_acknowledgement(*veto,{event(7,1,Stage::review_veto_committed),
        event(8,3,Stage::review_veto_committed)});
    QVERIFY(prepared);
    QCOMPARE(history.undo_count(),std::size_t(0));
    QVERIFY(p.trace()==oldTrace);
    QVERIFY(history.publish_acknowledgement(std::move(*prepared)));
    QVERIFY(!history.publish_acknowledgement(std::move(*prepared)));
    QCOMPARE(history.undo_count(),std::size_t(1));
    QCOMPARE(p.review_trash().size(),std::size_t(2));
    QVERIFY(!history.acknowledge(*veto,{}));
    const auto undo=history.undo();
    QVERIFY(undo.has_value());
    QVERIFY((undo->retained_in_original_order==std::vector<Id>{1,2,3}));
    QVERIFY(history.acknowledge(*undo,{event(9,1,Stage::review_restore_committed),
        event(10,3,Stage::review_restore_committed)}));
    QCOMPARE(history.redo_count(),std::size_t(1));
    QVERIFY(p.review_trash().empty());
    const auto redo=history.redo();
    QVERIFY(redo.has_value());
    QVERIFY(history.acknowledge(*redo,{event(11,1,Stage::review_veto_committed),
        event(12,3,Stage::review_veto_committed)}));
    const auto selective=history.restore({3});
    QVERIFY(selective.has_value());
    QVERIFY((selective->retained_in_original_order==std::vector<Id>{2,3}));
    QVERIFY(!history.restore({3,3}));
    QVERIFY(!history.restore({2}));
    QVERIFY(history.acknowledge(*selective,{event(13,3,Stage::review_restore_committed)}));
    QCOMPARE(history.undo_count(),std::size_t(2));
    const auto undoSelective=history.undo();
    QVERIFY(undoSelective.has_value());
    QVERIFY(history.acknowledge(*undoSelective,{event(14,3,Stage::review_veto_committed)}));
    QCOMPARE(history.redo_count(),std::size_t(1));
    const auto alternate=history.restore({1});
    QVERIFY(alternate.has_value());
    QVERIFY((alternate->retained_in_original_order==std::vector<Id>{1,2}));
    QVERIFY(history.acknowledge(*alternate,{event(15,1,Stage::review_restore_committed)}));
    QCOMPARE(history.redo_count(),std::size_t(0));
    QCOMPARE(history.undo_count(),std::size_t(2));
    QVERIFY(p.ingest(event(16,4,Stage::candidate_started)));
    QVERIFY(!history.current()); // external owner change: no stale history commands
    QVERIFY(!history.undo());
    QVERIFY(p.begin({31,2},{click,hum}));
    QVERIFY(!history.current());
}

void NumericFocusTest::autoHealNativeConfirmationReceiptIsSingleUseAndScoped()
{
    using namespace rgsml::app::ah_insight;
    const RunKey run{9007199254740993ULL,1};
    const Mapping a{"click-a","repair-a"};
    const Mapping b{"click-b","repair-b"};
    const Region first{10,12,1};
    const Region second{20,23,1};
    Projection p;
    QVERIFY(p.begin(run,{a,b}));
    QVERIFY(p.ingest(Event{run,1,1,a,Stage::candidate_started,first}));
    QVERIFY(p.ingest(Event{run,2,1,a,Stage::intervention_applied,first}));
    QVERIFY(p.ingest(Event{run,3,2,a,Stage::candidate_started,second}));
    QVERIFY(p.ingest(Event{run,4,2,a,Stage::intervention_applied,second}));
    QVERIFY(p.ingest(Event{run,5,3,b,Stage::candidate_started,first}));
    QVERIFY(p.ingest(Event{run,6,3,b,Stage::intervention_applied,first}));
    ReviewConfirmation broker(p);
    using Scope=ReviewConfirmation::Scope;
    const auto consume=[&](const ReviewConfirmation::View& v,bool allowed=true) {
        return broker.consume(v.owner_key,v.revision_key,v.receipt_key,v.scope,v.target_key,v.count,allowed);
    };
    QVERIFY(!broker.issue_group(run,Scope::family,"click","Declick",{a,b},false));
    QVERIFY(!broker.issue_group(run,Scope::type,"click","Declick",{a,b},true));
    auto single=broker.issue_instance(run,2,"Single click",true);
    QVERIFY(single.has_value());
    QCOMPARE(single->count,std::size_t(1));
    QCOMPARE(QString::fromStdString(single->owner_key),QStringLiteral("9007199254740993:1"));
    auto family=broker.issue_group(run,Scope::family,"click","Declick",{a,b},true);
    QVERIFY(family.has_value());
    QCOMPARE(family->count,std::size_t(3));
    QVERIFY(!consume(*single)); // old confirmation cannot consume new receipt
    QVERIFY(broker.current(true)==family);
    QVERIFY(!broker.current(false));
    auto forged=*family;
    forged.count=2;
    QVERIFY(!consume(forged));
    QVERIFY(!consume(*family)); // consumed rejected receipt
    family=broker.issue_group(run,Scope::family,"click","Declick",{a,b},true);
    QVERIFY(family.has_value());
    QVERIFY(!consume(*family,false));
    QVERIFY(!consume(*family));
    single=broker.issue_instance(run,2,"Single click",true);
    QVERIFY(single.has_value());
    const auto selected=consume(*single);
    QVERIFY(selected.has_value());
    QVERIFY(selected->single_instance==Id(2));
    QVERIFY(selected->instances==std::vector<Id>{2});
    QVERIFY(!consume(*single));
    QVERIFY(p.review_trash().empty()); // confirmation does not mutate projection
    QVERIFY(p.ingest_bulk_veto(*selected,{Event{run,7,2,a,Stage::review_veto_committed,second}}));
    QCOMPARE(p.review_trash().size(),std::size_t(1));
    QVERIFY(!broker.issue_instance(run,2,"Single click",true));
    family=broker.issue_group(run,Scope::family,"click","Declick",{a,b},true);
    QVERIFY(family.has_value());
    QCOMPARE(family->count,std::size_t(2));
    QVERIFY(p.ingest(Event{run,8,2,a,Stage::review_restore_committed,second}));
    QVERIFY(!broker.current(true));
    QVERIFY(!consume(*family));
    family=broker.issue_group(run,Scope::family,"click","Declick",{a,b},true);
    QVERIFY(family.has_value());
    QVERIFY(p.begin({run.generation,2},{a,b}));
    QVERIFY(!consume(*family));
}

void NumericFocusTest::autoHealAlternatingLoopClockUsesGeneratedAndConsumedFrames()
{
    using Clock=rgsml::app::ah_insight::AlternatingLoopClock;
    using Arm=Clock::Arm;
    QVERIFY(!Clock::create(10,10,10,Arm::with_intervention,true));
    QVERIFY(!Clock::create(10,20,20,Arm::with_intervention,true));
    const auto clock=Clock::create(10,20,10,Arm::with_intervention,true);
    QVERIFY(clock);
    QVERIFY(!clock->block(0,0));
    const auto first=clock->block(0,17);
    QVERIFY(first);
    QCOMPARE(first->first,Clock::Frame(10));
    QCOMPARE(first->count,Clock::Frame(10));
    QVERIFY(first->arm==Arm::with_intervention);
    const auto second=clock->block(10,17);
    QVERIFY(second);
    QCOMPARE(second->first,Clock::Frame(10));
    QCOMPARE(second->count,Clock::Frame(10));
    QCOMPARE(second->traversal,Clock::Frame(1));
    QVERIFY(second->arm==Arm::without_intervention);
    QVERIFY(clock->block(20,99)->arm==Arm::with_intervention);
    // Producer is ahead of device. At consumed=10 the last actual
    // frame belongs to the first arm, even if the second is queued.
    QVERIFY(!clock->last_consumed_arm(0,30,true));
    QVERIFY(clock->last_consumed_arm(10,30,true)==Arm::with_intervention);
    QVERIFY(clock->last_consumed_arm(11,30,true)==Arm::without_intervention);
    QVERIFY(clock->last_consumed_arm(21,30,true)==Arm::with_intervention);
    QVERIFY(!clock->last_consumed_arm(31,30,true));
    QVERIFY(!clock->last_consumed_arm(11,30,false));
    // A partial first traversal (seek) and odd/even short loops.
    const auto partial=Clock::create(10,20,17,Arm::without_intervention,true);
    QVERIFY(partial);
    QCOMPARE(partial->block(0,99)->count,Clock::Frame(3));
    QVERIFY(partial->block(3,99)->arm==Arm::with_intervention);
    QVERIFY(partial->block(13,99)->arm==Arm::without_intervention);
    const auto manual=Clock::create(10,20,17,Arm::with_intervention,false);
    QVERIFY(manual);
    QVERIFY(manual->block(103,99)->arm==Arm::with_intervention);
    const auto one=Clock::create(0,1,0,Arm::with_intervention,true);
    QVERIFY(one);
    const auto last=one->block((std::numeric_limits<Clock::Frame>::max)(),1);
    QVERIFY(last);
    QVERIFY(last->arm==Arm::without_intervention);
}

void NumericFocusTest::autoHealAuditionSelectorReflectsNativeArmOnly()
{
    QQmlEngine engine;
    engine.addImportPath(QLibraryInfo::path(QLibraryInfo::QmlImportsPath));
    QQmlComponent component{&engine};
    component.setData(R"qml(
import QtQuick
import QtQuick.Window
import Rgsml.Ui 1.0
Window {
    id: win
    width: 300; height: 110; visible: false
    property string arm: "unknown"
    property bool automatic: true
    property bool pending: false
    property string sessionKey: "9007199254740993"
    property var ownerProjection: null
    property int toggles: 0
    property int modes: 0
    property string request: ""
    AutoHealAuditionSelector {
        id: selector
        objectName: "auditionSelectorFixture"
        x: 10; y: 10; width: 260; height: 80
        nativeSnapshot: win.ownerProjection !== null ? win.ownerProjection : ({ownerKey:"owner",sessionKey:win.sessionKey,arm:win.arm,
            automatic:win.automatic,pending:win.pending,canToggle:true,canMode:true})
        onToggleRequested: function(ownerKey,sessionKey,requestedArm) {
            win.toggles+=1
            win.request=ownerKey+"/"+sessionKey+"/"+requestedArm
        }
        onAutomaticRequested: function(ownerKey,sessionKey,automatic) {
            win.modes+=1
        }
    }
    function toggle() { return selector.requestToggle() }
    function mode() { return selector.requestAutomatic() }
}
)qml",QUrl{QStringLiteral("qrc:/rgsml/tests/autoheal-audition-selector.qml")});
    QScopedPointer<QObject> owner{component.create()};
    QVERIFY2(owner,qPrintable(component.errorString()));
    auto* window=qobject_cast<QQuickWindow*>(owner.data());
    QVERIFY(window);
    auto* selector=window->findChild<QQuickItem*>(QStringLiteral("auditionSelectorFixture"));
    QVERIFY(selector);
    window->show();
    const auto invoke=[&](const char* command){
        QVariant result;
        return QMetaObject::invokeMethod(window,command,Q_RETURN_ARG(QVariant,result))&&result.toBool();
    };
    QVERIFY(!invoke("toggle"));
    QVERIFY(window->setProperty("arm",QStringLiteral("with")));
    QVERIFY(!invoke("toggle")); // auto mode, only native changes arm
    QVERIFY(invoke("mode"));
    QCOMPARE(window->property("modes").toInt(),1);
    QVERIFY(selector->property("automatic").toBool());
    QVERIFY(window->setProperty("automatic",false));
    QVERIFY(invoke("toggle"));
    QCOMPARE(window->property("request").toString(),QStringLiteral("owner/9007199254740993/without"));
    QCOMPARE(selector->property("audibleArm").toString(),QStringLiteral("with"));
    QVERIFY(window->setProperty("pending",true));
    QVERIFY(!invoke("toggle"));
    QVERIFY(!invoke("mode"));
    QVERIFY(window->setProperty("arm",QStringLiteral("without")));
    QCOMPARE(selector->property("audibleArm").toString(),QStringLiteral("without"));
    QVERIFY(window->setProperty("pending",false));
    QVERIFY(invoke("toggle"));
    QCOMPARE(window->property("toggles").toInt(),2);
    QVERIFY(window->setProperty("sessionKey",QString{}));
    QVERIFY(!invoke("toggle"));
    QCOMPARE(selector->property("audibleArm").toString(),QStringLiteral("unknown"));
    // Feed the actual native projection to the same registered QML control.
    // These are exact strings, not Javascript-safe-integer approximations.
    using namespace rgsml::app::ah_insight;
    using Arm=rgsml::core::AlternatingLoopClock::Arm;
    using State=rgsml::core::PlaybackState;
    const AuditionSelectorIdentity identity{{9007199254740993ULL,5},7,11,9007199254740995ULL};
    QVERIFY(identity.valid());
    QCOMPARE(identity.owner_key(),QStringLiteral("9007199254740993/5/7/11"));
    QCOMPARE(identity.session_key(),QStringLiteral("9007199254740995"));
    QVERIFY(identity.matches(identity.owner_key(),identity.session_key()));
    QVERIFY(!identity.matches(identity.owner_key(),QStringLiteral("9007199254740994")));
    const auto project=[&](State state,std::optional<Arm> arm,bool automatic,bool pending,bool permission){
        const auto snapshot=project_audition_selector(identity,state,arm,automatic,pending,permission);
        return window->setProperty("ownerProjection",QVariant::fromValue(snapshot));
    };
    QVERIFY(project(State::STOPPED,Arm::with_intervention,true,false,true));
    QCOMPARE(selector->property("audibleArm").toString(),QStringLiteral("unknown"));
    QVERIFY(!invoke("toggle"));
    QVERIFY(!invoke("mode"));
    QVERIFY(project(State::PLAYING,Arm::with_intervention,false,false,true));
    QVERIFY(invoke("toggle"));
    QCOMPARE(window->property("request").toString(),
        QStringLiteral("9007199254740993/5/7/11/9007199254740995/without"));
    QVERIFY(project(State::PLAYING,Arm::with_intervention,false,true,true));
    QVERIFY(!invoke("toggle"));
    QVERIFY(!invoke("mode"));
    QVERIFY(project(State::PAUSED,Arm::without_intervention,false,false,false));
    QCOMPARE(selector->property("audibleArm").toString(),QStringLiteral("without"));
    QVERIFY(!invoke("toggle"));
    QVERIFY(!invoke("mode"));
    const auto revoked=project_audition_selector(identity,State::PAUSED,
        Arm::without_intervention,false,false,false);
    QVERIFY(revoked.value(QStringLiteral("canStop")).toBool());
    QVERIFY(project_audition_selector({},State::PLAYING,Arm::with_intervention,true,false,true).isEmpty());
    window->close();
    // The existing dockable editor reuses its details rectangle without
    // changing geometry at rest or during a live presentation.
    QQmlComponent editorComponent{&engine};
    editorComponent.setData(R"qml(
import QtQuick
import QtQuick.Window
import Rgsml.Ui 1.0
Window {
    id: win
    width: 680; height: 340; visible: false
    property var snapshot: null
    property string request: ""
    AutoHealEditor {
        id: editor
        anchors.fill: parent
        auditionSnapshot: win.snapshot
        onAuditionToggleRequested: function(ownerKey,sessionKey,arm) {
            win.request=ownerKey+"/"+sessionKey+"/"+arm
        }
    }
}
)qml",QUrl{QStringLiteral("qrc:/rgsml/tests/autoheal-native-editor-selector.qml")});
    QScopedPointer<QObject> editorOwner{editorComponent.create()};
    QVERIFY2(editorOwner,qPrintable(editorComponent.errorString()));
    auto* editorWindow=qobject_cast<QQuickWindow*>(editorOwner.data());
    QVERIFY(editorWindow);
    auto* editorSelector=editorWindow->findChild<QQuickItem*>(QStringLiteral("autoHealNativeAuditionSelector"));
    auto* details=editorWindow->findChild<QQuickItem*>(QStringLiteral("autoHealObservationDetails"));
    QVERIFY(editorSelector&&details);
    editorWindow->show();
    QTRY_VERIFY(details->width()>0&&details->height()>0);
    QVERIFY(!editorSelector->isVisible());
    const QRectF rest(details->x(),details->y(),details->width(),details->height());
    const auto active=project_audition_selector(identity,State::PLAYING,Arm::with_intervention,false,false,true);
    QVERIFY(editorWindow->setProperty("snapshot",QVariant::fromValue(active)));
    QTRY_VERIFY(editorSelector->isVisible());
    QCOMPARE(QRectF(details->x(),details->y(),details->width(),details->height()),rest);
    QVariant requestResult;
    QVERIFY(QMetaObject::invokeMethod(editorSelector,"requestToggle",Q_RETURN_ARG(QVariant,requestResult)));
    QVERIFY(requestResult.toBool());
    QCOMPARE(editorWindow->property("request").toString(),
        QStringLiteral("9007199254740993/5/7/11/9007199254740995/without"));
    QVERIFY(editorWindow->setProperty("snapshot",QVariant::fromValue(QVariantMap{})));
    QTRY_VERIFY(!editorSelector->isVisible());
    QCOMPARE(QRectF(details->x(),details->y(),details->width(),details->height()),rest);
    editorWindow->close();
}

void NumericFocusTest::autoHealBulkConfirmationRejectsChangedSnapshot()
{
    QQmlEngine engine;
    engine.addImportPath(QLibraryInfo::path(QLibraryInfo::QmlImportsPath));
    QQmlComponent component{&engine};
    component.setData(R"qml(
import QtQuick
import QtQuick.Window
import Rgsml.Ui 1.0
Window {
    id: win
    width: 520; height: 360; visible: false
    property alias busy: dialog.reviewBusy
    property string revision: "9007199254740993"
    property string receipt: "selection-1"
    property string scope: "family"
    property int count: 3
    property bool eligible: true
    property int requests: 0
    property string resultKey: ""
    AutoHealBulkReviewConfirmation {
        id: dialog
        currentSelection: ({ownerKey:"owner-5",revisionKey:win.revision,
            receiptKey:win.receipt,scope:win.scope,targetKey:"click",targetName:"Declick",
            count:win.count,eligible:win.eligible})
        onRemovalConfirmed: function(ownerKey,revisionKey,receiptKey,scope,targetKey,count) {
            win.requests+=1
            win.resultKey=ownerKey+"/"+revisionKey+"/"+receiptKey+"/"+scope+"/"+targetKey+"/"+count
        }
    }
    function begin() { return dialog.beginConfirmation() }
    function cancel() { dialog.reject() }
    function accept() { dialog.accept() }
}
)qml",QUrl{QStringLiteral("qrc:/rgsml/tests/autoheal-bulk-confirmation.qml")});
    QScopedPointer<QObject> owner{component.create()};
    QVERIFY2(owner,qPrintable(component.errorString()));
    auto* window=qobject_cast<QQuickWindow*>(owner.data());
    QVERIFY(window);
    auto* dialog=window->findChild<QObject*>(QStringLiteral("autoHealBulkReviewConfirmation"));
    QVERIFY(dialog);
    window->show();
    const auto begin=[&] {
        QVariant result;
        return QMetaObject::invokeMethod(window,"begin",Q_RETURN_ARG(QVariant,result))&&result.toBool();
    };
    const auto close=[&](const char* command) {
        return QMetaObject::invokeMethod(window,command);
    };
    QVERIFY(window->setProperty("eligible",false));
    QVERIFY(!begin());
    QVERIFY(window->setProperty("eligible",true));
    QVERIFY(begin());
    QTRY_VERIFY(dialog->property("opened").toBool());
    QVERIFY(dialog->property("canConfirm").toBool());
    QVERIFY(!begin());
    QCOMPARE(window->property("requests").toInt(),0);
    // Same count, different exact receipt: invalid even within one revision.
    QVERIFY(window->setProperty("receipt",QStringLiteral("selection-2")));
    QTRY_VERIFY(!dialog->property("canConfirm").toBool());
    QVERIFY(close("accept"));
    QTRY_VERIFY(!dialog->property("opened").toBool());
    QCOMPARE(window->property("requests").toInt(),0);
    QVERIFY(begin());
    QTRY_VERIFY(dialog->property("opened").toBool());
    QVERIFY(window->setProperty("revision",QStringLiteral("9007199254740994")));
    QTRY_VERIFY(!dialog->property("canConfirm").toBool());
    QVERIFY(close("accept"));
    QTRY_VERIFY(!dialog->property("opened").toBool());
    QCOMPARE(window->property("requests").toInt(),0);
    QVERIFY(begin());
    QTRY_VERIFY(dialog->property("opened").toBool());
    QVERIFY(window->setProperty("busy",true));
    QTRY_VERIFY(!dialog->property("canConfirm").toBool());
    QVERIFY(close("cancel"));
    QTRY_VERIFY(!dialog->property("opened").toBool());
    QVERIFY(!begin());
    QVERIFY(window->setProperty("busy",false));
    QVERIFY(window->setProperty("scope",QStringLiteral("total")));
    QVERIFY(!begin());
    QVERIFY(window->setProperty("scope",QStringLiteral("instance")));
    QVERIFY(!begin());
    QVERIFY(window->setProperty("scope",QStringLiteral("type")));
    QVERIFY(begin());
    QTRY_VERIFY(dialog->property("opened").toBool());
    QVERIFY(close("cancel"));
    QTRY_VERIFY(!dialog->property("opened").toBool());
    QCOMPARE(window->property("requests").toInt(),0);
    QVERIFY(begin());
    QTRY_VERIFY(dialog->property("opened").toBool());
    QVERIFY(close("accept"));
    QTRY_COMPARE(window->property("requests").toInt(),1);
    QTRY_VERIFY(!dialog->property("opened").toBool());
    QCOMPARE(window->property("resultKey").toString(),
        QStringLiteral("owner-5/9007199254740994/selection-2/type/click/3"));
    QCOMPARE(window->property("count").toInt(),3);
    window->close();
}

void NumericFocusTest::autoHealFamilyTrashSharedGeometryAndEligibility()
{
    QQmlEngine engine;
    engine.addImportPath(QLibraryInfo::path(QLibraryInfo::QmlImportsPath));
    QQmlComponent component{&engine};
    component.setData(R"qml(
import QtQuick
import QtQuick.Window
import Rgsml.Ui 1.0
Window {
    id: win
    width: 250; height: 150; visible: false
    property alias ownerKey: indicator.reviewOwnerKey
    property alias familyKey: indicator.reviewFamilyKey
    property alias count: indicator.reviewCount
    property alias busy: indicator.reviewBusy
    property alias pending: indicator.reviewPending
    property alias activity: indicator.activity
    property string requestedOwner: ""
    property string requestedFamily: ""
    property int requestedCount: 0
    AutoHealIndicator {
        id: indicator
        objectName: "familyFixture"
        x: 10; y: 10; width: 60; height: 72
        glyph: "ah-dc-offset"; label: "DC"; fullName: "DC offset"
        centerText: "DC"
        onFamilyReviewRequested: function(ownerKey,familyKey,count) {
            win.requestedOwner=ownerKey; win.requestedFamily=familyKey
            win.requestedCount=count
        }
    }
    function request() { return indicator.requestFamilyReview() }
}
)qml",QUrl{QStringLiteral("qrc:/rgsml/tests/autoheal-family-review.qml")});
    QScopedPointer<QObject> owner{component.create()};
    QVERIFY2(owner,qPrintable(component.errorString()));
    auto* window=qobject_cast<QQuickWindow*>(owner.data());
    QVERIFY(window);
    auto* indicator=window->findChild<QQuickItem*>(QStringLiteral("familyFixture"));
    QVERIFY(indicator);
    auto* face=indicator->findChild<QQuickItem*>(QStringLiteral("studioMatchKnob"));
    QVERIFY(face);
    auto* glyph=face->findChild<QQuickItem*>(QStringLiteral("matchCenterVectorGlyph"));
    auto* centerText=face->findChild<QQuickItem*>(QStringLiteral("matchIndicatorCenterText"));
    QVERIFY(glyph&&centerText);
    QVERIFY(!indicator->findChild<QQuickItem*>(QStringLiteral("autoHealFamilyReviewTrash")));
    window->show();
    window->requestActivate();
    const auto request=[&] {
        QVariant result;
        return QMetaObject::invokeMethod(window,"request",Q_RETURN_ARG(QVariant,result))&&result.toBool();
    };
    QVERIFY(!indicator->property("familyReviewEligible").toBool());
    QVERIFY(!face->property("inputAdmitted").toBool());
    QVERIFY(!indicator->property("familyReviewVisible").toBool());
    QVERIFY(!request());
    const auto faceWidth=face->width();
    const auto faceY=face->y();
    QVERIFY(window->setProperty("ownerKey",QStringLiteral("owner-7")));
    QVERIFY(window->setProperty("familyKey",QStringLiteral("dc")));
    QVERIFY(window->setProperty("count",3));
    QVERIFY(!indicator->property("familyReviewEligible").toBool()); // count alone not proof of applied
    QVERIFY(window->setProperty("activity",QStringLiteral("applied")));
    QTRY_VERIFY(indicator->property("familyReviewEligible").toBool());
    QTRY_VERIFY(face->property("inputAdmitted").toBool());
    face->forceActiveFocus();
    QTRY_VERIFY(indicator->property("familyReviewVisible").toBool());
    QCOMPARE(glyph->property("kind").toString(),QStringLiteral("remove-dsp"));
    QCOMPARE(glyph->property("strokeColor").value<QColor>(),QColor(QStringLiteral("#F27683")));
    QVERIFY(!centerText->isVisible());
    QVERIFY(glyph->width()<faceWidth*0.62);
    QCOMPARE(face->width(),faceWidth);
    QCOMPARE(face->y(),faceY);
    QTest::keyClick(window,Qt::Key_Space);
    QTRY_COMPARE(window->property("requestedCount").toInt(),3);
    QCOMPARE(window->property("requestedOwner").toString(),QStringLiteral("owner-7"));
    QCOMPARE(window->property("requestedFamily").toString(),QStringLiteral("dc"));
    QCOMPARE(window->property("requestedCount").toInt(),3);
    QCOMPARE(window->property("count").toInt(),3); // no optimistic removal
    QVERIFY(window->setProperty("busy",true));
    QTRY_VERIFY(!indicator->property("familyReviewVisible").toBool());
    QVERIFY(!face->property("inputAdmitted").toBool());
    QCOMPARE(glyph->property("kind").toString(),QStringLiteral("ah-dc-offset"));
    QVERIFY(centerText->isVisible());
    QVERIFY(!request());
    QVERIFY(window->setProperty("busy",false));
    QVERIFY(window->setProperty("pending",true));
    QVERIFY(!request());
    QVERIFY(window->setProperty("pending",false));
    QVERIFY(window->setProperty("activity",QStringLiteral("processing")));
    QVERIFY(!request());
    QVERIFY(window->setProperty("activity",QStringLiteral("applied")));
    QTRY_VERIFY(face->property("inputAdmitted").toBool());
    QVERIFY(window->setProperty("requestedCount",0));
    const auto centre=face->mapToScene(QPointF(face->width()/2,face->height()/2)).toPoint();
    QTest::mouseClick(window,Qt::LeftButton,Qt::NoModifier,centre);
    QTRY_COMPARE(window->property("requestedCount").toInt(),3);
    QVERIFY(window->setProperty("familyKey",QString{}));
    QVERIFY(!request());
    QVERIFY(!indicator->property("familyReviewEligible").toBool());
    QCOMPARE(face->width(),faceWidth);
    QCOMPARE(face->y(),faceY);
    window->close();
}

void NumericFocusTest::autoHealBulkVetoRequiresCompleteCurrentNativeReceipt()
{
    using namespace rgsml::app::ah_insight;
    const RunKey run{21,1};
    const Mapping a{"fixture-click-a","repair-a"};
    const Mapping b{"fixture-click-b","repair-b"};
    const Mapping other{"fixture-hum","repair-hum"};
    const Mapping obs{"fixture-observation",""};
    const Region region{10,20,1};
    Projection p;
    QVERIFY(p.begin(run,{a,b,other,obs}));
    const auto event=[&](Id seq,Id id,const Mapping& m,Stage stage) {
        return Event{run,seq,id,m,stage,region};
    };
    QVERIFY(p.ingest(event(1,1,a,Stage::candidate_started)));
    QVERIFY(p.ingest(event(2,1,a,Stage::intervention_applied)));
    QVERIFY(p.ingest(event(3,2,b,Stage::candidate_started)));
    QVERIFY(!p.bulk_review_selection(run,{a,b}));
    QVERIFY(p.ingest(event(4,2,b,Stage::intervention_applied)));
    QVERIFY(p.ingest(event(5,3,other,Stage::candidate_started)));
    QVERIFY(p.ingest(event(6,3,other,Stage::intervention_applied)));
    QVERIFY(p.ingest(event(7,4,obs,Stage::observation_started)));
    QVERIFY(p.ingest(event(8,4,obs,Stage::observation_significant)));
    QVERIFY(p.ingest(event(9,5,a,Stage::candidate_started)));
    QVERIFY(p.ingest(event(10,5,a,Stage::safety_suspended)));
    QVERIFY(!p.bulk_review_selection(run,{}));
    QVERIFY(!p.bulk_review_selection(run,{a,a}));
    QVERIFY(!p.bulk_review_selection(run,{a,obs}));
    QVERIFY(!p.bulk_review_selection(run,{a,Mapping{"missing","repair"}}));
    QVERIFY(!p.bulk_review_selection({21,2},{a,b}));
    const auto one=p.bulk_review_selection(run,{a});
    QVERIFY(one.has_value());
    QVERIFY(one->instances==std::vector<Id>{1});
    auto family=p.bulk_review_selection(run,{a,b});
    QVERIFY(family.has_value());
    QVERIFY((family->instances==std::vector<Id>{1,2}));
    QVERIFY(p.bulk_review_current(*family));
    const auto before=p.trace();
    const auto first=event(11,1,a,Stage::review_veto_committed);
    const auto second=event(12,2,b,Stage::review_veto_committed);
    QVERIFY(!p.ingest_bulk_veto(*family,{first}));
    QVERIFY(!p.ingest_bulk_veto(*family,{first,event(12,3,other,Stage::review_veto_committed)}));
    QVERIFY(!p.ingest_bulk_veto(*family,{first,event(12,1,a,Stage::review_veto_committed)}));
    QVERIFY(p.trace()==before);
    QVERIFY(p.review_trash().empty());
    QVERIFY(p.ingest(event(11,6,other,Stage::candidate_started)));
    QVERIFY(!p.bulk_review_current(*family));
    QVERIFY(!p.ingest_bulk_veto(*family,{first,second}));
    QVERIFY(p.ingest(event(12,6,other,Stage::candidate_rejected)));
    family=p.bulk_review_selection(run,{a,b});
    QVERIFY(family.has_value());
    QVERIFY(p.ingest_bulk_veto(*family,{event(13,1,a,Stage::review_veto_committed),
        event(14,2,b,Stage::review_veto_committed)}));
    QCOMPARE(p.review_trash().size(),std::size_t(2));
    QVERIFY(!p.bulk_review_current(*family));
    QVERIFY(!p.bulk_review_selection(run,{a,b}));
    QVERIFY(p.review_entry(run,3)->event.stage==Stage::intervention_applied);
    QCOMPARE(p.filtered(run,obs)->size(),std::size_t(1));
    QCOMPARE(p.filtered(run,a)->size(),std::size_t(1)); // safety evidence survives
    QVERIFY(p.ingest(event(15,2,b,Stage::review_restore_committed)));
    QCOMPARE(p.review_trash().size(),std::size_t(1));
    QVERIFY(p.bulk_review_selection(run,{a,b})->instances==std::vector<Id>{2});
}

void NumericFocusTest::autoHealTypeGroupsAndTotalFollowRetainedInstances()
{
    using namespace rgsml::app::ah_insight;
    const RunKey run{19,1};
    const Mapping type{"fixture-click","fixture-repair"};
    const Mapping observation{"fixture-observation",""};
    const Mapping rejected{"fixture-other","fixture-other-repair"};
    const Region first{10,12,1};
    const Region second{20,23,1};
    Projection p;
    QVERIFY(p.begin(run,{type,observation,rejected}));
    QVERIFY(p.type_groups(run).has_value());
    QVERIFY(p.type_groups(run)->empty());
    QVERIFY(p.filtered(run,std::nullopt)->empty());
    const auto ingest=[&](Id seq,Id id,const Mapping& mapping,Stage stage,
                          std::optional<Region> region=std::nullopt) {
        return p.ingest(Event{run,seq,id,mapping,stage,region});
    };
    QVERIFY(ingest(1,1,type,Stage::candidate_started,first));
    QVERIFY(ingest(2,1,type,Stage::intervention_applied,first));
    QVERIFY(ingest(3,2,observation,Stage::observation_started));
    QVERIFY(ingest(4,2,observation,Stage::observation_significant));
    QVERIFY(ingest(5,3,type,Stage::candidate_started,second));
    QVERIFY(ingest(6,4,rejected,Stage::candidate_started,first));
    QVERIFY(ingest(7,4,rejected,Stage::candidate_rejected,first));
    auto groups=p.type_groups(run);
    QVERIFY(groups.has_value());
    QCOMPARE(groups->size(),std::size_t(2));
    QVERIFY(groups->at(0).mapping==type);
    QCOMPARE(groups->at(0).stages.size(),std::size_t(2));
    QVERIFY(groups->at(0).stages[0]==Stage::intervention_applied);
    QVERIFY(groups->at(0).stages[1]==Stage::candidate_started);
    QVERIFY(groups->at(1).mapping==observation);
    QVERIFY(groups->at(1).stages[0]==Stage::observation_significant);
    auto total=p.filtered(run,std::nullopt);
    QVERIFY(total.has_value());
    QCOMPARE(total->size(),std::size_t(3));
    auto filtered=p.filtered(run,type);
    QVERIFY(filtered.has_value());
    QCOMPARE(filtered->size(),std::size_t(2));
    QCOMPARE(filtered->at(0).event.instance,Id(1));
    QCOMPARE(filtered->at(1).event.instance,Id(3));
    QVERIFY(ingest(8,3,type,Stage::candidate_rejected,second));
    QVERIFY(ingest(9,1,type,Stage::review_veto_committed,first));
    QCOMPARE(p.type_groups(run)->size(),std::size_t(1));
    QVERIFY(p.filtered(run,type)->empty());
    QVERIFY(ingest(10,1,type,Stage::review_restore_committed,first));
    groups=p.type_groups(run);
    QCOMPARE(groups->size(),std::size_t(2));
    QVERIFY(groups->at(0).mapping==type);
    QVERIFY(groups->at(0).stages[0]==Stage::review_restore_committed);
    QVERIFY(!p.type_groups({19,2}));
    QVERIFY(!p.filtered({19,2},std::nullopt));
    QVERIFY(p.begin({19,2},{type}));
    QVERIFY(!p.filtered(run,type));
    QVERIFY(p.type_groups({19,2})->empty());
}

void NumericFocusTest::autoHealAuditionPlanUsesAuthoritativeFrames()
{
    using namespace rgsml::app::ah_insight;
    const RunKey run{12,1};
    const Mapping mapping{"fixture","fixture-operation"};
    Projection p;
    QVERIFY(p.begin(run,{mapping}));
    const auto event=[&](Id seq,Id id,Stage stage,std::optional<Region> region) {
        return p.ingest(Event{run,seq,id,mapping,stage,region});
    };
    const Region local{100,110,1};
    QVERIFY(event(1,1,Stage::candidate_started,local));
    QVERIFY(!plan_audition(p,run,1,AuditionScope::local,1000,50,60));
    QVERIFY(event(2,1,Stage::intervention_applied,local));
    auto plan=plan_audition(p,run,1,AuditionScope::local,1000,50,60);
    QVERIFY(plan.has_value());
    QCOMPARE(plan->first,Id(50));
    QCOMPARE(plan->end,Id(170));
    QVERIFY(plan->install_loop);
    const auto mark=overview_highlight(p,run,1,AuditionScope::local,1000);
    QVERIFY(mark.has_value());
    QVERIFY(qAbs(mark->first-0.1)<0.000001);
    QVERIFY(qAbs(mark->end-0.11)<0.000001);
    QVERIFY(event(3,1,Stage::review_veto_committed,local));
    plan=plan_audition(p,run,1,AuditionScope::local,120,Id(-1),Id(-1));
    QVERIFY(plan.has_value());
    QCOMPARE(plan->first,Id(0));
    QCOMPARE(plan->end,Id(120));
    QVERIFY(!plan_audition(p,run,1,AuditionScope::local,109,0,0));
    QVERIFY(!plan_audition(p,run,1,AuditionScope::whole_source,1000,0,0));
    QVERIFY(!plan_audition(p,{12,2},1,AuditionScope::local,1000,0,0));
    QVERIFY(event(4,2,Stage::candidate_started,std::nullopt));
    QVERIFY(event(5,2,Stage::intervention_applied,std::nullopt));
    QVERIFY(!plan_audition(p,run,2,AuditionScope::unknown,1000,0,0));
    QVERIFY(!plan_audition(p,run,2,AuditionScope::local,1000,0,0));
    plan=plan_audition(p,run,2,AuditionScope::whole_source,1000,100,100);
    QVERIFY(plan.has_value());
    QCOMPARE(plan->first,Id(0));
    QCOMPARE(plan->end,Id(1000));
    QVERIFY(!plan->install_loop);
    const auto whole=overview_highlight(p,run,2,AuditionScope::whole_source,1000);
    QVERIFY(whole.has_value());
    QCOMPARE(whole->first,0.0);
    QCOMPARE(whole->end,1.0);
    QVERIFY(!overview_highlight(p,run,2,AuditionScope::unknown,1000));
    QVERIFY(event(6,3,Stage::candidate_started,local));
    QVERIFY(event(7,3,Stage::candidate_rejected,local));
    QVERIFY(!p.review_entry(run,3));
    QVERIFY(event(8,1,Stage::review_restore_committed,local));
    QVERIFY(p.review_entry(run,1).has_value());
    QVERIFY(p.begin({12,2},{mapping}));
    QVERIFY(!p.review_entry(run,1));
}

void NumericFocusTest::autoHealTypedProjectionRetainsOnlySignificantInstances()
{
    using namespace rgsml::app::ah_insight;
    // Synthetic isolated contract test, not Product events or admitted DSP.
    const RunKey run{9,1};
    const Mapping observation{"fixture-observation",""};
    const Mapping intervention{"fixture-candidate","fixture-operation"};
    const Mapping verify{"fixture-verification",""};
    const Region first{100,110,1};
    const Region second{200,210,1};
    Projection projection;
    QVERIFY(projection.begin(run,{observation,intervention,verify}));
    const auto ingest=[&](Id seq,Id id,const Mapping& mapping,Stage stage,
                          std::optional<Region> region=std::nullopt) {
        return projection.ingest(Event{run,seq,id,mapping,stage,region});
    };
    QVERIFY(!ingest(1,1,intervention,Stage::intervention_applied,first));
    QVERIFY(ingest(1,1,observation,Stage::observation_started));
    QVERIFY(!ingest(1,2,intervention,Stage::candidate_started,first));
    QVERIFY(!ingest(2,2,Mapping{"unadmitted","fixture-operation"},Stage::candidate_started,first));
    QVERIFY(ingest(2,1,observation,Stage::observation_significant));
    QVERIFY(ingest(3,2,intervention,Stage::candidate_started,first));
    QVERIFY(ingest(4,3,intervention,Stage::candidate_started,second));
    QVERIFY(!ingest(5,2,intervention,Stage::candidate_rejected,second));
    QVERIFY(ingest(5,2,intervention,Stage::candidate_rejected,first));
    QVERIFY(ingest(6,3,intervention,Stage::intervention_applied,second));
    QVERIFY(ingest(7,4,intervention,Stage::candidate_started,first));
    QVERIFY(ingest(8,4,intervention,Stage::safety_suspended,first));
    QVERIFY(ingest(9,5,verify,Stage::verification_started,second));
    QVERIFY(ingest(10,5,verify,Stage::verification_significant,second));
    QVERIFY(ingest(11,6,intervention,Stage::candidate_started,first));
    QVERIFY(ingest(12,6,intervention,Stage::intervention_applied,first));
    QCOMPARE(projection.visible().size(),std::size_t(5));
    QVERIFY(!ingest(13,1,observation,Stage::review_veto_committed));
    QVERIFY(!ingest(13,3,intervention,Stage::review_veto_committed,first));
    QVERIFY(ingest(13,3,intervention,Stage::review_veto_committed,second));
    const auto visible=projection.visible();
    QCOMPARE(visible.size(),std::size_t(4));
    QCOMPARE(visible[0].event.instance,Id(1));
    QCOMPARE(visible[1].event.instance,Id(4));
    QCOMPARE(visible[2].event.instance,Id(5));
    QCOMPARE(visible[3].event.instance,Id(6));
    QVERIFY(visible[1].event.stage==Stage::safety_suspended);
    QVERIFY(visible[3].event.stage==Stage::intervention_applied);
    QCOMPARE(projection.trace().size(),std::size_t(13));
    QVERIFY(!ingest(14,3,intervention,Stage::candidate_started,second));
    QCOMPARE(projection.review_trash().size(),std::size_t(1));
    QCOMPARE(projection.review_trash().front().event.instance,Id(3));
    QVERIFY(!ingest(14,2,intervention,Stage::review_restore_committed,first));
    QVERIFY(!ingest(14,4,intervention,Stage::review_restore_committed,first));
    QVERIFY(!ingest(14,3,intervention,Stage::review_restore_committed,first));
    QVERIFY(ingest(14,3,intervention,Stage::review_restore_committed,second));
    QVERIFY(projection.review_trash().empty());
    const auto restored=projection.visible();
    QCOMPARE(restored.size(),std::size_t(5));
    QCOMPARE(restored[1].event.instance,Id(3));
    QVERIFY(restored[1].event.stage==Stage::review_restore_committed);
    QVERIFY(!ingest(15,3,intervention,Stage::review_restore_committed,second));
    QVERIFY(ingest(15,3,intervention,Stage::review_veto_committed,second));
    QVERIFY(ingest(16,6,intervention,Stage::review_veto_committed,first));
    QCOMPARE(projection.review_trash().size(),std::size_t(2));
    QVERIFY(ingest(17,3,intervention,Stage::review_restore_committed,second));
    QCOMPARE(projection.review_trash().size(),std::size_t(1));
    QCOMPARE(projection.review_trash().front().event.instance,Id(6));
    QVERIFY(ingest(18,6,intervention,Stage::review_restore_committed,first));
    QVERIFY(projection.review_trash().empty());
    QCOMPARE(projection.trace().size(),std::size_t(18));
    QVERIFY(!projection.begin(run,{observation}));
    QVERIFY(projection.begin({9,2},{observation}));
    QVERIFY(!ingest(14,7,observation,Stage::observation_started));
    QVERIFY(projection.visible().empty());
    QVERIFY(projection.trace().empty());
    QVERIFY(projection.review_trash().empty());
}

void NumericFocusTest::autoHealDiagramResponsiveReviewBoundary()
{
    QQmlEngine engine;
    engine.addImportPath(QLibraryInfo::path(QLibraryInfo::QmlImportsPath));
    QQmlComponent component{&engine};
    component.setData(R"qml(
import QtQuick
import QtQuick.Window
import Rgsml.Ui 1.0
Window {
    id: fixture
    width: 413; height: 168; visible: false
    property alias eligible: diagram.reviewEligible
    property alias pending: diagram.reviewPending
    property alias working: diagram.dynamicActive
    property alias reducedMotion: diagram.reducedMotion
    property alias shown: diagram.visible
    property string requestedId: ""
    AutoHealDiagram {
        id: diagram
        objectName: "responsiveDiagram"
        anchors.fill: parent
        instanceId: "9007199254740993"
        diagramId: "fixture-01"
        interventionCode: "operation-01"
        titleText: "Fixture mathematical observation"
        breath: 0.83
        onReviewRequested: function(instanceId) { fixture.requestedId=instanceId }
        diagramScene: Component { Item {} }
    }
    function request() { return diagram.requestReview() }
}
)qml",QUrl{QStringLiteral("qrc:/rgsml/tests/autoheal-diagram.qml")});
    QScopedPointer<QObject> owner{component.create()};
    QVERIFY2(owner,qPrintable(component.errorString()));
    auto* window=qobject_cast<QQuickWindow*>(owner.data());
    QVERIFY(window);
    auto* diagram=window->findChild<QQuickItem*>(QStringLiteral("responsiveDiagram"));
    QVERIFY(diagram);
    window->show();
    const auto verify=[&] {
        QVariant result;
        return QMetaObject::invokeMethod(diagram,"verifyGeometry",Q_RETURN_ARG(QVariant,result))&&result.toBool();
    };
    const auto request=[&] {
        QVariant result;
        return QMetaObject::invokeMethod(window,"request",Q_RETURN_ARG(QVariant,result))&&result.toBool();
    };
    QTRY_VERIFY(verify());
    QVERIFY(diagram->property("compact").toBool());
    QVERIFY(!diagram->property("reviewVisible").toBool());
    QVERIFY(!request());
    const auto smallSceneHeight=diagram->property("sceneHeight").toDouble();
    QCOMPARE(smallSceneHeight,118.0);
    QCOMPARE(diagram->property("sceneWidth").toDouble(),393.0);
    QCOMPARE(diagram->property("titlePixelSize").toInt(),16);
    QCOMPARE(diagram->property("codePixelSize").toInt(),10);
    QCOMPARE(diagram->property("protagonistPhase").toDouble(),0.0);
    QVERIFY(window->setProperty("working",true));
    QTRY_COMPARE(diagram->property("protagonistPhase").toDouble(),0.83);
    QVERIFY(qAbs(diagram->property("glowOpacity").toDouble()-(0.12+0.88*0.76))<0.0001);
    QVERIFY(window->setProperty("reducedMotion",true));
    QCOMPARE(diagram->property("glowOpacity").toDouble(),0.12);
    QVERIFY(window->setProperty("reducedMotion",false));
    QVERIFY(window->setProperty("eligible",true));
    QTRY_VERIFY(diagram->property("reviewVisible").toBool()&&verify());
    QVERIFY(request());
    QCOMPARE(window->property("requestedId").toString(),QStringLiteral("9007199254740993"));
    QVERIFY(window->setProperty("pending",true));
    QVERIFY(!diagram->property("reviewEnabled").toBool());
    QVERIFY(!request());
    window->resize(511,326);
    QTRY_VERIFY(!diagram->property("compact").toBool()&&verify());
    QVERIFY(diagram->property("sceneHeight").toDouble()>smallSceneHeight);
    QCOMPARE(diagram->property("titlePixelSize").toInt(),16);
    QCOMPARE(diagram->property("codePixelSize").toInt(),10);
    QVERIFY(window->setProperty("shown",false));
    QTRY_COMPARE(diagram->property("protagonistPhase").toDouble(),0.0);
    QCOMPARE(diagram->property("glowOpacity").toDouble(),0.0);
    QVERIFY(!request());
    window->close();
}

void NumericFocusTest::autoHealPrivateReviewQmlUsesExactOwnerGestures()
{
    QQmlEngine engine;
    engine.addImportPath(QLibraryInfo::path(QLibraryInfo::QmlImportsPath));
    QQmlComponent component{&engine};
    component.setData(R"qml(
import QtQuick
import QtQuick.Window
import Rgsml.Ui 1.0
Window {
    id: win
    width: 413; height: 340; visible: false
    property bool injected: false
    property int calls: 0
    property int closes: 0
    property string request: ""
    property var captured: null
    property var closing: null
    property bool ready: true
    property string revisionKey: "9007199254740993"
    property string bindingKey: "9007199254740995"
    property bool loop: false
    property bool autoMode: false
    property string selected: "A"
    property string consumed: ""
    property bool pending: false
    property bool playAllowed: true
    property real cursor: 120
    property real sourceCount: 1000
    QtObject {
        id: fixture
        property bool attached: true
        property bool available: win.ready
        property string revisionKey: win.ready ? win.revisionKey : ""
        property string bindingKey: win.bindingKey
        property string familyText: "Declip"
        property string stateText: win.playAllowed ? "Stopped" : "Playing"
        property bool qualificationOnly: true
        property bool protectedLoop: win.loop
        property bool automatic: win.autoMode
        property bool policyPending: win.pending
        property string selectedArm: win.selected
        property string consumedArm: win.consumed
        property real sourceFrames: win.sourceCount
        property real cropBegin: 100
        property real cropEnd: 400
        property real cursorFrame: win.cursor
        property real sampleRate: 48000
        property bool canPlay: win.playAllowed
        property bool canPause: !win.playAllowed
        property bool canStop: true
        property bool canSelectA: !win.pending && !win.autoMode
            && (win.loop ? win.consumed==="B" : win.selected==="B")
        property bool canSelectB: !win.pending && !win.autoMode
            && (win.loop ? win.consumed==="A" : win.selected==="A")
        property bool canChangeAutomatic: win.loop && !win.pending && win.consumed!==""
        property bool canSeek: win.loop && !win.pending
        function submitKey(intent,key,frame,automatic,explicitChoice) {
            if (!explicitChoice || key!==revisionKey) return false
            win.calls++
            win.request=intent+"/"+key+"/"+frame+"/"+automatic
            return true
        }
        function closeKey(key,explicitChoice) {
            if (!explicitChoice || key!==bindingKey) return false
            win.closes++
            return false // owner retained; no optimistic detach
        }
    }
    AutoHealEditor {
        anchors.fill: parent
        privateReviewModel: win.injected ? fixture : null
    }
    function savePlay() { captured=panel().capture("play"); return captured!==null }
    function sendSaved() { return panel().dispatch(captured,0) }
    function sendArm() { return panel().dispatch(panel().capture(panel().nextArm),0) }
    function sendAuto() { return panel().dispatch(panel().capture("automatic"),0) }
    function sendSeek() { return panel().dispatch(panel().capture("seek"),panel().seekFrame(.2)) }
    function sendOutside() { return panel().dispatch(panel().capture("seek"),panel().seekFrame(.4)) }
    function saveClose() { closing=panel().captureClose(); return closing!==null }
    function sendClose() { return panel().dispatchClose(closing) }
    function panel() { return privatePanel }
    // Locate exact nested instance through the editor's test-visible alias.
    property var privatePanel: null
}
)qml",QUrl{QStringLiteral("qrc:/rgsml/tests/autoheal-private-review.qml")});
    QScopedPointer<QObject> owner{component.create()};
    QVERIFY2(owner,qPrintable(component.errorString()));
    auto* window=qobject_cast<QQuickWindow*>(owner.data());
    QVERIFY(window);
    auto* panel=window->findChild<QQuickItem*>(QStringLiteral("autoHealPrivateReview"));
    auto* details=window->findChild<QQuickItem*>(QStringLiteral("autoHealObservationDetails"));
    auto* oldSelector=window->findChild<QQuickItem*>(QStringLiteral("autoHealNativeAuditionSelector"));
    QVERIFY(panel&&details&&oldSelector);
    QVERIFY(window->setProperty("privatePanel",QVariant::fromValue(static_cast<QObject*>(panel))));
    window->show();
    QTRY_VERIFY(details->width()>0&&details->height()>0);
    QVERIFY(!panel->isVisible());
    const QRectF rest(details->x(),details->y(),details->width(),details->height());
    const auto invoke=[&](const char* command){
        QVariant result;
        return QMetaObject::invokeMethod(window,command,Q_RETURN_ARG(QVariant,result))&&result.toBool();
    };
    QVERIFY(!invoke("savePlay"));
    QVERIFY(window->setProperty("injected",true));
    QTRY_VERIFY(panel->isVisible()&&panel->property("available").toBool());
    QVERIFY(!oldSelector->isVisible());
    QCOMPARE(QRectF(details->x(),details->y(),details->width(),details->height()),rest);
    const auto* status=panel->findChild<QQuickItem*>(QStringLiteral("privateReviewStatus"));
    auto* play=panel->findChild<QQuickItem*>(QStringLiteral("privateReviewPlay"));
    auto* close=panel->findChild<QQuickItem*>(QStringLiteral("privateReviewClose"));
    QVERIFY(status&&play&&close);
    QVERIFY(status->property("text").toString().contains(QStringLiteral("LAB ONLY")));
    QVERIFY(play->isEnabled()&&close->isEnabled());
    for(const auto* name:{"privateReviewStatus","privateReviewPlay","privateReviewPause",
                         "privateReviewStop","privateReviewArm","privateReviewAutomatic",
                         "privateReviewClose","privateReviewSeekRail","privateReviewTime"}){
        auto* item=panel->findChild<QQuickItem*>(QString::fromLatin1(name));
        QVERIFY(item&&item->width()>0&&item->height()>0);
        const auto origin=item->mapToItem(panel,QPointF{0,0});
        const auto geometry=QStringLiteral("%1: x=%2 y=%3 w=%4 h=%5; panel w=%6 h=%7")
            .arg(QString::fromLatin1(name)).arg(origin.x()).arg(origin.y())
            .arg(item->width()).arg(item->height()).arg(panel->width()).arg(panel->height());
        QVERIFY2(origin.x()>=-1.0&&origin.y()>=-1.0&&
                 origin.x()+item->width()<=panel->width()+1.0&&
                 origin.y()+item->height()<=panel->height()+1.0,qPrintable(geometry));
    }
    QVERIFY(invoke("savePlay"));
    QVERIFY(window->setProperty("revisionKey",QStringLiteral("9007199254740994")));
    QVERIFY(!invoke("sendSaved"));
    QCOMPARE(window->property("calls").toInt(),0);
    QVERIFY(invoke("savePlay")&&invoke("sendSaved"));
    QCOMPARE(window->property("request").toString(),QStringLiteral("play/9007199254740994/0/false"));
    QVERIFY(play->isEnabled()); // no optimistic state transition
    const auto priorClicks=window->property("calls").toInt();
    window->requestActivate();
    QTest::qWait(60);
    QTest::mouseClick(window,Qt::LeftButton,Qt::NoModifier,
        play->mapToScene(QPointF{play->width()/2,play->height()/2}).toPoint());
    QTRY_COMPARE(window->property("calls").toInt(),priorClicks+1);
    QCOMPARE(window->property("request").toString(),QStringLiteral("play/9007199254740994/0/false"));
    QVERIFY(invoke("sendArm"));
    QCOMPARE(window->property("request").toString(),QStringLiteral("b/9007199254740994/0/false"));
    QCOMPARE(panel->property("arm").toString(),QStringLiteral("A"));
    QVERIFY(window->setProperty("loop",true));
    QVERIFY(window->setProperty("playAllowed",false));
    QVERIFY(window->setProperty("consumed",QStringLiteral("A")));
    QVERIFY(invoke("sendAuto"));
    QCOMPARE(window->property("request").toString(),QStringLiteral("automatic/9007199254740994/0/true"));
    QVERIFY(invoke("sendSeek"));
    QCOMPARE(window->property("request").toString(),QStringLiteral("seek/9007199254740994/200/false"));
    QVERIFY(!invoke("sendOutside"));
    QVERIFY(window->setProperty("pending",true));
    QVERIFY(!invoke("sendArm")&&!invoke("sendAuto")&&!invoke("sendSeek"));
    QVERIFY(window->setProperty("pending",false));
    QVERIFY(window->setProperty("sourceCount",9007199254740992.0));
    QVERIFY(!invoke("sendSeek"));
    QVERIFY(invoke("saveClose"));
    QVERIFY(window->setProperty("bindingKey",QStringLiteral("9007199254740996")));
    QVERIFY(!invoke("sendClose"));
    QCOMPARE(window->property("closes").toInt(),0);
    QVERIFY(window->setProperty("ready",false));
    QVERIFY(panel->isVisible()&&!panel->property("available").toBool());
    QVERIFY(!play->isEnabled()&&close->isEnabled());
    QVERIFY(invoke("saveClose")&&!invoke("sendClose"));
    QCOMPARE(window->property("closes").toInt(),1);
    QVERIFY(panel->isVisible()); // failed retirement keeps retry route
    QVERIFY(window->setProperty("injected",false));
    QTRY_VERIFY(!panel->isVisible());
    QCOMPARE(QRectF(details->x(),details->y(),details->width(),details->height()),rest);
    window->close();
}

void NumericFocusTest::autoHealDc02NativeReceiptScene()
{
    QQmlEngine engine;
    engine.addImportPath(QLibraryInfo::path(QLibraryInfo::QmlImportsPath));
    QQmlComponent component{&engine};
    component.setData(R"qml(
import QtQuick
import QtQuick.Window
import Rgsml.Ui 1.0
Window {
    id: win
    width: 413; height: 194; visible: false
    property string nativeOwner: "9007199254740997:101"
    property var snapshot: null
    property string request: ""
    property int starts: 0
    property int cancels: 0
    AutoHealEventRibbon {
        id: ribbon
        objectName: "nativeDcRibbon"
        anchors.fill: parent
        useNativeDcSnapshot: true
        nativeDcSnapshot: win.snapshot
        auditionOwnerKey: win.nativeOwner
        auditionSelection: win.snapshot
        onAuditionRequested: function(ownerKey,revisionKey,instanceKey) {
            win.starts++
            win.request=ownerKey+"/"+revisionKey+"/"+instanceKey
        }
        onAuditionCancelRequested: function(ownerKey,revisionKey,instanceKey) {
            win.cancels++
            win.request=ownerKey+"/"+revisionKey+"/"+instanceKey
        }
    }
    function listen() { return ribbon.requestAudition() }
    function cancel() { return ribbon.cancelAudition() }
}
)qml",QUrl{QStringLiteral("qrc:/rgsml/tests/autoheal-native-dc02.qml")});
    QScopedPointer<QObject> owner{component.create()};
    QVERIFY2(owner,qPrintable(component.errorString()));
    auto* window=qobject_cast<QQuickWindow*>(owner.data());
    QVERIFY(window);
    auto* ribbon=window->findChild<QQuickItem*>(QStringLiteral("nativeDcRibbon"));
    QVERIFY(ribbon);
    const auto find=[](auto&& self,QQuickItem* parent,const QString& name)->QQuickItem* {
        if(parent->objectName()==name)return parent;
        for(auto* child:parent->childItems())
            if(auto* found=self(self,child,name))return found;
        return nullptr;
    };
    const auto body=[&] {return find(find,ribbon,QStringLiteral("autoHealDc02Body"));};
    const auto invoke=[&](const char* method){
        QVariant result;
        return QMetaObject::invokeMethod(window,method,Q_RETURN_ARG(QVariant,result))&&result.toBool();
    };
    window->show();
    QCOMPARE(ribbon->property("pageCount").toInt(),0);
    QVERIFY(!invoke("listen"));
    const auto viewport=window->findChild<QQuickItem*>(QStringLiteral("autoHealEventViewport"));
    const auto action=window->findChild<QQuickItem*>(QStringLiteral("autoHealRibbonAuditionAction"));
    QVERIFY(viewport&&action);
    QTRY_COMPARE(viewport->height(),194.0);
    QVERIFY(!action->isVisible());
    QVariantList storedOffsets;
    storedOffsets.push_back(QVariantMap{
        {QStringLiteral("name"),QStringLiteral("stored_offset")},
        {QStringLiteral("channel"),QStringLiteral("L")},
        {QStringLiteral("value"),0.25},{QStringLiteral("unit"),QStringLiteral("FS")},
        {QStringLiteral("finite"),true}});
    QVariantMap snapshot{
        {QStringLiteral("schemaId"),QStringLiteral("DC-02")},
        {QStringLiteral("ownerKey"),QStringLiteral("9007199254740997:101")},
        {QStringLiteral("revisionKey"),QStringLiteral("2")},
        {QStringLiteral("instanceKey"),QStringLiteral("9007199254740993")},
        {QStringLiteral("diagramId"),QStringLiteral("DC-02")},
        {QStringLiteral("interventionCode"),QStringLiteral("stored-dc")},
        {QStringLiteral("displayCode"),QStringLiteral("DSP")},
        {QStringLiteral("visualKey"),QStringLiteral("dc-stored-offset-v2")},
        {QStringLiteral("stage"),QStringLiteral("applied")},
        {QStringLiteral("state"),QStringLiteral("applied")},
        {QStringLiteral("repairApplied"),true},
        {QStringLiteral("stale"),false},
        {QStringLiteral("parameters"),storedOffsets},
        {QStringLiteral("title"),QStringLiteral("Constant subtraction")},
        {QStringLiteral("canAudition"),true},
        {QStringLiteral("busy"),false},{QStringLiteral("canCancel"),false}};
    const auto publish=[&]{return window->setProperty("snapshot",QVariant::fromValue(snapshot));};
    snapshot.insert(QStringLiteral("stage"),QStringLiteral("observation"));
    QVERIFY(publish());
    QCOMPARE(ribbon->property("pageCount").toInt(),0);
    snapshot.insert(QStringLiteral("stage"),QStringLiteral("applied"));
    QVERIFY(publish());
    QTRY_COMPARE(ribbon->property("pageCount").toInt(),1);
    // QQuickLayout applies geometry during polish, independently of Image.Ready.
    // Require the real action and exact reserved viewport before accepting the plate.
    QTRY_VERIFY(ribbon->property("canRequestAudition").toBool()&&action->isVisible());
    QTRY_COMPARE(viewport->height(),168.0);
    QTRY_VERIFY(body()&&body()->isVisible());
    QCOMPARE(body()->width(),393.0);
    QCOMPARE(body()->height(),118.0);
    QVariant viewportMetrics;
    QVERIFY(QMetaObject::invokeMethod(ribbon,"viewportMetrics",Q_RETURN_ARG(QVariant,viewportMetrics)));
    QVERIFY(viewportMetrics.toString().contains(QStringLiteral("\"navigationBudget\":26")));
    QVERIFY(invoke("listen"));
    QCOMPARE(window->property("starts").toInt(),1);
    QCOMPARE(window->property("request").toString(),
        QStringLiteral("9007199254740997:101/2/9007199254740993"));
    window->resize(511,352);
    QTRY_COMPARE(viewport->height(),326.0);
    QTRY_VERIFY(body()&&body()->isVisible()&&body()->width()==491.0&&body()->height()==276.0);
    window->resize(410,190);
    QTRY_VERIFY(body()&&!body()->isVisible());
    window->resize(511,352);
    QTRY_VERIFY(body()&&body()->isVisible());
    snapshot.insert(QStringLiteral("busy"),true);
    snapshot.insert(QStringLiteral("canCancel"),true);
    snapshot.insert(QStringLiteral("canAudition"),false);
    QVERIFY(publish());
    QTRY_COMPARE(ribbon->property("pageCount").toInt(),1);
    QVERIFY(!invoke("listen"));
    QVERIFY(invoke("cancel"));
    QCOMPARE(window->property("cancels").toInt(),1);
    snapshot.remove(QStringLiteral("visualKey"));
    snapshot.remove(QStringLiteral("stage"));
    QVERIFY(publish());
    QTRY_VERIFY(!body());
    QCOMPARE(ribbon->property("pageCount").toInt(),1);
    QVERIFY(invoke("cancel"));
    snapshot.insert(QStringLiteral("revisionKey"),QStringLiteral("3"));
    QVERIFY(publish());
    QTRY_COMPARE(ribbon->property("pageCount").toInt(),0);
    QVERIFY(!invoke("cancel"));
    QTRY_VERIFY(!action->isVisible());
    QTRY_COMPARE(viewport->height(),352.0);
    window->close();

    // Same native presentation slot in the dockable editor, not a
    // separate product surface. No applied snapshot means diagnostics.
    QQmlComponent editorComponent{&engine};
    editorComponent.setData(R"qml(
import QtQuick
import QtQuick.Window
import Rgsml.Ui 1.0
Window {
    id: win
    width: 1184; height: 688; visible: false
    property string ownerKey: "9007199254740997:101"
    property var snapshot: null
    property string request: ""
    AutoHealEditor {
        objectName: "nativeDcEditor"
        anchors.fill: parent
        reviewOwnerKey: win.ownerKey
        nativeDcReviewSnapshot: win.snapshot
        onDcReviewListenRequested: function(ownerKey,revisionKey,instanceKey) {
            win.request=ownerKey+"/"+revisionKey+"/"+instanceKey
        }
    }
}
)qml",QUrl{QStringLiteral("qrc:/rgsml/tests/autoheal-native-dc02-editor.qml")});
    QScopedPointer<QObject> editorOwner{editorComponent.create()};
    QVERIFY2(editorOwner,qPrintable(editorComponent.errorString()));
    auto* editorWindow=qobject_cast<QQuickWindow*>(editorOwner.data());
    QVERIFY(editorWindow);
    auto* actualRibbon=editorWindow->findChild<QQuickItem*>(QStringLiteral("autoHealNativeDcRibbon"));
    auto* diagnostics=editorWindow->findChild<QQuickItem*>(QStringLiteral("autoHealMathInsightStatus"));
    QVERIFY(actualRibbon&&diagnostics);
    editorWindow->show();
    QTRY_VERIFY(diagnostics->isVisible()&&!actualRibbon->isVisible());
    snapshot.insert(QStringLiteral("revisionKey"),QStringLiteral("2"));
    snapshot.insert(QStringLiteral("stage"),QStringLiteral("applied"));
    snapshot.insert(QStringLiteral("visualKey"),QStringLiteral("dc-stored-offset-v2"));
    snapshot.insert(QStringLiteral("busy"),false);
    snapshot.insert(QStringLiteral("canCancel"),false);
    snapshot.insert(QStringLiteral("canAudition"),true);
    QVERIFY(editorWindow->setProperty("snapshot",QVariant::fromValue(snapshot)));
    QTRY_VERIFY(actualRibbon->isVisible()&&!diagnostics->isVisible());
    QTRY_VERIFY(find(find,actualRibbon,QStringLiteral("autoHealDc02Body"))&&
        find(find,actualRibbon,QStringLiteral("autoHealDc02Body"))->isVisible());
    QVERIFY(editorWindow->property("request").toString().isEmpty()); // selection is not play
    QVariant emitted;
    QVERIFY(QMetaObject::invokeMethod(actualRibbon,"requestAudition",Q_RETURN_ARG(QVariant,emitted)));
    QVERIFY(emitted.toBool());
    QCOMPARE(editorWindow->property("request").toString(),
        QStringLiteral("9007199254740997:101/2/9007199254740993"));
    QVERIFY(editorWindow->setProperty("ownerKey",QStringLiteral("foreign")));
    QTRY_VERIFY(!actualRibbon->isVisible()&&diagnostics->isVisible());
    editorWindow->close();
}

void NumericFocusTest::autoHealInsightTapeNativeProjectionLayout()
{
    QQmlEngine engine;
    engine.addImportPath(QLibraryInfo::path(QLibraryInfo::QmlImportsPath));
    QQmlComponent component{&engine};
    component.setData(R"qml(
import QtQuick
import QtQuick.Window
import Rgsml.Ui 1.0
Window {
    id: fixture
    width: 413; height: 194; visible: false
    property var projection: null
    property bool contextAvailable: false
    property string primaryKey: "DC-01"
    property string expectedOwnerKey: ""
    property string expectedRevisionKey: ""
    MathInsightTape {
        id: tape
        objectName: "nativeProjectionTape"
        anchors.fill: parent
        primaryKey: fixture.primaryKey
        contextAvailable: fixture.contextAvailable
        projection: fixture.projection
        expectedOwnerKey: fixture.expectedOwnerKey
        expectedRevisionKey: fixture.expectedRevisionKey
    }
    function setPending() {
        fixture.primaryKey = "DC-01"
        fixture.projection = ({schemaId:"DC-01", state:"observation_pending",
            diagramId:"DC-01", interventionCode:"", repairApplied:false, stale:false,
            ownerKey:"7:3", instanceKey:"4", revisionKey:"2", diagramAsset:"DC-01",
            parameters:[], status:"DC observation pending"})
        return true
    }
    function setReady() {
        fixture.primaryKey = "DC-01"
        fixture.projection = ({schemaId:"DC-01", state:"observation_ready",
            diagramId:"DC-01", interventionCode:"", repairApplied:false, stale:false,
            ownerKey:"7:3", instanceKey:"4", revisionKey:"3", diagramAsset:"DC-01",
            parameters:[
                {name:"dc_mean", channel:"L", value:0.125, unit:"FS", finite:true},
                {name:"dc_mean", channel:"R", value:-0.5, unit:"FS", finite:true}],
            interval:{first:100,end:200,channelMask:3},
            status:"O1 observation only - no correction applied"})
        return true
    }
    function setDhReady() {
        fixture.primaryKey = "DH-01"
        fixture.projection = ({schemaId:"DH-01", state:"observation_ready",
            diagramId:"DH-01", interventionCode:"", repairApplied:false, stale:false,
            ownerKey:"7:3", instanceKey:"5", revisionKey:"1", diagramAsset:"DH-01",
            parameters:[
                {name:"requested_hz", channel:"C", value:50, unit:"Hz", finite:true},
                {name:"measured_bin_hz", channel:"C", value:50, unit:"Hz", finite:true},
                {name:"one_sided_psd", channel:"C", value:0.25, unit:"FS^2/Hz", finite:true}],
            interval:{first:4096,end:5120,channelMask:1},
            status:"H1 observation only"})
        return true
    }
    function setInvalid() {
        fixture.primaryKey = "DC-01"
        fixture.projection = ({schemaId:"DC-01", state:"observation_ready",
            diagramId:"DC-01", interventionCode:"", repairApplied:false, stale:false,
            ownerKey:"7:3", instanceKey:"4", revisionKey:"4", diagramAsset:"DC-01",
            parameters:[{name:"dc_mean", channel:"L", value:"not-a-number", unit:"FS", finite:true}],
            interval:{first:100,end:200,channelMask:1},
            status:"invalid fixture"})
        return true
    }
    function setPendingFakeValue() {
        fixture.primaryKey = "DC-01"
        fixture.projection = ({schemaId:"DC-01", state:"observation_pending",
            diagramId:"DC-01", interventionCode:"", repairApplied:false, stale:false,
            ownerKey:"7:3", instanceKey:"4", revisionKey:"5", diagramAsset:"DC-01",
            parameters:[{name:"dc_mean", channel:"L", value:0.0, unit:"FS", finite:true}],
            status:"pending with fabricated value"})
        return true
    }
}
)qml",QUrl(QStringLiteral("qrc:/rgsml/tests/autoheal-insight-projection.qml")));
    QScopedPointer<QObject> owner{component.create()};
    QVERIFY2(owner,qPrintable(component.errorString()));
    auto* window=qobject_cast<QQuickWindow*>(owner.data());
    QVERIFY(window);
    auto* tape=window->findChild<QQuickItem*>(QStringLiteral("nativeProjectionTape"));
    auto* viewport=window->findChild<QQuickItem*>(QStringLiteral("autoHealMathInsightViewport"));
    auto* primary=window->findChild<QQuickItem*>(QStringLiteral("autoHealMathInsightDiagram"));
    auto* context=window->findChild<QQuickItem*>(QStringLiteral("autoHealMathInsightContext"));
    auto* meta=window->findChild<QQuickItem*>(QStringLiteral("autoHealMathInsightMeta"));
    auto* badge=window->findChild<QQuickItem*>(QStringLiteral("autoHealMathInsightStateBadge"));
    auto* parameters=window->findChild<QQuickItem*>(QStringLiteral("autoHealMathInsightParameters"));
    auto* unavailable=window->findChild<QQuickItem*>(QStringLiteral("autoHealMathInsightUnavailable"));
    QVERIFY(tape&&viewport&&primary&&context&&meta&&badge&&parameters&&unavailable);
    const auto call=[&](const char* name) {
        QVariant result;
        return QMetaObject::invokeMethod(window,name,Q_RETURN_ARG(QVariant,result))&&result.toBool();
    };
    const auto verify=[&] {
        QVariant result;
        return QMetaObject::invokeMethod(tape,"verifyLayout",Q_RETURN_ARG(QVariant,result))&&result.toBool();
    };
    window->show();
    QVERIFY(call("setPending"));
    QTRY_COMPARE(tape->property("pageCount").toInt(),1);
    QTRY_VERIFY(!primary->isVisible() || primary->property("source").toUrl().fileName()==QStringLiteral("DC-01.svg"));
    QTRY_VERIFY(badge->isVisible()&&badge->property("text").toString().contains(QStringLiteral("PENDING")));
    QTRY_COMPARE(parameters->property("text").toString(),QStringLiteral("No measured value"));
    QVERIFY(!tape->property("projection").toMap().value(QStringLiteral("repairApplied")).toBool());
    QTRY_VERIFY(meta->isVisible()&&meta->width()>0&&meta->height()>0);
    QVERIFY(meta->x()>=-0.5&&meta->x()+meta->width()<=tape->width()+0.5);
    QVERIFY(meta->y()>=-0.5&&meta->y()+meta->height()<=tape->height()+0.5);
    QVERIFY(parameters->width()>0&&parameters->x()>=meta->x()-0.5);
    QVERIFY(parameters->x()+parameters->width()<=meta->x()+meta->width()+0.5);
    QVERIFY(verify());
    // Pending cannot carry a fabricated measurement.
    QVERIFY(call("setPendingFakeValue"));
    QTRY_VERIFY(badge->isVisible()&&badge->property("text").toString().contains(QStringLiteral("INVALID")));
    QCOMPARE(parameters->property("text").toString(),QStringLiteral("Invalid native parameter"));
    QVERIFY(!primary->isVisible());
    QVERIFY(unavailable->isVisible()&&unavailable->property("text").toString().contains(QStringLiteral("invalid")));
    QVERIFY(verify());
    // Actual ready O1 parameters and units are displayed; no repair claim.
    QVERIFY(call("setReady"));
    QTRY_VERIFY(primary->isVisible()&&primary->property("source").toUrl().fileName()==QStringLiteral("DC-01.svg"));
    QTRY_COMPARE(badge->property("text").toString(),QStringLiteral("OBSERVATION ONLY"));
    QTRY_VERIFY(parameters->property("text").toString().contains(QStringLiteral("L dc_mean=0.125 FS")));
    QTRY_VERIFY(parameters->property("text").toString().contains(QStringLiteral("R dc_mean=-0.5 FS")));
    QVERIFY(!badge->property("text").toString().contains(QStringLiteral("APPLIED")));
    QVERIFY(verify());
    // The second contextual card is clipped to its own page and the
    // existing slide/navigation remains coherent on resize.
    QVERIFY(window->setProperty("contextAvailable",true));
    QTRY_COMPARE(tape->property("pageCount").toInt(),2);
    QTRY_VERIFY(context->isVisible()&&context->clip());
    QVERIFY(viewport->clip());
    QTRY_VERIFY(qAbs(primary->x()-viewport->width())<0.5);
    QVERIFY(primary->x()+primary->width()<=viewport->width()*2+0.5);
    QTRY_VERIFY(verify());
    window->resize(511,326);
    QTRY_VERIFY(qAbs(tape->width()-511.0)<0.01 && qAbs(tape->height()-326.0)<0.01);
    QTRY_VERIFY(verify());
    QVERIFY(meta->x()+meta->width()<=tape->width()+0.5);
    QVERIFY(parameters->x()+parameters->width()<=meta->x()+meta->width()+0.5);
    // Changing the selected owner/schema replaces parameters coherently.
    QVERIFY(call("setDhReady"));
    QTRY_VERIFY(primary->isVisible()&&primary->property("source").toUrl().fileName()==QStringLiteral("DH-01.svg"));
    QTRY_VERIFY(parameters->property("text").toString().contains(QStringLiteral("C one_sided_psd=0.25 FS^2/Hz")));
    QTRY_VERIFY(parameters->property("text").toString().contains(QStringLiteral("C requested_hz=50 Hz")));
    QVERIFY(verify());
    // Invalid nonfinite/typed parameter yields explicit unavailable state.
    QVERIFY(call("setInvalid"));
    QTRY_VERIFY(!primary->isVisible()&&unavailable->isVisible());
    QTRY_VERIFY(unavailable->property("text").toString().contains(QStringLiteral("invalid")));
    QVERIFY(parameters->property("text").toString().isEmpty()
        || parameters->property("text").toString()==QStringLiteral("Invalid native parameter"));
    window->resize(413,194);
    QTRY_VERIFY(qAbs(tape->width()-413.0)<0.01 && qAbs(tape->height()-194.0)<0.01);
    QTRY_VERIFY(verify());
    window->close();
}

void NumericFocusTest::autoHealMathInsightIdentityStaleAndDc02()
{
    QQmlEngine engine;
    engine.addImportPath(QLibraryInfo::path(QLibraryInfo::QmlImportsPath));
    QQmlComponent component{&engine};
    component.setData(R"qml(
import QtQuick
import QtQuick.Window
import Rgsml.Ui 1.0
Window {
    id: fixture
    width: 420; height: 210; visible: false
    property string primaryKey: "DC-01"
    property string expectedOwnerKey: ""
    property string expectedRevisionKey: ""
    property var projection: null
    property bool nativeRequired: true
    MathInsightTape {
        id: tape
        objectName: "identityTape"
        anchors.fill: parent
        primaryKey: fixture.primaryKey
        projection: fixture.projection
        nativeRequired: fixture.nativeRequired
        expectedOwnerKey: fixture.expectedOwnerKey
        expectedRevisionKey: fixture.expectedRevisionKey
    }
    function dcReady(revision, value, owner) {
        fixture.primaryKey = "DC-01"
        fixture.projection = ({schemaId:"DC-01", state:"observation_ready",
            diagramId:"DC-01", interventionCode:"", repairApplied:false, stale:false,
            ownerKey: owner || "7:3", instanceKey:"4", revisionKey: String(revision),
            diagramAsset:"DC-01",
            parameters:[{name:"dc_mean", channel:"L", value:value, unit:"FS", finite:true}],
            interval:{first:100,end:200,channelMask:1}})
        return true
    }
    function newRequestA() { return dcReady(2, 0.125, "") }
    function newRequestB() { return dcReady(6, 0.75, "") }
    function staleReady() {
        fixture.projection = ({schemaId:"DC-02", state:"applied",
            diagramId:"DC-02", interventionCode:"stored-dc", repairApplied:true,
            committedRepair:true, observationOnly:false, stale:true,
            ownerKey:"7:3", instanceKey:"8", revisionKey:"2", diagramAsset:"DC-02",
            parameters:[
                {name:"stored_offset", channel:"L", value:0.25, unit:"FS", finite:true},
                {name:"stored_offset", channel:"R", value:-0.125, unit:"FS", finite:true}],
            interval:{first:2,end:8,channelMask:3}})
        return true
    }
    function revokedNull() { fixture.projection = null; return true }
    function dhReady() {
        fixture.primaryKey = "DH-01"
        fixture.projection = ({schemaId:"DH-01", state:"observation_ready",
            diagramId:"DH-01", interventionCode:"", repairApplied:false, stale:false,
            ownerKey:"7:3", instanceKey:"5", revisionKey:"1", diagramAsset:"DH-01",
            parameters:[
                {name:"requested_hz", channel:"C", value:50, unit:"Hz", finite:true},
                {name:"measured_bin_hz", channel:"C", value:50, unit:"Hz", finite:true},
                {name:"one_sided_psd", channel:"C", value:0.25, unit:"FS^2/Hz", finite:true}],
            interval:{first:4096,end:5120,channelMask:1}})
        return true
    }
    function clPlateau() {
        fixture.primaryKey = "CL-01"
        fixture.projection = ({schemaId:"CL-01", state:"observation_ready",
            diagramId:"CL-01", interventionCode:"", repairApplied:false, stale:false,
            ownerKey:"7:3", instanceKey:"6", revisionKey:"2", diagramAsset:"CL-01",
            parameters:[
                {name:"plateau_value", channel:"L", value:0.125, unit:"FS", finite:true},
                {name:"plateau_frames", channel:"L", value:3, unit:"frames", finite:true}],
            interval:{first:40,end:43,channelMask:1}})
        return true
    }
    function imCurvature() {
        fixture.primaryKey = "IM-01"
        fixture.projection = ({schemaId:"IM-01", state:"observation_ready",
            diagramId:"IM-01", interventionCode:"", repairApplied:false, stale:false,
            ownerKey:"7:3", instanceKey:"7", revisionKey:"2", diagramAsset:"IM-01",
            parameters:[{name:"curvature_peak", channel:"C", value:4, unit:"1", finite:true}],
            interval:{first:2,end:3,channelMask:1}})
        return true
    }
    function dcApplied() {
        fixture.primaryKey = "DC-02"
        fixture.projection = ({schemaId:"DC-02", state:"applied",
            diagramId:"DC-02", interventionCode:"stored-dc", repairApplied:true,
            committedRepair:true, observationOnly:false, stale:false,
            ownerKey:"7:3", instanceKey:"8", revisionKey:"2", diagramAsset:"DC-02",
            parameters:[
                {name:"stored_offset", channel:"L", value:0.25, unit:"FS", finite:true},
                {name:"stored_offset", channel:"R", value:-0.125, unit:"FS", finite:true}],
            interval:{first:2,end:8,channelMask:3}})
        return true
    }
    function dcReviewState() {
        fixture.primaryKey = "DC-02"
        fixture.projection = ({schemaId:"DC-02", state:"review_vetoed",
            diagramId:"DC-02", interventionCode:"stored-dc", repairApplied:false,
            stale:false, ownerKey:"7:3", instanceKey:"8", revisionKey:"3",
            diagramAsset:"DC-02",
            parameters:[{name:"stored_offset", channel:"L", value:0.25, unit:"FS", finite:true}],
            interval:{first:2,end:8,channelMask:1}})
        return true
    }
}
)qml",QUrl(QStringLiteral("qrc:/rgsml/tests/autoheal-insight-identity.qml")));
    QScopedPointer<QObject> owner{component.create()};
    QVERIFY2(owner,qPrintable(component.errorString()));
    auto* window=qobject_cast<QQuickWindow*>(owner.data());
    QVERIFY(window);
    auto* tape=window->findChild<QQuickItem*>(QStringLiteral("identityTape"));
    auto* primary=window->findChild<QQuickItem*>(QStringLiteral("autoHealMathInsightDiagram"));
    auto* badge=window->findChild<QQuickItem*>(QStringLiteral("autoHealMathInsightStateBadge"));
    auto* parameters=window->findChild<QQuickItem*>(QStringLiteral("autoHealMathInsightParameters"));
    auto* unavailable=window->findChild<QQuickItem*>(QStringLiteral("autoHealMathInsightUnavailable"));
    QVERIFY(tape&&primary&&badge&&parameters&&unavailable);
    const auto call=[&](const char* name) {
        QVariant result;
        return QMetaObject::invokeMethod(window,name,Q_RETURN_ARG(QVariant,result))&&result.toBool();
    };
    const auto verify=[&] {
        QVariant result;
        return QMetaObject::invokeMethod(tape,"verifyLayout",Q_RETURN_ARG(QVariant,result))&&result.toBool();
    };
    window->show();
    // Native-required mode with no projection must never show a legacy diagram.
    QTRY_VERIFY(!primary->isVisible()&&unavailable->isVisible());
    QVERIFY(unavailable->property("text").toString().contains(QStringLiteral("no current")));
    QVERIFY(verify());
    QVERIFY(call("newRequestA"));
    QTRY_VERIFY(primary->isVisible()
        &&primary->property("source").toUrl().fileName()==QStringLiteral("DC-01.svg"));
    QTRY_VERIFY(parameters->property("text").toString().contains(QStringLiteral("L dc_mean=0.125 FS")));
    QVERIFY(verify());
    // Selection/schema change clears old parameters and uses the new asset.
    QVERIFY(call("dhReady"));
    QTRY_VERIFY(primary->property("source").toUrl().fileName()==QStringLiteral("DH-01.svg"));
    QTRY_VERIFY(parameters->property("text").toString().contains(QStringLiteral("one_sided_psd=0.25 FS^2/Hz")));
    QVERIFY(!parameters->property("text").toString().contains(QStringLiteral("dc_mean")));
    QVERIFY(verify());
    // New preserved runtime shape mappings use existing archive assets.
    QVERIFY(call("clPlateau"));
    QTRY_VERIFY(primary->property("source").toUrl().fileName()==QStringLiteral("CL-01_413x168.svg"));
    QTRY_VERIFY(parameters->property("text").toString().contains(QStringLiteral("plateau_frames=3 frames")));
    QVERIFY(!badge->property("text").toString().contains(QStringLiteral("APPLIED")));
    QVERIFY(verify());
    QVERIFY(call("imCurvature"));
    QTRY_VERIFY(primary->property("source").toUrl().fileName()==QStringLiteral("IM-01_413x168.svg"));
    QTRY_VERIFY(parameters->property("text").toString().contains(QStringLiteral("curvature_peak=4 1")));
    QVERIFY(verify());
    // Applied DC-02 preserves its own schema/asset and actual parameters.
    QVERIFY(call("dcApplied"));
    QTRY_VERIFY(primary->property("source").toUrl().fileName().contains(QStringLiteral("DC-02")));
    QCOMPARE(badge->property("text").toString(),QStringLiteral("APPLIED INTERVENTION"));
    QTRY_VERIFY(parameters->property("text").toString().contains(QStringLiteral("stored_offset=0.25 FS")));
    QVERIFY(!parameters->property("text").toString().contains(QStringLiteral("dc_mean")));
    QVERIFY(verify());
    // Review veto/restore states are never shown as a new applied repair.
    QVERIFY(call("dcReviewState"));
    QTRY_COMPARE(badge->property("text").toString(),QStringLiteral("REVIEW VETOED"));
    QVERIFY(!badge->property("text").toString().contains(QStringLiteral("APPLIED")));
    QVERIFY(verify());
    // Stale, owner/revision mismatch and revoked withdrawal withhold all data.
    QVERIFY(call("dcApplied"));
    QVERIFY(window->setProperty("expectedOwnerKey",QStringLiteral("7:4")));
    QTRY_VERIFY(!primary->isVisible()&&unavailable->isVisible());
    QVERIFY(window->setProperty("expectedOwnerKey",QStringLiteral("")));
    QTRY_VERIFY(primary->isVisible());
    QVERIFY(window->setProperty("expectedRevisionKey",QStringLiteral("9")));
    QTRY_VERIFY(!primary->isVisible()&&unavailable->isVisible());
    QVERIFY(window->setProperty("expectedRevisionKey",QStringLiteral("")));
    QTRY_VERIFY(primary->isVisible());
    QVERIFY(call("staleReady"));
    QTRY_VERIFY(!primary->isVisible()&&unavailable->isVisible());
    QTRY_VERIFY(badge->property("text").toString().contains(QStringLiteral("STALE")));
    QVERIFY(verify());
    QVERIFY(call("revokedNull"));
    QTRY_VERIFY(!primary->isVisible()&&unavailable->isVisible());
    QTRY_VERIFY(badge->property("text").toString().contains(QStringLiteral("REVOKED")));
    QVERIFY(verify());
    // New request after revocation is accepted as current.
    QVERIFY(call("newRequestB"));
    QTRY_VERIFY(primary->isVisible()
        &&primary->property("source").toUrl().fileName()==QStringLiteral("DC-01.svg"));
    QTRY_VERIFY(parameters->property("text").toString().contains(QStringLiteral("dc_mean=0.75 FS")));
    QVERIFY(verify());
    window->close();
}

void NumericFocusTest::autoHealOverviewHighlightExtendedSpanAvoidsDimming()
{
    QQmlEngine engine;
    engine.addImportPath(QLibraryInfo::path(QLibraryInfo::QmlImportsPath));
    QQmlComponent component{&engine};
    component.setData(R"qml(
import QtQuick
import QtQuick.Window
import Rgsml.Ui 1.0
Window {
    id: fixture
    width: 413; height: 100; visible: false
    property string ownerKey: "12:1"
    property bool ready: true
    property var selection: ({owner:"12:1",instanceId:"1",scope:"local",first:0.25,end:0.5})
    AutoHealOverviewHighlight {
        id: highlight
        objectName: "highlightUnderTest"
        anchors.fill: parent
        ownerKey: fixture.ownerKey
        fullSourceReady: fixture.ready
        selection: fixture.selection
    }
    function setWhole() {
        fixture.selection = ({owner:"12:1",instanceId:"1",scope:"whole",first:0,end:1})
        return true
    }
    function setInvalid() {
        fixture.selection = ({owner:"12:1",instanceId:"1",scope:"local",first:0.5,end:0.25})
        return true
    }
}
)qml",QUrl(QStringLiteral("qrc:/rgsml/tests/autoheal-overview-highlight.qml")));
    QScopedPointer<QObject> owner{component.create()};
    QVERIFY2(owner,qPrintable(component.errorString()));
    auto* window=qobject_cast<QQuickWindow*>(owner.data());
    QVERIFY(window);
    auto* highlight=window->findChild<QQuickItem*>(QStringLiteral("highlightUnderTest"));
    auto* fill=window->findChild<QQuickItem*>(QStringLiteral("autoHealOverviewAffectedRegion"));
    auto* start=window->findChild<QQuickItem*>(QStringLiteral("autoHealOverviewBoundaryStart"));
    auto* end=window->findChild<QQuickItem*>(QStringLiteral("autoHealOverviewBoundaryEnd"));
    QVERIFY(highlight&&fill&&start&&end);
    const auto call=[&](const char* name) {
        QVariant result;
        return QMetaObject::invokeMethod(window,name,Q_RETURN_ARG(QVariant,result))&&result.toBool();
    };
    const auto bounded=[&](QQuickItem* item) {
        return item->isVisible()&&item->x()>=-0.5
            && item->x()+item->width()<=highlight->width()+0.5
            && item->y()>=-0.5&&item->y()+item->height()<=highlight->height()+0.5;
    };
    window->show();
    QTRY_VERIFY(highlight->property("validSelection").toBool());
    QVERIFY(!highlight->property("extendedSpan").toBool());
    QVERIFY(fill->isVisible()&&bounded(fill));
    QVERIFY(start->isVisible()&&end->isVisible()&&bounded(start)&&bounded(end));
    QVERIFY(qAbs(start->x()-highlight->width()*0.25)<0.001);
    // Long DC observation: no indiscriminate interior wash, clear boundaries.
    QVERIFY(window->setProperty("selection",
        QVariantMap{{QStringLiteral("owner"),QStringLiteral("12:1")},
            {QStringLiteral("instanceId"),QStringLiteral("1")},
            {QStringLiteral("scope"),QStringLiteral("local")},
            {QStringLiteral("first"),0.05},{QStringLiteral("end"),0.98}}));
    QTRY_VERIFY(highlight->property("extendedSpan").toBool());
    QTRY_VERIFY(!fill->isVisible());
    QVERIFY(start->isVisible()&&end->isVisible()&&bounded(start)&&bounded(end));
    QVERIFY(qAbs(start->x()-highlight->width()*0.05)<0.001);
    QVERIFY(qAbs(end->x()-(highlight->width()*0.98-2))<0.001);
    // Whole-source observation has boundaries only, no full-width overlay.
    QVERIFY(call("setWhole"));
    QTRY_VERIFY(highlight->property("extendedSpan").toBool());
    QTRY_VERIFY(!fill->isVisible());
    QVERIFY(start->isVisible()&&end->isVisible()&&bounded(start)&&bounded(end));
    QCOMPARE(start->x(),0.0);
    QVERIFY(qAbs(end->x()-(highlight->width()-2))<0.001);
    // Selection/owner invalidation and stale readiness hide all markers.
    QVERIFY(window->setProperty("ownerKey",QStringLiteral("12:2")));
    QTRY_VERIFY(!highlight->property("validSelection").toBool());
    QVERIFY(!fill->isVisible()&&!start->isVisible()&&!end->isVisible());
    QVERIFY(window->setProperty("ownerKey",QStringLiteral("12:1")));
    QTRY_VERIFY(highlight->property("validSelection").toBool());
    QVERIFY(window->setProperty("ready",false));
    QTRY_VERIFY(!highlight->property("validSelection").toBool());
    QVERIFY(window->setProperty("ready",true));
    QVERIFY(call("setInvalid"));
    QTRY_VERIFY(!highlight->property("validSelection").toBool());
    // Short subpixel interval stays visible; resize preserves proportions.
    QVERIFY(window->setProperty("selection",QVariantMap{
        {QStringLiteral("owner"),QStringLiteral("12:1")},
        {QStringLiteral("instanceId"),QStringLiteral("1")},
        {QStringLiteral("scope"),QStringLiteral("local")},
        {QStringLiteral("first"),0.5},{QStringLiteral("end"),0.50001}}));
    QTRY_VERIFY(highlight->property("validSelection").toBool());
    QVERIFY(start->isVisible()&&end->isVisible()&&bounded(start)&&bounded(end));
    window->resize(511,100);
    QTRY_VERIFY(qAbs(highlight->width()-511.0)<0.01);
    QTRY_VERIFY(bounded(start)&&bounded(end));
    window->close();
}

void NumericFocusTest::autoHealEventRibbonConfirmedRemoval()
{
    QQmlEngine engine;
    engine.addImportPath(QLibraryInfo::path(QLibraryInfo::QmlImportsPath));
    QQmlComponent component{&engine};
    component.setData(R"qml(
import QtQuick
import QtQuick.Window
import Rgsml.Ui 1.0
Window {
    id: fixture
    width: 413; height: 194; visible: false
    property alias ribbonShown: ribbon.visible
    property string nativeOwner: ""
    property var nativeSelection: null
    property string request: ""
    property int starts: 0
    property int cancels: 0
    AutoHealEventRibbon {
        id: ribbon
        objectName: "eventRibbonFixture"
        anchors.fill: parent
        auditionOwnerKey: fixture.nativeOwner
        auditionSelection: fixture.nativeSelection
        onAuditionRequested: function(ownerKey,revisionKey,instanceKey) {
            fixture.starts++
            fixture.request=ownerKey+"/"+revisionKey+"/"+instanceKey
        }
        onAuditionCancelRequested: function(ownerKey,revisionKey,instanceKey) {
            fixture.cancels++
            fixture.request=ownerKey+"/"+revisionKey+"/"+instanceKey
        }
    }
    function requestListen() { return ribbon.requestAudition() }
    function requestCancel() { return ribbon.cancelAudition() }
    function completeFirst() { return ribbon.completeEntry("9007199254740993") }
    function seed() {
        return ribbon.appendEntry("9007199254740993","fixture-diagram","First",true)
            && ribbon.appendEntry("9007199254740994","fixture-diagram","Second",true)
            && ribbon.appendEntry("9007199254740995","fixture-candidate","Third",false)
    }
    function rejectFirst() { return ribbon.expelConfirmed("9007199254740993") }
    function rejectSecond() { return ribbon.expelConfirmed("9007199254740994") }
    function rejectThird() { return ribbon.expelConfirmed("9007199254740995") }
    function restoreFirst() { return ribbon.restoreConfirmed("9007199254740993","fixture-diagram","First",0,true) }
    function restoreSecond() { return ribbon.restoreConfirmed("9007199254740994","fixture-diagram","Second",1,false) }
    function invalidRestore() { return ribbon.restoreConfirmed("bad","fixture-diagram","Bad",99,true) }
    function selectLast() { ribbon.selectIndex(ribbon.pageCount-1,false); return true }
    function clearRun() { ribbon.resetEntries(); return true }
    function swipeContract() {
        return ribbon.swipeOpacity(0)===1 && ribbon.swipeOpacity(0.35)===1
            && Math.abs(ribbon.swipeOpacity(0.675)-0.5)<0.00001
            && ribbon.swipeOpacity(1)===0
            && Math.abs(ribbon.swipeTravel(0.5)-0.125)<0.00001
            && ribbon.swipeTravel(1)===1
    }
}
)qml",QUrl{QStringLiteral("qrc:/rgsml/tests/autoheal-event-ribbon.qml")});
    QScopedPointer<QObject> owner{component.create()};
    QVERIFY2(owner,qPrintable(component.errorString()));
    auto* window=qobject_cast<QQuickWindow*>(owner.data());
    QVERIFY(window);
    auto* ribbon=window->findChild<QQuickItem*>(QStringLiteral("eventRibbonFixture"));
    auto* viewport=window->findChild<QQuickItem*>(QStringLiteral("autoHealEventViewport"));
    QVERIFY(ribbon&&viewport);
    const auto call=[&](const char* method) {
        QVariant result;
        return QMetaObject::invokeMethod(window,method,Q_RETURN_ARG(QVariant,result))&&result.toBool();
    };
    const auto findCard=[](auto&& self,QQuickItem* parent,const QString& name)->QQuickItem* {
        if(parent->objectName()==name)return parent;
        for(auto* child:parent->childItems())
            if(auto* found=self(self,child,name))return found;
        return nullptr;
    };
    const auto card=[&](const QString& id) {
        return findCard(findCard,ribbon,QStringLiteral("autoHealEventCard_")+id);
    };
    const QString first=QStringLiteral("9007199254740993");
    const QString second=QStringLiteral("9007199254740994");
    const QString third=QStringLiteral("9007199254740995");
    window->show();
    QVERIFY(call("swipeContract"));
    QVERIFY(call("seed"));
    QTRY_COMPARE(ribbon->property("pageCount").toInt(),3);
    QTRY_COMPARE(ribbon->property("currentId").toString(),first);
    QTRY_VERIFY(card(first)&&card(second)&&card(third));
    QTRY_VERIFY(card(first)->property("dynamicActive").toBool());
    QVERIFY(!card(second)->property("dynamicActive").toBool());
    QVERIFY(!call("requestListen"));
    QVERIFY(window->setProperty("nativeOwner",QStringLiteral("9007199254740997:1")));
    const auto setSelection=[&](QString instance,bool eligible,bool busy){
        QVariantMap selection{{QStringLiteral("ownerKey"),QStringLiteral("9007199254740997:1")},
            {QStringLiteral("revisionKey"),QStringLiteral("9007199254740999")},
            {QStringLiteral("instanceKey"),instance},
            {QStringLiteral("canAudition"),eligible},
            {QStringLiteral("busy"),busy},
            {QStringLiteral("canCancel"),busy}};
        return window->setProperty("nativeSelection",QVariant::fromValue(selection));
    };
    QVERIFY(setSelection(second,true,false));
    QVERIFY(!call("requestListen")); // not the selected native instance
    QVERIFY(setSelection(first,true,false));
    QVERIFY(!call("requestListen")); // still processing
    QVERIFY(call("completeFirst"));
    QTRY_VERIFY(ribbon->property("canRequestAudition").toBool());
    QVERIFY(call("requestListen"));
    QCOMPARE(window->property("starts").toInt(),1);
    QCOMPARE(window->property("request").toString(),
        QStringLiteral("9007199254740997:1/9007199254740999/9007199254740993"));
    QVERIFY(setSelection(first,false,true));
    QVERIFY(!call("requestListen"));
    QVERIFY(call("requestCancel"));
    QCOMPARE(window->property("cancels").toInt(),1);
    QVERIFY(window->setProperty("nativeOwner",QStringLiteral("different-run")));
    QVERIFY(!call("requestCancel"));
    QVERIFY(!call("requestListen"));
    QCOMPARE(window->property("starts").toInt(),1);
    QCOMPARE(window->property("cancels").toInt(),1);
    QVERIFY(call("rejectFirst"));
    QVERIFY(ribbon->property("expelling").toBool());
    QVERIFY(!card(first)->property("dynamicActive").toBool());
    QVERIFY(!call("rejectFirst"));
    QTRY_VERIFY(card(first)&&card(first)->y()<0&&card(first)->opacity()<1.0);
    QTRY_COMPARE(ribbon->property("pageCount").toInt(),2);
    QTRY_COMPARE(ribbon->property("currentId").toString(),second);
    QTRY_VERIFY(card(second)&&qAbs(card(second)->x())<0.5);
    QVERIFY(call("selectLast"));
    QTRY_COMPARE(ribbon->property("currentId").toString(),third);
    QVERIFY(call("rejectSecond")); // offscreen, no autonomous swipe
    QCOMPARE(ribbon->property("pageCount").toInt(),1);
    QCOMPARE(ribbon->property("currentId").toString(),third);
    QVERIFY(!ribbon->property("expelling").toBool());
    window->resize(511,352);
    QTRY_VERIFY(qAbs(viewport->property("contentX").toDouble())<0.5);
    QVERIFY(call("rejectThird"));
    QVERIFY(ribbon->property("expelling").toBool());
    QVERIFY(window->setProperty("ribbonShown",false));
    QTRY_COMPARE(ribbon->property("pageCount").toInt(),0);
    QVERIFY(!ribbon->property("expelling").toBool());
    QVERIFY(window->setProperty("ribbonShown",true));
    QVERIFY(call("seed"));
    QVERIFY(call("rejectFirst"));
    QVERIFY(call("clearRun"));
    QTRY_COMPARE(ribbon->property("pageCount").toInt(),0);
    QVERIFY(!ribbon->property("expelling").toBool());
    QVERIFY(call("seed"));
    QTRY_COMPARE(ribbon->property("pageCount").toInt(),3);
    QCOMPARE(ribbon->property("currentId").toString(),first);
    QVERIFY(!call("invalidRestore"));
    QVERIFY(!call("restoreFirst")); // duplicate visible instance
    QVERIFY(call("rejectFirst"));
    QTRY_COMPARE(ribbon->property("pageCount").toInt(),2);
    QVERIFY(call("restoreFirst"));
    QVERIFY(ribbon->property("restoring").toBool());
    QTRY_VERIFY(card(first)&&card(first)->y()<0&&card(first)->opacity()<1.0);
    QTRY_COMPARE(ribbon->property("pageCount").toInt(),3);
    QCOMPARE(ribbon->property("currentId").toString(),first);
    QTRY_VERIFY(card(first));
    QVERIFY(!card(first)->property("dynamicActive").toBool());
    QTRY_VERIFY(!ribbon->property("restoring").toBool());
    QTRY_VERIFY(qAbs(card(first)->y())<0.5&&qAbs(card(first)->opacity()-1.0)<0.001);
    QVERIFY(call("rejectSecond"));
    QCOMPARE(ribbon->property("pageCount").toInt(),2);
    QVERIFY(call("restoreSecond")); // hidden page, preserve selection
    QCOMPARE(ribbon->property("pageCount").toInt(),3);
    QCOMPARE(ribbon->property("currentId").toString(),first);
    QVERIFY(!ribbon->property("restoring").toBool());
    QTRY_VERIFY(card(second)&&qAbs(card(second)->x()-viewport->width())<0.5);
    QVERIFY(call("rejectFirst"));
    QVERIFY(call("restoreFirst")); // acknowledged restore before exit completes
    QCOMPARE(ribbon->property("pageCount").toInt(),3);
    QVERIFY(!ribbon->property("expelling").toBool());
    QVERIFY(window->setProperty("ribbonShown",false));
    QTRY_VERIFY(!ribbon->property("restoring").toBool());
    QVERIFY(call("clearRun"));
    QCOMPARE(ribbon->property("pageCount").toInt(),0);
    window->close();
}

void NumericFocusTest::autoHealInsightTapeRetainsPreviousDiagram()
{
    QQmlEngine engine;
    engine.addImportPath(QLibraryInfo::path(QLibraryInfo::QmlImportsPath));
    QQmlComponent component{&engine};
    component.setData(R"qml(
import QtQuick
import QtQuick.Window
import Rgsml.Ui 1.0
Window {
    id: fixture
    width: 420; height: 210; visible: false
    property string diagnosticKey: "DC-01"
    property bool completed: false
    MathInsightTape {
        objectName: "testInsightTape"
        anchors.fill: parent
        primaryKey: fixture.diagnosticKey
        contextAvailable: fixture.completed
    }
}
)qml",QUrl{QStringLiteral("qrc:/rgsml/tests/autoheal-insight.qml")});
    QScopedPointer<QObject> owner{component.create()};
    QVERIFY2(owner,qPrintable(component.errorString()));
    auto* window=qobject_cast<QQuickWindow*>(owner.data());
    QVERIFY(window);
    auto* tape=window->findChild<QQuickItem*>(QStringLiteral("testInsightTape"));
    auto* primary=window->findChild<QQuickItem*>(QStringLiteral("autoHealMathInsightDiagram"));
    auto* context=window->findChild<QQuickItem*>(QStringLiteral("autoHealMathInsightContext"));
    auto* diagram=window->findChild<QQuickItem*>(QStringLiteral("autoHealMathInsightContextDiagram"));
    auto* viewport=window->findChild<QQuickItem*>(QStringLiteral("autoHealMathInsightViewport"));
    auto* previous=window->findChild<QQuickItem*>(QStringLiteral("autoHealInsightPrevious"));
    auto* next=window->findChild<QQuickItem*>(QStringLiteral("autoHealInsightNext"));
    QVERIFY(tape&&primary&&context&&diagram&&viewport&&previous&&next);
    window->show();
    QTRY_COMPARE(tape->property("pageCount").toInt(),1);
    QTRY_VERIFY(primary->isVisible()&&!context->isVisible());
    QTRY_VERIFY(viewport->height()>0);
    const auto fullViewportHeight=viewport->height();
    QVERIFY(window->setProperty("completed",true));
    QTRY_COMPARE(tape->property("pageCount").toInt(),2);
    QTRY_COMPARE(tape->property("currentKey").toString(),QStringLiteral("DC-03"));
    QTRY_VERIFY(qAbs(fullViewportHeight-viewport->height()-26.0)<0.5);
    QVariant viewportMetrics;
    QVERIFY(QMetaObject::invokeMethod(tape,"viewportMetrics",Q_RETURN_ARG(QVariant,viewportMetrics)));
    QVERIFY(viewportMetrics.toString().contains(QStringLiteral("\"navigation\":true")));
    qInfo().noquote()<<"AH_RIBBON_NATIVE_NAVIGATION_WITNESS="<<viewportMetrics.toString();
    QTRY_VERIFY(diagram->isVisible()&&diagram->property("paintedWidth").toDouble()>=360.0);
    QTRY_VERIFY(qAbs(primary->x()-viewport->width())<0.5);
    const auto click=[&](QQuickItem* item){
        QTest::mouseClick(window,Qt::LeftButton,Qt::NoModifier,
            item->mapToScene(QPointF(item->width()/2,item->height()/2)).toPoint());
    };
    click(next);
    QTRY_COMPARE(tape->property("currentKey").toString(),QStringLiteral("DC-01"));
    QTRY_VERIFY(qAbs(viewport->property("contentX").toDouble()-viewport->width())<0.5);
    window->resize(900,600);
    QTRY_VERIFY(qAbs(viewport->property("contentX").toDouble()-viewport->width())<0.5);
    click(previous);
    QTRY_COMPARE(tape->property("currentKey").toString(),QStringLiteral("DC-03"));
    QTRY_VERIFY(qAbs(viewport->property("contentX").toDouble())<0.5);
    QVariant check;
    QVERIFY(QMetaObject::invokeMethod(tape,"verifyLayout",Q_RETURN_ARG(QVariant,check))&&check.toBool());
    QVERIFY(window->setProperty("completed",false));
    QVERIFY(window->setProperty("diagnosticKey",QString{}));
    QTRY_COMPARE(tape->property("pageCount").toInt(),0);
    QTRY_VERIFY(!primary->isVisible()&&!context->isVisible());
    QTRY_COMPARE(tape->property("currentPage").toInt(),0);
    QVERIFY(window->setProperty("diagnosticKey",QStringLiteral("DH-01")));
    QTRY_COMPARE(tape->property("currentKey").toString(),QStringLiteral("DH-01"));
    QTRY_VERIFY(primary->isVisible());
    window->close();
}

void NumericFocusTest::permanentAuditionSlotsProjectSignalRoles()
{
    QQmlEngine engine;
    engine.addImportPath(QLibraryInfo::path(QLibraryInfo::QmlImportsPath));
    QQmlComponent component{&engine};
    component.setData(R"qml(
import QtQuick
import QtQuick.Window
import Rgsml.Ui 1.0
Window {
    id: fixture
    width: 480; height: 100; visible: false
    property alias rawAvailable: nativeModel.rawAvailable
    property alias preparedAvailable: nativeModel.preparedAvailable
    property alias restoredAvailable: nativeModel.restoredAvailable
    property alias processedAvailable: nativeModel.processedAvailable
    property alias goldAvailable: nativeModel.goldAvailable
    property alias activeTarget: nativeModel.activeTarget
    property bool mastering: true
    property string requestedTarget: ""
    QtObject {
        id: nativeModel
        property bool rawAvailable: false
        property bool preparedAvailable: false
        property bool restoredAvailable: false
        property bool processedAvailable: false
        property bool goldAvailable: false
        property string activeTarget: "NONE"
    }
    AuditionSourceSelector {
        objectName: "testAuditionSelector"
        selectorModel: nativeModel
        masteringWorkspace: fixture.mastering
        width: implicitWidth; height: implicitHeight
        anchors.right: parent.right
        targetSwitchHandler: function(target) { fixture.requestedTarget = target; return true }
    }
}
)qml",QUrl{QStringLiteral("qrc:/rgsml/tests/audition-roles.qml")});
    QScopedPointer<QObject> owner{component.create()};
    QVERIFY2(owner,qPrintable(component.errorString()));
    auto* window=qobject_cast<QQuickWindow*>(owner.data());
    QVERIFY(window);
    auto* selector=window->findChild<QQuickItem*>(QStringLiteral("testAuditionSelector"));
    auto* source=window->findChild<QQuickItem*>(QStringLiteral("auditionSourceButton"));
    auto* restored=window->findChild<QQuickItem*>(QStringLiteral("auditionRestoredButton"));
    auto* processed=window->findChild<QQuickItem*>(QStringLiteral("auditionProcessedButton"));
    auto* reference=window->findChild<QQuickItem*>(QStringLiteral("auditionGoldButton"));
    QVERIFY(selector&&source&&restored&&processed&&reference);
    window->show();
    QTRY_VERIFY(source->isVisible()&&restored->isVisible()&&processed->isVisible()&&reference->isVisible());
    QTRY_VERIFY(!source->isEnabled()&&!restored->isEnabled()&&!processed->isEnabled()&&!reference->isEnabled());
    const auto positions=[&]{
        return QList<QPointF>{source->mapToScene(QPointF{}),restored->mapToScene(QPointF{}),
            processed->mapToScene(QPointF{}),reference->mapToScene(QPointF{})};
    };
    const auto originalPositions=positions();
    const auto click=[&](QQuickItem* item){
        QTest::mouseClick(window,Qt::LeftButton,Qt::NoModifier,
            item->mapToScene(QPointF(item->width()/2,item->height()/2)).toPoint());
    };
    QVERIFY(window->setProperty("preparedAvailable",true));
    QVERIFY(window->setProperty("rawAvailable",true));
    QVERIFY(window->setProperty("activeTarget",QStringLiteral("PREPARED")));
    QTRY_VERIFY(source->isEnabled()&&source->property("selected").toBool());
    QVERIFY(!restored->isEnabled());
    click(source);
    QTRY_COMPARE(window->property("requestedTarget").toString(),QStringLiteral("PREPARED"));
    QVERIFY(window->setProperty("mastering",false));
    QTRY_COMPARE(selector->property("sourceTarget").toString(),QStringLiteral("RAW"));
    QCOMPARE(positions(),originalPositions);
    click(source);
    QTRY_COMPARE(window->property("requestedTarget").toString(),QStringLiteral("RAW"));
    QVERIFY(window->setProperty("restoredAvailable",true));
    QTRY_VERIFY(restored->isEnabled()&&restored->property("selected").toBool());
    QCOMPARE(selector->property("publicTarget").toString(),QStringLiteral("RESTORED"));
    QVERIFY(!source->property("selected").toBool());
    QVERIFY(window->setProperty("mastering",true));
    QTRY_VERIFY(!restored->isEnabled()&&source->property("selected").toBool());
    QCOMPARE(selector->property("publicTarget").toString(),QStringLiteral("SOURCE"));
    QVERIFY(window->setProperty("activeTarget",QStringLiteral("RAW")));
    QTRY_VERIFY(selector->property("retainedOutsideWorkspace").toBool());
    QCOMPARE(selector->property("publicTarget").toString(),QStringLiteral("ORIGINAL SOURCE"));
    QVERIFY(!source->property("selected").toBool());
    QVERIFY(window->setProperty("goldAvailable",true));
    QVERIFY(window->setProperty("processedAvailable",true));
    QVERIFY(window->setProperty("activeTarget",QStringLiteral("GOLD")));
    QTRY_VERIFY(reference->isEnabled()&&processed->isEnabled()&&reference->property("selected").toBool());
    QCOMPARE(selector->property("publicTarget").toString(),QStringLiteral("REFERENCE"));
    QVERIFY(window->setProperty("mastering",false));
    QTRY_VERIFY(!reference->isEnabled()&&!processed->isEnabled()&&selector->property("retainedOutsideWorkspace").toBool());
    QCOMPARE(window->property("activeTarget").toString(),QStringLiteral("GOLD"));
    QCOMPARE(positions(),originalPositions);
    QVariant check;
    QVERIFY(QMetaObject::invokeMethod(selector,"verifyWorkspaceTargets",Q_RETURN_ARG(QVariant,check))&&check.toBool());
    window->close();
}

void NumericFocusTest::sharedEditorPopupGeometryAndClose()
{
    QQmlEngine engine;
    engine.addImportPath(QLibraryInfo::path(QLibraryInfo::QmlImportsPath));
    QQmlComponent component{&engine};
    component.setData(R"qml(
import QtQuick
import QtQuick.Window
import Rgsml.Ui 1.0
Window {
    id: fixture
    width: 680; height: 338; visible: false
    StudioEditorPopup {
        id: exportPanel
        objectName: "testExportPanel"
        parent: fixture.contentItem
        panelAccent: "#6CBCCF"
    }
    StudioEditorPopup {
        id: reviewPanel
        objectName: "testReviewPanel"
        parent: fixture.contentItem
        panelAccent: "#00C8FF"
        StudioEditorPopupClose {
            objectName: "testReviewClose"
            onClicked: reviewPanel.close()
        }
    }
}
)qml",QUrl{QStringLiteral("qrc:/rgsml/tests/shared-editor-popup.qml")});
    QScopedPointer<QObject> owner{component.create()};
    QVERIFY2(owner,qPrintable(component.errorString()));
    auto* window=qobject_cast<QQuickWindow*>(owner.data());
    QVERIFY(window);
    auto* exportPanel=window->findChild<QObject*>(QStringLiteral("testExportPanel"));
    auto* reviewPanel=window->findChild<QObject*>(QStringLiteral("testReviewPanel"));
    auto* close=window->findChild<QObject*>(QStringLiteral("testReviewClose"));
    QVERIFY(exportPanel&&reviewPanel&&close);
    window->show();
    for(const auto size:{QSize{680,338},QSize{1000,700}}) {
        window->resize(size);
        QVERIFY(QMetaObject::invokeMethod(exportPanel,"open"));
        QTRY_VERIFY(exportPanel->property("opened").toBool());
        QVERIFY(QMetaObject::invokeMethod(exportPanel,"close"));
        QTRY_VERIFY(!exportPanel->property("opened").toBool());
        QVERIFY(QMetaObject::invokeMethod(reviewPanel,"open"));
        QTRY_VERIFY(reviewPanel->property("opened").toBool());
        for(const auto* name:{"x","y","width","height","closePolicy"})
            QCOMPARE(reviewPanel->property(name),exportPanel->property(name));
        QVERIFY(!reviewPanel->property("modal").toBool());
        QVERIFY(reviewPanel->property("height").toDouble()+reviewPanel->property("y").toDouble()<=size.height());
        QVERIFY(QMetaObject::invokeMethod(close,"clicked"));
        QTRY_VERIFY(!reviewPanel->property("opened").toBool());
        QVERIFY(!exportPanel->property("opened").toBool());
    }
    window->close();
}

void NumericFocusTest::vectorMatchIdentityDoesNotImplyActivity()
{
    QQmlEngine engine;
    engine.addImportPath(QLibraryInfo::path(QLibraryInfo::QmlImportsPath));
    QQmlComponent component{&engine};
    component.setData(R"qml(
import QtQuick
import QtQuick.Window
import Rgsml.Ui 1.0
Window {
    id: win
    width: 220; height: 100; visible: false
    property bool measured: false
    property bool running: false
    property string glyph: "am-tonal"
    property int dialDiameter: 58
    StudioMatchKnob {
        objectName: "vectorAM"
        x: 8; y: 8; width: win.dialDiameter; height: width
        directEndpoint: true
        endpointGlyph: win.glyph
        endpointAvailable: win.measured
        endpointValue: 0
        breathingEnabled: win.running
        accentColor: "#E5BC55"
    }
    AutoHealIndicator {
        objectName: "vectorAH"
        x: 90; y: 8; width: 60; height: 72
        glyph: "adaptive-brain"
        label: "AutoHeal"
        requestedDiameter: win.dialDiameter
        activity: win.running ? "processing" : "inactive"
        moduleTint: "#83B5DA"
    }
}
)qml",QUrl{QStringLiteral("qrc:/rgsml/tests/vector-match-identity.qml")});
    QScopedPointer<QObject> owner{component.create()};
    QVERIFY2(owner,qPrintable(component.errorString()));
    auto* window=qobject_cast<QQuickWindow*>(owner.data());
    QVERIFY(window);
    auto* am=window->findChild<QQuickItem*>(QStringLiteral("vectorAM"));
    auto* ah=window->findChild<QQuickItem*>(QStringLiteral("vectorAH"));
    QVERIFY(am&&ah);
    auto* glyph=am->findChild<QQuickItem*>(QStringLiteral("matchCenterVectorGlyph"));
    auto* readout=am->findChild<QQuickItem*>(QStringLiteral("autoMatchCenterReadout"));
    auto* ahFace=ah->findChild<QQuickItem*>(QStringLiteral("studioMatchKnob"));
    QVERIFY(glyph&&readout&&ahFace);
    auto* ahGlyph=ahFace->findChild<QQuickItem*>(QStringLiteral("matchCenterVectorGlyph"));
    auto* ahText=ahFace->findChild<QQuickItem*>(QStringLiteral("matchIndicatorCenterText"));
    QVERIFY(ahGlyph&&ahText);
    window->show();
    QTRY_VERIFY(ahGlyph->isVisible()&&!ahText->isVisible());
    QCOMPARE(ahGlyph->property("kind").toString(),QStringLiteral("adaptive-brain"));
    QVERIFY(ahFace->property("prominent").toBool());
    QVERIFY(am->property("identityGapVisible").toBool());
    QVERIFY(ahFace->property("identityGapVisible").toBool());
    QCOMPARE(am->property("fraction").toDouble(),0.0);
    const auto gap=am->property("identityGapColor").value<QColor>();
    QVERIFY(gap.alphaF()>0.0&&gap.alphaF()<1.0);
    for(const auto* name:{"am-tonal","am-dynamics","am-stereo","am-loudness","adaptive-brain"}) {
        QVERIFY(window->setProperty("glyph",QString::fromLatin1(name)));
        QTRY_COMPARE(glyph->property("kind").toString(),QString::fromLatin1(name));
        QTRY_VERIFY(glyph->isVisible()&&!readout->isVisible());
        QVERIFY(glyph->width()<am->width()*0.62);
    }
    // Both product diameters: common brain geometry and positive dark
    // space from the actual identity halo borders, not just equal tint.
    const auto verifyGap=[](QQuickItem* face) {
        const auto size=face->property("identityDialSize").toDouble();
        const auto radius=face->property("identityGapRadius").toDouble();
        const auto stroke=face->property("identityGapStrokeWidth").toDouble();
        const auto inner=face->property("identityHaloInnerRadius").toDouble();
        return face->property("identityGapVisible").toBool()
            && inner-radius-stroke/2>=0.99
            && radius-stroke/2>=size*0.305+0.5
            && radius<size*0.392
            && face->property("identityGapEndInset").toDouble()>=0.24;
    };
    for(const int diameter:{52,58}) {
        QVERIFY(window->setProperty("dialDiameter",diameter));
        QTRY_COMPARE(am->width(),double(diameter));
        QTRY_COMPARE(ahFace->width(),double(diameter));
        QTRY_COMPARE(glyph->width(),ahGlyph->width());
        QVERIFY(qAbs(glyph->width()/am->width()-0.47)<0.0001);
        QVERIFY(verifyGap(am)&&verifyGap(ahFace));
        QCOMPARE(am->property("identityGapRadius").toDouble(),ahFace->property("identityGapRadius").toDouble());
    }
    QVERIFY(ahFace->property("identityGlowVisible").toBool());
    QVERIFY(!ahFace->property("indicatorLit").toBool());
    QVERIFY(!ahFace->property("inputAdmitted").toBool());
    QVERIFY(!ahFace->property("breathingArcActive").toBool());
    QVERIFY(window->setProperty("measured",true));
    QTRY_VERIFY(!glyph->isVisible()&&readout->isVisible());
    QCOMPARE(readout->property("text").toString(),QStringLiteral("0%"));
    QCOMPARE(readout->property("color").value<QColor>(),am->property("accentColor").value<QColor>());
    QVERIFY(am->property("identityGapVisible").toBool());
    QCOMPARE(am->property("identityGapColor").value<QColor>(),gap);
    QVERIFY(am->setProperty("endpointValue",100));
    QTRY_COMPARE(readout->property("text").toString(),QStringLiteral("100%"));
    QCOMPARE(am->property("fraction").toDouble(),1.0);
    QCOMPARE(am->property("identityGapColor").value<QColor>(),gap);
    QVERIFY(window->setProperty("running",true));
    QTRY_VERIFY(ahFace->property("breathingArcActive").toBool());
    QVERIFY(verifyGap(am)&&verifyGap(ahFace));
    QVERIFY(!ahFace->property("inputAdmitted").toBool());
    QVERIFY(window->setProperty("running",false));
    QTRY_VERIFY(!ahFace->property("breathingArcActive").toBool());
    QVERIFY(ahFace->property("identityGlowVisible").toBool());
    window->close();
}

void NumericFocusTest::autoHealV2DynamicSceneCoversAll80SchemasAndRealEvents()
{
    const auto findItem=[](auto&& self,QQuickItem* parent,const QString& name)->QQuickItem* {
        if(parent->objectName()==name)return parent;
        for(auto* child:parent->childItems())
            if(auto* found=self(self,child,name))return found;
        return nullptr;
    };
    QQmlEngine engine;
    engine.addImportPath(QLibraryInfo::path(QLibraryInfo::QmlImportsPath));
    QQmlComponent component{&engine};
    component.setData(R"qml(
import QtQuick
import QtQuick.Window
import Rgsml.Ui 1.0
Window {
    id: fixture
    width: 393; height: 118; visible: false
    property string schemaId: "DC-09"
    property bool sceneActive: false
    property bool sceneReduced: false
    property real sceneGlow: 0.5
    property int lookupIndex: 0
    property string lookupId: "DC-09"
    AutoHealV2Scene {
        id: scene
        objectName: "v2SceneFixture"
        anchors.fill: parent
        schemaId: fixture.schemaId
        active: fixture.sceneActive
        reducedMotion: fixture.sceneReduced
        glowOpacity: fixture.sceneGlow
    }
    function schemaCount() { return scene.schemaCount() }
    function schemaAtLookup() { return scene.schemaAt(fixture.lookupIndex) }
    function metadata() { return scene.schemaMetadata(fixture.lookupId) }
    function verify() { return scene.verifyScene() }
}
)qml",QUrl(QStringLiteral("qrc:/rgsml/tests/ah03r-gfx-v2-scene.qml")));
    QScopedPointer<QObject> owner{component.create()};
    QVERIFY2(owner,qPrintable(component.errorString()));
    auto* window=qobject_cast<QQuickWindow*>(owner.data());
    QVERIFY(window);
    auto* scene=window->findChild<QQuickItem*>(QStringLiteral("v2SceneFixture"));
    QVERIFY(scene);
    const auto call=[&](const char* name) {
        QVariant result;
        return QMetaObject::invokeMethod(window,name,Q_RETURN_ARG(QVariant,result))
            ? result : QVariant{};
    };
    window->show();
    QTRY_VERIFY(call("verify").toBool());
    QCOMPARE(call("schemaCount").toInt(),80);
    QSet<QString> ids;
    for(int i=0;i<80;++i) {
        QVERIFY(window->setProperty("lookupIndex",i));
        const auto key=call("schemaAtLookup").toString();
        QVERIFY(!key.isEmpty()&&!ids.contains(key));
        ids.insert(key);
        QVERIFY(window->setProperty("schemaId",key));
        QTRY_VERIFY(call("verify").toBool());
        QVERIFY(window->setProperty("lookupId",key));
        const auto meta=call("metadata").toString();
        QVERIFY(meta.startsWith(key+QStringLiteral("|")));
        QCOMPARE(meta.split(QLatin1Char('|')).size(),5);
        QCOMPARE(scene->property("weakElementCount").toInt(),2);
        QCOMPARE(scene->property("glowBElementCount").toInt(),6);
        QVERIFY(scene->property("layerCount").toInt()>0);
        QVERIFY(!scene->property("titleText").toString().isEmpty());
        QVERIFY(scene->property("codeText").toString().startsWith(key+QStringLiteral(" · ")));
        QVERIFY(scene->property("weakVisible").toBool());
        QVERIFY(!scene->property("glowBVisible").toBool());
        QVERIFY(scene->property("glowStrokeSpec").toList().size()==6);
    }
    QCOMPARE(ids.size(),80);
    QVERIFY(window->setProperty("schemaId",QStringLiteral("DC-09")));
    QVERIFY(window->setProperty("sceneActive",true));
    QVERIFY(window->setProperty("sceneGlow",0.5));
    QTRY_VERIFY(call("verify").toBool());
    QVERIFY(scene->property("glowBVisible").toBool());
    QVERIFY(!scene->property("weakVisible").toBool());
    QVERIFY(qAbs(scene->property("effectiveGlowOpacity").toDouble()-0.5)<0.0001);
    auto* glowCanvas=findItem(findItem,scene,QStringLiteral("autoHealV2GlowB"));
    auto* weakCanvas=findItem(findItem,scene,QStringLiteral("autoHealV2Weak"));
    QVERIFY(glowCanvas&&weakCanvas);
    QVERIFY(glowCanvas->isVisible()&&!weakCanvas->isVisible());
    QVERIFY(qAbs(glowCanvas->opacity()-0.5)<0.0001);
    QVERIFY(window->setProperty("sceneReduced",true));
    QTRY_VERIFY(qAbs(scene->property("effectiveGlowOpacity").toDouble()-0.12)<0.0001);
    QVERIFY(qAbs(glowCanvas->opacity()-0.12)<0.0001);
    QVERIFY(window->setProperty("sceneReduced",false));
    QVERIFY(window->setProperty("sceneActive",false));
    QTRY_VERIFY(call("verify").toBool());
    QVERIFY(scene->property("weakVisible").toBool());
    QVERIFY(!scene->property("glowBVisible").toBool());
    window->resize(491,276);
    QVERIFY(window->setProperty("schemaId",QStringLiteral("DH-10")));
    QTRY_VERIFY(qAbs(scene->width()-491.0)<0.01 && qAbs(scene->height()-276.0)<0.01);
    QTRY_COMPARE(scene->property("variantName").toString(),QStringLiteral("511x326"));
    QVERIFY(call("verify").toBool());
    QVERIFY(scene->property("layerCount").toInt()>0);
    window->close();

    // Shared shell, ribbon active event and Math Insight tape integration.
    QQmlComponent integration{&engine};
    integration.setData(R"qml(
import QtQuick
import QtQuick.Window
import Rgsml.Ui 1.0
Window {
    id: shellFixture
    width: 413; height: 168; visible: false
    property bool working: false
    property bool reduced: false
    property real breath: 0.83
    AutoHealDiagram {
        id: diagram
        objectName: "v2ShellDiagram"
        anchors.fill: parent
        instanceId: "1"
        diagramId: "DC-09"
        titleText: "Scope boundary impact"
        breath: shellFixture.breath
        dynamicActive: shellFixture.working
        reducedMotion: shellFixture.reduced
    }
    function verifyGeometry() { return diagram.verifyGeometry() }
}
)qml",QUrl(QStringLiteral("qrc:/rgsml/tests/ah03r-gfx-shell.qml")));
    QScopedPointer<QObject> shellOwner{integration.create()};
    QVERIFY2(shellOwner,qPrintable(integration.errorString()));
    auto* shellWindow=qobject_cast<QQuickWindow*>(shellOwner.data());
    QVERIFY(shellWindow);
    auto* diagram=shellWindow->findChild<QQuickItem*>(QStringLiteral("v2ShellDiagram"));
    QVERIFY(diagram);
    shellWindow->show();
    QTRY_VERIFY(diagram->property("hasDynamicV2Scene").toBool());
    QVariant geometryResult;
    QVERIFY(QMetaObject::invokeMethod(shellWindow,"verifyGeometry",
        Q_RETURN_ARG(QVariant,geometryResult))&&geometryResult.toBool());
    auto* shellScene=findItem(findItem,diagram,QStringLiteral("autoHealDiagramV2Scene"));
    QVERIFY(shellScene);
    QCOMPARE(shellScene->property("schemaId").toString(),QStringLiteral("DC-09"));
    QVERIFY(!shellScene->property("active").toBool());
    QVERIFY(shellScene->property("weakVisible").toBool());
    QVERIFY(shellWindow->setProperty("working",true));
    QTRY_VERIFY(shellScene->property("glowBVisible").toBool());
    QVERIFY(qAbs(shellScene->property("effectiveGlowOpacity").toDouble()
        -(0.12+0.88*((0.83-0.45)/0.50)))<0.0001);
    QVERIFY(shellWindow->setProperty("reduced",true));
    QTRY_VERIFY(qAbs(shellScene->property("effectiveGlowOpacity").toDouble()-0.12)<0.0001);
    QVERIFY(shellWindow->setProperty("reduced",false));
    QVERIFY(shellWindow->setProperty("working",false));
    QTRY_VERIFY(shellScene->property("weakVisible").toBool());
    shellWindow->resize(511,326);
    QTRY_VERIFY(qAbs(shellScene->width()-491.0)<0.01 && qAbs(shellScene->height()-276.0)<0.01);
    QTRY_COMPARE(shellScene->property("variantName").toString(),QStringLiteral("511x326"));
    QTRY_VERIFY(QMetaObject::invokeMethod(shellWindow,"verifyGeometry",
        Q_RETURN_ARG(QVariant,geometryResult))&&geometryResult.toBool());
    shellWindow->close();

    QQmlComponent ribbonComponent{&engine};
    ribbonComponent.setData(R"qml(
import QtQuick
import QtQuick.Window
import Rgsml.Ui 1.0
Window {
    id: ribbonFixture
    width: 413; height: 194; visible: false
    AutoHealEventRibbon {
        id: ribbon
        objectName: "eventRibbonFixture"
        anchors.fill: parent
    }
    function seed() {
        return ribbon.appendEntry("9007199254740993","DC-09","Scope boundary impact",true)
    }
    function complete() { return ribbon.completeEntry("9007199254740993") }
    function expel() { return ribbon.expelConfirmed("9007199254740993") }
}
)qml",QUrl(QStringLiteral("qrc:/rgsml/tests/ah03r-gfx-ribbon.qml")));
    QScopedPointer<QObject> ribbonOwner{ribbonComponent.create()};
    QVERIFY2(ribbonOwner,qPrintable(ribbonComponent.errorString()));
    auto* ribbonWindow=qobject_cast<QQuickWindow*>(ribbonOwner.data());
    QVERIFY(ribbonWindow);
    auto* ribbon=ribbonWindow->findChild<QQuickItem*>(QStringLiteral("eventRibbonFixture"));
    if(!ribbon) ribbon=ribbonWindow->findChild<QQuickItem*>();
    QVERIFY(ribbon);
    ribbonWindow->show();
    auto* ribbonContent=ribbonWindow->contentItem();
    QVERIFY(ribbonContent);
    QVariant ribbonResult;
    QVERIFY(QMetaObject::invokeMethod(ribbonWindow,"seed",Q_RETURN_ARG(QVariant,ribbonResult))
        &&ribbonResult.toBool());
    QTRY_VERIFY(findItem(findItem,ribbonContent,QStringLiteral("autoHealDiagramV2Scene"))!=nullptr);
    auto* ribbonScene=findItem(findItem,ribbonContent,QStringLiteral("autoHealDiagramV2Scene"));
    QVERIFY(ribbonScene);
    QCOMPARE(ribbonScene->property("schemaId").toString(),QStringLiteral("DC-09"));
    QTRY_VERIFY(ribbonScene->property("active").toBool());
    QTRY_VERIFY(ribbonScene->property("glowBVisible").toBool());
    QVERIFY(QMetaObject::invokeMethod(ribbonWindow,"complete",Q_RETURN_ARG(QVariant,ribbonResult))
        &&ribbonResult.toBool());
    QTRY_VERIFY(!ribbonScene->property("active").toBool());
    QTRY_VERIFY(ribbonScene->property("weakVisible").toBool());
    QVERIFY(QMetaObject::invokeMethod(ribbonWindow,"expel",Q_RETURN_ARG(QVariant,ribbonResult))
        &&ribbonResult.toBool());
    QTRY_VERIFY(findItem(findItem,ribbonContent,QStringLiteral("autoHealV2Weak"))==nullptr);
    ribbonWindow->close();

    QQmlComponent tapeComponent{&engine};
    tapeComponent.setData(R"qml(
import QtQuick
import QtQuick.Window
import Rgsml.Ui 1.0
Window {
    id: tapeFixture
    width: 413; height: 194; visible: false
    property var projection: ({schemaId:"DC-09", state:"diagnostic_simulation",
        diagramId:"DC-09", interventionCode:"", repairApplied:false, stale:false,
        ownerKey:"7:3", instanceKey:"4", revisionKey:"2", diagramAsset:"DC-09",
        parameters:[
            {name:"edit_peak", channel:"L", value:0.25, unit:"FS", finite:true},
            {name:"edit_mean_square", channel:"L", value:0.5, unit:"2^-2148", finite:true}],
        interval:{first:0,end:10,channelMask:1}})
    property bool activity: true
    property real breath: 0.83
    property bool reduced: false
    property string primaryKey: "DC-09"
    MathInsightTape {
        id: tape
        anchors.fill: parent
        primaryKey: tapeFixture.primaryKey
        projection: tapeFixture.projection
        dynamicActive: tapeFixture.activity
        breath: tapeFixture.breath
        reducedMotion: tapeFixture.reduced
    }
    function verifyLayout() { return tape.verifyLayout() }
    function setContextual() {
        tapeFixture.primaryKey = "CA-05"
        tapeFixture.projection = ({schemaId:"CA-05", state:"contextual",
            diagramId:"CA-05", interventionCode:"", repairApplied:false, stale:false,
            ownerKey:"7:3", instanceKey:"5", revisionKey:"3", diagramAsset:"CA-05",
            parameters:[], interval:{first:0,end:10,channelMask:1}})
        return true
    }
}
)qml",QUrl(QStringLiteral("qrc:/rgsml/tests/ah03r-gfx-tape.qml")));
    QScopedPointer<QObject> tapeOwner{tapeComponent.create()};
    QVERIFY2(tapeOwner,qPrintable(tapeComponent.errorString()));
    auto* tapeWindow=qobject_cast<QQuickWindow*>(tapeOwner.data());
    QVERIFY(tapeWindow);
    tapeWindow->show();
    auto* tapeContent=tapeWindow->contentItem();
    QVERIFY(tapeContent);
    QTRY_VERIFY(findItem(findItem,tapeContent,QStringLiteral("autoHealMathInsightDiagram"))!=nullptr);
    auto* primary=tapeWindow->findChild<QQuickItem*>(QStringLiteral("autoHealMathInsightDiagram"));
    QVERIFY(primary);
    QTRY_VERIFY(primary->isVisible());
    QTRY_COMPARE(primary->property("source").toUrl().fileName(),
        QStringLiteral("DC-09_413x168.svg"));
    auto* legacy=findItem(findItem,primary,QStringLiteral("autoHealMathInsightLegacyImage"));
    auto* dynamicDiagram=findItem(findItem,primary,QStringLiteral("autoHealMathInsightDynamicDiagram"));
    QVERIFY(legacy&&dynamicDiagram);
    QVERIFY(!legacy->isVisible());
    QVERIFY(dynamicDiagram->isVisible());
    auto* tapeScene=findItem(findItem,dynamicDiagram,QStringLiteral("autoHealDiagramV2Scene"));
    QVERIFY(tapeScene);
    QCOMPARE(tapeScene->property("schemaId").toString(),QStringLiteral("DC-09"));
    QVERIFY(tapeScene->property("glowBVisible").toBool());
    QVERIFY(qAbs(tapeScene->property("effectiveGlowOpacity").toDouble()
        -(0.12+0.88*((0.83-0.45)/0.50)))<0.0001);
    QVariant layoutResult;
    QVERIFY(QMetaObject::invokeMethod(tapeWindow,"verifyLayout",
        Q_RETURN_ARG(QVariant,layoutResult))&&layoutResult.toBool());
    QVERIFY(tapeWindow->setProperty("activity",false));
    QTRY_VERIFY(tapeScene->property("weakVisible").toBool());
    QVERIFY(tapeWindow->setProperty("reduced",true));
    QVERIFY(tapeWindow->setProperty("activity",true));
    QTRY_VERIFY(tapeScene->property("glowBVisible").toBool());
    QTRY_VERIFY(qAbs(tapeScene->property("effectiveGlowOpacity").toDouble()-0.12)<0.0001);
    QVERIFY(tapeWindow->setProperty("reduced",false));
    QVERIFY(QMetaObject::invokeMethod(tapeWindow,"setContextual",
        Q_RETURN_ARG(QVariant,layoutResult))&&layoutResult.toBool());
    QTRY_COMPARE(tapeScene->property("schemaId").toString(),QStringLiteral("CA-05"));
    QTRY_VERIFY(primary->isVisible());
    QTRY_COMPARE(primary->property("source").toUrl().fileName(),
        QStringLiteral("CA-05_413x168.svg"));
    QVERIFY(QMetaObject::invokeMethod(tapeWindow,"verifyLayout",
        Q_RETURN_ARG(QVariant,layoutResult))&&layoutResult.toBool());
    tapeWindow->close();
}

void NumericFocusTest::autoHealNativeVariantListInteropAndValidation()
{
    QQmlEngine engine;
    engine.addImportPath(QLibraryInfo::path(QLibraryInfo::QmlImportsPath));

    // Real C++ QVariantList parameters are array-like in QML, not JS Array.
    QQmlComponent ribbonComponent{&engine};
    ribbonComponent.setData(R"qml(
import QtQuick
import QtQuick.Window
import Rgsml.Ui 1.0
Window {
    id: win
    width: 413; height: 194; visible: false
    property string nativeOwner: "9007199254740997:101"
    property var snapshot: null
    AutoHealEventRibbon {
        objectName: "cppVariantRibbon"
        anchors.fill: parent
        useNativeDcSnapshot: true
        nativeDcSnapshot: win.snapshot
        auditionOwnerKey: win.nativeOwner
        auditionSelection: win.snapshot
    }
}
)qml",QUrl(QStringLiteral("qrc:/rgsml/tests/ah-cpp-variantlist-ribbon.qml")));
    QScopedPointer<QObject> ribbonOwner{ribbonComponent.create()};
    QVERIFY2(ribbonOwner,qPrintable(ribbonComponent.errorString()));
    auto* ribbonWindow=qobject_cast<QQuickWindow*>(ribbonOwner.data());
    QVERIFY(ribbonWindow);
    auto* ribbon=ribbonWindow->findChild<QQuickItem*>(QStringLiteral("cppVariantRibbon"));
    QVERIFY(ribbon);
    ribbonWindow->show();
    QVariantList validDcParams;
    validDcParams.push_back(QVariantMap{
        {QStringLiteral("name"),QStringLiteral("stored_offset")},
        {QStringLiteral("channel"),QStringLiteral("L")},
        {QStringLiteral("value"),0.25},
        {QStringLiteral("unit"),QStringLiteral("FS")},
        {QStringLiteral("finite"),true}});
    QVariantMap ribbonSnapshot{
        {QStringLiteral("schemaId"),QStringLiteral("DC-02")},
        {QStringLiteral("ownerKey"),QStringLiteral("9007199254740997:101")},
        {QStringLiteral("revisionKey"),QStringLiteral("2")},
        {QStringLiteral("instanceKey"),QStringLiteral("9007199254740993")},
        {QStringLiteral("diagramId"),QStringLiteral("DC-02")},
        {QStringLiteral("interventionCode"),QStringLiteral("stored-dc")},
        {QStringLiteral("displayCode"),QStringLiteral("DSP")},
        {QStringLiteral("visualKey"),QStringLiteral("dc-stored-offset-v2")},
        {QStringLiteral("stage"),QStringLiteral("applied")},
        {QStringLiteral("state"),QStringLiteral("applied")},
        {QStringLiteral("repairApplied"),true},
        {QStringLiteral("stale"),false},
        {QStringLiteral("parameters"),validDcParams},
        {QStringLiteral("title"),QStringLiteral("Constant subtraction")},
        {QStringLiteral("canAudition"),true},
        {QStringLiteral("busy"),false},
        {QStringLiteral("canCancel"),false}};
    QVERIFY(ribbonWindow->setProperty("snapshot",QVariant::fromValue(ribbonSnapshot)));
    QTRY_COMPARE(ribbon->property("pageCount").toInt(),1);
    QVERIFY(ribbon->property("nativeDcCurrent").toBool());
    QVariantList invalidDcParams=validDcParams;
    QVariantMap badDcParam=invalidDcParams.front().toMap();
    badDcParam.insert(QStringLiteral("unit"),QStringLiteral("Hz"));
    invalidDcParams[0]=QVariant::fromValue(badDcParam);
    ribbonSnapshot.insert(QStringLiteral("parameters"),invalidDcParams);
    QVERIFY(ribbonWindow->setProperty("snapshot",QVariant::fromValue(ribbonSnapshot)));
    QTRY_COMPARE(ribbon->property("pageCount").toInt(),0);
    QVERIFY(!ribbon->property("nativeDcCurrent").toBool());
    ribbonWindow->close();

    QQmlComponent tapeComponent{&engine};
    tapeComponent.setData(R"qml(
import QtQuick
import QtQuick.Window
import Rgsml.Ui 1.0
Window {
    id: win
    width: 413; height: 194; visible: false
    property string primaryKey: "DC-04"
    property var projection: null
    MathInsightTape {
        objectName: "cppVariantTape"
        anchors.fill: parent
        primaryKey: win.primaryKey
        projection: win.projection
        nativeRequired: true
    }
}
)qml",QUrl(QStringLiteral("qrc:/rgsml/tests/ah-cpp-variantlist-tape.qml")));
    QScopedPointer<QObject> tapeOwner{tapeComponent.create()};
    QVERIFY2(tapeOwner,qPrintable(tapeComponent.errorString()));
    auto* tapeWindow=qobject_cast<QQuickWindow*>(tapeOwner.data());
    QVERIFY(tapeWindow);
    auto* tape=tapeWindow->findChild<QQuickItem*>(QStringLiteral("cppVariantTape"));
    QVERIFY(tape);
    tapeWindow->show();
    QVariantList dcParams;
    dcParams.push_back(QVariantMap{
        {QStringLiteral("name"),QStringLiteral("mean_fs")},
        {QStringLiteral("channel"),QStringLiteral("C")},
        {QStringLiteral("value"),0.125},
        {QStringLiteral("unit"),QStringLiteral("FS")},
        {QStringLiteral("finite"),true}});
    dcParams.push_back(QVariantMap{
        {QStringLiteral("name"),QStringLiteral("sample_count")},
        {QStringLiteral("channel"),QStringLiteral("C")},
        {QStringLiteral("value"),128.0},
        {QStringLiteral("unit"),QStringLiteral("count")},
        {QStringLiteral("finite"),true}});
    QVariantMap dcProjection{
        {QStringLiteral("schemaId"),QStringLiteral("DC-04")},
        {QStringLiteral("state"),QStringLiteral("observation_ready")},
        {QStringLiteral("diagramId"),QStringLiteral("DC-04")},
        {QStringLiteral("interventionCode"),QStringLiteral("")},
        {QStringLiteral("repairApplied"),false},
        {QStringLiteral("stale"),false},
        {QStringLiteral("ownerKey"),QStringLiteral("7:3")},
        {QStringLiteral("instanceKey"),QStringLiteral("4")},
        {QStringLiteral("revisionKey"),QStringLiteral("2")},
        {QStringLiteral("diagramAsset"),QStringLiteral("DC-04")},
        {QStringLiteral("parameters"),dcParams},
        {QStringLiteral("interval"),QVariantMap{
            {QStringLiteral("first"),0},
            {QStringLiteral("end"),128},
            {QStringLiteral("channelMask"),1}}}};
    QVERIFY(tapeWindow->setProperty("projection",QVariant::fromValue(dcProjection)));
    QTRY_VERIFY(tape->property("projectionValid").toBool());
    QVERIFY(!tape->property("withheld").toBool());
    QVERIFY(tape->property("projectionProblem").toString().isEmpty());
    QVERIFY(tape->property("diagramExpected").toBool());
    QVariantMap badProjection=dcProjection;
    QVariantList badDcParams=dcParams;
    QVariantMap badRow=badDcParams.front().toMap();
    badRow.insert(QStringLiteral("unit"),QStringLiteral("Hz"));
    badDcParams[0]=QVariant::fromValue(badRow);
    badProjection.insert(QStringLiteral("parameters"),badDcParams);
    QVERIFY(tapeWindow->setProperty("projection",QVariant::fromValue(badProjection)));
    QTRY_VERIFY(!tape->property("projectionValid").toBool());
    QVERIFY(tape->property("withheld").toBool());
    QCOMPARE(tape->property("projectionProblem").toString(),QStringLiteral("parameters"));
    tapeWindow->close();

    QQmlComponent editorComponent{&engine};
    editorComponent.setData(R"qml(
import QtQuick
import QtQuick.Window
import Rgsml.Ui 1.0
Window {
    id: win
    width: 1184; height: 688; visible: false
    property var catalog: []
    property var diagnosticProjection: null
    property var snapshot: null
    QtObject {
        id: model
        property var diagnosticCatalog: win.catalog
        property var diagnosticProjection: win.diagnosticProjection
        property string diagnosticSchemaId: "DC-04"
        property var diagnosticSnapshot: null
        property string statusText: ""
        property bool busy: false
        property bool canCancel: false
    }
    AutoHealEditor {
        id: editorUnderTest
        objectName: "cppVariantEditor"
        anchors.fill: parent
        reviewOwnerKey: "9007199254740997:101"
        diagnosticModel: model
        nativeDcReviewSnapshot: win.snapshot
    }
    function schemaCount() { return editorUnderTest.diagnosticSchemaIds.length }
    function firstSchema() { return editorUnderTest.diagnosticSchemaIds[0] }
    function projectionLive() { return editorUnderTest.diagnosticProjectionLive }
    function activeSchema() { return editorUnderTest.activeInsightProjection ? editorUnderTest.activeInsightProjection.schemaId : "" }
}
)qml",QUrl(QStringLiteral("qrc:/rgsml/tests/ah-cpp-variantlist-editor.qml")));
    QScopedPointer<QObject> editorOwner{editorComponent.create()};
    QVERIFY2(editorOwner,qPrintable(editorComponent.errorString()));
    auto* editorWindow=qobject_cast<QQuickWindow*>(editorOwner.data());
    QVERIFY(editorWindow);
    editorWindow->show();
    const auto invokeEditor=[&](const char* method) {
        QVariant result;
        return QMetaObject::invokeMethod(editorWindow,method,Q_RETURN_ARG(QVariant,result))
            ? result : QVariant{};
    };
    QVariantList catalog;
    catalog.push_back(QVariantMap{{QStringLiteral("schemaId"),QStringLiteral("DC-04")}});
    catalog.push_back(QVariantMap{{QStringLiteral("schemaId"),QStringLiteral("CA-03")}});
    QVERIFY(editorWindow->setProperty("catalog",QVariant::fromValue(catalog)));
    QTRY_COMPARE(invokeEditor("schemaCount").toInt(),2);
    QCOMPARE(invokeEditor("firstSchema").toString(),QStringLiteral("DC-04"));
    QVariantList badCatalog;
    badCatalog.push_back(QVariantMap{{QStringLiteral("schemaId"),128}});
    QVERIFY(editorWindow->setProperty("catalog",QVariant::fromValue(badCatalog)));
    QTRY_COMPARE(invokeEditor("schemaCount").toInt(),0);
    QVariantList liveEntries;
    liveEntries.push_back(QVariantMap{{QStringLiteral("schemaId"),QStringLiteral("DC-04")},
        {QStringLiteral("stage"),QStringLiteral("observation_started")}});
    QVariantMap liveProjection{{QStringLiteral("live"),true},
        {QStringLiteral("entries"),liveEntries}};
    QVERIFY(editorWindow->setProperty("diagnosticProjection",QVariant::fromValue(liveProjection)));
    QTRY_VERIFY(invokeEditor("projectionLive").toBool());
    QVariantList endedEntries;
    endedEntries.push_back(QVariantMap{{QStringLiteral("schemaId"),QStringLiteral("DC-04")},
        {QStringLiteral("stage"),QStringLiteral("observation_significant")}});
    QVariantMap endedProjection{{QStringLiteral("live"),true},
        {QStringLiteral("entries"),endedEntries}};
    QVERIFY(editorWindow->setProperty("diagnosticProjection",QVariant::fromValue(endedProjection)));
    QTRY_VERIFY(!invokeEditor("projectionLive").toBool());
    QVariantList validOffsets;
    validOffsets.push_back(QVariantMap{
        {QStringLiteral("name"),QStringLiteral("stored_offset")},
        {QStringLiteral("channel"),QStringLiteral("L")},
        {QStringLiteral("value"),0.25},
        {QStringLiteral("unit"),QStringLiteral("FS")},
        {QStringLiteral("finite"),true}});
    QVariantMap appliedSnapshot{
        {QStringLiteral("schemaId"),QStringLiteral("DC-02")},
        {QStringLiteral("state"),QStringLiteral("applied")},
        {QStringLiteral("stage"),QStringLiteral("applied")},
        {QStringLiteral("repairApplied"),true},
        {QStringLiteral("stale"),false},
        {QStringLiteral("diagramId"),QStringLiteral("DC-02")},
        {QStringLiteral("interventionCode"),QStringLiteral("stored-dc")},
        {QStringLiteral("visualKey"),QStringLiteral("dc-stored-offset-v2")},
        {QStringLiteral("displayCode"),QStringLiteral("DSP")},
        {QStringLiteral("ownerKey"),QStringLiteral("9007199254740997:101")},
        {QStringLiteral("instanceKey"),QStringLiteral("9007199254740993")},
        {QStringLiteral("revisionKey"),QStringLiteral("2")},
        {QStringLiteral("parameters"),validOffsets}};
    QVERIFY(editorWindow->setProperty("snapshot",QVariant::fromValue(appliedSnapshot)));
    QTRY_COMPARE(invokeEditor("activeSchema").toString(),QStringLiteral("DC-02"));
    appliedSnapshot.insert(QStringLiteral("parameters"),QVariantList{});
    QVERIFY(editorWindow->setProperty("snapshot",QVariant::fromValue(appliedSnapshot)));
    QTRY_VERIFY(invokeEditor("activeSchema").toString().isEmpty());
    editorWindow->close();

    QQmlComponent trashComponent{&engine};
    trashComponent.setData(R"qml(
import QtQuick
import QtQuick.Window
import Rgsml.Ui 1.0
Window {
    id: win
    width: 413; height: 352; visible: false
    property var rows: []
    AutoHealReviewTrash {
        id: trash
        objectName: "cppVariantTrash"
        anchors.fill: parent
    }
    function seed() { return trash.setSnapshot("12:1", win.rows) }
    function count() { return trash.entryCount }
}
)qml",QUrl(QStringLiteral("qrc:/rgsml/tests/ah-cpp-variantlist-trash.qml")));
    QScopedPointer<QObject> trashOwner{trashComponent.create()};
    QVERIFY2(trashOwner,qPrintable(trashComponent.errorString()));
    auto* trashWindow=qobject_cast<QQuickWindow*>(trashOwner.data());
    QVERIFY(trashWindow);
    trashWindow->show();
    const auto invokeTrash=[&](const char* method) {
        QVariant result;
        return QMetaObject::invokeMethod(trashWindow,method,Q_RETURN_ARG(QVariant,result))
            ? result : QVariant{};
    };
    QVariantList trashRows;
    trashRows.push_back(QVariantMap{
        {QStringLiteral("instanceId"),QStringLiteral("9007199254740993")},
        {QStringLiteral("diagramId"),QStringLiteral("fixture-diagram")},
        {QStringLiteral("titleText"),QStringLiteral("Fixture")},
        {QStringLiteral("moduleText"),QStringLiteral("Fixture module")},
        {QStringLiteral("scopeText"),QStringLiteral("Local fixture")},
        {QStringLiteral("restoreAllowed"),true},
        {QStringLiteral("auditionAllowed"),true},
        {QStringLiteral("pending"),false},
        {QStringLiteral("highlight"),QVariantMap{{QStringLiteral("scope"),QStringLiteral("local")},
            {QStringLiteral("first"),0.25},{QStringLiteral("end"),0.5}}}});
    QVERIFY(trashWindow->setProperty("rows",QVariant::fromValue(trashRows)));
    QTRY_VERIFY(invokeTrash("seed").toBool());
    QTRY_COMPARE(invokeTrash("count").toInt(),1);
    QVariantList duplicateRows=trashRows;
    duplicateRows.push_back(trashRows.front());
    QVERIFY(trashWindow->setProperty("rows",QVariant::fromValue(duplicateRows)));
    QTRY_VERIFY(!invokeTrash("seed").toBool());
    QCOMPARE(invokeTrash("count").toInt(),1);
    trashWindow->close();
}

int main(int argc,char** argv)
{
    QQuickStyle::setStyle(QStringLiteral("Basic"));
    QGuiApplication application(argc,argv);
    NumericFocusTest test;
    return QTest::qExec(&test,argc,argv);
}

#include "test_numeric_focus.moc"
