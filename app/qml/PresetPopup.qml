import QtQuick
import QtQuick.Controls.Basic
Popup { // bez przyciemnienia, żeby widzieć zmianę na zdjęciu
    id: p
    objectName: "presets"
    required property Batch batch
    required property PhotoModel photos
    property bool single: true  // otwarte zdjęcie; inaczej: zaznaczone w eksploratorze
    property bool ready: false
    property bool saving: false
    property int groups: 60
    padding: 14; width: 312; focus: true; onAboutToShow: saving = false
    background: Rectangle { color: "#333333"; radius: 12; border.color: "#454545" }
    contentItem: Column {
        spacing: 6
        Item { width: parent.width; height: 34
            Text { height: 34; text: p.saving ? "Nowy preset" : "Presety"; color: Theme.ink; font.pixelSize: 16; font.weight: Font.DemiBold; verticalAlignment: Text.AlignVCenter }
            IconBtn { objectName: "presetNew"; anchors.right: parent.right; y: 2; visible: p.single && !p.saving; enabled: p.ready; glyph: "plus"; hint: "Zapisz ustawienia tego zdjęcia jako preset"; onClicked: { p.saving = true; name.text = ""; p.groups = p.batch.setting("presetGroups", 60); name.forceActiveFocus() } } }
        Text { width: parent.width; visible: !p.single; wrapMode: Text.WordWrap; text: p.photos.selected ? "Kliknij preset, aby nałożyć go na zaznaczone zdjęcia: " + p.photos.selected : "Najpierw zaznacz zdjęcia."; color: Theme.dim; font.pixelSize: 13 }
        Text { width: parent.width; visible: !p.saving && !list.count; wrapMode: Text.WordWrap; lineHeight: 1.2; text: p.single ? "Nie masz jeszcze presetów. Ustaw zdjęcie i zapisz jego wygląd przyciskiem +." : "Nie masz jeszcze presetów. Zapiszesz je w karcie Wywołaj."; color: Theme.dim; font.pixelSize: 13 }
        ListView { id: list; objectName: "presetList"; visible: !p.saving && count; width: parent.width; height: Math.min(contentHeight, 340); clip: true; model: p.batch.presets; boundsBehavior: Flickable.StopAtBounds; ScrollBar.vertical: ScrollBar { }
            delegate: ItemDelegate { id: d; required property int index; required property string modelData; objectName: "preset" + index; width: ListView.view.width; height: 36; enabled: p.single ? p.ready : p.photos.selected > 0 && !p.batch.busy; onClicked: p.batch.applyPreset(index, p.single ? [] : p.photos.selectedPaths())
                contentItem: Text { rightPadding: 28; text: d.modelData; elide: Text.ElideRight; color: Theme.ink; opacity: d.enabled ? 1 : 0.5; font.pixelSize: 14; verticalAlignment: Text.AlignVCenter }
                background: Rectangle { color: d.hovered || d.visualFocus ? "#4a4a4a" : "transparent"; radius: 7 }
                IconBtn { objectName: "presetDel" + d.index; anchors { right: parent.right; rightMargin: 3; verticalCenter: parent.verticalCenter } visible: d.hovered; glyph: "del"; hint: "Usuń preset"; onClicked: p.batch.removePreset(d.index) } } }
        TextField { id: name; objectName: "presetName"; visible: p.saving; width: parent.width; height: 36; placeholderText: "Nazwa"; placeholderTextColor: "#8a8a8a"; maximumLength: 60; color: Theme.ink; font.pixelSize: 14; selectByMouse: true; leftPadding: 10; background: Rectangle { radius: 8; color: "#242424"; border.width: name.activeFocus ? 1 : 0; border.color: Theme.accent } onAccepted: if (go.enabled) go.clicked() }
        Column { visible: p.saving; width: parent.width
            Repeater { model: [[1, "Balans bieli"], [2, "Ekspozycja"], [4, "Kontrast, światła i cienie"], [8, "Jaskrawość i nasycenie"], [16, "Warstwy dopasowań (bez masek)"], [64, "Wstawiona grafika, np. logo"], [32, "Parametry separacji"]]
                Check { required property var modelData; objectName: "presetG" + modelData[0]; width: 284; text: modelData[1]; checked: p.groups & modelData[0]; onToggled: { p.groups ^= modelData[0]; checked = Qt.binding(() => !!(p.groups & modelData[0])) } } } }
        Row { visible: p.saving; anchors.right: parent.right; topPadding: 6; spacing: 8
            Btn { text: "Anuluj"; onClicked: p.saving = false }
            Btn { id: go; objectName: "presetSave"; primary: true; enabled: name.text.trim() && p.groups > 0; text: p.batch.presets.some(x => x.toLowerCase() === name.text.trim().toLowerCase()) ? "Zastąp" : "Zapisz"; onClicked: if (p.batch.savePreset(name.text, p.groups)) { p.batch.setSetting("presetGroups", p.groups); p.saving = false } } }
    }
}
