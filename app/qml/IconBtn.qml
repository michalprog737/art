import QtQuick
import QtQuick.Controls.Basic
AbstractButton {
    id: b
    property string glyph
    property string hint
    width: 30; height: 30; opacity: enabled ? 1 : 0.35; hoverEnabled: true; focusPolicy: Qt.TabFocus
    Accessible.name: hint
    contentItem: Item { Icon { anchors.centerIn: parent; name: b.glyph; color: b.hovered ? Theme.ink : Theme.dim } }
    background: Rectangle { radius: 7; color: b.hovered ? "#3c3c3c" : "transparent"; border.width: b.visualFocus ? 2 : 0; border.color: Theme.accent }
    ToolTip.visible: hovered && hint; ToolTip.text: hint; ToolTip.delay: 600
}
