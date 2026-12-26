import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Dialogs
import QtQuick.Layouts
ApplicationWindow {
    id: win
    visible: true; width: 1440; height: 900; minimumWidth: 980; minimumHeight: 560; color: Theme.bg
    title: (developing && doc.name ? doc.name + " – " : "") + "Lico"
    property string mode: "browse"
    property bool clean: false
    readonly property bool developing: mode !== "browse" // zdjęcie na ekranie
    // obliczenia zawsze biegną: retusz, dodge & burn, wywołanie, edycja (warstwy)
    readonly property var tabs: [["browse", "Przeglądaj"], ["develop", "Wywołaj"], ["retouch", "Retuszuj"], ["db", "Dodge & burn"], ["edit", "Edycja"]]
    function go(m) {
        if (m !== "browse" && lib.currentRow >= 0) load(lib.currentRow)
        if (m !== mode) { view.helper = 0; view.maskView = 0; view.fsView = 0; if (m === "db" || m === "retouch") tools.painting = true }
        mode = m; if (m === "browse") { browser.focusGrid(); Qt.callLater(browser.showCurrent) } else { view.forceActiveFocus(); Qt.callLater(strip.showCurrent) }
    }
    function load(row) { const u = lib.urlAt(row); if (u.toString() && !((doc.ready || doc.busy) && lib.pathAt(row) === doc.path)) doc.open(u) }
    function openRow(row) { lib.click(row, 0); go("develop") }
    readonly property bool painting: mode === "edit" || mode === "db" || mode === "retouch"
    // każdy poziom i maski warstw pamiętają własny pędzel; rozmiar jako część dłuższego boku zdjęcia
    property var brushes: ({ edit: [400, 0.2, 1, 0.3], paint: [80, 0.7, 1, 1], macro: [900, 0, 1, 0.02], micro: [70, 0.1, 1, 0.03], rt0: [60, 0.5, 1, 1], rt1: [120, 0.3, 1, 1], rt2: [260, 0.1, 1, 0.25], rt3: [120, 0.3, 1, 0.6], rt4: [120, 0.3, 1, 1] })
    readonly property string brushKey: mode === "db" ? (dbPanel.level ? "micro" : "macro") : mode === "retouch" ? "rt" + rtPanel.tool : tools.pic && tools.picTool >= 20 ? "paint" : "edit"
    property string brushNow: "edit"
    onBrushKeyChanged: { brushes[brushNow] = [view.brushSize, view.brushHardness, view.brushOpacity, view.brushFlow]; const b = brushes[brushKey]; brushNow = brushKey; view.brushSize = b[0]; view.brushHardness = b[1]; view.brushOpacity = b[2]; view.brushFlow = b[3] }
    function brushSize(k) { view.brushSize = Math.max(5, Math.min(3000, view.brushSize * k)) }
    function step(d) { lib.step(d); if (developing) { load(lib.currentRow); strip.showCurrent() } else browser.showCurrent() }
    function openAny(url) { lib.openUrl(url); if (lib.currentRow >= 0) go("develop"); else go("browse") }
    function askExport() { if (developing ? doc.ready : lib.selected > 0) exportPop.start(developing) }
    function askSync() { if (lib.currentRow >= 0 && lib.count > 1) syncPop.start() }
    property bool sure: false // zamknięcie mimo trwającego eksportu
    onClosing: c => { if (batch.exporting && !sure) { c.accepted = false; quitPop.open(); return } if (visibility !== Window.FullScreen) batch.setSetting("window", [normal.x, normal.y, normal.width, normal.height, visibility === Window.Maximized ? 1 : 0].map(Math.round).join(" ")) }
    property rect normal: Qt.rect(x, y, width, height) // ostatni rozmiar niezmaksymalizowanego okna
    function keepSize() { if (visibility === Window.Windowed) normal = Qt.rect(x, y, width, height) }
    onWidthChanged: Qt.callLater(keepSize); onHeightChanged: Qt.callLater(keepSize); onXChanged: Qt.callLater(keepSize); onYChanged: Qt.callLater(keepSize)
    function restoreSize() { // tylko gdy okno zmieści się na ekranie: monitor mógł się zmienić
        const v = String(batch.setting("window", "")).split(" ").map(Number); if (v.length !== 5 || v.some(isNaN)) return
        if (v[2] >= minimumWidth && v[3] >= minimumHeight && v[2] <= Screen.desktopAvailableWidth && v[3] <= Screen.desktopAvailableHeight) { width = v[2]; height = v[3]; const s = Qt.application.screens.find(q => v[0] + v[2] / 2 > q.virtualX && v[0] + v[2] / 2 < q.virtualX + q.width && v[1] >= q.virtualY && v[1] < q.virtualY + q.height - 80); if (s) { x = v[0]; y = v[1] } }
        if (v[4]) visibility = Window.Maximized
    }
    Document { id: doc; onMessage: t => toast.show(t); onPictureAdded: { win.go("edit"); tools.painting = false; tools.placing = true; tools.picTool = -1; view.brushHide = true } onSaved: p => lib.refresh(p) }
    Batch { id: batch; document: doc; photos: lib; onMessage: (t, u) => toast.show(t, u) }
    PhotoModel { id: lib; onMessage: t => toast.show(t) }
    Component.onCompleted: { restoreSize(); browser.focusGrid() }

    Shortcut { sequence: "Ctrl+Z"; enabled: win.developing; onActivated: doc.undo() }
    Shortcut { sequences: ["Ctrl+Y", "Ctrl+Shift+Z"]; enabled: win.developing; onActivated: doc.redo() }
    Shortcut { sequence: "Ctrl+O"; onActivated: openDlg.open() }
    Shortcut { sequence: "Ctrl+E"; onActivated: win.askExport() }
    Shortcut { sequence: "Ctrl+Shift+S"; onActivated: win.askSync() }
    Shortcut { sequence: "Ctrl+A"; enabled: !win.developing; onActivated: lib.selectAll() }
    Shortcut { sequence: "F"; enabled: win.developing; onActivated: view.fit() }
    Shortcut { sequence: "Z"; enabled: win.developing; onActivated: view.zoomTo(1) }
    Shortcut { sequence: "G"; onActivated: win.go("browse") }
    Shortcut { sequence: "PgDown"; onActivated: win.step(1) }
    Shortcut { sequence: "PgUp"; onActivated: win.step(-1) }
    Shortcut { sequence: "F1"; onActivated: helpPop.open() }
    Shortcut { sequence: "F11"; onActivated: win.visibility = win.visibility === Window.FullScreen ? Window.Windowed : Window.FullScreen }
    Shortcut { sequence: "Ctrl+Tab"; enabled: win.developing; onActivated: win.clean = !win.clean }
    Instantiator { model: 6; delegate: Shortcut { required property int index; sequence: String(index); enabled: !win.painting; onActivated: lib.rate(index) } }
    // karty z pędzlem: skróty jak w Photoshopie
    Instantiator { model: 10; delegate: Shortcut { required property int index; sequence: String(index); enabled: win.painting; onActivated: view.brushOpacity = index ? index / 10 : 1 } }
    component EditKey: Shortcut { enabled: win.mode === "edit" }
    component PaintKey: Shortcut { enabled: win.painting }
    component DbKey: Shortcut { enabled: win.mode === "db" }
    component RtKey: Shortcut { enabled: win.mode === "retouch" }
    RtKey { sequence: "J"; onActivated: rtPanel.tool = 0 }
    RtKey { sequence: "S"; onActivated: rtPanel.tool = 1 }
    RtKey { sequence: "T"; onActivated: rtPanel.tool = 2 }
    RtKey { sequence: "R"; onActivated: rtPanel.tool = 3 }
    RtKey { sequence: "E"; onActivated: rtPanel.tool = 4 }
    RtKey { sequence: "V"; onActivated: view.fsView = (view.fsView + 1) % 3 }
    DbKey { sequence: "X"; onActivated: dbPanel.tool = dbPanel.tool === 0 ? 1 : 0 }
    DbKey { sequence: "E"; onActivated: dbPanel.tool = dbPanel.tool === 2 ? dbPanel.shown : 2 }
    DbKey { sequence: "M"; onActivated: dbPanel.level = 1 - dbPanel.level }
    DbKey { sequence: "V"; onActivated: view.helper = (view.helper + 1) % 3 }
    PaintKey { sequence: "B"; onActivated: tools.painting = true }
    PaintKey { sequence: "H"; onActivated: { tools.painting = false; tools.placing = false } }
    EditKey { sequence: "X"; onActivated: { if (view.target >= 20) tools.picTool = 41 - tools.picTool; else view.brushHide = !view.brushHide } }
    EditKey { sequence: "V"; onActivated: if (doc.layerType === 5) { tools.painting = false; tools.placing = true } }
    Shortcut { sequences: [StandardKey.Paste]; enabled: win.developing && doc.ready; onActivated: doc.pastePicture() }
    PaintKey { sequence: "["; onActivated: win.brushSize(1 / 1.15) }
    PaintKey { sequence: "]"; onActivated: win.brushSize(1.15) }
    PaintKey { sequence: "\\"; onActivated: view.maskView = view.maskView ? 0 : 1 }
    EditKey { sequence: "Ctrl+J"; onActivated: doc.duplicateLayer() }
    EditKey { sequence: "Ctrl+I"; onActivated: doc.invertMask() }
    EditKey { sequence: "Delete"; onActivated: doc.removeLayer() }

    RowLayout {
        id: head
        anchors { left: parent.left; right: parent.right; leftMargin: 12; rightMargin: 8 } height: 36; spacing: 2
        Text { text: "Lico"; color: Theme.ink; font.pixelSize: 15; font.weight: Font.DemiBold; Layout.rightMargin: 4 }
        Btn { text: "Otwórz"; onClicked: openDlg.open() }
        IconBtn { objectName: "helpBtn"; glyph: "help"; hint: "Skróty klawiszowe (F1)"; onClicked: helpPop.open() }
        Item { id: gap; Layout.fillWidth: true }
        readonly property bool tight: win.width < 1160 // wąskie okno: ikony zamiast napisów
        Btn { text: "Cofnij"; visible: win.developing && !head.tight; enabled: doc.canUndo; onClicked: doc.undo() }
        Btn { text: "Ponów"; visible: win.developing && !head.tight; enabled: doc.canRedo; onClicked: doc.redo() }
        IconBtn { visible: win.developing && head.tight; glyph: "undo"; hint: "Cofnij (Ctrl+Z)"; enabled: doc.canUndo; onClicked: doc.undo() }
        IconBtn { visible: win.developing && head.tight; glyph: "redo"; hint: "Ponów (Ctrl+Y)"; enabled: doc.canRedo; onClicked: doc.redo() }
        Btn { objectName: "browsePresets"; implicitHeight: 26; text: "Presety"; visible: !win.developing && lib.count > 0; enabled: lib.selected > 0; onClicked: { presetPop.single = false; presetPop.open() } }
        Btn { objectName: "syncBtn"; implicitHeight: 26; text: "Synchronizuj"; visible: lib.count > 1; enabled: lib.currentRow >= 0 && (!win.developing || doc.ready); onClicked: win.askSync() }
        Btn { objectName: "exportBtn"; implicitHeight: 26; text: "Eksportuj"; visible: win.developing || lib.count > 0; primary: true; enabled: win.developing ? doc.ready : lib.selected > 0; onClicked: win.askExport() }
    }
    Row {
        objectName: "tabs"; x: Math.round(Math.min((win.width - width) / 2, head.x + gap.x + gap.width - width - 8)); height: head.height // na środku, a w wąskim oknie obok przycisków
        Repeater {
            model: win.tabs
            AbstractButton {
                id: tab
                required property var modelData
                readonly property bool on: win.mode === modelData[0]
                objectName: "tab_" + modelData[0]; text: modelData[1]; width: tl.width + (win.width < 1100 ? 18 : 24); height: head.height; focusPolicy: Qt.TabFocus
                onClicked: win.go(modelData[0])
                contentItem: Item { Text { id: tl; anchors.centerIn: parent; text: tab.text; font.pixelSize: 13; color: tab.on || tab.hovered ? Theme.ink : Theme.dim } }
                Rectangle { visible: tab.on || tab.visualFocus; anchors { bottom: parent.bottom; horizontalCenter: parent.horizontalCenter } width: tl.width; height: 2; color: Theme.accent }
            }
        }
    }
    Browser { id: browser; anchors { top: head.bottom; bottom: parent.bottom; left: parent.left; right: parent.right } visible: win.mode === "browse"; photos: lib; onOpenPhoto: r => win.openRow(r) }
    Item {
        visible: win.developing; anchors { top: head.bottom; bottom: strip.visible ? strip.top : parent.bottom; left: parent.left; right: side.visible ? side.left : parent.right }
        Viewport { id: view; objectName: "view"; anchors.fill: parent; document: doc; brush: win.painting && tools.painting; target: win.mode === "db" ? dbPanel.level * 3 + dbPanel.tool : win.mode === "retouch" ? 10 + rtPanel.tool : tools.pic && tools.painting ? tools.picTool : -1; HoverHandler { id: vh; onPointChanged: if (hovered) view.cursor = point.position }
            Keys.onPressed: e => { const d = placer.visible ? ({ [Qt.Key_Left]: [-1, 0], [Qt.Key_Right]: [1, 0], [Qt.Key_Up]: [0, -1], [Qt.Key_Down]: [0, 1] })[e.key] : null; if (!d) return; const k = e.modifiers & Qt.ShiftModifier ? 10 : 1; placer.nudge(d[0] * k, d[1] * k); e.accepted = true } }
        Rectangle { // obrys pędzla
            objectName: "brushRing"
            readonly property real d: view.brushSize * view.zoom / Screen.devicePixelRatio
            visible: view.brush && !view.panning && (vh.hovered || view.stroking) && doc.ready; parent: view; x: view.cursor.x - d / 2; y: view.cursor.y - d / 2; width: d; height: d; radius: d / 2; color: "transparent"; border.color: "#d0ffffff"
            Rectangle { anchors { fill: parent; margins: 1 } radius: width / 2; color: "transparent"; border.color: "#80000000" }
        }
        Rectangle { // źródło retuszu: skąd pochodzi skóra pod pędzlem
            readonly property rect img: view.zoom >= 0 && view.revision >= 0 ? view.photoRect() : Qt.rect(0, 0, 0, 0)
            readonly property bool point: doc.sourceMode === 1 && !doc.healing
            readonly property real d: view.brushSize * view.zoom / Screen.devicePixelRatio
            objectName: "sourceMark"; visible: win.mode === "retouch" && rtPanel.usesSource && view.brush && !view.panning && doc.ready && (point || ((doc.sourceMode === 2 || doc.healing) && (vh.hovered || view.stroking))); parent: view; width: d; height: d; radius: d / 2; color: "transparent"; border.color: Theme.accent
            x: (point ? img.x + doc.source.x * img.width : view.cursor.x + doc.source.x * img.width) - d / 2; y: (point ? img.y + doc.source.y * img.height : view.cursor.y + doc.source.y * img.height) - d / 2
            Rectangle { anchors.centerIn: parent; width: 9; height: 1; color: Theme.accent } Rectangle { anchors.centerIn: parent; width: 1; height: 9; color: Theme.accent }
        }
        Place { id: placer; objectName: "placer"; anchors.fill: view; doc: doc; view: view; visible: win.mode === "edit" && tools.pic && tools.placing && !tools.painting && doc.ready }
        Text { x: 12; y: 7; width: parent.width - 200; elide: Text.ElideRight; text: doc.name + (doc.info ? "   " + doc.info : ""); color: "#d2d2d2"; font.pixelSize: 12; style: Text.Outline; styleColor: "#80000000" }
        Row {
            visible: doc.ready; anchors { right: parent.right; rightMargin: 8; top: parent.top; topMargin: 2 }
            Btn { height: 24; text: "Dopasuj"; onClicked: view.fit() } Btn { height: 24; text: "100%"; onClicked: view.zoomTo(1) }
            Text { width: 42; height: 24; text: Math.round(view.zoom * 100) + "%"; color: "#d2d2d2"; font.pixelSize: 12; horizontalAlignment: Text.AlignRight; verticalAlignment: Text.AlignVCenter }
        }
        Text { anchors.centerIn: parent; visible: !doc.name; text: "Wybierz zdjęcie w karcie Przeglądaj"; color: Theme.dim; font.pixelSize: 18 }
        Rectangle { // postęp
            visible: doc.busy; anchors.bottom: parent.bottom; height: 2; width: parent.width * 0.25; color: Theme.accent
            SequentialAnimation on x { running: doc.busy; loops: Animation.Infinite; NumberAnimation { from: 0; to: view.width * 0.75; duration: 900; easing.type: Easing.InOutSine } NumberAnimation { to: 0; duration: 900; easing.type: Easing.InOutSine } }
        }
    }
    ListView {
        id: strip
        objectName: "strip"
        function showCurrent() { if (lib.currentRow >= 0) positionViewAtIndex(lib.currentRow, ListView.Contain) }
        visible: win.developing && !win.clean && lib.count > 0; height: 94; anchors { left: parent.left; right: side.left; bottom: parent.bottom; leftMargin: 8; rightMargin: 8 }
        orientation: ListView.Horizontal; clip: true; model: lib; spacing: 6; boundsBehavior: Flickable.StopAtBounds; reuseItems: true
        WheelHandler { acceptedDevices: PointerDevice.Mouse; onWheel: e => strip.contentX = Math.max(strip.originX, Math.min(strip.originX + Math.max(0, strip.contentWidth - strip.width), strip.contentX - e.angleDelta.y)) }
        delegate: Item {
            id: sd
            required property int index
            required property string thumb
            required property string name
            required property int rating
            required property bool isSelected
            readonly property bool among: isSelected && lib.selected > 1
            width: Math.max(44, si.paintedWidth || 44); height: 94
            Accessible.role: Accessible.Button; Accessible.name: name
            Image { id: si; y: 8; width: height * 1.5; height: 72; anchors.horizontalCenter: parent.horizontalCenter; source: sd.thumb; sourceSize.height: 160; fillMode: Image.PreserveAspectFit; asynchronous: true; retainWhileLoading: true; mipmap: true; opacity: sd.index === lib.currentRow || sd.among || sm.containsMouse ? 1 : 0.55 }
            Rectangle { visible: sd.index === lib.currentRow || sd.among; y: 83; width: parent.width; height: 2; color: sd.index === lib.currentRow ? Theme.accent : "#d0d0d0" }
            MouseArea { id: sm; anchors.fill: parent; hoverEnabled: true; onClicked: m => { lib.pick(sd.index, m.modifiers); if (!(m.modifiers & (Qt.ControlModifier | Qt.ShiftModifier))) win.load(sd.index) } }
        }
    }
    Rectangle { id: side; objectName: "side"; visible: win.developing && !win.clean; width: 320; color: Theme.panel; anchors { top: head.bottom; bottom: parent.bottom; right: parent.right }
        property real histHeight: Math.max(28, Math.min(260, Number(batch.setting("histogramHeight", 56)) || 56))
        Histogram { objectName: "histogram"; x: 12; y: 8; height: Math.min(side.histHeight, side.height * 0.4); doc: doc }
        Grip { id: histGrip; objectName: "histGrip"; y: 10 + Math.min(side.histHeight, side.height * 0.4); width: parent.width; above: true; size: side.histHeight; onResized: h => side.histHeight = Math.max(28, Math.min(260, h)); onFinished: batch.setSetting("histogramHeight", Math.round(side.histHeight)); onRestored: side.histHeight = 56 }
        ToolBox { id: tools; objectName: "tools"; visible: win.painting; width: parent.width; anchors.top: histGrip.bottom; view: view; doc: doc; mode: win.mode; dbTool: win.mode === "db" ? dbPanel.tool : -1; onDbPicked: t => dbPanel.tool = t; rtTool: win.mode === "retouch" ? rtPanel.tool : -1; onRtPicked: t => rtPanel.tool = t; onInkClicked: { inkDlg.selectedColor = doc.paintColor; inkDlg.open() } }
        Item { width: parent.width; anchors { top: tools.visible ? tools.bottom : histGrip.bottom; bottom: parent.bottom }
            Rectangle { visible: tools.visible; z: 1; width: parent.width; height: 1; color: "#363636" }
            DevelopPanel { visible: win.mode === "develop"; height: parent.height; document: doc; onPresets: { presetPop.single = true; presetPop.open() } }
            RetouchPanel { id: rtPanel; objectName: "rtPanel"; visible: win.mode === "retouch"; y: 6; height: parent.height - 6; document: doc; view: view }
            DbPanel { id: dbPanel; objectName: "dbPanel"; visible: win.mode === "db"; y: 6; height: parent.height - 6; document: doc; view: view }
            EditPanel { id: editPanel; visible: win.mode === "edit"; y: 1; height: parent.height - 1; document: doc; view: view; onMask: tools.painting && !(tools.pic && tools.picTool >= 20); onPicture: tools.pic && (tools.painting ? tools.picTool >= 20 : tools.placing)
                layersHeight: Number(batch.setting("layersHeight", 0)) || 0; onKept: batch.setSetting("layersHeight", Math.round(layersHeight))
                onMaskActivated: { tools.painting = true; tools.picTool = -1 } onPictureActivated: { tools.painting = false; tools.placing = true }
                onLayerAdded: t => { tools.placing = false; tools.mask(t !== 4) } // nowa maska od razu pod pędzlem: białą się zasłania, czarną odsłania
                onAskPicture: picDlg.open(); onBlankAdded: { tools.placing = false; tools.painting = true; tools.picTool = 20 } } } }
    DropArea { anchors { fill: parent; topMargin: 36 } onDropped: d => { if (!d.hasUrls) return; const g = d.urls.filter(u => doc.isPicture(u)); if (win.developing && doc.ready && g.length) g.forEach(u => doc.insertPicture(u)); else win.openAny(d.urls[0]) } }
    FileDialog { id: picDlg; title: "Wstaw grafikę"; fileMode: FileDialog.OpenFiles; nameFilters: doc.pictureFilters(); onAccepted: selectedFiles.forEach(u => doc.insertPicture(u)) }
    ColorDialog { id: inkDlg; title: "Kolor pędzla"; onAccepted: doc.paintColor = selectedColor }
    FileDialog { id: openDlg; title: "Otwórz zdjęcie"; nameFilters: ["Zdjęcia RAW (*.arw *.sr2 *.srf *.dng *.cr2 *.cr3 *.nef *.raf *.orf *.rw2)", "Wszystkie pliki (*)"]; onAccepted: win.openAny(selectedFile) }
    ExportPopup { id: exportPop; document: doc; batch: batch; photos: lib }
    HelpPopup { id: helpPop }
    SyncPopup { id: syncPop; batch: batch; photos: lib }
    PresetPopup { id: presetPop; batch: batch; photos: lib; ready: doc.ready; x: win.width - width - 8; y: single ? 150 : 40 }
    Popup { id: quitPop; objectName: "quit"; anchors.centerIn: Overlay.overlay; modal: true; focus: true; padding: 24; width: 400; background: Rectangle { color: "#292929"; radius: 16 } Overlay.modal: Rectangle { color: "#99000000" }
        contentItem: Column { spacing: 14
            Text { text: "Trwa eksport"; color: Theme.ink; font.pixelSize: 20; font.weight: Font.DemiBold }
            Text { width: parent.width; wrapMode: Text.WordWrap; lineHeight: 1.2; color: "#c9c9c9"; font.pixelSize: 14; text: "Gotowe: " + batch.done + " z " + batch.total + ". Jeśli zamkniesz program, pozostałe zdjęcia nie zostaną zapisane." }
            Row { anchors.right: parent.right; spacing: 8; Btn { text: "Zamknij program"; onClicked: { win.sure = true; batch.cancelExport(); win.close() } } Btn { text: "Eksportuj dalej"; primary: true; onClicked: quitPop.close() } } } }
    Rectangle { // postęp eksportu
        objectName: "exportBar"; visible: batch.exporting; z: 5; anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: 112 } width: 380; height: 52; radius: 12; color: "#f0333333"; border.color: "#4a4a4a"
        Text { x: 16; y: 9; width: 260; elide: Text.ElideMiddle; color: Theme.ink; font.pixelSize: 14; text: "Eksport " + Math.min(batch.done + 1, batch.total) + " z " + batch.total + "   " + batch.current }
        Rectangle { x: 16; y: 36; width: 260; height: 3; radius: 2; color: Theme.line; Rectangle { height: 3; radius: 2; color: Theme.accent; width: batch.total ? parent.width * batch.done / batch.total : 0 } }
        Btn { objectName: "exportCancel"; anchors { right: parent.right; rightMargin: 8; verticalCenter: parent.verticalCenter } text: "Przerwij"; onClicked: batch.cancelExport() }
    }
    Rectangle {
        id: toast
        property string undo
        function show(t, u) { tt.text = t; undo = u || ""; opacity = 1; tm.interval = undo || t.length > 70 ? 9000 : 3500; tm.restart() }
        opacity: 0; visible: opacity > 0; z: 6; y: 44; anchors.horizontalCenter: parent.horizontalCenter; radius: 10; color: Theme.ink; width: Math.min(tt.implicitWidth + 32 + (undo ? 76 : 0), win.width - 40); height: 38
        Text { objectName: "toastUndo"; visible: toast.undo; anchors { right: parent.right; rightMargin: 16; verticalCenter: parent.verticalCenter } text: "Cofnij"; color: "#161616"; font.pixelSize: 14; font.weight: Font.DemiBold; font.underline: uh.hovered; Accessible.role: Accessible.Button; Accessible.name: text; HoverHandler { id: uh; cursorShape: Qt.PointingHandCursor }
            TapHandler { gesturePolicy: TapHandler.ReleaseWithinBounds; onTapped: { const u = toast.undo; toast.undo = ""; toast.opacity = 0; if (u === "sync") batch.undoSync(); else batch.restorePreset() } } }
        Text { id: tt; objectName: "toastText"; x: 16; anchors.verticalCenter: parent.verticalCenter; width: parent.width - 32 - (toast.undo ? 76 : 0); elide: Text.ElideMiddle; color: "#161616"; font.pixelSize: 14 }
        Behavior on opacity { NumberAnimation { duration: 180 } }
        Timer { id: tm; onTriggered: toast.opacity = 0 }
    }
}
