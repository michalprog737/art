import QtQuick
import QtQuick.Controls.Basic
ComboBox {
    id: c
    implicitHeight: 34; implicitWidth: 200; font.pixelSize: 14
    contentItem: Text { leftPadding: 10; text: c.displayText; color: Theme.ink; font: c.font; verticalAlignment: Text.AlignVCenter }
    indicator: Text { x: c.width - 22; height: c.height; text: "›"; rotation: 90; color: Theme.dim; font.pixelSize: 17; verticalAlignment: Text.AlignVCenter }
    background: Rectangle { radius: 8; color: "#3a3a3a"; border.width: c.visualFocus ? 2 : 0; border.color: Theme.accent }
    delegate: ItemDelegate { id: d; required property int index; required property string modelData; width: c.width; height: 34; highlighted: c.highlightedIndex === index
        contentItem: Text { text: d.modelData; color: Theme.ink; font: c.font; verticalAlignment: Text.AlignVCenter } background: Rectangle { color: d.highlighted ? "#505050" : "transparent"; radius: 6 } }
    popup: Popup { y: c.height + 2; width: c.width; implicitHeight: contentItem.implicitHeight + 8; padding: 4
        contentItem: ListView { clip: true; implicitHeight: contentHeight; model: c.popup.visible ? c.delegateModel : null } background: Rectangle { color: "#3a3a3a"; radius: 8 } }
}
