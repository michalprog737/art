import QtQuick
Rectangle {
    id: e
    required property Document doc
    property int channel: 0
    property int grabbed: -1
    readonly property var pts: doc.revision >= 0 ? doc.curve(channel) : []
    readonly property var cols: ["#ececec", "#e8736a", "#74c282", "#7a9fe6"]
    height: Math.min(width, 210); color: "#1a1a1a"; radius: 6; clip: true
    onPtsChanged: cv.requestPaint(); onChannelChanged: { grabbed = -1; cv.requestPaint() }
    Connections { target: e.doc; function onHistogramChanged() { cv.requestPaint() } }
    Canvas {
        id: cv
        anchors.fill: parent
        onPaint: {
            const c = getContext("2d"), w = width, h = height, H = e.doc.histogram; c.reset()
            if (H.length) { c.fillStyle = "#2f2f2f"; c.beginPath(); c.moveTo(0, h); for (let i = 0; i < 64; i++) { const v = e.channel && e.channel < 4 ? H[e.channel - 1][i] : Math.max(H[0][i], H[1][i], H[2][i]); c.lineTo(i / 63 * w, h - v * h * 0.7) } c.lineTo(w, h); c.fill() }
            c.strokeStyle = "#383838"; c.lineWidth = 1; c.beginPath(); for (let i = 1; i < 4; i++) { const k = Math.round(w * i / 4) + .5; c.moveTo(k, 0); c.lineTo(k, h); c.moveTo(0, k); c.lineTo(w, k) } c.moveTo(0, h); c.lineTo(w, 0); c.stroke()
            const L = e.doc.curveLine(e.channel, 129); c.strokeStyle = c.fillStyle = e.cols[e.channel] || e.cols[0]; c.lineWidth = 2; c.beginPath(); for (let i = 0; i < L.length; i++) { const x = i / 128 * w, y = h - L[i] * h; if (i) c.lineTo(x, y); else c.moveTo(x, y) } c.stroke()
            for (let i = 0; i < e.pts.length; i++) { c.beginPath(); c.arc(e.pts[i].x * w, h - e.pts[i].y * h, i === e.grabbed ? 6 : 4.5, 0, 7); c.fill() }
        }
    }
    MouseArea {
        objectName: e.channel < 10 ? "curve" : "dbCurve"
        anchors.fill: parent; preventStealing: true; cursorShape: Qt.CrossCursor
        function pos(m) { return Qt.point(Math.max(0, Math.min(1, m.x / width)), Math.max(0, Math.min(1, 1 - m.y / height))) }
        function near(p) { let b = -1, d = 0.05; for (let i = 0; i < e.pts.length; i++) { const q = Math.hypot(e.pts[i].x - p.x, e.pts[i].y - p.y); if (q < d) { d = q; b = i } } return b }
        onPressed: m => { const p = pos(m); let i = near(p); if (i < 0 && e.pts.length < 32) { const a = Array.from(e.pts); i = a.findIndex(q => q.x > p.x); if (i < 0) i = a.length; a.splice(i, 0, p); e.doc.setCurve(e.channel, a) } e.grabbed = i }
        onPositionChanged: m => { const i = e.grabbed; if (i < 0) return; const a = Array.from(e.pts), p = pos(m); p.x = Math.max(i ? a[i - 1].x + 0.01 : 0, Math.min(i < a.length - 1 ? a[i + 1].x - 0.01 : 1, p.x)); a[i] = p; e.doc.setCurve(e.channel, a) }
        onReleased: { e.grabbed = -1; cv.requestPaint(); e.doc.commit() }
        onCanceled: { e.grabbed = -1; e.doc.commit() }
        onDoubleClicked: m => { const i = near(pos(m)); if (i >= 0 && e.pts.length > 2) { const a = Array.from(e.pts); a.splice(i, 1); e.grabbed = -1; e.doc.setCurve(e.channel, a); e.doc.commit() } }
    }
}
