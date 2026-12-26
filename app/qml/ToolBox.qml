import QtQuick
import QtQuick.Controls.Basic
Item { // narzędzia na zdjęciu i maska w jednym miejscu: same ikony, pod nimi pędzel
    id: b
    required property Viewport view
    required property Document doc
    property string mode           // edit, db, retouch
    property bool painting: false
    property int dbTool: -1        // 0..2: dodge & burn
    property int rtTool: -1        // 0..4: retusz
    property bool placing: false   // grafika: ustawianie zamiast pędzla
    property int picTool: -1       // -1 maska, 20 malowanie grafiki, 21 zmazywanie
    readonly property bool edit: mode === "edit"
    readonly property bool pic: edit && doc.layerType === 5 // wybrana warstwa to grafika
    readonly property bool some: doc.ready && doc.layerType >= 0
    signal inkClicked()
    signal dbPicked(int tool)
    signal rtPicked(int tool)
    readonly property var rtNames: ["Korekta skóry", "Klonowanie", "Ton skóry", "Faktura skóry", "Gumka"]
    readonly property var dbNames: ["Rozjaśnianie", "Przyciemnianie", "Gumka"]
    readonly property string toolName: !painting ? pic && placing ? "Ustawianie grafiki" : "Przesuwanie zdjęcia" : mode === "db" ? dbNames[dbTool] || "" : mode === "retouch" ? rtNames[rtTool] || "" : !some ? "" : pic && picTool === 20 ? "Malowanie grafiki" : pic && picTool === 21 ? "Zmazywanie grafiki" : view.brushHide ? "Zasłanianie" : "Odsłanianie"
    function mask(hide) { picTool = -1; painting = true; view.brushHide = hide }
    height: col.height + 6
    component Tool: IconBtn { width: 28; height: 26 }
    component Gap: Item { width: 9; height: 26; Rectangle { x: 4; y: 5; width: 1; height: 16; color: Theme.line } }
    component Val: Item {
        id: v
        property string label
        property string prop
        property real from: 0; property real to: 1; property bool percent: true; property bool curveScale: false
        width: 142; height: 32; opacity: enabled ? 1 : 0.35
        readonly property real now: b.view[prop]
        Text { y: 1; text: v.label; color: Theme.dim; font.pixelSize: 12 }
        Text { y: 1; anchors.right: parent.right; text: v.percent ? (v.now < 0.0995 ? (v.now * 100).toFixed(1).replace(".0", "") : Math.round(v.now * 100)) + "%" : Math.round(v.now) + " px"; color: Theme.ink; font.pixelSize: 12 }
        Slide { objectName: v.prop; y: 15; width: parent.width; height: 16; focusPolicy: Qt.NoFocus; filled: false; Accessible.name: v.label
            from: v.curveScale ? Math.log(v.from) : v.from; to: v.curveScale ? Math.log(v.to) : v.to; value: v.curveScale ? Math.log(v.now) : v.now
            onSlid: q => b.view[v.prop] = v.curveScale ? Math.exp(q) : q }
    }
    Column {
        id: col
        x: 12; width: 296; spacing: 3
        Item { width: 296; height: 20
            Text { height: 20; verticalAlignment: Text.AlignVCenter; text: b.pic ? "Maska i grafika" : b.edit ? "Maska" : b.mode === "db" ? "Dodge & burn" : "Retusz"; color: Theme.ink; font.pixelSize: 13; font.weight: Font.DemiBold }
            Text { objectName: "toolName"; anchors.right: parent.right; height: 20; verticalAlignment: Text.AlignVCenter; text: b.toolName; color: Theme.dim; font.pixelSize: 12 } }
        Flow { // przy grafice ikony maski schodzą do drugiego rzędu
            width: 296; spacing: 0
            Row {
                Tool { objectName: "toolHand"; glyph: "hand"; hint: "Przesuwaj zdjęcie (H lub spacja)"; checked: !b.painting && !(b.pic && b.placing); onClicked: { b.painting = false; b.placing = false } }
                Tool { objectName: "toolPlace"; visible: b.pic; glyph: "move"; hint: "Ustaw grafikę: przesuń, skaluj, obróć (V)"; checked: !b.painting && b.placing; onClicked: { b.painting = false; b.placing = true } }
                Repeater { model: b.mode === "retouch" ? [["heal", "Korekta skóry (J)"], ["clone", "Klon (S)"], ["tone", "Ton skóry (T)"], ["texture", "Faktura skóry (R)"], ["eraser", "Gumka (E)"]] : []
                    Tool { required property int index; required property var modelData; objectName: "rtTool" + index; glyph: modelData[0]; hint: modelData[1]; checked: b.painting && b.rtTool === index; onClicked: { b.painting = true; b.rtPicked(index) } } }
                Repeater { model: b.mode === "db" ? [["dodge", "Rozjaśniaj (X)"], ["burn", "Przyciemniaj (X)"], ["eraser", "Gumka (E)"]] : []
                    Tool { required property int index; required property var modelData; objectName: "dbTool" + index; glyph: modelData[0]; hint: modelData[1]; checked: b.painting && b.dbTool === index; onClicked: { b.painting = true; b.dbPicked(index) } } }
                Tool { objectName: "paint0"; visible: b.edit; enabled: b.some; glyph: "reveal"; hint: "Odsłaniaj warstwę pędzlem (X). Na białej masce: pokaż warstwę tylko tam, gdzie malujesz"; checked: b.painting && b.some && b.picTool < 20 && !b.view.brushHide; onClicked: b.mask(false) }
                Tool { objectName: "paint1"; visible: b.edit; enabled: b.some; glyph: "hide"; hint: "Zasłaniaj warstwę pędzlem (X)"; checked: b.painting && b.some && (b.picTool < 20 || !b.pic) && b.view.brushHide; onClicked: b.mask(true) }
                Gap { visible: b.pic }
                Tool { objectName: "picPaint2"; visible: b.pic; glyph: "brush"; hint: "Maluj po grafice kolorem"; checked: b.painting && b.picTool === 20; onClicked: { b.painting = true; b.picTool = 20 } }
                Tool { objectName: "picPaint3"; visible: b.pic; glyph: "eraser"; hint: "Zmazuj grafikę"; checked: b.painting && b.picTool === 21; onClicked: { b.painting = true; b.picTool = 21 } }
                Item { visible: b.pic; width: 28; height: 26; Rectangle { objectName: "ink"; anchors.centerIn: parent; width: 18; height: 18; radius: 5; color: b.doc.paintColor; border.color: "#888888"; Accessible.role: Accessible.Button; Accessible.name: "Kolor pędzla" } TapHandler { onTapped: b.inkClicked() } HoverHandler { id: ih } ToolTip.visible: ih.hovered; ToolTip.delay: 500; ToolTip.text: "Kolor pędzla. Alt + klik na zdjęciu pobiera kolor" }
            }
            Row {
                Gap { visible: !b.pic }
                Tool { objectName: "maskInvert"; visible: b.edit; enabled: b.some; glyph: "invert"; hint: "Odwróć maskę (Ctrl+I)"; onClicked: b.doc.invertMask() }
                Tool { objectName: "maskWhite"; visible: b.edit; enabled: b.some; glyph: "white"; hint: "Biała maska: warstwa widoczna wszędzie"; onClicked: b.doc.fillMask(true) }
                Tool { objectName: "maskBlack"; visible: b.edit; enabled: b.some; glyph: "black"; hint: "Czarna maska: warstwa ukryta wszędzie"; onClicked: b.doc.fillMask(false) }
                Gap { visible: b.edit }
                Tool { objectName: "maskView1"; enabled: !b.edit || b.some; glyph: "overlay"; hint: "Pokaż maskę na zdjęciu (\\)"; checked: b.view.maskView === 1; onClicked: b.view.maskView = b.view.maskView === 1 ? 0 : 1 }
                Tool { objectName: "maskView2"; enabled: !b.edit || b.some; glyph: "maskonly"; hint: "Pokaż samą maskę"; checked: b.view.maskView === 2; onClicked: b.view.maskView = b.view.maskView === 2 ? 0 : 2 }
                Gap { visible: b.pic }
                Tool { objectName: "maskLinked"; visible: b.pic; glyph: "link"; hint: checked ? "Maska przesuwa się razem z grafiką" : "Maska stoi w miejscu na zdjęciu"; checked: b.doc.maskLinked; onClicked: b.doc.maskLinked = !b.doc.maskLinked }
            }
        }
        Grid { columns: 2; columnSpacing: 12; enabled: b.doc.ready
            Val { label: "Rozmiar"; prop: "brushSize"; from: 5; to: 3000; percent: false; curveScale: true }
            Val { label: "Twardość"; prop: "brushHardness" }
            Val { label: "Krycie"; prop: "brushOpacity"; from: 0.01 }
            Val { label: "Przepływ"; prop: "brushFlow"; enabled: b.rtTool !== 0; from: 0.005; curveScale: true } }
        Row { visible: b.view.pen; spacing: 4; Text { height: 24; verticalAlignment: Text.AlignVCenter; text: "Nacisk pióra:"; color: Theme.dim; font.pixelSize: 12 }
            Btn { height: 24; text: "przepływ"; checked: b.view.pressFlow; onClicked: b.view.pressFlow = !b.view.pressFlow } Btn { height: 24; text: "rozmiar"; checked: b.view.pressSize; onClicked: b.view.pressSize = !b.view.pressSize } }
    }
}
