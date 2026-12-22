import QtQuick

Canvas {
    id: icon

    property string kind: ""
    property real balanceAspect: 1
    property color strokeColor: "#DDE6F3"
    property color fillColor: strokeColor
    property real strokeWidth: 1.8
    // Brighter same-hue phosphor glow follows the silhouette, not a second LED.
    // Default/unconfigured icons and non-chain controls remain unlit.
    property bool glowEnabled: false
    readonly property bool processingProfile: kind === "profile-background"
        || kind === "profile-balanced" || kind === "profile-high-performance"
    // PO screenshot 2026-11-30: sampled core hues (raster estimates).
    readonly property color profileInk: kind === "profile-background" ? "#AFAFAF"
        : kind === "profile-balanced" ? "#69B4FA" : "#09B74C"
    readonly property real glowBlur: glowEnabled && !processingProfile ? 10.0 : 0.0
    readonly property color glowTint: Qt.lighter(strokeColor, 1.65)

    implicitWidth: 18
    implicitHeight: 18
    antialiasing: true

    onKindChanged: requestPaint()
    onBalanceAspectChanged: requestPaint()
    onStrokeColorChanged: requestPaint()
    onFillColorChanged: requestPaint()
    onStrokeWidthChanged: requestPaint()
    onGlowEnabledChanged: requestPaint()
    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()
    Component.onCompleted: requestPaint()

    onPaint: {
        const ctx = getContext("2d")
        ctx.reset()
        ctx.clearRect(0, 0, width, height)
        const sx = width / 18.0
        const sy = height / 18.0
        // Utility glyphs must retain a square design coordinate system
        // even if a Controls content slot acquires a rectangular size.
        if (processingProfile || kind === "preset-reset" || kind === "preset-open" || kind === "preset-save") {
            const uniform = Math.min(sx, sy)
            ctx.translate((width - 18.0 * uniform) / 2.0,
                          (height - 18.0 * uniform) / 2.0)
            ctx.scale(uniform, uniform)
        } else {
            ctx.scale(sx, sy)
        }
        ctx.strokeStyle = strokeColor
        ctx.fillStyle = fillColor
        ctx.lineWidth = strokeWidth
        ctx.lineCap = "round"
        ctx.lineJoin = "round"
        // Qt 6 Canvas Context2D natively supports shadowBlur/shadowColor.
        // One path emits a crisp core plus an integrated colored halo; no
        // extra item, dot, size change, new import or glow under Bypass.
        ctx.shadowBlur = icon.glowBlur
        ctx.shadowColor = icon.glowEnabled ? icon.glowTint : "transparent"
        ctx.shadowOffsetX = 0
        ctx.shadowOffsetY = 0

        function line(x1, y1, x2, y2) {
            ctx.beginPath(); ctx.moveTo(x1, y1); ctx.lineTo(x2, y2); ctx.stroke()
        }
        function rect(x, y, w, h) {
            ctx.beginPath(); ctx.rect(x, y, w, h); ctx.stroke()
        }
        function dashRect(x, y, w, h, dash, gap) {
            for (let px = x; px < x + w; px += dash + gap) {
                line(px, y, Math.min(px + dash, x + w), y)
                line(px, y + h, Math.min(px + dash, x + w), y + h)
            }
            for (let py = y; py < y + h; py += dash + gap) {
                line(x, py, x, Math.min(py + dash, y + h))
                line(x + w, py, x + w, Math.min(py + dash, y + h))
            }
        }

        // PO-approved source silhouettes, 2026-10-25, 18x18 optical grid.
        // Keep the family hue, opacity and fixed 16px row slot in
        // DspChainSelector; these are semantic glyphs, never LED dots.
        if (processingProfile) {
            // Frozen PO visual reference, reconstructed on a 24-unit grid.
            // These utility glyphs do not inherit DSP family glow or tint.
            ctx.save()
            ctx.scale(0.75, 0.75)
            ctx.shadowBlur = 0
            ctx.shadowColor = "transparent"
            ctx.strokeStyle = profileInk
            ctx.fillStyle = profileInk
            ctx.lineWidth = 2.0
            if (kind === "profile-background") {
                // Wide low-charge battery; rounded case and two vertical ticks.
                ctx.beginPath()
                ctx.moveTo(4, 7); ctx.lineTo(16, 7)
                ctx.quadraticCurveTo(18, 7, 18, 9)
                ctx.lineTo(18, 15)
                ctx.quadraticCurveTo(18, 17, 16, 17)
                ctx.lineTo(4, 17)
                ctx.quadraticCurveTo(2, 17, 2, 15)
                ctx.lineTo(2, 9)
                ctx.quadraticCurveTo(2, 7, 4, 7)
                ctx.closePath(); ctx.stroke()
                line(22, 11, 22, 13)
                line(6, 11, 6, 13)
            } else if (kind === "profile-balanced") {
                // The approved screenshot uses a slightly smaller optical
                // footprint for the scales than the battery on the same grid.
                ctx.translate(12, 12)
                ctx.scale(0.91, 0.91)
                ctx.translate(-12, -12)
                // Symmetric curved beam, two hollow triangular pans, foot.
                ctx.lineWidth = 2.15
                ctx.beginPath()
                ctx.moveTo(3, 7); ctx.lineTo(5, 7)
                ctx.bezierCurveTo(7.5, 7, 10.0, 6.0, 12, 4.5)
                ctx.bezierCurveTo(14.0, 6.0, 16.5, 7, 19, 7)
                ctx.lineTo(21, 7)
                ctx.moveTo(12, 3.0); ctx.lineTo(12, 21)
                ctx.moveTo(7.5, 21); ctx.lineTo(16.5, 21)
                ctx.moveTo(5, 8); ctx.lineTo(2, 16)
                ctx.bezierCurveTo(3.5, 17.8, 6.5, 17.8, 8, 16)
                ctx.closePath()
                ctx.moveTo(19, 8); ctx.lineTo(16, 16)
                ctx.bezierCurveTo(17.5, 17.8, 20.5, 17.8, 22, 16)
                ctx.closePath()
                ctx.stroke()
            } else {
                // Open dial and the approved solid tapered needle, not a line.
                ctx.lineWidth = 2.25
                ctx.beginPath()
                ctx.arc(12, 13, 9.0, 2.35, 7.075, false)
                ctx.stroke()
                ctx.beginPath()
                ctx.moveTo(16.5, 9.4)
                ctx.bezierCurveTo(16.4, 11.6, 14.5, 15.9, 13.3, 17.2)
                ctx.bezierCurveTo(12.4, 18.1, 10.1, 17.6, 9.9, 16.0)
                ctx.bezierCurveTo(9.7, 14.4, 12.6, 11.6, 16.5, 9.4)
                ctx.closePath()
                ctx.fill()
            }
            ctx.restore()
        } else if (kind === "history-undo" || kind === "history-redo") {
            ctx.save()
            if (kind === "history-redo") { ctx.translate(18,0); ctx.scale(-1,1) }
            ctx.beginPath()
            ctx.moveTo(3,8)
            ctx.bezierCurveTo(8,3,15,4,15,10)
            ctx.bezierCurveTo(15,13,12,15,8,15)
            ctx.stroke()
            line(3,8,3,3)
            line(3,8,8,8)
            ctx.restore()
        } else if (kind === "am-balance") {
            // Four inward arrows follow the rectangular domain-centre vectors.
            const ratio = Math.max(0.1, balanceAspect)
            const norm = Math.sqrt(ratio*ratio+1)
            ctx.lineWidth = 1.15
            for (const dx of [-1,1]) for (const dy of [-1,1]) {
                const ux = dx*ratio/norm, uy = dy/norm
                const tx = 9+3.0*ux, ty = 9+3.0*uy
                const sx = 9+8.0*ux, sy = 9+8.0*uy
                line(sx,sy,tx,ty)
                line(tx,ty,tx+2.6*ux-1.6*uy,ty+2.6*uy+1.6*ux)
                line(tx,ty,tx+2.6*ux+1.6*uy,ty+2.6*uy-1.6*ux)
            }
            ctx.beginPath(); ctx.arc(9,9,1.45,0,Math.PI*2); ctx.fill()
        } else if (kind === "adaptive-brain") {
            // Shared AM/AH identity: identical 18-unit geometry, caller tint.
            // One rounded path and the existing phosphor renderer.
            ctx.save()
            ctx.lineWidth = 1.25
            ctx.beginPath()
            ctx.moveTo(9,4.0)
            ctx.bezierCurveTo(9,1.3,5.1,1.1,4.7,4.1)
            ctx.bezierCurveTo(2.3,4.0,1.5,6.1,2.7,7.8)
            ctx.bezierCurveTo(0.5,9.3,1.5,12.0,3.8,12.3)
            ctx.bezierCurveTo(3.0,14.4,5.1,15.7,6.5,15.0)
            ctx.bezierCurveTo(6.7,17.1,9,16.9,9,14.5)
            ctx.lineTo(9,4.0)
            ctx.bezierCurveTo(9,1.3,12.9,1.1,13.3,4.1)
            ctx.bezierCurveTo(15.7,4.0,16.5,6.1,15.3,7.8)
            ctx.bezierCurveTo(17.5,9.3,16.5,12.0,14.2,12.3)
            ctx.bezierCurveTo(15.0,14.4,12.9,15.7,11.5,15.0)
            ctx.bezierCurveTo(11.3,17.1,9,16.9,9,14.5)
            ctx.moveTo(4.0,7.0); ctx.quadraticCurveTo(5.4,7.7,6.7,6.5)
            ctx.moveTo(14.0,7.0); ctx.quadraticCurveTo(12.6,7.7,11.3,6.5)
            ctx.moveTo(3.8,12.3); ctx.quadraticCurveTo(4.5,9.6,6.7,11.3)
            ctx.moveTo(14.2,12.3); ctx.quadraticCurveTo(13.5,9.6,11.3,11.3)
            ctx.stroke()
            ctx.restore()
        } else if (kind === "am-tonal" || kind === "am-dynamics"
                   || kind === "am-stereo" || kind === "am-loudness") {
            // PO reference silhouettes on the same vector optical grid.
            // The physical dial supplies the enclosing circle, no duplicate rim.
            ctx.save()
            ctx.lineWidth = 1.25
            if (kind === "am-tonal") {
                ctx.beginPath(); ctx.moveTo(1.7,13)
                ctx.bezierCurveTo(5.2,13,6.3,9.5,7.3,5.6)
                ctx.bezierCurveTo(8.1,2.4,9.9,2.4,10.7,5.6)
                ctx.bezierCurveTo(11.7,9.5,12.8,13,16.3,13)
                ctx.stroke()
            } else if (kind === "am-dynamics") {
                ctx.globalAlpha = 0.42
                line(2.5,15.5,15.5,2.5)
                ctx.globalAlpha = 1
                ctx.beginPath(); ctx.moveTo(2.5,15.5)
                ctx.lineTo(9,8.7); ctx.lineTo(15.7,5.4); ctx.stroke()
            } else if (kind === "am-stereo") {
                ctx.beginPath(); ctx.ellipse(1.5,3.2,9.3,11.6); ctx.stroke()
                ctx.beginPath(); ctx.ellipse(7.2,3.2,9.3,11.6); ctx.stroke()
            } else {
                ctx.lineWidth = 2.15
                for (const bar of [[3,11],[7,6.5],[11,2.8],[15,7.8]])
                    line(bar[0],14.8,bar[0],bar[1])
            }
            ctx.restore()
        } else if (kind === "ah-dc-offset" || kind === "ah-dehum" || kind === "ah-declip"
                   || kind === "ah-denoise" || kind === "ah-dehiss" || kind === "ah-declick"
                   || kind === "ah-decrackle" || kind === "ah-overtone") {
            // PO AutoHeal GUI 10 Dec 2026: same vector pack, 18-unit optical
            // grid, rounded fine strokes; glyphs are indicators, not actions.
            ctx.save()
            ctx.lineWidth = 1.15
            if (kind === "ah-dc-offset") {
                for (let x=2; x<9; x+=2) line(x,12,x+1,12)
                ctx.beginPath(); ctx.moveTo(2,7); ctx.lineTo(7,7)
                ctx.quadraticCurveTo(10,7,11,12); ctx.lineTo(16,12); ctx.stroke()
            } else if (kind === "ah-dehum") {
                ctx.beginPath(); ctx.moveTo(2,9)
                ctx.bezierCurveTo(4,1,6,1,8,9)
                ctx.bezierCurveTo(10,17,12,17,14,9)
                ctx.quadraticCurveTo(15,5,16,6); ctx.stroke()
                line(2,13,6,13); line(6,13,9,16); line(9,16,12,13); line(12,13,16,13)
            } else if (kind === "ah-declip") {
                ctx.beginPath(); ctx.moveTo(2,15); ctx.lineTo(7,6)
                ctx.lineTo(11,6); ctx.lineTo(16,15); ctx.stroke()
                ctx.beginPath(); ctx.setLineDash([1.2,1.3]); ctx.moveTo(7,6)
                ctx.quadraticCurveTo(9,1,11,6); ctx.stroke(); ctx.setLineDash([])
            } else if (kind === "ah-denoise") {
                for (const p of [[2,9],[3,5],[5,7],[5,12],[7,4],[7,14],[8,9]]) {
                    ctx.beginPath(); ctx.arc(p[0],p[1],0.48,0,Math.PI*2); ctx.fill()
                }
                ctx.beginPath(); ctx.moveTo(9,9)
                ctx.bezierCurveTo(11,3,12,3,13,9)
                ctx.bezierCurveTo(14,15,15,15,16,9); ctx.stroke()
            } else if (kind === "ah-dehiss") {
                line(2,15,16,15)
                for(let i=0;i<6;++i) line(3+i*2.35,13,3+i*2.35,12-i*1.9)
                line(3,10,15,2)
            } else if (kind === "ah-overtone") {
                // PO-approved distinct AI identity: 3 -> 2 -> 1 neural layers.
                // Trim edges at node rims so the five hollow nodes remain legible.
                const inputNodes = [[3,3.8],[3,9],[3,14.2]]
                const hiddenNodes = [[9,6],[9,12]]
                const outputNode = [15,9]
                function edge(a,b,ar,br) {
                    const dx=b[0]-a[0], dy=b[1]-a[1]
                    const length=Math.sqrt(dx*dx+dy*dy)
                    line(a[0]+ar*dx/length,a[1]+ar*dy/length,
                         b[0]-br*dx/length,b[1]-br*dy/length)
                }
                ctx.lineWidth = 0.8
                for (const a of inputNodes)
                    for (const b of hiddenNodes) edge(a,b,1.35,1.35)
                for (const a of hiddenNodes) edge(a,outputNode,1.35,1.65)
                ctx.lineWidth = 1.05
                for (const p of inputNodes.concat(hiddenNodes)) {
                    ctx.beginPath(); ctx.arc(p[0],p[1],1.3,0,Math.PI*2); ctx.stroke()
                }
                ctx.beginPath(); ctx.arc(outputNode[0],outputNode[1],1.6,0,Math.PI*2); ctx.fill()
            } else if (kind === "ah-declick") {
                ctx.beginPath(); ctx.moveTo(2,12); ctx.lineTo(6,11.5); ctx.lineTo(9,2)
                ctx.lineTo(10,16); ctx.lineTo(13,10); ctx.lineTo(16,9.5); ctx.stroke()
                ctx.beginPath(); ctx.setLineDash([1.2,1.3]); ctx.moveTo(2,12)
                ctx.lineTo(16,9.5); ctx.stroke(); ctx.setLineDash([])
            } else {
                ctx.beginPath(); ctx.moveTo(2,12); ctx.lineTo(4,4); ctx.lineTo(6,14)
                ctx.lineTo(8,3); ctx.lineTo(10,15); ctx.lineTo(12,5); ctx.lineTo(14,13)
                ctx.lineTo(16,9); ctx.stroke()
                ctx.beginPath(); ctx.setLineDash([1.2,1.3]); ctx.moveTo(2,11)
                ctx.lineTo(16,10); ctx.stroke(); ctx.setLineDash([])
            }
            ctx.restore()
        } else if (kind === "module-gain") {
            // ONE luminous horizontal GAIN fader, distinct from EQ's
            // three vertical sliders. Preserve 18x18 scale, single-track
            // phosphor halo and caller-owned dim/glow/bypass semantics.
            line(2.4, 9.0, 15.6, 9.0)
            ctx.save()
            ctx.lineWidth = 2.2
            line(10.5, 5.2, 10.5, 12.8)
            ctx.restore()
        } else if (kind === "module-dynamic-eq") {
            // EQ response with dynamic control arrows, in the shared canvas grammar.
            line(2.0, 14.5, 16.0, 14.5)
            line(2.0, 10.5, 5.0, 10.5)
            line(5.0, 10.5, 8.8, 5.0)
            line(8.8, 5.0, 12.5, 10.5)
            line(12.5, 10.5, 16.0, 10.5)
            line(8.8, 1.5, 8.8, 3.5)
            line(7.0, 2.0, 8.8, 3.5)
            line(10.6, 2.0, 8.8, 3.5)
        } else if (kind === "module-transient-shaper") {
            // Sharp transient followed by controlled sustain.
            line(1.8, 13.5, 4.4, 13.5)
            line(4.4, 13.5, 6.0, 2.0)
            line(6.0, 2.0, 8.2, 9.0)
            line(8.2, 9.0, 10.0, 8.0)
            line(10.0, 8.0, 13.0, 10.0)
            line(13.0, 10.0, 16.0, 10.0)
        } else if (kind === "module-multiband-eq") {
            // Multi-band response with alternating peaks and valleys.
            // Same 18-unit vector grid, family ink and phosphor renderer
            // as PEQ; intentionally not the three-fader PEQ silhouette.
            ctx.beginPath()
            ctx.moveTo(1.7, 11.6)
            ctx.lineTo(4.5, 5.2)
            ctx.lineTo(7.5, 12.7)
            ctx.lineTo(10.5, 4.0)
            ctx.lineTo(13.5, 9.3)
            ctx.lineTo(16.3, 6.7)
            ctx.stroke()
            // Discrete band control points identify an editable EQ curve.
            ctx.save()
            ctx.beginPath()
            for (const p of [[4.5,5.2],[7.5,12.7],[10.5,4.0],[13.5,9.3]]) {
                ctx.moveTo(p[0]+1.25,p[1])
                ctx.arc(p[0],p[1],1.25,0,Math.PI*2)
            }
            ctx.fill()
            ctx.restore()
        } else if (kind === "module-eq") {
            // Three VERTICAL mixing faders, staggered per source artwork.
            line(3.5, 2.0, 3.5, 9.2)
            line(3.5, 12.2, 3.5, 16.0)
            line(1.9, 10.7, 5.1, 10.7)
            line(9.0, 2.0, 9.0, 4.6)
            line(9.0, 7.6, 9.0, 16.0)
            line(7.4, 6.1, 10.6, 6.1)
            line(14.5, 2.0, 14.5, 11.0)
            line(14.5, 14.0, 14.5, 16.0)
            line(12.9, 12.5, 16.1, 12.5)
        } else if (kind === "module-compressor") {
            // Rounded audio bars; the old transfer curve is NOT approved.
            ctx.save()
            ctx.lineWidth = 2.5
            line(2.8, 7.1, 2.8, 11.1)
            line(5.9, 4.5, 5.9, 13.5)
            line(9.0, 2.1, 9.0, 15.9)
            line(12.1, 5.0, 12.1, 13.0)
            line(15.2, 7.2, 15.2, 10.8)
            ctx.restore()
        } else if (kind === "module-stereo") {
            // The approved branching M/S arrow, not overlapping rings.
            line(9.0, 16.1, 9.0, 9.3)
            line(9.0, 9.3, 3.4, 3.7)
            line(9.0, 9.3, 14.6, 3.7)
            line(3.4, 3.7, 3.4, 7.1)
            line(3.4, 3.7, 6.8, 3.7)
            line(14.6, 3.7, 11.2, 3.7)
            line(14.6, 3.7, 14.6, 7.1)
        } else if (kind === "module-peak-meter") {
            // A metering HISTOGRAM: three solid graduated columns.
            ctx.save()
            ctx.lineWidth = 3.2
            line(3.6, 10.4, 3.6, 15.1)
            line(9.0, 4.3, 9.0, 15.1)
            line(14.4, 8.0, 14.4, 15.1)
            ctx.restore()
        } else if (kind === "analysis-levels"
                   || kind === "analysis-spectrum"
                   || kind === "analysis-delta"
                   || kind === "module-output-dither") {
            // M19-M21 use the EXACT same Canvas painter and phosphor
            // shadow as TP Meter, not a second Shapes/PathSvg overlay.
            // Approved compact 24-unit vector geometry is mapped onto
            // StudioIcon's 18-unit grid (and its fixed 16px Chain slot).
            ctx.save()
            ctx.scale(0.75, 0.75)
            ctx.lineWidth = 2.55
            ctx.beginPath()
            if (kind === "analysis-levels") {
                // M19: measured-level trace between fixed upper/lower rails.
                ctx.moveTo(2.5, 5); ctx.lineTo(21.5, 5)
                ctx.moveTo(2.5, 19); ctx.lineTo(21.5, 19)
                ctx.moveTo(3, 12); ctx.lineTo(6, 12)
                ctx.lineTo(8, 15); ctx.lineTo(11, 7)
                ctx.lineTo(13.2, 13); ctx.lineTo(15.5, 10)
                ctx.lineTo(18, 12); ctx.lineTo(21, 12)
            } else if (kind === "analysis-spectrum") {
                // M20: two independent spectrum contours.
                ctx.moveTo(2.5, 10.5); ctx.lineTo(5, 8.5)
                ctx.lineTo(7.5, 10); ctx.lineTo(10.7, 4)
                ctx.lineTo(13.2, 9); ctx.lineTo(16, 7)
                ctx.lineTo(19, 10.5); ctx.lineTo(21.5, 10.5)
                ctx.moveTo(2.5, 15.5); ctx.lineTo(5, 13.5)
                ctx.lineTo(7.5, 15); ctx.lineTo(10.7, 9)
                ctx.lineTo(13.2, 14); ctx.lineTo(16, 12)
                ctx.lineTo(19, 15.5); ctx.lineTo(21.5, 15.5)
            } else if (kind === "analysis-delta") {
                // M21: two readouts and a bidirectional delta bracket.
                ctx.moveTo(3, 6); ctx.lineTo(12.3, 6)
                ctx.moveTo(3, 18); ctx.lineTo(12.3, 18)
                ctx.moveTo(17.1, 5); ctx.lineTo(17.1, 19)
                ctx.moveTo(14.6, 7.6); ctx.lineTo(17.1, 5)
                ctx.lineTo(19.6, 7.6)
                ctx.moveTo(14.6, 16.4); ctx.lineTo(17.1, 19)
                ctx.lineTo(19.6, 16.4)
            } else {
                // Reserved M18 Export Dither symbol, not a Chain row.
                ctx.moveTo(3, 20); ctx.lineTo(3, 16.5)
                ctx.moveTo(7, 20); ctx.lineTo(7, 12)
                ctx.moveTo(11, 20); ctx.lineTo(11, 8)
                ctx.moveTo(15, 7); ctx.lineTo(15, 7.2)
                ctx.moveTo(19, 9); ctx.lineTo(19, 9.2)
                ctx.moveTo(16, 12.5); ctx.lineTo(16, 12.7)
                ctx.moveTo(20, 14); ctx.lineTo(20, 14.2)
                ctx.moveTo(15, 18); ctx.lineTo(15, 18.2)
                ctx.moveTo(20, 19); ctx.lineTo(20, 19.2)
            }
            // One combined path/stroke -> one identical halo pass,
            // avoiding multiplied glow from separately drawn segments.
            ctx.stroke()
            ctx.restore()
        } else if (kind === "module-streaming-true-peak-limiter") {
            // Copper live waveform controlled below ceiling, not M17 shield.
            line(2.0,4.8,16.0,4.8)
            ctx.beginPath()
            ctx.moveTo(2.0,13.0); ctx.lineTo(4.1,10.5)
            ctx.lineTo(6.2,13.0); ctx.lineTo(8.7,7.4)
            ctx.quadraticCurveTo(9.4,5.9,10.2,7.4)
            ctx.lineTo(12.4,12.7); ctx.lineTo(14.0,8.1)
            ctx.quadraticCurveTo(14.8,6.9,16.0,8.2)
            ctx.stroke()
        } else if (kind === "module-limiter") {
            // Verified-terminal shield/check mark, not a ceiling curve.
            ctx.beginPath()
            ctx.moveTo(9.0, 1.9)
            ctx.lineTo(15.1, 4.7)
            ctx.lineTo(15.1, 9.4)
            ctx.quadraticCurveTo(15.1, 13.3, 9.0, 16.3)
            ctx.quadraticCurveTo(2.9, 13.3, 2.9, 9.4)
            ctx.lineTo(2.9, 4.7)
            ctx.closePath()
            ctx.stroke()
            line(6.1, 9.3, 8.2, 11.4)
            line(8.2, 11.4, 12.2, 7.3)
        } else if (kind === "module-headphones") {
            // Rounded headset band and two independent ear cups.
            ctx.beginPath()
            ctx.arc(9.0, 9.0, 6.0, Math.PI, Math.PI * 2)
            ctx.stroke()
            line(3.0, 9.0, 3.0, 14.4)
            line(15.0, 9.0, 15.0, 14.4)
            ctx.beginPath()
            ctx.moveTo(3.1, 11.1)
            ctx.quadraticCurveTo(6.0, 10.4, 6.0, 13.4)
            ctx.quadraticCurveTo(6.0, 16.4, 3.1, 15.0)
            ctx.closePath()
            ctx.stroke()
            ctx.beginPath()
            ctx.moveTo(14.9, 11.1)
            ctx.quadraticCurveTo(12.0, 10.4, 12.0, 13.4)
            ctx.quadraticCurveTo(12.0, 16.4, 14.9, 15.0)
            ctx.closePath()
            ctx.stroke()
        } else if (kind === "preset-reset") {
            // Same optical family as the approved Dock/Undock glyph:
            // a compact circular silhouette, broad arrow and single zero.
            ctx.save()
            ctx.shadowBlur = 0
            ctx.lineWidth = 2.1
            ctx.beginPath()
            ctx.arc(9.1,9.0,6.5,-2.35,3.35,false)
            ctx.stroke()
            ctx.beginPath()
            ctx.moveTo(1.8,11.0)
            ctx.lineTo(2.74,7.65)
            ctx.lineTo(6.2,9.7)
            ctx.stroke()
            ctx.lineWidth = 1.6
            ctx.beginPath()
            ctx.moveTo(9.1,6.6)
            ctx.bezierCurveTo(11.5,6.6,11.5,11.4,9.1,11.4)
            ctx.bezierCurveTo(6.7,11.4,6.7,6.6,9.1,6.6)
            ctx.closePath()
            ctx.stroke()
            ctx.restore()
        } else if (kind === "preset-open") {
            // Broad, shallow folder: match the Dock's visual weight
            // without making a folder into a square window.
            ctx.save()
            ctx.shadowBlur = 0
            ctx.lineWidth = 2.1
            ctx.beginPath()
            ctx.moveTo(2.2,8.1)
            ctx.lineTo(2.2,4.8)
            ctx.quadraticCurveTo(2.2,3.9,3.1,3.9)
            ctx.lineTo(7.0,3.9)
            ctx.lineTo(8.4,5.4)
            ctx.lineTo(14.9,5.4)
            ctx.quadraticCurveTo(15.8,5.4,15.8,6.3)
            ctx.lineTo(15.8,8.1)
            ctx.stroke()
            ctx.beginPath()
            ctx.moveTo(3.4,8.1)
            ctx.lineTo(15.4,8.1)
            ctx.lineTo(14.2,14.0)
            ctx.quadraticCurveTo(14.6,14.6,13.2,14.6)
            ctx.lineTo(3.0,14.6)
            ctx.quadraticCurveTo(2.0,14.6,2.2,13.7)
            ctx.closePath()
            ctx.stroke()
            ctx.restore()
        } else if (kind === "preset-save") {
            // Compact floppy silhouette with a wider body and rounded
            // corners; internal details share the Dock's stroke grammar.
            ctx.save()
            ctx.shadowBlur = 0
            ctx.lineWidth = 2.1
            ctx.beginPath()
            ctx.moveTo(3.1,2.7)
            ctx.lineTo(13.7,2.7)
            ctx.lineTo(15.7,4.7)
            ctx.lineTo(15.7,14.4)
            ctx.quadraticCurveTo(15.7,15.3,15.3,15.3)
            ctx.lineTo(3.1,15.3)
            ctx.quadraticCurveTo(2.2,15.3,2.2,14.4)
            ctx.lineTo(2.2,3.6)
            ctx.quadraticCurveTo(2.2,2.7,3.1,2.7)
            ctx.closePath()
            ctx.stroke()
            ctx.lineWidth = 1.65
            ctx.beginPath()
            ctx.moveTo(5.4,2.7)
            ctx.lineTo(5.4,7.1)
            ctx.lineTo(12.2,7.1)
            ctx.lineTo(12.2,2.7)
            ctx.stroke()
            ctx.beginPath()
            ctx.moveTo(5.2,15.3)
            ctx.lineTo(5.2,10.0)
            ctx.lineTo(12.8,10.0)
            ctx.lineTo(12.8,15.3)
            ctx.stroke()
            ctx.restore()
        } else if (kind === "dock-large") {
            // PO 2026-10-27: independent optical drawing for 64x64 center
            // well, NOT an enlarged clone of the 20x20 native-window icon.
            // The inward arrow has shorter prongs, visibly thinner strokes
            // and positive breathing room from the surrounding square.
            // Native small Dock/Undock kinds below MUST remain unchanged.
            ctx.save()
            ctx.lineWidth = strokeWidth
            ctx.beginPath()
            ctx.moveTo(10.5, 4.1)
            ctx.lineTo(4.1, 4.1)
            ctx.quadraticCurveTo(3.0, 4.1, 3.0, 5.2)
            ctx.lineTo(3.0, 13.8)
            ctx.quadraticCurveTo(3.0, 14.9, 4.1, 14.9)
            ctx.lineTo(12.8, 14.9)
            ctx.quadraticCurveTo(13.9, 14.9, 13.9, 13.8)
            ctx.lineTo(13.9, 9.3)
            ctx.stroke()
            // Arrow enters the gap and ends inside the frame without
            // resting on either the frame's right wall or its upper edge.
            line(15.2, 2.8, 8.3, 9.7)
            line(8.3, 6.3, 8.3, 9.7)
            line(8.3, 9.7, 11.7, 9.7)
            ctx.restore()
        } else if (kind === "undock" || kind === "dock") {
            // The SAME open-window silhouette in both actions: arrow
            // exits towards the upper right or enters towards lower left.
            // PO-approved minimal pictogram; fits exact 18x18 Canvas.
            ctx.save()
            ctx.lineWidth = 2.1
            ctx.beginPath()
            ctx.moveTo(10.5,3.7); ctx.lineTo(3.4,3.7)
            ctx.quadraticCurveTo(2.4,3.7,2.4,4.7)
            ctx.lineTo(2.4,14.1)
            ctx.quadraticCurveTo(2.4,15.2,3.5,15.2)
            ctx.lineTo(13.2,15.2)
            ctx.quadraticCurveTo(14.3,15.2,14.3,14.1)
            ctx.lineTo(14.3,8.9)
            ctx.stroke()
            if (kind === "undock") {
                line(8.0,9.8,16.0,1.8)
                line(11.8,1.8,16.0,1.8)
                line(16.0,1.8,16.0,6.0)
            } else {
                line(16.0,1.8,8.0,9.8)
                line(8.0,5.6,8.0,9.8)
                line(8.0,9.8,12.2,9.8)
            }
            ctx.restore()
        } else if (kind === "zoom-in" || kind === "zoom-out") {
            // Approved Transport Icon Concept v2: original 24x24 SVG
            // geometry, uniformly mapped onto StudioIcon's 18x18 Canvas.
            // Four open target corners replace the stock magnifying lens.
            // Colors and disabled/hover/down states remain the caller's;
            // these utility controls are NOT illuminated DSP module LEDs.
            ctx.save()
            ctx.shadowBlur = 0
            ctx.scale(0.75, 0.75)
            ctx.strokeStyle = strokeColor
            ctx.globalAlpha = 0.82
            ctx.lineWidth = 2.25
            ctx.beginPath()
            ctx.moveTo(8, 3.6)
            ctx.lineTo(5.5, 3.6)
            ctx.quadraticCurveTo(3.6, 3.6, 3.6, 5.5)
            ctx.lineTo(3.6, 8)
            ctx.moveTo(16, 3.6)
            ctx.lineTo(18.5, 3.6)
            ctx.quadraticCurveTo(20.4, 3.6, 20.4, 5.5)
            ctx.lineTo(20.4, 8)
            ctx.moveTo(3.6, 16)
            ctx.lineTo(3.6, 18.5)
            ctx.quadraticCurveTo(3.6, 20.4, 5.5, 20.4)
            ctx.lineTo(8, 20.4)
            ctx.moveTo(20.4, 16)
            ctx.lineTo(20.4, 18.5)
            ctx.quadraticCurveTo(20.4, 20.4, 18.5, 20.4)
            ctx.lineTo(16, 20.4)
            ctx.stroke()
            ctx.globalAlpha = 1.0
            ctx.lineWidth = 2.8
            line(8.6, 12, 15.4, 12)
            if (kind === "zoom-in") line(12, 8.6, 12, 15.4)
            ctx.restore()
        } else if (kind === "fit-source") {
            // Approved v2: SOURCE waveform between the two time boundaries.
            // Distinct from Stereo/M-S Width and the region-fit command.
            ctx.save()
            ctx.shadowBlur = 0
            ctx.scale(0.75, 0.75)
            ctx.strokeStyle = strokeColor
            ctx.globalAlpha = 0.82
            ctx.lineWidth = 2.35
            line(4.1, 5, 4.1, 19)
            line(19.9, 5, 19.9, 19)
            ctx.globalAlpha = 1.0
            ctx.lineWidth = 2.45
            ctx.beginPath()
            ctx.moveTo(6.6, 12)
            ctx.lineTo(8.2, 12)
            ctx.lineTo(10, 9.1)
            ctx.lineTo(12.15, 15)
            ctx.lineTo(14.15, 10.15)
            ctx.lineTo(15.55, 12)
            ctx.lineTo(17.4, 12)
            ctx.stroke()
            ctx.restore()
        } else if (kind === "fit-region") {
            // Transport/Region v2: selected-span brackets and inward
            // arrows, on the same 24px optical grid as Zoom v2.
            ctx.save()
            ctx.shadowBlur = 0
            ctx.scale(0.75, 0.75)
            ctx.globalAlpha = 0.82
            ctx.lineWidth = 2.1
            line(4.5, 5.0, 4.5, 19.0)
            line(19.5, 5.0, 19.5, 19.0)
            ctx.globalAlpha = 1.0
            ctx.lineWidth = 2.4
            line(7.3, 12, 11.0, 12)
            line(8.7, 9.9, 11.0, 12)
            line(8.7, 14.1, 11.0, 12)
            line(16.7, 12, 13.0, 12)
            line(15.3, 9.9, 13.0, 12)
            line(15.3, 14.1, 13.0, 12)
            ctx.restore()
        } else if (kind === "clear-region") {
            // Selection release, NOT deleting audio: interrupted region
            // frame with a narrow diagonal release stroke, never a trash X.
            ctx.save()
            ctx.shadowBlur = 0
            ctx.scale(0.75, 0.75)
            ctx.lineWidth = 2.1
            ctx.globalAlpha = 0.82
            ctx.setLineDash([3.5, 2.6])
            ctx.strokeRect(4.7, 5.2, 14.6, 13.6)
            ctx.setLineDash([])
            ctx.globalAlpha = 1.0
            ctx.lineWidth = 2.5
            line(7.4, 16.5, 16.6, 7.5)
            ctx.restore()
        } else if (kind === "workspace-restore") {
            // PO approved: damaged trace -> restored smooth trace, repair spark.
            ctx.save()
            ctx.globalAlpha = 0.66
            ctx.lineWidth = 1.3
            ctx.beginPath(); ctx.moveTo(0.9,10); ctx.lineTo(2.1,10);
            ctx.lineTo(3,4.8); ctx.lineTo(4.1,14.8);
            ctx.lineTo(5,7.4); ctx.lineTo(6.2,10); ctx.stroke()
            ctx.globalAlpha = 1
            ctx.lineWidth = 1.5
            ctx.beginPath(); ctx.moveTo(7.8,10);
            ctx.bezierCurveTo(9.3,10,9.5,5.2,11.3,5.2);
            ctx.bezierCurveTo(13.1,5.2,13.1,14.8,14.9,14.8);
            ctx.bezierCurveTo(16.7,14.8,16.3,10,17.1,10); ctx.stroke()
            ctx.beginPath(); ctx.moveTo(7.3,1.2);
            ctx.quadraticCurveTo(7.3,3.8,9.9,3.8);
            ctx.quadraticCurveTo(7.3,3.8,7.3,6.4);
            ctx.quadraticCurveTo(7.3,3.8,4.7,3.8);
            ctx.quadraticCurveTo(7.3,3.8,7.3,1.2); ctx.closePath(); ctx.fill()
            ctx.restore()
        } else if (kind === "workspace-mastering") {
            // PO diagonal refinement: use the square canvas corners.
            // Retain original groove, two centre holes, arrow and sparkle.
            // Both 4.2 radius discs are larger than the prior 3.6/3.3.
            ctx.save()
            ctx.shadowBlur = 0
            ctx.lineWidth = 0.9
            ctx.globalAlpha = 0.65
            ctx.beginPath(); ctx.arc(4.9,4.9,4.2,0,Math.PI*2); ctx.stroke()
            ctx.lineWidth = 0.7
            ctx.beginPath(); ctx.arc(4.9,4.9,1,0,Math.PI*2); ctx.stroke()
            ctx.beginPath(); ctx.arc(4.9,4.9,2.8,-2.7,-Math.PI/2); ctx.stroke()
            ctx.globalAlpha = 1
            ctx.lineWidth = 0.8
            line(8.2,8.2,9.8,9.8); line(9.8,8.4,9.8,9.8); line(9.8,9.8,8.4,9.8)
            ctx.beginPath(); ctx.arc(13.1,13.1,4.2,0,Math.PI*2); ctx.stroke()
            ctx.lineWidth = 0.6
            ctx.beginPath(); ctx.arc(13.1,13.1,2.9,0,Math.PI*2); ctx.stroke()
            ctx.lineWidth = 0.7
            ctx.beginPath(); ctx.arc(13.1,13.1,1,0,Math.PI*2); ctx.stroke()
            ctx.beginPath(); ctx.moveTo(14.6,0.6);
            ctx.quadraticCurveTo(14.6,3,17,3);
            ctx.quadraticCurveTo(14.6,3,14.6,5.4);
            ctx.quadraticCurveTo(14.6,3,12.2,3);
            ctx.quadraticCurveTo(14.6,3,14.6,0.6); ctx.closePath(); ctx.fill()
            ctx.restore()
        } else if (kind === "source-import" || kind === "reference-import") {
            // Source/Reference load family: a precision audio-page glyph
            // with the SAME waveform core; a stacked page marks Reference.
            ctx.save()
            ctx.shadowBlur = 0
            ctx.lineWidth = 1.7
            if (kind === "reference-import") {
                ctx.globalAlpha = 0.52
                line(5, 1.6, 14, 1.6)
                line(16.4, 4.1, 16.4, 14.6)
                ctx.globalAlpha = 1.0
            }
            ctx.beginPath()
            ctx.moveTo(3.0, 3.3)
            ctx.lineTo(10.8, 3.3)
            ctx.lineTo(14.6, 7.1)
            ctx.lineTo(14.6, 15.0)
            ctx.quadraticCurveTo(14.6, 15.8, 13.8, 15.8)
            ctx.lineTo(3.8, 15.8)
            ctx.quadraticCurveTo(3.0, 15.8, 3.0, 15.0)
            ctx.closePath()
            ctx.stroke()
            line(10.8, 3.3, 10.8, 7.1)
            line(10.8, 7.1, 14.6, 7.1)
            ctx.lineWidth = 1.65
            ctx.beginPath()
            ctx.moveTo(4.6, 11.1)
            ctx.lineTo(6.0, 11.1)
            ctx.lineTo(7.15, 8.7)
            ctx.lineTo(8.5, 13.0)
            ctx.lineTo(9.8, 10.0)
            ctx.lineTo(10.9, 11.1)
            ctx.lineTo(12.5, 11.1)
            ctx.stroke()
            ctx.restore()
        } else if (kind === "source") {
            ctx.beginPath(); ctx.moveTo(4.0, 2.0); ctx.lineTo(11.5, 2.0); ctx.lineTo(15.0, 5.5); ctx.lineTo(15.0, 16.0); ctx.lineTo(4.0, 16.0); ctx.closePath(); ctx.stroke()
            line(11.5, 2.0, 11.5, 5.5); line(11.5, 5.5, 15.0, 5.5)
            ctx.beginPath(); ctx.moveTo(6.0, 11.0); ctx.lineTo(7.5, 9.0); ctx.lineTo(9.0, 13.0); ctx.lineTo(10.5, 8.0); ctx.lineTo(12.5, 11.0); ctx.stroke()
        } else if (kind === "play") {
            ctx.beginPath(); ctx.moveTo(6.0, 3.5); ctx.lineTo(15.0, 9.0); ctx.lineTo(6.0, 14.5); ctx.closePath(); ctx.fill()
        } else if (kind === "pause") {
            ctx.fillRect(5.0, 3.5, 3.0, 11.0); ctx.fillRect(10.5, 3.5, 3.0, 11.0)
        } else if (kind === "stop") {
            ctx.fillRect(4.5, 4.5, 9.0, 9.0)
        } else if (kind === "minimize") {
            line(3.0, 11.0, 15.0, 11.0)
        } else if (kind === "maximize") {
            rect(4.0, 4.0, 10.0, 10.0)
        } else if (kind === "restore") {
            rect(5.5, 3.5, 9.0, 9.0); rect(3.5, 5.5, 9.0, 9.0)
        } else if (kind === "remove-dsp") {
            // Compact trash glyph, intentionally unlit and neutral.
            ctx.save()
            ctx.shadowBlur = 0
            ctx.lineWidth = 1.65
            line(3.0, 5.0, 15.0, 5.0)
            ctx.beginPath(); ctx.moveTo(6.7, 5.0); ctx.lineTo(6.7, 3.0)
            ctx.lineTo(11.3, 3.0); ctx.lineTo(11.3, 5.0); ctx.stroke()
            ctx.beginPath(); ctx.moveTo(4.5, 5.0); ctx.lineTo(5.3, 15.5)
            ctx.lineTo(12.7, 15.5); ctx.lineTo(13.5, 5.0); ctx.stroke()
            line(7.5, 8.0, 7.5, 12.5); line(10.5, 8.0, 10.5, 12.5)
            ctx.restore()
        } else if (kind === "close") {
            line(4.0, 4.0, 14.0, 14.0); line(14.0, 4.0, 4.0, 14.0)
        } else if (kind === "folder-open") {
            ctx.beginPath(); ctx.moveTo(2.5, 6.0); ctx.lineTo(7.0, 6.0); ctx.lineTo(8.5, 4.0); ctx.lineTo(15.5, 4.0); ctx.lineTo(15.5, 14.5); ctx.lineTo(2.5, 14.5); ctx.closePath(); ctx.stroke()
            line(2.5, 8.0, 15.5, 8.0)
        }
    }
}
