import QtQuick
Item { // jeden wiersz: opis, suwak, wartość do wpisania
    id: p
    required property Document doc
    required property string key
    required property string label
    property real from: -100; property real to: 100; property real step: 1; property int decimals: 0
    property real labelWidth: 106
    readonly property real value: doc.revision >= 0 ? doc.param(key) : 0 // revision wymusza odświeżenie
    readonly property real origin: doc.revision >= 0 ? doc.defaultParam(key) : 0
    implicitHeight: 25; enabled: doc.ready; opacity: enabled ? 1 : 0.4
    Text { width: p.labelWidth; height: p.height; text: p.label; elide: Text.ElideRight; color: "#c9c9c9"; font.pixelSize: 13; verticalAlignment: Text.AlignVCenter }
    Slide {
        id: s
        objectName: p.key
        x: p.labelWidth; width: parent.width - p.labelWidth - 46; height: p.height; from: p.from; to: p.to; stepSize: p.step; value: p.value; origin: p.origin
        Accessible.name: p.label
        onSlid: v => { p.doc.setParam(p.key, v); value = Qt.binding(() => p.value) }
        onDone: p.doc.commit()
        onReset: { p.doc.setParam(p.key, p.origin); p.doc.commit() }
    }
    TextInput {
        objectName: p.key + "_text"
        anchors.right: parent.right; width: 42; height: p.height; horizontalAlignment: Text.AlignRight; verticalAlignment: Text.AlignVCenter; color: Theme.ink; font.pixelSize: 13; font.features: { "tnum": 1 }; selectByMouse: true; selectionColor: Theme.accent; selectedTextColor: "#111"
        text: p.value.toFixed(p.decimals)
        Accessible.name: p.label
        onActiveFocusChanged: if (activeFocus) selectAll()
        onEditingFinished: { const v = parseFloat(text.replace(",", ".")); if (!isNaN(v)) { p.doc.setParam(p.key, Math.max(p.from, Math.min(p.to, v))); p.doc.commit() } text = Qt.binding(() => p.value.toFixed(p.decimals)); focus = false }
    }
}
