import QtQuick
import QtQuick.Controls.Basic
AbstractButton {
    id: b
    property string glyph
    property string hint
    width: 28; height: 28; opacity: enabled ? 1 : 0.35; hoverEnabled: true; focusPolicy: Qt.TabFocus
    Accessible.name: hint
    contentItem: Item { Icon { anchors.centerIn: parent; width: 18; height: 18; name: b.glyph; color: b.hovered || b.checked ? Theme.ink : Theme.dim } }
    background: Rectangle { radius: 7; color: b.checked ? "#4a4a4a" : b.hovered ? "#3c3c3c" : "transparent"; border.width: b.visualFocus ? 2 : 0; border.color: Theme.accent }
    ToolTip.visible: hovered && hint; ToolTip.text: hint; ToolTip.delay: 600
}
