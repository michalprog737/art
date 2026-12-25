import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Dialogs
import QtQuick.Layouts
ApplicationWindow {
    id: win
    visible: true; width: 1440; height: 900; minimumWidth: 860; minimumHeight: 560; title: doc.name ? doc.name + " – Lico" : "Lico"; color: Theme.bg
    property bool clean: false
    readonly property Document document_: doc
    Document { id: doc; onMessage: t => toast.show(t) }
    Shortcut { sequence: "Ctrl+Z"; onActivated: doc.undo() }
    Shortcut { sequences: ["Ctrl+Y", "Ctrl+Shift+Z"]; onActivated: doc.redo() }
    Shortcut { sequence: "Ctrl+O"; onActivated: openDlg.open() }
    Shortcut { sequence: "Ctrl+E"; enabled: doc.ready; onActivated: exportPop.open() }
    Shortcut { sequence: "F"; onActivated: view.fit() }
    Shortcut { sequence: "1"; onActivated: view.zoomTo(1) }
    Shortcut { sequence: "F11"; onActivated: win.visibility = win.visibility === Window.FullScreen ? Window.Windowed : Window.FullScreen }
    Shortcut { sequence: "Ctrl+Tab"; onActivated: win.clean = !win.clean }

    RowLayout {
        id: head
        anchors { left: parent.left; right: parent.right; leftMargin: 14; rightMargin: 14 } height: 52; spacing: 4
        Text { text: "Lico"; color: Theme.ink; font.pixelSize: 19; font.weight: Font.DemiBold; Layout.rightMargin: 10 }
        Btn { text: "Otwórz"; onClicked: openDlg.open() }
        Item { Layout.fillWidth: true }
        Btn { text: "Cofnij"; enabled: doc.canUndo; onClicked: doc.undo() }
        Btn { text: "Ponów"; enabled: doc.canRedo; onClicked: doc.redo() }
        Btn { text: "Eksportuj"; primary: true; enabled: doc.ready; onClicked: exportPop.open() }
    }
    Row {
        anchors.horizontalCenter: parent.horizontalCenter; height: 52
        Repeater {
            model: ["Przeglądaj", "Wywołaj", "Dodge & burn", "Retuszuj"]
            Item {
                id: tab
                required property string modelData
                required property int index
                width: tl.width + 36; height: 52
                Text { id: tl; anchors.centerIn: parent; text: tab.modelData; font.pixelSize: 15; color: tab.index === 1 ? Theme.ink : "#6d6d6d" }
                Rectangle { visible: tab.index === 1; anchors { bottom: parent.bottom; horizontalCenter: parent.horizontalCenter } width: tl.width; height: 2; color: Theme.accent }
                HoverHandler { id: hh }
                ToolTip.visible: hh.hovered && index !== 1; ToolTip.text: "W kolejnym etapie"; ToolTip.delay: 300
            }
        }
    }
    Item {
        anchors { top: head.bottom; bottom: parent.bottom; left: parent.left; right: side.visible ? side.left : parent.right }
        Viewport { id: view; objectName: "view"; anchors.fill: parent; document: doc }
        Text { x: 14; y: 12; width: parent.width - 220; elide: Text.ElideRight; text: doc.name + (doc.info ? "   " + doc.info : ""); color: "#d2d2d2"; font.pixelSize: 13; style: Text.Outline; styleColor: "#80000000" }
        Row {
            visible: doc.ready; anchors { right: parent.right; rightMargin: 10; top: parent.top; topMargin: 4 }
            Btn { text: "Dopasuj"; onClicked: view.fit() } Btn { text: "100%"; onClicked: view.zoomTo(1) }
            Text { width: 48; height: 34; text: Math.round(view.zoom * 100) + "%"; color: "#d2d2d2"; font.pixelSize: 13; horizontalAlignment: Text.AlignRight; verticalAlignment: Text.AlignVCenter }
        }
        Column {
            anchors.centerIn: parent; spacing: 14; visible: !doc.name
            Text { text: "Upuść tutaj zdjęcie RAW"; color: Theme.ink; font.pixelSize: 22; anchors.horizontalCenter: parent.horizontalCenter }
            Btn { text: "Wybierz plik"; primary: true; anchors.horizontalCenter: parent.horizontalCenter; onClicked: openDlg.open() }
        }
        Rectangle { // postęp
            visible: doc.busy; anchors.bottom: parent.bottom; height: 2; width: parent.width * 0.25; color: Theme.accent
            SequentialAnimation on x { running: doc.busy; loops: Animation.Infinite; NumberAnimation { from: 0; to: view.width * 0.75; duration: 900; easing.type: Easing.InOutSine } NumberAnimation { to: 0; duration: 900; easing.type: Easing.InOutSine } }
        }
        DropArea { anchors.fill: parent; onDropped: d => { if (d.hasUrls) doc.open(d.urls[0]) } }
    }
    Rectangle {
        id: side
        visible: !win.clean; anchors { top: head.bottom; bottom: parent.bottom; right: parent.right } width: 328; color: Theme.panel
        Canvas {
            id: hist
            x: 16; y: 14; width: 296; height: 72
            Connections { target: doc; function onHistogramChanged() { hist.requestPaint() } }
            onPaint: { const c = getContext("2d"), h = doc.histogram; c.globalCompositeOperation = "source-over"; c.clearRect(0, 0, width, height); if (!h.length) return; c.globalCompositeOperation = "lighter"
                const col = ["#b0483f", "#4d9458", "#4a72b8"]; for (let k = 0; k < 3; k++) { c.fillStyle = col[k]; c.beginPath(); c.moveTo(0, height); for (let i = 0; i < 64; i++) c.lineTo(i / 63 * width, height - h[k][i] * height); c.lineTo(width, height); c.fill() } }
        }
        Flickable {
            anchors { fill: parent; topMargin: 96 } contentHeight: col.height + 20; clip: true; boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
            Column {
                id: col
                x: 16; width: 296
                component Head: Text { color: Theme.dim; font.pixelSize: 14; font.weight: Font.Medium; topPadding: 14; bottomPadding: 6 }
                RowLayout { width: parent.width; Text { text: "Wywołanie"; color: Theme.ink; font.pixelSize: 15; font.weight: Font.DemiBold; Layout.fillWidth: true } Btn { text: "Zeruj"; enabled: doc.ready; onClicked: doc.reset() } }
                Head { text: "Balans bieli"; topPadding: 4 }
                Param { width: parent.width; doc: win.document_; key: "temp"; label: "Temperatura"; from: 2000; to: 12000; step: 10 }
                Param { width: parent.width; doc: win.document_; key: "tint"; label: "Tinta"; from: -150; to: 150 }
                Head { text: "Światło" }
                Param { width: parent.width; doc: win.document_; key: "exposure"; label: "Ekspozycja"; from: -5; to: 5; step: 0.05; decimals: 2 }
                Repeater { model: [["contrast", "Kontrast"], ["highlights", "Światła"], ["shadows", "Cienie"], ["whites", "Biele"], ["blacks", "Czernie"]]
                    Param { required property var modelData; width: col.width; doc: win.document_; key: modelData[0]; label: modelData[1] } }
                Head { text: "Kolor" }
                Param { width: parent.width; doc: win.document_; key: "vibrance"; label: "Jaskrawość" }
                Param { width: parent.width; doc: win.document_; key: "saturation"; label: "Nasycenie" }
            }
        }
    }
    FileDialog { id: openDlg; title: "Otwórz zdjęcie"; nameFilters: ["Zdjęcia RAW (*.arw *.ARW *.dng *.DNG)", "Wszystkie pliki (*)"]; onAccepted: doc.open(selectedFile) }
    FileDialog { id: saveDlg; title: "Eksportuj"; fileMode: FileDialog.SaveFile; onAccepted: doc.exportTo(selectedFile, [0, 2048, 1350][fs.currentIndex], fc.currentIndex, Math.round(fq.value)) }
    Popup {
        id: exportPop
        objectName: "export"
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
                Btn { text: "Wybierz miejsce"; primary: true; onClicked: { exportPop.close(); const e = ff.currentIndex ? "tif" : "jpg"; saveDlg.defaultSuffix = e; saveDlg.nameFilters = ff.currentIndex ? ["TIFF (*.tif)"] : ["JPEG (*.jpg)"]; saveDlg.selectedFile = doc.exportName(e); saveDlg.open() } } }
        }
    }
    Rectangle {
        id: toast
        function show(t) { tt.text = t; opacity = 1; tm.restart() }
        opacity: 0; visible: opacity > 0; y: 64; anchors.horizontalCenter: parent.horizontalCenter; radius: 10; color: Theme.ink; width: Math.min(tt.implicitWidth + 32, win.width - 40); height: 38
        Text { id: tt; anchors.centerIn: parent; width: parent.width - 32; elide: Text.ElideMiddle; color: "#161616"; font.pixelSize: 14 }
        Behavior on opacity { NumberAnimation { duration: 180 } }
        Timer { id: tm; interval: 3500; onTriggered: toast.opacity = 0 }
    }
}
