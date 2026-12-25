import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Dialogs
Item {
    id: b
    required property PhotoModel photos
    signal openPhoto(int row)
    function focusGrid() { grid.forceActiveFocus() }
    function showCurrent() { if (photos.currentRow >= 0) grid.positionViewAtIndex(photos.currentRow, GridView.Contain) }
    FolderDialog { id: pick; title: "Wybierz folder ze zdjęciami"; onAccepted: b.photos.openUrl(selectedFolder) }
    FolderModel { id: tree }
    Connections { target: b.photos; function onFolderChanged() { const r = tree.reveal(b.photos.folder); if (r >= 0) Qt.callLater(() => folders.positionViewAtIndex(r, ListView.Contain)) } }
    Rectangle {
        id: side
        width: 250; height: parent.height; color: Theme.panel
        Btn { id: choose; x: 10; y: 14; width: parent.width - 20; text: "Wybierz folder"; primary: true; onClicked: pick.open() }
        ListView {
            id: folders
            objectName: "folders"
            anchors { fill: parent; topMargin: 60; leftMargin: 6; rightMargin: 6; bottomMargin: 8 } clip: true; model: tree; boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar { }
            delegate: Rectangle {
                id: f
                required property int index
                required property string name
                required property string path
                required property int depth
                required property bool expanded
                width: ListView.view.width; height: 32; radius: 8; color: path === b.photos.folder ? "#373737" : fh.hovered ? Theme.raised : "transparent"
                HoverHandler { id: fh }
                TapHandler { onTapped: b.photos.openFolder(f.path); onDoubleTapped: tree.toggle(f.index) }
                Text { id: arrow; x: 4 + f.depth * 14; width: 20; height: parent.height; text: "›"; rotation: f.expanded ? 90 : 0; color: Theme.dim; font.pixelSize: 18; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
                    Accessible.role: Accessible.Button; Accessible.name: (f.expanded ? "Zwiń " : "Rozwiń ") + f.name
                    TapHandler { gesturePolicy: TapHandler.ReleaseWithinBounds; onTapped: tree.toggle(f.index) } }
                Text { anchors { left: arrow.right; right: parent.right; rightMargin: 8; verticalCenter: parent.verticalCenter } text: f.name; elide: Text.ElideRight; font.pixelSize: 14; color: f.path === b.photos.folder ? Theme.ink : "#c4c4c4" }
            }
        }
    }
    Item {
        anchors { left: side.right; right: parent.right; top: parent.top; bottom: parent.bottom }
        Item {
            id: bar
            width: parent.width; height: 50
            Text { anchors { left: parent.left; leftMargin: 18; right: tools.left; rightMargin: 12; verticalCenter: parent.verticalCenter } elide: Text.ElideRight; color: Theme.dim; font.pixelSize: 14
                text: !b.photos.folder ? "" : b.photos.folderName + "   " + (b.photos.count === b.photos.total ? b.photos.total + " zdj." : b.photos.count + " z " + b.photos.total + " zdj.") + (b.photos.selected > 1 ? "   zaznaczone: " + b.photos.selected : "") }
            Row {
                id: tools
                anchors { right: parent.right; rightMargin: 18; verticalCenter: parent.verticalCenter } spacing: 8; visible: b.photos.total > 0
                Pick { width: 130; visible: b.photos.cameras.length > 1; model: ["Każdy aparat", ...b.photos.cameras]; currentIndex: b.photos.camera ? b.photos.cameras.indexOf(b.photos.camera) + 1 : 0; onActivated: i => { b.photos.camera = i ? b.photos.cameras[i - 1] : ""; b.focusGrid() } }
                Pick { objectName: "ratingFilter"; width: 128; model: ["Każda ocena", "★ i więcej", "★★ i więcej", "★★★ i więcej", "★★★★ i więcej", "★★★★★"]; currentIndex: b.photos.minRating; onActivated: i => { b.photos.minRating = i; b.focusGrid() } }
                Pick { width: 120; model: ["Wg nazwy", "Wg daty", "Wg oceny"]; currentIndex: b.photos.sorting; onActivated: i => { b.photos.sorting = i; b.focusGrid() } }
                Slider { id: size; width: 90; height: 34; from: 140; to: 340; value: 200; Accessible.name: "Wielkość miniatur"
                    background: Rectangle { y: 16; width: size.width; height: 3; radius: 2; color: Theme.line } handle: Rectangle { x: size.visualPosition * (size.width - 13); y: 11; width: 13; height: 13; radius: 7; color: "#f4f4f4" } }
            }
        }
        GridView {
            id: grid
            objectName: "grid"
            anchors { top: bar.bottom; bottom: parent.bottom; left: parent.left; right: parent.right; leftMargin: 12; rightMargin: 6 } clip: true; focus: true; reuseItems: true; cacheBuffer: 600; boundsBehavior: Flickable.StopAtBounds; keyNavigationEnabled: false
            model: b.photos
            readonly property int cols: Math.max(1, Math.floor((width - 12) / size.value))
            cellWidth: Math.floor((width - 12) / cols); cellHeight: Math.round(cellWidth * 0.8) + 44
            ScrollBar.vertical: ScrollBar { }
            Keys.onPressed: e => {
                const d = { [Qt.Key_Left]: -1, [Qt.Key_Right]: 1, [Qt.Key_Up]: -cols, [Qt.Key_Down]: cols }[e.key]
                if (d) { b.photos.step(d, !!(e.modifiers & Qt.ShiftModifier)); b.showCurrent(); e.accepted = true }
                else if ((e.key === Qt.Key_Return || e.key === Qt.Key_Enter) && b.photos.currentRow >= 0) { b.openPhoto(b.photos.currentRow); e.accepted = true }
            }
            delegate: Item {
                id: c
                required property int index
                required property string name
                required property string camera
                required property int rating
                required property bool edited
                required property string thumb
                required property bool isSelected
                width: grid.cellWidth; height: grid.cellHeight
                Accessible.role: Accessible.ListItem; Accessible.name: name; Accessible.selected: isSelected
                Rectangle {
                    anchors { fill: parent; margins: 5 } radius: 10; color: c.isSelected ? "#3a3a3a" : ch.hovered ? "#292929" : Theme.panel; border.width: c.index === b.photos.currentRow ? 2 : 0; border.color: Theme.accent
                    HoverHandler { id: ch }
                    MouseArea { anchors.fill: parent; onPressed: m => { grid.forceActiveFocus(); b.photos.click(c.index, m.modifiers) } onDoubleClicked: m => { if (!(m.modifiers & (Qt.ControlModifier | Qt.ShiftModifier))) b.openPhoto(c.index) } }
                    Image { id: im; objectName: "thumb" + c.index; anchors { fill: parent; margins: 9; bottomMargin: 41 } source: c.thumb; fillMode: Image.PreserveAspectFit; asynchronous: true; retainWhileLoading: true; mipmap: true }
                    Text { anchors.centerIn: im; visible: im.status === Image.Error; text: "Nie można odczytać"; color: Theme.dim; font.pixelSize: 13 }
                    Text { id: nm; anchors { left: parent.left; leftMargin: 10; right: st.left; rightMargin: 6; bottom: parent.bottom; bottomMargin: 11 } text: c.name; elide: Text.ElideMiddle; color: Theme.ink; font.pixelSize: 13 }
                    Rectangle { visible: c.edited; width: 8; height: 8; radius: 4; color: Theme.accent; anchors { right: im.right; top: im.top; margins: 4 } border.color: "#80000000"; HoverHandler { id: eh } ToolTip.visible: eh.hovered; ToolTip.text: "Ma zmienione ustawienia" }
                    Stars { id: st; anchors { right: parent.right; rightMargin: 7; bottom: parent.bottom; bottomMargin: 7 } value: c.rating; quiet: !ch.hovered; onRated: n => b.photos.rateRow(c.index, n) }
                }
            }
        }
        Column {
            anchors.centerIn: grid; spacing: 14; visible: b.photos.count === 0
            Text { anchors.horizontalCenter: parent.horizontalCenter; color: Theme.ink; font.pixelSize: 20; text: !b.photos.folder ? "Wybierz folder ze zdjęciami" : b.photos.total ? "Żadne zdjęcie nie pasuje do filtra" : "W tym folderze nie ma plików RAW" }
            Btn { anchors.horizontalCenter: parent.horizontalCenter; visible: b.photos.total > 0; text: "Wyczyść filtr"; onClicked: { b.photos.camera = ""; b.photos.minRating = 0 } }
        }
    }
}
