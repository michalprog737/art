import QtQuick
import QtQuick.Controls.Basic
CheckBox {
    id: c
    property int bit: 0
    implicitHeight: 26; padding: 0; spacing: 8; opacity: enabled ? 1 : 0.4
    indicator: Rectangle { width: 16; height: 16; radius: 4; y: (c.height - height) / 2; color: c.checked ? Theme.ink : "transparent"; border.width: c.visualFocus ? 2 : 1; border.color: c.visualFocus ? Theme.accent : c.checked ? Theme.ink : "#777777"
        Icon { anchors.centerIn: parent; width: 13; height: 13; name: "ok"; color: "#161616"; visible: c.checked } }
    contentItem: Text { leftPadding: 24; text: c.text; color: Theme.ink; font.pixelSize: 13; verticalAlignment: Text.AlignVCenter; elide: Text.ElideRight }
}
