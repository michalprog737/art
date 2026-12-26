import QtQuick
Item { // granica dwóch części panelu: przeciągnij w pionie, dwuklik przywraca wysokość
    id: g
    property real size          // obecna wysokość zmienianej części
    property bool above: false  // zmieniana część leży nad uchwytem
    signal resized(real size)
    signal finished()
    signal restored()
    height: 9
    Rectangle { y: 4; width: parent.width; height: 1; color: ma.containsMouse || ma.pressed ? Theme.accent : "#363636" }
    Rectangle { anchors.centerIn: parent; width: 28; height: 3; radius: 2; color: ma.containsMouse || ma.pressed ? Theme.accent : "#5c5c5c" }
    Accessible.role: Accessible.Splitter; Accessible.name: "Zmień wysokość"
    MouseArea {
        id: ma
        property real y0
        property real s0
        anchors { fill: parent; topMargin: -2; bottomMargin: -2 } hoverEnabled: true; preventStealing: true; cursorShape: Qt.SplitVCursor
        onPressed: m => { y0 = mapToItem(null, 0, m.y).y; s0 = g.size }
        onPositionChanged: m => { if (pressed) g.resized(s0 + (mapToItem(null, 0, m.y).y - y0) * (g.above ? 1 : -1)) }
        onReleased: g.finished()
        onDoubleClicked: g.restored()
    }
}
