import QtQuick
import QtQuick.Controls.Basic
CheckBox {
    id: c
    property int bit: 0
    implicitHeight: 30; padding: 0; spacing: 10; opacity: enabled ? 1 : 0.4
    indicator: Rectangle { width: 18; height: 18; radius: 5; y: (c.height - height) / 2; color: c.checked ? Theme.ink : "transparent"; border.width: c.visualFocus ? 2 : 1; border.color: c.visualFocus ? Theme.accent : c.checked ? Theme.ink : "#777777"
        Icon { anchors.centerIn: parent; width: 14; height: 14; name: "ok"; color: "#161616"; visible: c.checked } }
    contentItem: Text { leftPadding: 28; text: c.text; color: Theme.ink; font.pixelSize: 14; verticalAlignment: Text.AlignVCenter; elide: Text.ElideRight }
}
