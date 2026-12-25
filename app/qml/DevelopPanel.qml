import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
Rectangle {
    id: panel
    required property Document document
    width: 328; color: Theme.panel
    Canvas {
        id: hist
        x: 16; y: 14; width: 296; height: 72
        Connections { target: panel.document; function onHistogramChanged() { hist.requestPaint() } }
        onPaint: { const c = getContext("2d"), h = panel.document.histogram; c.globalCompositeOperation = "source-over"; c.clearRect(0, 0, width, height); if (!h.length) return; c.globalCompositeOperation = "lighter"
            const col = ["#b0483f", "#4d9458", "#4a72b8"]; for (let k = 0; k < 3; k++) { c.fillStyle = col[k]; c.beginPath(); c.moveTo(0, height); for (let i = 0; i < 64; i++) c.lineTo(i / 63 * width, height - h[k][i] * height); c.lineTo(width, height); c.fill() } }
    }
    Flickable {
        anchors { fill: parent; topMargin: 96 } contentHeight: col.height + 20; clip: true; boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
        Column {
            id: col
            x: 16; width: 296
            component Head: Text { color: Theme.dim; font.pixelSize: 14; font.weight: Font.Medium; topPadding: 14; bottomPadding: 6 }
            RowLayout { width: parent.width; Text { text: "Wywołanie"; color: Theme.ink; font.pixelSize: 15; font.weight: Font.DemiBold; Layout.fillWidth: true } Btn { text: "Zeruj"; enabled: panel.document.ready; onClicked: panel.document.reset() } }
            Head { text: "Balans bieli"; topPadding: 4 }
            Param { width: parent.width; doc: panel.document; key: "temp"; label: "Temperatura"; from: 2000; to: 12000; step: 10 }
            Param { width: parent.width; doc: panel.document; key: "tint"; label: "Tinta"; from: -150; to: 150 }
            Head { text: "Światło" }
            Param { width: parent.width; doc: panel.document; key: "exposure"; label: "Ekspozycja"; from: -5; to: 5; step: 0.05; decimals: 2 }
            Repeater { model: [["contrast", "Kontrast"], ["highlights", "Światła"], ["shadows", "Cienie"], ["whites", "Biele"], ["blacks", "Czernie"]]
                Param { required property var modelData; width: col.width; doc: panel.document; key: modelData[0]; label: modelData[1] } }
            Head { text: "Kolor" }
            Param { width: parent.width; doc: panel.document; key: "vibrance"; label: "Jaskrawość" }
            Param { width: parent.width; doc: panel.document; key: "saturation"; label: "Nasycenie" }
        }
    }
    }
