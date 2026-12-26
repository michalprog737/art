import QtQuick
Row { // przełącznik kilku opcji
    id: s
    property var model: []
    property int current: 0
    property string prefix
    signal picked(int i)
    height: 26; spacing: 2
    Repeater { model: s.model
        Rectangle { id: r; required property int index; required property string modelData; objectName: s.prefix + index; width: (s.width - 2 * (s.model.length - 1)) / s.model.length; height: s.height; radius: 6; color: index === s.current ? "#4a4a4a" : h.hovered ? Theme.raised : "transparent"
            Accessible.role: Accessible.RadioButton; Accessible.name: modelData; Accessible.checked: index === s.current
            Text { anchors.centerIn: parent; text: r.modelData; font.pixelSize: 12; color: r.index === s.current ? Theme.ink : Theme.dim }
            HoverHandler { id: h } TapHandler { gesturePolicy: TapHandler.ReleaseWithinBounds; onTapped: s.picked(r.index) } } }
}
