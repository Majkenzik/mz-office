import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import MzOffice
import "Studio.js" as Studio

Row {
    id: pdfTools
    required property OfficePage editor
    signal find()
    property string mode: "copy"
    readonly property bool dialogOpen: dialog.visible
    property point notePoint
    property string error
    spacing: 6
    function feedback(value) {
        if (dialog.visible) {
            error = value
            return true
        }
        return false
    }
    function openDialog(kind) {
        dialog.kind = kind
        error = ""
        input.clear()
        replacement.clear()
        dialog.open()
        if (kind !== "list") input.forceActiveFocus()
    }
    function finish() {
        error = ""
        if (dialog.kind === "note") {
            if (!input.text.trim()) return
            editor.annotate(Qt.rect(notePoint.x, notePoint.y, 22, 22), input.text, false)
            if (error) return
            mode = "copy"
        } else if (dialog.kind === "replace") {
            if (!editor.replacePdf(input.text, replacement.text)) return
        }
        dialog.close()
    }
    Connections {
        target: editor
        function onOpened() { pdfTools.mode = "copy" }
    }
    Label {
        visible: Qt.platform.os === "osx"
        text: "PDF  ·  Tylko do odczytu"
        anchors.verticalCenter: parent.verticalCenter
        rightPadding: 12
    }
    ActionButton {
        objectName: "pdfCopy"
        text: "Kopiuj"; hint: "Przeciągnij po tekście, aby go skopiować"
        selected: pdfTools.mode === "copy"
        glyph: "M6 7H15V18H6Z M3 13V3H12"
        onClicked: pdfTools.mode = "copy"
    }
    ActionButton {
        objectName: "pdfHighlight"
        visible: Qt.platform.os !== "osx"
        text: "Podświetl"; hint: "Przeciągnij po fragmencie strony"
        enabled: editor.canAnnotate
        selected: pdfTools.mode === "highlight"
        glyph: "M3 14L14 3L17 6L6 17Z M10 17H17"
        onClicked: pdfTools.mode = "highlight"
    }
    ActionButton {
        objectName: "pdfNote"
        visible: Qt.platform.os !== "osx"
        text: "Komentarz"; hint: "Wskaż miejsce na stronie"
        enabled: editor.canAnnotate
        selected: pdfTools.mode === "note"
        glyph: "M3 3H17V14H9L5 17V14H3Z M6 7H14 M6 10H11"
        onClicked: pdfTools.mode = "note"
    }
    ActionButton {
        objectName: "pdfReplace"
        visible: Qt.platform.os !== "osx"
        text: "Zmień tekst"
        hint: "Zamień pojedynczy fragment na bieżącej stronie"
        enabled: editor.canAnnotate
        onClicked: pdfTools.openDialog("replace")
    }
    ActionButton {
        objectName: "pdfMarks"
        visible: Qt.platform.os !== "osx"
        text: "Adnotacje  " + editor.annotations.length
        onClicked: pdfTools.openDialog("list")
    }
    ActionButton {
        hint: "Wyszukaj  ·  Ctrl+F"
        glyph: "M14.4 8.6A5.8 5.8 0 1 1 2.8 8.6A5.8 5.8 0 1 1 14.4 8.6 M12.7 12.7L17 17"
        onClicked: pdfTools.find()
    }
    Popup {
        id: dialog
        property string kind
        objectName: "pdfDialog"
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: 468; padding: 24
        modal: true; focus: true
        onClosed: editor.forceActiveFocus()
        background: Rectangle { radius: 14; color: "white"; border.color: Studio.rule }
        Overlay.modal: Rectangle { radius: ApplicationWindow.window?.background?.radius ?? 0; color: "#50101828" }
        contentItem: ColumnLayout {
            spacing: 14
            Label {
                font.pixelSize: 20; font.weight: Font.DemiBold
                text: dialog.kind === "note" ? "Dodaj komentarz" : dialog.kind === "replace" ?
                      "Zmień tekst w PDF" : "Adnotacje na stronie " + editor.pageNumber
            }
            Label {
                Layout.fillWidth: true; wrapMode: Text.Wrap
                visible: dialog.kind === "replace" || (dialog.kind === "list" && !editor.annotations.length)
                text: dialog.kind === "replace"
                    ? "Podaj unikalny fragment bieżącej strony. Tylko tekst w jednym obiekcie PDF. Sprawdź wygląd kopii po zmianie."
                    : "Na tej stronie nie ma komentarzy ani podświetleń."
                color: Studio.muted
            }
            TextField {
                id: input
                objectName: "pdfInput"
                visible: dialog.kind !== "list"
                placeholderText: dialog.kind === "note" ? "Treść komentarza" : "Tekst do zmiany"
                Accessible.name: placeholderText
                Layout.fillWidth: true; selectByMouse: true
                onAccepted: if (dialog.kind === "note") pdfTools.finish(); else replacement.forceActiveFocus()
            }
            TextField {
                id: replacement
                objectName: "pdfReplacement"
                visible: dialog.kind === "replace"
                placeholderText: "Nowy tekst"; Accessible.name: placeholderText
                Layout.fillWidth: true; selectByMouse: true
                onAccepted: pdfTools.finish()
            }
            ListView {
                visible: dialog.kind === "list" && count > 0
                Layout.fillWidth: true; Layout.preferredHeight: Math.min(210, contentHeight)
                clip: true
                model: editor.annotations
                ScrollBar.vertical: ScrollBar {}
                delegate: RowLayout {
                    required property var modelData
                    required property int index
                    width: ListView.view.width; height: Math.max(46, comment.implicitHeight + 10)
                    Label {
                        id: comment
                        Layout.fillWidth: true; wrapMode: Text.Wrap
                        textFormat: Text.PlainText
                        text: modelData.text || (modelData.highlight ? "Podświetlenie" : "Komentarz")
                    }
                    ActionButton {
                        text: "Usuń"
                        enabled: editor.canAnnotate && !modelData.locked
                        onClicked: editor.removeAnnotation(index)
                    }
                }
            }
            Label { visible: !!text; text: pdfTools.error; Layout.fillWidth: true; wrapMode: Text.Wrap; color: "#a42c22" }
            RowLayout {
                Item { Layout.fillWidth: true }
                ActionButton { text: dialog.kind === "list" ? "Zamknij" : "Anuluj"; onClicked: dialog.close() }
                ActionButton {
                    objectName: "pdfAccept"
                    text: dialog.kind === "note" ? "Dodaj" : "Zmień"
                    visible: dialog.kind !== "list"
                    enabled: !!input.text.trim() && (dialog.kind !== "replace" || !!replacement.text.trim())
                    primary: true
                    onClicked: pdfTools.finish()
                }
            }
        }
    }
}
