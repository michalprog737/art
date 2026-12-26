import QtQuick
import QtQuick.Controls.Basic
Button {
    id: b
    property bool primary: false
    implicitHeight: 28; leftPadding: 10; rightPadding: 10; opacity: enabled ? 1 : 0.35
    contentItem: Text { text: b.text; font.pixelSize: 13; font.weight: b.primary ? Font.Medium : Font.Normal; color: b.primary ? "#161616" : b.hovered || b.checked ? Theme.ink : Theme.dim; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
    background: Rectangle { radius: 7; color: b.primary ? Theme.ink : b.hovered || b.checked ? Theme.raised : "transparent"; border.width: b.visualFocus ? 2 : 0; border.color: Theme.accent }
}
