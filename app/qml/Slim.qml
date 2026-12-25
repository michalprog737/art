import QtQuick
import QtQuick.Controls.Basic
Slider { // cienki suwak bez opisu
    id: s
    implicitWidth: 90; implicitHeight: 34; padding: 0
    background: Rectangle { y: (s.height - 3) / 2; width: s.width; height: 3; radius: 2; color: Theme.line }
    handle: Rectangle { x: s.visualPosition * (s.width - 13); y: (s.height - 13) / 2; width: 13; height: 13; radius: 7; color: "#f4f4f4"; border.width: s.visualFocus ? 2 : 0; border.color: Theme.accent }
}
