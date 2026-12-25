import QtQuick
import QtQuick.Controls.Basic
Item { // narzędzia maski, pod zdjęciem; w wąskim oknie dwa rzędy
    id: b
    required property Viewport view
    property bool painting: false
    property int dbTool: -1 // -1: maska warstwy; 0..2: dodge & burn
    property int rtTool: -1 // 0..4: retusz
    property bool pic: false     // wybrana warstwa to grafika
    property bool placing: false // grafika: ustawianie zamiast pędzla
    property int picTool: -1     // -1 maska, 20 malowanie grafiki, 21 zmazywanie
    property color ink: "white"
    signal inkClicked()
    signal dbPicked(int tool)
    signal rtPicked(int tool)
    height: r.height
    readonly property real wanted: { let w = -r.spacing; for (const c of r.children) if (c.visible) w += c.width + r.spacing; return w }
    component Val: Row {
        id: v
        property string label
        property string prop
        property real from: 0; property real to: 1; property bool percent: true; property bool curveScale: false
        property bool used: true
        spacing: 6; visible: b.painting && used
        Text { height: 46; verticalAlignment: Text.AlignVCenter; text: v.label; color: Theme.dim; font.pixelSize: 13 }
        Slider { id: s; anchors.verticalCenter: parent.verticalCenter; width: 74; height: 24; padding: 0; focusPolicy: Qt.NoFocus; Accessible.name: v.label
            from: v.curveScale ? Math.log(v.from) : v.from; to: v.curveScale ? Math.log(v.to) : v.to; value: v.curveScale ? Math.log(b.view[v.prop]) : b.view[v.prop]
            onMoved: { b.view[v.prop] = v.curveScale ? Math.exp(value) : value; value = Qt.binding(() => v.curveScale ? Math.log(b.view[v.prop]) : b.view[v.prop]) }
            background: Rectangle { y: 11; width: s.width; height: 3; radius: 1.5; color: Theme.line } handle: Rectangle { x: s.visualPosition * (s.width - 12); y: 6; width: 13; height: 13; radius: 7; color: "#f4f4f4" } }
        Text { width: 38; height: 46; verticalAlignment: Text.AlignVCenter; text: v.percent ? (b.view[v.prop] < 0.0995 ? (b.view[v.prop] * 100).toFixed(1).replace(".0", "") : Math.round(b.view[v.prop] * 100)) + "%" : Math.round(b.view[v.prop]); color: Theme.ink; font.pixelSize: 13 }
    }
    component Cell: Item { default property alias inner: h.data; width: childrenRect.width; height: 46; Item { id: h; y: 7; width: childrenRect.width; height: 32 } }
    Flow {
        id: r
        width: Math.min(b.width, b.wanted + 1); anchors.horizontalCenter: parent.horizontalCenter; spacing: 12
        Cell { visible: !b.pic; Seg { width: 160; prefix: "tool"; model: ["Przesuwaj", "Pędzel"]; current: b.painting ? 1 : 0; onPicked: i => b.painting = i === 1 } }
        Cell { visible: b.pic; Seg { width: 230; prefix: "picMode"; model: ["Przesuwaj", "Ustaw", "Pędzel"]; current: b.painting ? 2 : b.placing ? 1 : 0; onPicked: i => { b.painting = i === 2; b.placing = i === 1 } } }
        Cell { visible: b.painting && b.pic; Seg { width: 316; prefix: "picPaint"; model: ["Odsłaniaj", "Zasłaniaj", "Maluj", "Zmazuj"]; current: b.picTool === 20 ? 2 : b.picTool === 21 ? 3 : b.view.brushHide ? 1 : 0; onPicked: i => { b.picTool = i === 2 ? 20 : i === 3 ? 21 : -1; if (i < 2) b.view.brushHide = i === 1 } } }
        Cell { visible: b.painting && b.pic && b.picTool === 20; Rectangle { objectName: "ink"; width: 32; height: 32; radius: 8; color: b.ink; border.color: "#777777"; Accessible.role: Accessible.Button; Accessible.name: "Kolor pędzla"; TapHandler { onTapped: b.inkClicked() } HoverHandler { id: ih } ToolTip.visible: ih.hovered; ToolTip.delay: 500; ToolTip.text: "Kolor pędzla. Alt + klik na zdjęciu pobiera kolor" } }
        Cell { visible: b.painting && b.dbTool >= 0; Seg { width: 270; prefix: "dbTool"; model: ["Rozjaśniaj", "Przyciemniaj", "Gumka"]; current: b.dbTool; onPicked: i => b.dbPicked(i) } }
        Cell { visible: b.painting && b.rtTool >= 0; Seg { width: 360; prefix: "rtTool"; model: ["Korekta", "Klon", "Ton", "Faktura", "Gumka"]; current: b.rtTool; onPicked: i => b.rtPicked(i) } }
        Cell { visible: b.painting && !b.pic && b.dbTool < 0 && b.rtTool < 0; Seg { width: 150; prefix: "paint"; model: ["Odsłaniaj", "Zasłaniaj"]; current: b.view.brushHide ? 1 : 0; onPicked: i => b.view.brushHide = i === 1 } }
        Val { label: "Rozmiar"; prop: "brushSize"; from: 5; to: 3000; percent: false; curveScale: true }
        Val { label: "Twardość"; prop: "brushHardness" }
        Val { label: "Krycie"; prop: "brushOpacity"; from: 0.01 }
        Val { label: "Przepływ"; prop: "brushFlow"; used: b.rtTool !== 0; from: 0.005; curveScale: true }
        Cell { visible: b.painting && b.view.pen; Row { spacing: 4; Text { height: 32; verticalAlignment: Text.AlignVCenter; text: "Nacisk:"; color: Theme.dim; font.pixelSize: 13 }
            Btn { height: 32; text: "przepływ"; checked: b.view.pressFlow; onClicked: b.view.pressFlow = !b.view.pressFlow } Btn { height: 32; text: "rozmiar"; checked: b.view.pressSize; onClicked: b.view.pressSize = !b.view.pressSize } } }
    }
}
