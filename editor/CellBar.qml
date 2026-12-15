import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import MzOffice
import "Studio.js" as Studio

Rectangle {
    id: bar
    required property OfficePage editor
    color: "#ffffff"
    function selectAddress() {
        address.forceActiveFocus()
        address.selectAll()
    }
    function start(value, replace) {
        formula.forceActiveFocus()
        formula.text = value
        formula.edited = replace
        formula.cursorPosition = value.length
        if (!replace) formula.deselect()
    }
    function complete(direction) {
        if (!formula.activeFocus) return true
        const text = formula.text
        if (!editor.setCell(text, direction, formula.edited)) return false
        formula.editing = false
        editor.forceActiveFocus()
        return true
    }
    Connections {
        target: editor
        function onEditCell(start, replace) { bar.start(start, replace) }
        function onCellChanged() {
            if (!formula.activeFocus) formula.text = editor.formula
            if (!address.activeFocus) address.text = editor.address
        }
    }
    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 8; anchors.rightMargin: 10
        spacing: 6
        TextField {
            id: address
            objectName: "cellAddress"
            Layout.preferredWidth: 105; Layout.preferredHeight: 29
            Accessible.name: "Adres komórki lub zakres"
            horizontalAlignment: Text.AlignHCenter
            text: editor.address
            selectByMouse: true
            color: Studio.deep; font.weight: Font.DemiBold
            background: Rectangle { radius: 5; color: Studio.tint; border.color: address.activeFocus ? Studio.accent : "transparent" }
            onAccepted: {
                if (!editor.goTo(text)) { text = editor.address; selectAll() }
            }
            onActiveFocusChanged: if (!activeFocus) text = editor.address
            Keys.onEscapePressed: editor.forceActiveFocus()
        }
        Label { text: "ƒx"; font.italic: true; color: Studio.subtle; leftPadding: 6; rightPadding: 4 }
        TextField {
            id: formula
            objectName: "formula"
            Layout.fillWidth: true; Layout.preferredHeight: 30
            Accessible.name: "Wartość lub formuła"
            placeholderText: "Wpisz wartość lub formułę"
            selectByMouse: true
            property bool editing: false
            property bool edited: false
            onTextEdited: edited = true
            background: Rectangle { radius: 5; color: "white"; border.color: formula.activeFocus ? Studio.accent : "transparent" }
            onActiveFocusChanged: {
                if (activeFocus) { editing = true; edited = false }
                else if (editing) {
                    editing = false
                    if (edited) editor.setCell(text, 0)
                }
            }
            Keys.onPressed: event => {
                if (event.key === Qt.Key_Escape) {
                    editing = false
                    text = editor.formula
                    editor.forceActiveFocus()
                } else if ([Qt.Key_Return, Qt.Key_Enter, Qt.Key_Tab, Qt.Key_Backtab].includes(event.key)) {
                    const d = event.key === Qt.Key_Tab || event.key === Qt.Key_Backtab ? 2 : 1
                    bar.complete(event.modifiers & Qt.ShiftModifier ? -d : d)
                } else return
                event.accepted = true
            }
        }
        ActionButton {
            visible: formula.activeFocus
            hint: "Anuluj  ·  Esc"
            glyph: "M5 5L15 15 M5 15L15 5"
            onClicked: { formula.editing = false; formula.text = editor.formula; editor.forceActiveFocus() }
        }
        ActionButton {
            visible: formula.activeFocus
            hint: "Zatwierdź  ·  Enter"
            glyph: "M3 10L8 15L17 5"
            onClicked: bar.complete(0)
        }
    }
    Rectangle { width: parent.width; height: 1; color: Studio.rule; anchors.bottom: parent.bottom }
}
