import QtQuick
import QtQuick.Controls.Basic
Popup {
    id: p
    objectName: "help"
    readonly property var sections: [
        ["Wszędzie", [["G", "Przeglądaj"], ["PgUp, PgDn", "Poprzednie, następne zdjęcie"], ["0–5", "Ocena zaznaczonych"], ["Ctrl+O", "Otwórz zdjęcie"], ["Ctrl+Shift+S", "Synchronizuj ustawienia"], ["Ctrl+E", "Eksportuj"], ["F11", "Pełny ekran"], ["F1", "Ten spis"]]],
        ["Zdjęcie", [["Ctrl+Z, Ctrl+Y", "Cofnij, ponów"], ["F", "Dopasuj do okna"], ["Z", "Powiększenie 100%"], ["Spacja + ruch", "Przesuń zdjęcie"], ["Shift + suwak", "Dokładna regulacja"], ["Ctrl+Tab", "Ukryj panele"], ["Ctrl / Shift + klik", "Zaznacz na pasku"]]],
        ["Pędzel", [["B, H", "Pędzel, przesuwanie"], ["[ i ]", "Rozmiar"], ["1–9, 0", "Krycie 10–90%, 100%"], ["\\", "Pokaż maskę"]]],
        ["Retuszuj", [["J, S, T, R, E", "Korekta, klon, ton, faktura, gumka"], ["Alt + klik", "Wskaż źródło"], ["V", "Całość, ton, faktura"]]],
        ["Dodge & burn", [["M", "Makro lub mikro"], ["X", "Rozjaśniaj lub przyciemniaj"], ["E", "Gumka"], ["V", "Podgląd pomocniczy"]]],
        ["Edycja", [["X", "Odsłaniaj lub zasłaniaj"], ["Ctrl+I", "Odwróć maskę"], ["Alt + klik maski", "Pokaż samą maskę"], ["Ctrl+J", "Powiel warstwę"], ["Delete", "Usuń warstwę"]]],
        ["Grafika", [["Ctrl+V", "Wklej ze schowka"], ["V", "Ustaw: przesuń, skaluj, obróć"], ["Strzałki", "Przesuń o 1 px, z Shift o 10 px"], ["Alt + klik", "Pobierz kolor pędzla"]]]]
    anchors.centerIn: Overlay.overlay; modal: true; focus: true; padding: 24; width: 860
    background: Rectangle { color: "#292929"; radius: 16 }
    Overlay.modal: Rectangle { color: "#99000000" }
    contentItem: Column {
        spacing: 12
        Item { width: parent.width; height: 34; Text { text: "Skróty klawiszowe"; color: Theme.ink; font.pixelSize: 20; font.weight: Font.DemiBold } Text { anchors.right: parent.right; y: 6; text: "Lico " + Qt.application.version; color: Theme.dim; font.pixelSize: 13 } }
        Row { spacing: 28
            component Sec: Column { required property var data1; width: 392; bottomPadding: 12; spacing: 5
                Text { text: data1[0]; color: Theme.dim; font.pixelSize: 14; font.weight: Font.Medium; bottomPadding: 2 }
                Repeater { model: data1[1]; Row { required property var modelData; Text { width: 138; text: modelData[0]; color: Theme.ink; font.pixelSize: 14; font.weight: Font.Medium } Text { width: 254; elide: Text.ElideRight; text: modelData[1]; color: "#c9c9c9"; font.pixelSize: 14 } } } }
            Column { Repeater { model: p.sections.slice(0, 3); Sec { required property var modelData; data1: modelData } } }
            Column { Repeater { model: p.sections.slice(3); Sec { required property var modelData; data1: modelData } } } }
    }
}
