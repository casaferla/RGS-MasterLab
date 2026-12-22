import QtQuick
import "AutoHealV2SceneData.js" as SceneData

// Native layered Math Insight v2.0 scene renderer.
// Draws the immutable archive geometry from the verified under / weak /
// glowB / over vector layers, preserving original palette, transforms, text
// and draw order. Never scales or displays a static SVG plate as an image.
// Typography and stroke widths stay fixed in logical pixels; geometry expands
// with the native viewport. Only a real active visible instance opens Glow B
// under the shared AutoHeal phase; reduced motion keeps a static low glow.
Item {
    id: root
    property string schemaId: ""
    property string diagramState: ""
    property bool active: false
    property bool reducedMotion: false
    property real glowOpacity: 1.0
    readonly property var schemaRecord: SceneData.schema(schemaId)
    readonly property bool hasSchema: schemaRecord !== null && schemaRecord !== undefined
    readonly property string variantName: (width >= 486 && height >= 270)
        ? "511x326" : "413x168"
    readonly property var variantRecord: hasSchema
        ? schemaRecord.variants[variantName] : null
    readonly property string titleText: hasSchema ? schemaRecord.title : ""
    readonly property string codeText: hasSchema ? schemaRecord.code : ""
    readonly property int layerCount: variantRecord
        ? variantRecord.layerCounts.under + variantRecord.layerCounts.weak
          + variantRecord.layerCounts.glowB + variantRecord.layerCounts.over : 0
    readonly property real effectiveGlowOpacity: active
        ? (reducedMotion ? 0.12 : Math.max(0, Math.min(1, glowOpacity))) : 0
    readonly property bool weakVisible: hasSchema && !active
    readonly property bool glowBVisible: hasSchema && active
    readonly property int underElementCount: variantRecord ? variantRecord.layerCounts.under : 0
    readonly property int weakElementCount: variantRecord ? variantRecord.layerCounts.weak : 0
    readonly property int glowBElementCount: variantRecord ? variantRecord.layerCounts.glowB : 0
    readonly property int overElementCount: variantRecord ? variantRecord.layerCounts.over : 0
    readonly property color semanticFocusColor: {
        if (!variantRecord || !variantRecord.layers.glowB.length) return "#FFB54D"
        const first = variantRecord.layers.glowB[0]
        return first.s || first.f || "#FFB54D"
    }
    readonly property var glowStrokeSpec: variantRecord && variantRecord.layers.glowB.length === 6
        ? variantRecord.layers.glowB.map(function(element) { return [element.sw, element.o] })
        : []
    Accessible.role: Accessible.Graphic
    Accessible.name: hasSchema ? schemaRecord.key + " — " + schemaRecord.title : "Diagram unavailable"
    clip: true

    function layerData(layerName) {
        return variantRecord ? variantRecord.layers[layerName] : null
    }
    function schemaCount() { return SceneData.keys().length }
    function schemaAt(index) {
        const keys = SceneData.keys()
        return index >= 0 && index < keys.length ? keys[index] : ""
    }
    function schemaMetadata(id) {
        const record = SceneData.schema(id)
        if (!record) return ""
        return record.key + "|" + record.title + "|" + record.code + "|"
            + record.family + "|" + record.focus
    }
    function styleAlpha(element, stroke) {
        const opacity = element.o === undefined ? 1.0 : element.o
        if (stroke)
            return opacity * (element.so === undefined ? 1.0 : element.so)
        return opacity * (element.fo === undefined ? 1.0 : element.fo)
    }
    function tracePath(ctx, commands, sx, sy) {
        for (let i = 0; i < commands.length; ++i) {
            const command = commands[i]
            const kind = command[0]
            if (kind === "M")
                ctx.moveTo((command[1] - 10) * sx, (command[2] - 40) * sy)
            else if (kind === "L")
                ctx.lineTo((command[1] - 10) * sx, (command[2] - 40) * sy)
            else if (kind === "Q")
                ctx.quadraticCurveTo((command[1] - 10) * sx, (command[2] - 40) * sy,
                    (command[3] - 10) * sx, (command[4] - 40) * sy)
            else if (kind === "Z")
                ctx.closePath()
        }
    }
    function traceRoundedRect(ctx, x, y, w, h, r) {
        const radius = Math.max(0, Math.min(r, w / 2, h / 2))
        if (radius <= 0) {
            ctx.moveTo(x, y)
            ctx.lineTo(x + w, y)
            ctx.lineTo(x + w, y + h)
            ctx.lineTo(x, y + h)
            ctx.closePath()
            return
        }
        ctx.moveTo(x + radius, y)
        ctx.lineTo(x + w - radius, y)
        ctx.quadraticCurveTo(x + w, y, x + w, y + radius)
        ctx.lineTo(x + w, y + h - radius)
        ctx.quadraticCurveTo(x + w, y + h, x + w - radius, y + h)
        ctx.lineTo(x + radius, y + h)
        ctx.quadraticCurveTo(x, y + h, x, y + h - radius)
        ctx.lineTo(x, y + radius)
        ctx.quadraticCurveTo(x, y, x + radius, y)
        ctx.closePath()
    }
    function traceEllipse(ctx, cx, cy, rx, ry) {
        const k = 0.5522847498
        ctx.moveTo(cx + rx, cy)
        ctx.bezierCurveTo(cx + rx, cy + ry * k, cx + rx * k, cy + ry, cx, cy + ry)
        ctx.bezierCurveTo(cx - rx * k, cy + ry, cx - rx, cy + ry * k, cx - rx, cy)
        ctx.bezierCurveTo(cx - rx, cy - ry * k, cx - rx * k, cy - ry, cx, cy - ry)
        ctx.bezierCurveTo(cx + rx * k, cy - ry, cx + rx, cy - ry * k, cx + rx, cy)
        ctx.closePath()
    }
    function strokeAndFill(ctx, element) {
        if (element.f !== undefined) {
            ctx.globalAlpha = styleAlpha(element, false)
            ctx.fillStyle = element.f
            ctx.fill()
        }
        if (element.s !== undefined) {
            ctx.globalAlpha = styleAlpha(element, true)
            ctx.strokeStyle = element.s
            ctx.lineWidth = element.sw === undefined ? 1.0 : element.sw
            ctx.lineCap = element.cap || "butt"
            ctx.lineJoin = element.join || "miter"
            ctx.setLineDash(element.dash || [])
            ctx.stroke()
        }
    }
    function drawElement(ctx, element, sx, sy) {
        const kind = element.t
        ctx.save()
        if (kind === "x") {
            ctx.globalAlpha = element.o === undefined ? 1.0 : element.o
            ctx.fillStyle = element.f || "#E5EDF5"
            const family = element.family || "Segoe UI, Arial, sans-serif"
            ctx.font = (element.weight || 400) + " " + element.size + "px " + family
            ctx.textBaseline = "alphabetic"
            ctx.textAlign = element.anchor === "middle" ? "center"
                : element.anchor === "end" ? "right" : "left"
            ctx.fillText(element.txt, (element.x - 10) * sx, (element.y - 40) * sy)
            ctx.restore()
            return
        }
        ctx.beginPath()
        if (kind === "r") {
            const x = (element.x - 10) * sx
            const y = (element.y - 40) * sy
            const w = element.w * sx
            const h = element.h * sy
            const r = (element.rx || 0) * Math.min(sx, sy)
            traceRoundedRect(ctx, x, y, w, h, r)
        } else if (kind === "l") {
            ctx.moveTo((element.x1 - 10) * sx, (element.y1 - 40) * sy)
            ctx.lineTo((element.x2 - 10) * sx, (element.y2 - 40) * sy)
        } else if (kind === "c") {
            traceEllipse(ctx, (element.cx - 10) * sx, (element.cy - 40) * sy,
                element.rx * sx, element.ry * sy)
        } else if (kind === "p") {
            tracePath(ctx, element.cmd, sx, sy)
        } else if (kind === "g" || kind === "pl") {
            const pts = element.pts
            for (let i = 0; i < pts.length; ++i) {
                const px = (pts[i][0] - 10) * sx
                const py = (pts[i][1] - 40) * sy
                if (i === 0) ctx.moveTo(px, py)
                else ctx.lineTo(px, py)
            }
            if (kind === "g") ctx.closePath()
        } else {
            ctx.restore()
            return
        }
        strokeAndFill(ctx, element)
        ctx.restore()
    }
    function paintLayer(ctx, layerName, canvasWidth, canvasHeight) {
        ctx.reset()
        if (!variantRecord || canvasWidth <= 0 || canvasHeight <= 0) return
        const body = variantRecord.body
        const sx = canvasWidth / body[2]
        const sy = canvasHeight / body[3]
        const elements = variantRecord.layers[layerName] || []
        for (let i = 0; i < elements.length; ++i)
            drawElement(ctx, elements[i], sx, sy)
    }
    function verifyScene() {
        if (!hasSchema || !variantRecord || width <= 0 || height <= 0
                || layerCount <= 0 || Math.abs(underCanvas.width - width) > 0.01
                || Math.abs(overCanvas.width - width) > 0.01
                || Math.abs(underCanvas.height - height) > 0.01)
            return false
        return weakElementCount >= 1 && glowBElementCount === 6
            && weakCanvas.visible === weakVisible
            && glowBCanvas.visible === glowBVisible
            && Math.abs(glowBCanvas.opacity - effectiveGlowOpacity) < 0.0001
            && schemaRecord.title === titleText && schemaRecord.code === codeText
    }

    Canvas {
        id: underCanvas
        objectName: "autoHealV2Under"
        anchors.fill: parent
        antialiasing: true
        onPaint: root.paintLayer(getContext("2d"), "under", width, height)
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
        Connections {
            target: root
            function onSchemaIdChanged() { underCanvas.requestPaint() }
            function onVariantNameChanged() { underCanvas.requestPaint() }
        }
    }
    Canvas {
        id: weakCanvas
        objectName: "autoHealV2Weak"
        anchors.fill: parent
        antialiasing: true
        visible: root.weakVisible
        onPaint: root.paintLayer(getContext("2d"), "weak", width, height)
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
        onVisibleChanged: if (visible) requestPaint()
        Connections {
            target: root
            function onSchemaIdChanged() { weakCanvas.requestPaint() }
            function onVariantNameChanged() { weakCanvas.requestPaint() }
        }
    }
    Canvas {
        id: glowBCanvas
        objectName: "autoHealV2GlowB"
        anchors.fill: parent
        antialiasing: true
        visible: root.glowBVisible
        opacity: root.effectiveGlowOpacity
        onPaint: root.paintLayer(getContext("2d"), "glowB", width, height)
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
        onVisibleChanged: if (visible) requestPaint()
        Connections {
            target: root
            function onSchemaIdChanged() { glowBCanvas.requestPaint() }
            function onVariantNameChanged() { glowBCanvas.requestPaint() }
        }
    }
    Canvas {
        id: overCanvas
        objectName: "autoHealV2Over"
        anchors.fill: parent
        antialiasing: true
        onPaint: root.paintLayer(getContext("2d"), "over", width, height)
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
        Connections {
            target: root
            function onSchemaIdChanged() { overCanvas.requestPaint() }
            function onVariantNameChanged() { overCanvas.requestPaint() }
        }
    }
}
