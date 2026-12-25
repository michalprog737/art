import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Dialogs
import QtQuick.Layouts
Popup {
    id: exportPop
    objectName: "export"
    required property Document document
    required property Batch batch
    required property PhotoModel photos
    property var picked: []      // zaznaczone zdjęcia
    property bool opened1: false // jest otwarte zdjęcie, więc można wybrać tylko je
    property int scope: 0        // 0 otwarte, 1 zaznaczone
    property string folder
    readonly property bool many: scope === 1
    function start(single) {
        picked = photos.selectedPaths(); opened1 = single; scope = single && picked.length < 2 ? 0 : 1; folder = batch.exportFolder(picked.length ? picked[0] : document.path)
        ff.currentIndex = batch.setting("exportFormat", 0); fs.currentIndex = batch.setting("exportSize", 0); fc.currentIndex = batch.setting("exportSpace", 0); fq.value = batch.setting("exportQuality", 95); fr.currentIndex = batch.setting("exportReplace", 0); fm.currentIndex = batch.setting("exportCamera", 0); open()
    }
    function keep() { batch.setSetting("exportFormat", ff.currentIndex); batch.setSetting("exportSize", fs.currentIndex); batch.setSetting("exportSpace", fc.currentIndex); batch.setSetting("exportQuality", Math.round(fq.value)); batch.setSetting("exportReplace", fr.currentIndex); batch.setSetting("exportCamera", fm.currentIndex) }
    readonly property bool psd: ff.currentIndex === 2
    readonly property int side: psd ? 0 : [0, 2048, 1350][fs.currentIndex]
    readonly property string ext: ["jpg", "tif", "psd"][ff.currentIndex]
    FileDialog { id: saveDlg; title: "Eksportuj"; fileMode: FileDialog.SaveFile; onAccepted: exportPop.document.exportTo(selectedFile, exportPop.side, fc.currentIndex, Math.round(fq.value), fm.currentIndex === 0) }
    FolderDialog { id: dirDlg; title: "Folder na wyeksportowane zdjęcia"; onAccepted: exportPop.folder = exportPop.batch.localPath(selectedFolder) }
    anchors.centerIn: Overlay.overlay; modal: true; focus: true; padding: 24; width: 440
    background: Rectangle { color: "#292929"; radius: 16 }
    Overlay.modal: Rectangle { color: "#99000000" }
    contentItem: GridLayout {
        columns: 2; rowSpacing: 10; columnSpacing: 12
        component Lab: Text { color: "#c9c9c9"; font.pixelSize: 14 }
        Text { text: "Eksportuj"; color: Theme.ink; font.pixelSize: 20; font.weight: Font.DemiBold; Layout.columnSpan: 2; Layout.bottomMargin: 6 }
        Seg { Layout.columnSpan: 2; Layout.fillWidth: true; visible: exportPop.opened1 && exportPop.picked.length > 1; prefix: "exportScope"; model: ["Otwarte zdjęcie", "Zaznaczone: " + exportPop.picked.length]; current: exportPop.scope; onPicked: i => exportPop.scope = i }
        Lab { text: "Zdjęcia: " + exportPop.picked.length; visible: !exportPop.opened1; Layout.columnSpan: 2 }
        Lab { text: "Format" } Pick { id: ff; objectName: "exportFormat"; model: ["JPEG", "TIFF 16-bit", "PSD z warstwami"]; Layout.fillWidth: true }
        Text { visible: exportPop.psd; Layout.columnSpan: 2; Layout.fillWidth: true; Layout.preferredWidth: 10; wrapMode: Text.WordWrap; lineHeight: 1.2; color: Theme.dim; font.pixelSize: 13; text: "Pełny rozmiar, 16 bitów, szeroka paleta barw. Krzywe, poziomy i pozostałe dopasowania z maskami można dalej zmieniać w Photoshopie. Retusz, dodge & burn i wywołanie są już wliczone w zdjęcie." }
        Lab { text: "Rozmiar"; visible: !exportPop.psd } Pick { id: fs; visible: !exportPop.psd; model: ["Oryginalny", "Dłuższy bok 2048 px", "Dłuższy bok 1350 px"]; Layout.fillWidth: true }
        Lab { text: "Kolor"; visible: !exportPop.psd } Pick { id: fc; visible: !exportPop.psd; model: ["sRGB", "Adobe RGB", "ProPhoto RGB"]; Layout.fillWidth: true }
        Lab { text: "Jakość: " + Math.round(fq.value); visible: ff.currentIndex === 0 } Slim { id: fq; visible: ff.currentIndex === 0; from: 60; to: 100; value: 95; Layout.fillWidth: true }
        Lab { text: "Dane aparatu" } Pick { id: fm; objectName: "exportCamera"; model: ["Dołącz", "Pomiń"]; Layout.fillWidth: true }
        Lab { text: "Folder"; visible: exportPop.many }
        RowLayout { visible: exportPop.many; Layout.fillWidth: true
            Text { Layout.fillWidth: true; Layout.preferredWidth: 10; elide: Text.ElideLeft; text: exportPop.batch.shownPath(exportPop.folder); color: Theme.ink; font.pixelSize: 14 }
            Btn { text: "Zmień"; onClicked: dirDlg.open() } }
        Lab { text: "Istniejące pliki"; visible: exportPop.many } Pick { id: fr; objectName: "exportReplace"; visible: exportPop.many; model: ["Zachowaj, dodaj numer", "Zastąp"]; Layout.fillWidth: true }
        Row { Layout.columnSpan: 2; Layout.alignment: Qt.AlignRight; Layout.topMargin: 10; spacing: 8
            Btn { text: "Anuluj"; onClicked: exportPop.close() }
            Btn { visible: !exportPop.many; text: "Wybierz miejsce"; primary: true; onClicked: { exportPop.keep(); exportPop.close(); saveDlg.defaultSuffix = exportPop.ext; saveDlg.nameFilters = [["JPEG (*.jpg)"], ["TIFF (*.tif)"], ["PSD (*.psd)"]][ff.currentIndex]; saveDlg.selectedFile = exportPop.document.exportName(exportPop.ext); saveDlg.open() } }
            Btn { objectName: "exportGo"; visible: exportPop.many; text: exportPop.batch.exporting ? "Trwa eksport" : "Eksportuj"; primary: true; enabled: exportPop.picked.length > 0 && !exportPop.batch.exporting; onClicked: { exportPop.keep(); exportPop.close(); exportPop.batch.exportPhotos(exportPop.picked, { folder: exportPop.folder, ext: exportPop.ext, side: exportPop.side, space: fc.currentIndex, quality: Math.round(fq.value), replace: fr.currentIndex === 1, camera: fm.currentIndex === 0 }) } } }
    }
}
