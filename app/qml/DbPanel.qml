import QtQuick
import QtQuick.Controls.Basic
Rectangle {
    id: panel
    required property Document document
    required property Viewport view
    property int level: 0 // 0 makro, 1 mikro
    property int tool: 0  // 0 rozjaśnianie, 1 przyciemnianie, 2 gumka
    property int shown: 0 // krzywa na ekranie: ostatnio używana
    onToolChanged: if (tool < 2) shown = tool
    readonly property int slot: level * 2 + shown
    readonly property bool on: document.revision >= 0 ? document.dbOn(level) : true
    width: 328; color: Theme.panel
    component Head: Text { color: Theme.dim; font.pixelSize: 14; font.weight: Font.Medium; topPadding: 12; bottomPadding: 6 }
    component P: Param { width: 296; doc: panel.document }
    Histogram { x: 16; y: 14; doc: panel.document }
    Flickable {
        anchors { fill: parent; topMargin: 96 } contentHeight: col.height + 20; clip: true; boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
        Column {
            id: col
            x: 16; width: 296
            Seg { width: 296; prefix: "level"; model: ["Makro: bryła", "Mikro: skóra"]; current: panel.level; onPicked: i => panel.level = i }
            Text { width: 296; topPadding: 10; bottomPadding: 6; wrapMode: Text.WordWrap; color: Theme.dim; font.pixelSize: 13; lineHeight: 1.25
                text: panel.level ? "Wyrównuje drobne plamy i cienie. Nie przesuwa świateł i cieni twarzy." : "Modeluje kształt twarzy szerokim pędzlem. Nie zmienia kontrastu faktury skóry." }
            Row { spacing: 6
                Btn { objectName: "dbOn"; text: panel.on ? "Włączone" : "Wyłączone"; checked: panel.on; enabled: panel.document.ready; onClicked: panel.document.setDbOn(panel.level, !panel.on) }
                Btn { objectName: "dbClear"; text: "Wyczyść poziom"; enabled: panel.document.revision >= 0 && (panel.document.dbHasMask(panel.level * 2) || panel.document.dbHasMask(panel.level * 2 + 1)); onClicked: panel.document.clearDb(panel.level) } }
            Head { text: "Podgląd pomocniczy" }
            Seg { width: 296; prefix: "helper"; model: ["Kolor", "Kontrast", "Bryła"]; current: panel.view.helper; onPicked: i => panel.view.helper = i }
            Head { text: "Siła" }
            P { key: "D." + (panel.level * 2); label: "Rozjaśnianie"; from: 0; to: 200 }
            P { key: "D." + (panel.level * 2 + 1); label: "Przyciemnianie"; from: 0; to: 200 }
            P { visible: panel.level === 1; key: "D.protect"; label: "Ochrona bryły"; from: 0; to: 100 }
            P { key: "D.split"; label: "Granica makro / mikro, % zdjęcia"; from: 0.8; to: 8; step: 0.1; decimals: 1 }
            Item { width: 296; height: 40
                Text { height: 40; text: "Krzywa: " + (panel.shown ? "przyciemnianie" : "rozjaśnianie"); color: Theme.dim; font.pixelSize: 14; font.weight: Font.Medium; verticalAlignment: Text.AlignVCenter }
                Btn { anchors { right: parent.right; verticalCenter: parent.verticalCenter } text: "Zeruj"; onClicked: panel.document.resetDbCurve(panel.slot) } }
            CurveEditor { width: 296; doc: panel.document; channel: 10 + panel.slot }
            Head { text: "Maska: " + (panel.shown ? "przyciemnianie" : "rozjaśnianie") }
            Seg { width: 296; prefix: "dbMaskView"; model: ["Ukryta", "Nakładka", "Sama maska"]; current: panel.view.maskView; onPicked: i => panel.view.maskView = i }
        }
    }
}
