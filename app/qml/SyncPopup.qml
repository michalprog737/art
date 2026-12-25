import QtQuick
import QtQuick.Controls.Basic
Popup {
    id: p
    objectName: "sync"
    required property Batch batch
    required property PhotoModel photos
    property string source      // zdjęcie, z którego bierzemy ustawienia
    property var picked: []     // zaznaczone, bez źródła
    property var all: []
    property int scope: 0
    property int groups: 31
    readonly property var targets: scope ? all : picked
    function start() { source = photos.currentPath(); picked = photos.selectedPaths().filter(x => x !== source); all = photos.visiblePaths().filter(x => x !== source); scope = 0; groups = batch.setting("syncGroups", 31); open() }
    anchors.centerIn: Overlay.overlay; modal: true; focus: true; padding: 24; width: 420
    background: Rectangle { color: "#292929"; radius: 16 }
    Overlay.modal: Rectangle { color: "#99000000" }
    contentItem: Column {
        spacing: 4
        Text { text: "Synchronizuj ustawienia"; color: Theme.ink; font.pixelSize: 20; font.weight: Font.DemiBold }
        Text { width: parent.width; elide: Text.ElideMiddle; text: "Ze zdjęcia " + p.source.replace(/^.*[\/\\]/, ""); color: Theme.dim; font.pixelSize: 14; bottomPadding: 8 }
        Seg { width: parent.width; prefix: "syncScope"; model: ["Na zaznaczone: " + p.picked.length, (p.photos.count < p.photos.total ? "Na widoczne: " : "Na cały folder: ") + p.all.length]; current: p.scope; onPicked: i => p.scope = i }
        Text { width: parent.width; visible: !p.targets.length; wrapMode: Text.WordWrap; topPadding: 6; text: "Zaznacz zdjęcia: Ctrl lub Shift + klik na pasku pod zdjęciem albo w karcie Przeglądaj."; color: Theme.dim; font.pixelSize: 13; lineHeight: 1.2 }
        Item { width: 1; height: 6 }
        Repeater { model: [[1, "Balans bieli"], [2, "Ekspozycja"], [4, "Kontrast, światła i cienie"], [8, "Jaskrawość i nasycenie"], [16, "Warstwy dopasowań"], [64, "Wstawiona grafika, np. logo"], [32, "Parametry separacji częstotliwości"]]
            Check { required property var modelData; objectName: "syncG" + modelData[0]; width: 372; text: modelData[1]; checked: p.groups & modelData[0]; onToggled: { p.groups ^= modelData[0]; checked = Qt.binding(() => !!(p.groups & modelData[0])) } } }
        Text { width: parent.width; wrapMode: Text.WordWrap; topPadding: 6; text: "Maski, retusz i dodge & burn zostają osobne dla każdego zdjęcia; z grafiką przechodzi tylko maska, która się z nią przesuwa. Warstwa, której maska zakrywa większość zdjęcia, przejdzie z czarną maską: zamaluj miejsce, w którym ma działać."; color: Theme.dim; font.pixelSize: 13; lineHeight: 1.2 }
        Item { width: 1; height: 10 }
        Item { width: parent.width; height: 34
            Btn { objectName: "syncUndo"; x: -12; visible: p.batch.canUndo; text: "Cofnij ostatnią"; onClicked: { p.close(); p.batch.undoSync() } }
            Row { anchors.right: parent.right; spacing: 8
                Btn { text: "Anuluj"; onClicked: p.close() }
                Btn { objectName: "syncGo"; text: "Synchronizuj"; primary: true; enabled: p.targets.length > 0 && p.groups > 0 && !p.batch.busy; onClicked: { p.batch.setSetting("syncGroups", p.groups); p.close(); p.batch.sync(p.source, p.targets, p.groups) } } } }
    }
}
