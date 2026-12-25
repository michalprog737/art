import QtQuick
Row {
    id: r
    property int value: 0
    property bool quiet: false // pokazuj tylko ustawioną ocenę
    signal rated(int stars)
    Repeater {
        model: 5
        Text {
            id: s
            required property int index
            width: 17; height: 24; text: "★"; font.pixelSize: 15; verticalAlignment: Text.AlignVCenter; horizontalAlignment: Text.AlignHCenter
            color: index < r.value ? Theme.ink : "#5a5a5a"; opacity: index < r.value || !r.quiet ? 1 : 0
            Accessible.role: Accessible.Button; Accessible.name: "Ocena " + (index + 1)
            TapHandler { gesturePolicy: TapHandler.WithinBounds; onTapped: r.rated(s.index + 1) }
        }
    }
}
