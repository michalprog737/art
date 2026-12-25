import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Dialogs
import QtQuick.Layouts
Popup {
    id: exportPop
    objectName: "export"
    required property Document document
    FileDialog { id: saveDlg; title: "Eksportuj"; fileMode: FileDialog.SaveFile; onAccepted: exportPop.document.exportTo(selectedFile, [0, 2048, 1350][fs.currentIndex], fc.currentIndex, Math.round(fq.value)) }
    anchors.centerIn: Overlay.overlay; modal: true; padding: 24; width: 400
    background: Rectangle { color: "#292929"; radius: 16 }
    Overlay.modal: Rectangle { color: "#99000000" }
    contentItem: GridLayout {
        columns: 2; rowSpacing: 10; columnSpacing: 12
        component Lab: Text { color: "#c9c9c9"; font.pixelSize: 14 }
        Text { text: "Eksportuj"; color: Theme.ink; font.pixelSize: 20; font.weight: Font.DemiBold; Layout.columnSpan: 2; Layout.bottomMargin: 6 }
        Lab { text: "Format" } Pick { id: ff; model: ["JPEG", "TIFF 16-bit"]; Layout.fillWidth: true }
        Lab { text: "Rozmiar" } Pick { id: fs; model: ["Oryginalny", "Dłuższy bok 2048 px", "Dłuższy bok 1350 px"]; Layout.fillWidth: true }
        Lab { text: "Kolor" } Pick { id: fc; model: ["sRGB", "Adobe RGB", "ProPhoto RGB"]; Layout.fillWidth: true }
        Lab { text: "Jakość: " + Math.round(fq.value); visible: ff.currentIndex === 0 } Slider { id: fq; visible: ff.currentIndex === 0; from: 60; to: 100; value: 95; Layout.fillWidth: true }
        Row { Layout.columnSpan: 2; Layout.alignment: Qt.AlignRight; Layout.topMargin: 10; spacing: 8
            Btn { text: "Anuluj"; onClicked: exportPop.close() }
            Btn { text: "Wybierz miejsce"; primary: true; onClicked: { exportPop.close(); const e = ff.currentIndex ? "tif" : "jpg"; saveDlg.defaultSuffix = e; saveDlg.nameFilters = ff.currentIndex ? ["TIFF (*.tif)"] : ["JPEG (*.jpg)"]; saveDlg.selectedFile = exportPop.document.exportName(e); saveDlg.open() } } }
    }
}
