import QtQuick
import QtQuick.Controls.Basic
Item {
    id: p
    required property Document doc
    required property string key
    required property string label
    property real from: -100; property real to: 100; property real step: 1; property int decimals: 0
    readonly property real value: doc.revision >= 0 ? doc.param(key) : 0 // revision wymusza odświeżenie
    readonly property real origin: doc.revision >= 0 ? doc.defaultParam(key) : 0
    implicitHeight: 47; enabled: doc.ready; opacity: enabled ? 1 : 0.4
    Text { text: p.label; color: "#c9c9c9"; font.pixelSize: 14; y: 2 }
    TextInput {
        id: t
        objectName: p.key + "_text"
        anchors.right: parent.right; y: 2; width: 64; horizontalAlignment: Text.AlignRight; color: Theme.ink; font.pixelSize: 14; font.features: { "tnum": 1 }; selectByMouse: true; selectionColor: Theme.accent; selectedTextColor: "#111"
        text: p.value.toFixed(p.decimals)
        Accessible.name: p.label
        onActiveFocusChanged: if (activeFocus) selectAll()
        onEditingFinished: { const v = parseFloat(text.replace(",", ".")); if (!isNaN(v)) { p.doc.setParam(p.key, Math.max(p.from, Math.min(p.to, v))); p.doc.commit() } text = Qt.binding(() => p.value.toFixed(p.decimals)); focus = false }
    }
    Slider {
        id: s
        objectName: p.key
        y: 22; width: parent.width; height: 20; padding: 0; from: p.from; to: p.to; stepSize: p.step; value: p.value
        Accessible.name: p.label
        onMoved: { p.doc.setParam(p.key, value); value = Qt.binding(() => p.value) }
        onPressedChanged: if (!pressed) p.doc.commit()
        Keys.onReleased: e => { if (!e.isAutoRepeat) p.doc.commit() }
        background: Rectangle {
            y: 9; width: s.width; height: 3; radius: 1.5; color: Theme.line
            readonly property real a: 6 + (s.width - 12) * (p.origin - p.from) / (p.to - p.from)
            readonly property real b: s.handle.x + 6
            Rectangle { x: Math.min(parent.a, parent.b); width: Math.abs(parent.b - parent.a); height: 3; color: Theme.accent }
        }
        handle: Rectangle { x: s.visualPosition * (s.width - 12); y: 4; width: 13; height: 13; radius: 7; color: "#f4f4f4"; border.width: s.visualFocus ? 2 : 0; border.color: Theme.accent }
        TapHandler { onDoubleTapped: { p.doc.setParam(p.key, p.origin); p.doc.commit() } }
    }
}
