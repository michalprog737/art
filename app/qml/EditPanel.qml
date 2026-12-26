import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Dialogs
import QtQuick.Layouts
Rectangle {
    id: panel
    required property Document document
    required property Viewport view
    property int channel: 0
    property int group: 0
    readonly property var groups: ["Czerwienie", "Żółcie", "Zielenie", "Cyjany", "Niebieskie", "Magenty", "Biele", "Neutralne", "Czernie"]
    readonly property var groupColors: ["#c9453e", "#c9ab3a", "#4c9a50", "#3f9da6", "#4366b8", "#a94c95", "#e8e8e8", "#8a8a8a", "#111111"]
    signal layerAdded(int type)
    signal askPicture()
    signal blankAdded()
    signal maskActivated()
    signal pictureActivated()
    signal kept()
    property bool onMask: false    // pędzel maluje po masce wybranej warstwy
    property bool onPicture: false // ustawiana albo malowana jest sama grafika
    property real layersHeight: 0  // 0: dobierana sama
    readonly property real rowHeight: 34
    width: 320; color: Theme.panel
    component Head: Text { color: Theme.dim; font.pixelSize: 12; font.weight: Font.Medium; topPadding: 8; bottomPadding: 3 }
    component P: Param { width: 296; doc: panel.document }
    Flickable {
        id: props
        objectName: "props"
        anchors { left: parent.left; right: parent.right; top: parent.top; bottom: stack.top; } contentHeight: col.height + 8; clip: true; boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
        Column {
            id: col
            x: 12; width: 296; visible: panel.document.layerType >= 0
            Text { width: 296; height: 24; text: panel.document.layerName; elide: Text.ElideRight; color: Theme.ink; font.pixelSize: 13; font.weight: Font.DemiBold; verticalAlignment: Text.AlignVCenter }
            Row { spacing: 10
                Pick { id: mode; objectName: "mode"; width: 126; height: 26; model: panel.document.modeNames; currentIndex: panel.document.layerMode; onActivated: i => { panel.document.setLayerMode(i); currentIndex = Qt.binding(() => panel.document.layerMode); panel.view.forceActiveFocus() } }
                P { width: 160; labelWidth: 46; key: "L.op"; label: "Krycie"; from: 0; to: 100 } }
            Check { objectName: "clip"; width: 296; visible: panel.document.canClip; text: "Tylko na grafikę poniżej"; checked: panel.document.clip; onToggled: { panel.document.clip = !panel.document.clip; checked = Qt.binding(() => panel.document.clip) } }
            Loader { width: 296; sourceComponent: panel.document.layerType < 0 ? null : [curves, levels, bw, sel, fill, picture][panel.document.layerType] }
        }
        Text { x: 12; y: 8; width: 296; visible: panel.document.ready && panel.document.layerType < 0; wrapMode: Text.WordWrap; color: Theme.dim; font.pixelSize: 13; lineHeight: 1.2; text: "Dodaj pierwszą warstwę przyciskiem + poniżej." }
    }
    Component { id: curves
        Column { spacing: 5; topPadding: 4
            Seg { width: 296; prefix: "ch"; model: ["RGB", "R", "G", "B"]; current: panel.channel; onPicked: i => panel.channel = i }
            CurveEditor { width: 296; height: Math.max(130, Math.min(296, props.height - 138 - (panel.document.canClip ? 26 : 0))); doc: panel.document; channel: panel.channel }
            Text { width: 296; text: "Kliknij, aby dodać punkt. Dwuklik usuwa punkt."; color: Theme.dim; font.pixelSize: 12 } } }
    Component { id: levels
        Column { topPadding: 4
            Seg { width: 296; prefix: "ch"; model: ["RGB", "R", "G", "B"]; current: panel.channel; onPicked: i => panel.channel = i }
            Head { text: "Wejście" }
            P { key: "L." + (panel.channel * 5); label: "Czerń"; from: 0; to: 253 }
            P { key: "L." + (panel.channel * 5 + 1); label: "Gamma"; from: 0.1; to: 4; step: 0.01; decimals: 2 }
            P { key: "L." + (panel.channel * 5 + 2); label: "Biel"; from: 2; to: 255 }
            Head { text: "Wyjście" }
            P { key: "L." + (panel.channel * 5 + 3); label: "Czerń"; from: 0; to: 255 }
            P { key: "L." + (panel.channel * 5 + 4); label: "Biel"; from: 0; to: 255 } } }
    Component { id: bw
        Column {
            Head { text: "Jasność kolorów" }
            Repeater { model: panel.groups.slice(0, 6); P { required property int index; required property string modelData; key: "L." + index; label: modelData; from: -200; to: 300 } }
            Head { text: "Zabarwienie" }
            P { key: "L.7"; label: "Siła"; from: 0; to: 100 }
            P { key: "L.6"; label: "Odcień"; from: 0; to: 360 } } }
    Component { id: sel
        Column {
            Row { topPadding: 8; spacing: 6
                Repeater { model: 9
                    Rectangle { id: sw; required property int index; objectName: "group" + index; width: 27; height: 22; radius: 6; color: panel.groupColors[index]; border.width: index === panel.group ? 2 : 1; border.color: index === panel.group ? Theme.accent : "#555555"
                        Accessible.role: Accessible.RadioButton; Accessible.name: panel.groups[index]; TapHandler { onTapped: panel.group = sw.index } HoverHandler { id: sh } ToolTip.visible: sh.hovered; ToolTip.text: panel.groups[index]; ToolTip.delay: 500 } } }
            Head { text: panel.groups[panel.group] }
            Repeater { model: ["Cyjan", "Magenta", "Żółty", "Czarny"]; P { required property int index; required property string modelData; key: "L." + (panel.group * 4 + index); label: modelData } }
            Seg { width: 296; prefix: "rel"; model: ["Względnie", "Bezwzględnie"]; current: panel.document.revision >= 0 ? panel.document.param("L.36") : 0; onPicked: i => { panel.document.setParam("L.36", i); panel.document.commit() } } } }
    Component { id: fill
        Column { topPadding: 8; spacing: 10
            Row { spacing: 10
                Rectangle { width: 28; height: 28; radius: 7; color: panel.document.revision >= 0 ? panel.document.layerColor() : "black"; border.color: "#666666"; TapHandler { onTapped: { cd.selectedColor = panel.document.layerColor(); cd.open() } } }
                Btn { text: "Zmień kolor"; onClicked: { cd.selectedColor = panel.document.layerColor(); cd.open() } } }
            Text { width: 296; wrapMode: Text.WordWrap; text: "Nowa warstwa koloru ma czarną maskę: maluj po zdjęciu pędzlem, aby nałożyć kolor."; color: Theme.dim; font.pixelSize: 12 } } }
    Component { id: picture
        Column {
            P { key: "L.2"; label: "Rozmiar (%)"; from: 1; to: Math.max(200, value); step: 0.1; decimals: 1 }
            P { key: "L.3"; label: "Obrót"; from: -180; to: 180; step: 0.1; decimals: 1 }
            Item { width: 1; height: 4 }
            Row { spacing: 6
                Btn { objectName: "picFit"; text: "Dopasuj"; onClicked: panel.document.fitPicture(false) }
                Btn { objectName: "picCover"; text: "Wypełnij"; onClicked: panel.document.fitPicture(true) }
                IconBtn { objectName: "picFlipH"; glyph: "flipH"; hint: "Odbij w poziomie"; onClicked: panel.document.flipPicture(false) }
                IconBtn { objectName: "picFlipV"; glyph: "flipV"; hint: "Odbij w pionie"; onClicked: panel.document.flipPicture(true) } } } }
    ColorDialog { id: cd; title: "Kolor warstwy"; onAccepted: panel.document.setLayerColor(selectedColor) }
    Item { // warstwy: wysokość z uchwytu, a dopóki nikt go nie ruszył, dobiera się sama
        id: stack
        readonly property real most: panel.height - 90
        width: parent.width; height: Math.max(84, Math.min(most, panel.layersHeight > 0 ? panel.layersHeight : Math.min(panel.height * 0.6, 46 + Math.max(2, Math.min(list.count, 7)) * panel.rowHeight))); anchors.bottom: parent.bottom
        Grip { id: grip; objectName: "layersGrip"; width: parent.width; size: stack.height; onResized: h => panel.layersHeight = Math.max(84, Math.min(stack.most, h)); onFinished: panel.kept(); onRestored: { panel.layersHeight = 0; panel.kept() } }
        Text { x: 12; y: 9; height: 28; text: "Warstwy"; color: Theme.ink; font.pixelSize: 13; font.weight: Font.DemiBold; verticalAlignment: Text.AlignVCenter }
        Row { id: add; anchors { right: parent.right; rightMargin: 8 } y: 9; enabled: panel.document.ready
            IconBtn { objectName: "historyBtn"; glyph: "history"; hint: "Historia zmian"; onClicked: hist.open() }
            IconBtn { objectName: "dupLayer"; glyph: "dup"; hint: "Powiel warstwę (Ctrl+J)"; enabled: panel.document.layerType >= 0; onClicked: panel.document.duplicateLayer() }
            IconBtn { objectName: "delLayer"; glyph: "del"; hint: "Usuń warstwę (Delete)"; enabled: panel.document.layerType >= 0; onClicked: panel.document.removeLayer() }
            IconBtn { objectName: "addLayer"; glyph: "plus"; hint: "Dodaj warstwę"; onClicked: menu.open() } }
        Popup { id: menu; x: parent.width - width - 12; y: -height + 4; width: 260; padding: 5; background: Rectangle { color: "#3a3a3a"; radius: 10 }
            contentItem: Column { Repeater { model: panel.document.typeNames.slice(0, 5).concat(["Grafika z pliku…", "Grafika ze schowka", "Pusta warstwa do malowania"])
                ItemDelegate { id: mi; required property int index; required property string modelData; objectName: "add" + index; width: 250; height: 30
                    onClicked: { menu.close(); panel.view.forceActiveFocus(); if (index < 5) { panel.document.addLayer(index); panel.layerAdded(index) } else if (index === 5) panel.askPicture(); else if (index === 6) panel.document.pastePicture(); else { panel.document.addBlank(); panel.blankAdded() } }
                    contentItem: Row { spacing: 10; Icon { name: ["t0", "t1", "t2", "t3", "t4", "t5", "paste", "brush"][mi.index]; color: "#cccccc"; anchors.verticalCenter: parent.verticalCenter } Text { text: mi.modelData; color: Theme.ink; font.pixelSize: 13; anchors.verticalCenter: parent.verticalCenter } }
                    background: Rectangle { color: mi.hovered || mi.visualFocus ? "#505050" : "transparent"; radius: 7 } } } } }
        Popup { id: hist; objectName: "historyPopup"; x: parent.width - width - 12; y: -height + 4; width: 260; padding: 5; background: Rectangle { color: "#3a3a3a"; radius: 10 }
            onOpened: hl.positionViewAtIndex(panel.document.historyPos, ListView.Contain)
            contentItem: ListView { id: hl; implicitHeight: Math.min(contentHeight, 360); clip: true; model: panel.document.history; boundsBehavior: Flickable.StopAtBounds; ScrollBar.vertical: ScrollBar { }
                delegate: ItemDelegate { id: hd; required property int index; required property string modelData; objectName: "step" + index; width: 250; height: 28; onClicked: panel.document.jump(index)
                    contentItem: Text { text: hd.modelData; elide: Text.ElideRight; color: hd.index > panel.document.historyPos ? "#8a8a8a" : Theme.ink; font.pixelSize: 13; verticalAlignment: Text.AlignVCenter }
                    background: Rectangle { color: hd.index === panel.document.historyPos ? "#565656" : hd.hovered ? "#474747" : "transparent"; radius: 6 } } } }
        ListView {
            id: list
            objectName: "layerList"
            anchors { fill: parent; topMargin: 39; bottomMargin: 6; leftMargin: 6; rightMargin: 6 } clip: true; model: panel.document.layers; interactive: false; boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar { policy: list.contentHeight > list.height + 1 ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff }
            WheelHandler { onWheel: e => list.contentY = Math.max(0, Math.min(Math.max(0, list.contentHeight - list.height), list.contentY - e.angleDelta.y / 2)) }
            moveDisplaced: Transition { NumberAnimation { properties: "y"; duration: 120 } }
            delegate: Rectangle {
                id: row
                required property int index
                required property string layerId
                required property string name
                required property int type
                required property bool on
                required property double op
                required property string maskThumb
                required property string picThumb
                required property bool clipped
                property bool renaming: false
                objectName: "layer" + index
                width: list.width; height: panel.rowHeight; radius: 7; color: layerId === panel.document.activeLayer ? "#3d3d3d" : rh.hovered ? Theme.raised : "transparent"
                Accessible.role: Accessible.ListItem; Accessible.name: name
                HoverHandler { id: rh }
                MouseArea { // wybór i przeciąganie w pionie
                    anchors.fill: parent; preventStealing: true; property real y0; property bool moved
                    onPressed: m => { panel.document.activeLayer = row.layerId; y0 = m.y; moved = false; panel.view.forceActiveFocus() }
                    onPositionChanged: m => { if (!moved && Math.abs(m.y - y0) < 10) return; moved = true; const t = Math.max(0, Math.min(list.count - 1, Math.floor(mapToItem(list.contentItem, 0, m.y).y / panel.rowHeight))); if (t !== row.index) panel.document.moveLayer(row.index, t) }
                    onReleased: if (moved) panel.document.commit()
                    onDoubleClicked: { row.renaming = true; ti.forceActiveFocus(); ti.selectAll() }
                }
                readonly property bool active: layerId === panel.document.activeLayer
                IconBtn { id: eye; objectName: "eye" + row.index; x: 3; width: 26; height: 26; anchors.verticalCenter: parent.verticalCenter; glyph: row.on ? "eye" : "no"; hint: row.on ? "Ukryj warstwę" : "Pokaż warstwę"; onClicked: panel.document.toggleLayer(row.index) }
                Icon { visible: row.clipped; x: 30; width: 14; height: 14; anchors.verticalCenter: parent.verticalCenter; name: "clip"; Accessible.name: "Tylko na grafikę poniżej" }
                Item { id: ic; x: row.clipped ? 46 : 32; width: 32; height: 26; anchors.verticalCenter: parent.verticalCenter; opacity: row.on ? 1 : 0.4
                    Rectangle { visible: row.picThumb; anchors.fill: parent; color: "transparent"; border.width: row.active && panel.onPicture ? 2 : 0; border.color: Theme.accent }
                    Image { visible: row.picThumb; anchors { fill: parent; margins: 3 } fillMode: Image.PreserveAspectFit; source: row.picThumb; retainWhileLoading: true }
                    Icon { visible: !row.picThumb; anchors.centerIn: parent; width: 18; height: 18; name: "t" + row.type }
                    TapHandler { enabled: row.picThumb; gesturePolicy: TapHandler.ReleaseWithinBounds; onTapped: { panel.document.activeLayer = row.layerId; panel.pictureActivated() } } }
                Rectangle { // maska: ramka = pędzel maluje po niej; klik wybiera ją, Alt + klik pokazuje samą maskę
                    id: th
                    objectName: "mask" + row.index
                    anchors { left: ic.right; leftMargin: 4; verticalCenter: parent.verticalCenter } width: Math.max(16, mt.paintedWidth + 4); height: 26; color: "transparent"; border.width: row.active && panel.onMask ? 2 : 1; border.color: row.active && panel.onMask ? Theme.accent : "#666666"; opacity: row.on ? 1 : 0.4
                    Accessible.role: Accessible.Button; Accessible.name: "Maska: " + row.name
                    Image { id: mt; anchors.centerIn: parent; height: 22; width: 34; fillMode: Image.PreserveAspectFit; source: row.maskThumb; retainWhileLoading: true }
                    HoverHandler { id: mh } ToolTip.visible: mh.hovered; ToolTip.delay: 800; ToolTip.text: "Maska warstwy. Alt + klik pokazuje samą maskę"
                    MouseArea { anchors.fill: parent; onClicked: m => { panel.document.activeLayer = row.layerId; panel.view.forceActiveFocus(); if (m.modifiers & Qt.AltModifier) panel.view.maskView = panel.view.maskView === 2 ? 0 : 2; else panel.maskActivated() } } }
                TextInput { id: ti; anchors { left: ic.right; leftMargin: 50; right: opt.left; rightMargin: 4; verticalCenter: parent.verticalCenter } clip: true; readOnly: !row.renaming; enabled: row.renaming; text: row.name; color: row.on ? Theme.ink : "#777777"; font.pixelSize: 13; selectByMouse: true; selectionColor: Theme.accent; selectedTextColor: "#111111"
                    onEditingFinished: { if (!row.renaming) return; row.renaming = false; panel.document.renameLayer(row.index, text); text = Qt.binding(() => row.name); panel.view.forceActiveFocus() } }
                Text { id: opt; anchors { right: parent.right; rightMargin: 8; verticalCenter: parent.verticalCenter } text: row.op < 100 ? Math.round(row.op) + "%" : ""; color: Theme.dim; font.pixelSize: 12 }
            }
        }
    }
}
