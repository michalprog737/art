import QtQuick
import QtQuick.Controls.Basic
Slider { // suwak: uchwyt nie skacze przy chwyceniu, Shift = 10 razy dokładniej, dwuklik = wartość początkowa
    id: s
    property real origin: from // skąd rysować wypełnienie
    property bool filled: true
    signal slid(real v)
    signal done()
    signal reset()
    implicitHeight: 18; padding: 0
    onMoved: slid(value)
    Keys.onReleased: e => { if (!e.isAutoRepeat) done() }
    background: Rectangle {
        y: (s.height - 3) / 2; width: s.width; height: 3; radius: 1.5; color: Theme.line
        readonly property real a: 6 + (s.width - 12) * (s.origin - s.from) / (s.to - s.from)
        readonly property real b: s.handle.x + 6
        Rectangle { visible: s.filled; x: Math.min(parent.a, parent.b); width: Math.abs(parent.b - parent.a); height: 3; color: Theme.accent }
    }
    handle: Rectangle { x: s.visualPosition * (s.width - 12); y: (s.height - 12) / 2; width: 12; height: 12; radius: 6; color: "#f4f4f4"; border.width: s.visualFocus ? 2 : 0; border.color: Theme.accent }
    MouseArea {
        anchors.fill: parent; preventStealing: true
        property real v
        property real px
        function emit1() { const q = s.stepSize > 0 ? s.from + Math.round((v - s.from) / s.stepSize) * s.stepSize : v; s.slid(Math.max(s.from, Math.min(s.to, q))) }
        onPressed: m => { if (s.focusPolicy !== Qt.NoFocus) s.forceActiveFocus(Qt.MouseFocusReason); px = m.x; v = s.value; if (Math.abs(m.x - s.handle.x - 6) > 8) { v = s.from + (m.x - 6) / (s.width - 12) * (s.to - s.from); emit1() } }
        onPositionChanged: m => { v += (m.x - px) / (s.width - 12) * (s.to - s.from) * (m.modifiers & Qt.ShiftModifier ? 0.1 : 1); px = m.x; emit1() }
        onReleased: s.done()
        onCanceled: s.done()
        onDoubleClicked: s.reset()
    }
}
