import QtQuick
Canvas {
    id: hist
    required property Document doc
    width: 296; height: 56; onHeightChanged: requestPaint()
    Connections { target: hist.doc; function onHistogramChanged() { hist.requestPaint() } }
    onPaint: { const c = getContext("2d"), h = doc.histogram; c.globalCompositeOperation = "source-over"; c.clearRect(0, 0, width, height); if (!h.length) return; c.globalCompositeOperation = "lighter"
        const col = ["#b0483f", "#4d9458", "#4a72b8"]; for (let k = 0; k < 3; k++) { c.fillStyle = col[k]; c.beginPath(); c.moveTo(0, height); for (let i = 0; i < 64; i++) c.lineTo(i / 63 * width, height - h[k][i] * height); c.lineTo(width, height); c.fill() } }
}
