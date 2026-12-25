import QtQuick
import QtQuick.Controls.Basic
Rectangle {
    id: panel
    required property Document document
    required property Viewport view
    property int tool: 0 // 0 korekta, 1 klon, 2 ton, 3 faktura, 4 gumka
    readonly property bool on: document.revision >= 0 ? document.retouchOn : true
    readonly property bool usesSource: tool === 0 || tool === 1 || tool === 3
    readonly property var hints: ["Zamaluj pryszcz, bliznę lub włos. Skóra uzupełni się z najbliższej okolicy.", "Kopiuje dokładnie to, co wskażesz. Najpierw przytrzymaj Alt i kliknij źródło.",
        "Wyrównuje plamy i przebarwienia. Pory zostają takie same.", "Przenosi same pory ze źródła. Kolor i jasność skóry się nie zmieniają.", "Przywraca oryginał tam, gdzie malujesz."]
    width: 328; color: Theme.panel
    component Head: Text { color: Theme.dim; font.pixelSize: 14; font.weight: Font.Medium; topPadding: 12; bottomPadding: 6 }
    component Hint: Text { width: 296; wrapMode: Text.WordWrap; color: Theme.dim; font.pixelSize: 13; lineHeight: 1.25 }
    component P: Param { width: 296; doc: panel.document }
    Histogram { x: 16; y: 14; doc: panel.document }
    Flickable {
        anchors { fill: parent; topMargin: 96 } contentHeight: col.height + 20; clip: true; boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
        Column {
            id: col
            x: 16; width: 296
            Text { text: ["Korekta skóry", "Klonowanie", "Ton skóry", "Faktura skóry", "Gumka"][panel.tool]; color: Theme.ink; font.pixelSize: 15; font.weight: Font.Medium; bottomPadding: 4 }
            Hint { text: panel.hints[panel.tool]; height: 56 }
            Row { spacing: 6
                Btn { objectName: "rtOn"; text: panel.on ? "Włączony" : "Wyłączony"; checked: panel.on; enabled: panel.document.ready; onClicked: panel.document.retouchOn = !panel.on }
                Btn { objectName: "rtClear"; text: "Wyczyść retusz"; enabled: panel.document.revision >= 0 && panel.document.retouchUsed; onClicked: panel.document.clearRetouch() } }
            Head { text: "Podgląd" }
            Seg { width: 296; prefix: "fsView"; model: ["Całość", "Ton", "Faktura"]; current: panel.view.fsView; onPicked: i => panel.view.fsView = i }
            Column { visible: panel.usesSource
                Head { text: "Źródło" }
                Seg { width: 296; prefix: "source"; model: ["Automatyczne", "Własne (Alt + klik)"]; current: panel.document.sourceMode > 0 ? 1 : 0; enabled: panel.tool !== 1; opacity: enabled ? 1 : 0.4; onPicked: i => i ? panel.document.askSource() : panel.document.clearSource() } }
            Head { text: "Separacja częstotliwości" }
            P { key: "R.strength"; label: "Siła retuszu tonu"; from: 0; to: 100 }
            P { key: "R.smooth"; label: "Wygładzenie tonu, % zdjęcia"; from: 0.1; to: 3; step: 0.05; decimals: 2 }
            P { key: "R.radius"; label: "Granica faktury, % zdjęcia"; from: 0.05; to: 0.5; step: 0.01; decimals: 2 }
            Head { text: "Maska tonu" }
            Seg { width: 296; prefix: "rtMaskView"; model: ["Ukryta", "Nakładka", "Sama maska"]; current: panel.view.maskView; onPicked: i => panel.view.maskView = i }
        }
    }
}
