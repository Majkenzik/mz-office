import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import MzOffice
import "Studio.js" as Studio

Popup {
    id: box
    objectName: "renameSheetDialog"
    required property OfficePage editor
    property string error
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: 410
    padding: 22
    modal: true
    focus: true
    closePolicy: Popup.CloseOnEscape
    background: Rectangle { radius: 12; color: "white"; border.color: Studio.border }
    Overlay.modal: Rectangle { radius: ApplicationWindow.window?.background?.radius ?? 0; color: "#50101828" }
    function show() {
        error = ""
        input.text = editor.sheets[editor.currentSheet] || ""
        open()
        input.forceActiveFocus()
        input.selectAll()
    }
    function apply() {
        error = editor.renameSheet(input.text)
        if (!error) close()
        else input.forceActiveFocus()
    }
    onClosed: editor.forceActiveFocus()
    contentItem: ColumnLayout {
        spacing: 15
        Label {
            text: "Zmień nazwę karty"
            font.pixelSize: 20; font.weight: Font.DemiBold
            color: Studio.ink
        }
        TextField {
            id: input
            objectName: "sheetName"
            Layout.fillWidth: true
            Layout.preferredHeight: 36
            Accessible.name: "Nazwa karty"
            selectByMouse: true
            onTextEdited: box.error = ""
            onAccepted: box.apply()
            background: Rectangle {
                radius: 6
                color: Studio.canvas
                border.color: box.error ? "#ad382f" : input.activeFocus ? Studio.accent : Studio.border
            }
        }
        Label {
            Layout.fillWidth: true; wrapMode: Text.Wrap
            color: "#a12f25"
            text: box.error
            visible: !!text
        }
        RowLayout {
            Item { Layout.fillWidth: true }
            ActionButton { text: "Anuluj"; onClicked: box.close() }
            ActionButton {
                text: "Zmień nazwę"; primary: true
                enabled: !!input.text.trim()
                onClicked: box.apply()
            }
        }
    }
}
