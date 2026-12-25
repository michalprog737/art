import QtQuick
Item { // ustawianie grafiki na zdjęciu: środek przesuwa, narożniki zmieniają rozmiar, kółko nad ramką obraca
    id: p
    required property Document doc
    required property Viewport view
    readonly property rect img: view.revision >= 0 && view.zoom >= 0 && width >= 0 ? view.photoRect() : Qt.rect(0, 0, 0, 0)
    readonly property real unit: Math.max(img.width, img.height)
    readonly property real px: doc.revision >= 0 ? doc.param("L.0") : 0
    readonly property real py: doc.revision >= 0 ? doc.param("L.1") : 0
    readonly property real size: doc.revision >= 0 ? doc.param("L.2") : 1
    readonly property real angle: doc.revision >= 0 ? doc.param("L.3") : 0
    function local(x, y) { const a = -angle * Math.PI / 180, dx = x - box.cx, dy = y - box.cy; return Qt.point(dx * Math.cos(a) - dy * Math.sin(a), dx * Math.sin(a) + dy * Math.cos(a)) }
    function hit(x, y) { // 0 nic, 1 środek, 2 narożnik, 3 obrót
        const q = local(x, y), w = box.width / 2, h = box.height / 2, r = Math.max(7, Math.min(13, Math.min(w, h) / 2))
        if (Math.hypot(q.x, q.y + h + 28) < 13) return 3
        if (Math.abs(Math.abs(q.x) - w) < r && Math.abs(Math.abs(q.y) - h) < r) return 2
        return Math.abs(q.x) < w && Math.abs(q.y) < h ? 1 : 0
    }
    function nudge(dx, dy) { const f = view.fullSize(); if (f.width > 0) doc.place(px + dx / f.width, py + dy / f.height, size, angle); later.restart() }
    Timer { id: later; interval: 600; onTriggered: p.doc.commit() }
    clip: true
    Rectangle {
        id: box
        objectName: "placeBox"
        readonly property real cx: p.img.x + p.px * p.img.width
        readonly property real cy: p.img.y + p.py * p.img.height
        width: p.doc.picSize.width * p.unit; height: p.doc.picSize.height * p.unit; x: cx - width / 2; y: cy - height / 2; rotation: p.angle; color: "transparent"; border.color: Theme.accent; antialiasing: true
        Rectangle { anchors { fill: parent; margins: 1 } color: "transparent"; border.color: "#60000000"; antialiasing: true }
        Repeater { model: 4; Rectangle { required property int index; x: (index % 2) * box.width - 5; y: (index > 1) * box.height - 5; width: 10; height: 10; radius: 2; color: "#f4f4f4"; border.color: "#404040"; antialiasing: true } }
        Rectangle { x: box.width / 2 - 0.5; y: -22; width: 1; height: 22; color: Theme.accent; antialiasing: true }
        Rectangle { x: box.width / 2 - 6; y: -34; width: 12; height: 12; radius: 6; color: "#f4f4f4"; border.color: "#404040"; antialiasing: true }
    }
    MouseArea {
        id: m
        property int part: 0
        property point grab
        property var from
        anchors.fill: parent; hoverEnabled: true; preventStealing: true; enabled: !p.view.space
        cursorShape: { const h = pressed ? part : containsMouse ? p.hit(mouseX, mouseY) : 0; return h === 1 ? Qt.SizeAllCursor : h === 2 ? ((p.local(mouseX, mouseY).x * p.local(mouseX, mouseY).y > 0) ? Qt.SizeFDiagCursor : Qt.SizeBDiagCursor) : h === 3 ? Qt.PointingHandCursor : Qt.ArrowCursor }
        onPressed: e => { part = p.hit(e.x, e.y); if (!part) { e.accepted = false; return } p.view.forceActiveFocus(); grab = Qt.point(e.x, e.y); const q = p.local(e.x, e.y); from = { x: p.px, y: p.py, size: p.size, angle: p.angle, cx: box.cx, cy: box.cy, sx: q.x < 0 ? -1 : 1, sy: q.y < 0 ? -1 : 1, w: box.width, h: box.height } }
        onPositionChanged: e => {
            if (!pressed || !part) return
            if (part === 1) p.doc.place(from.x + (e.x - grab.x) / p.img.width, from.y + (e.y - grab.y) / p.img.height, from.size, from.angle)
            else if (part === 3) { let a = from.angle + (Math.atan2(e.y - from.cy, e.x - from.cx) - Math.atan2(grab.y - from.cy, grab.x - from.cx)) * 180 / Math.PI; if (e.modifiers & Qt.ShiftModifier) a = Math.round(a / 15) * 15; p.doc.place(from.x, from.y, from.size, a) }
            else { // przeciwległy narożnik stoi w miejscu; z Alt stoi środek
                const a = from.angle * Math.PI / 180, vx = from.sx * from.w, vy = from.sy * from.h, dx = vx * Math.cos(a) - vy * Math.sin(a), dy = vx * Math.sin(a) + vy * Math.cos(a), n = dx * dx + dy * dy, mid = e.modifiers & Qt.AltModifier
                const k = Math.max(0.01, 1 + ((e.x - grab.x) * dx + (e.y - grab.y) * dy) / n * (mid ? 2 : 1)), s = Math.max(0.2, Math.min(1000, from.size * k)), q = s / from.size
                p.doc.place(mid ? from.x : from.x + dx * (q - 1) / 2 / p.img.width, mid ? from.y : from.y + dy * (q - 1) / 2 / p.img.height, s, from.angle) }
        }
        onReleased: { part = 0; p.doc.commit() }
        onCanceled: { part = 0; p.doc.commit() }
    }
}
