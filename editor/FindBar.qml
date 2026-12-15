import QtQuick
import QtQuick.Controls
import MzOffice
import "Studio.js" as Studio

Row {
    id: bar
    required property OfficePage writer
    property bool missing: false
    property bool matched: false
    property bool matchCase: false
    property bool words: false
    readonly property bool compact: parent.width < 900
    signal resultMessage(string value)
    visible: false
    spacing: 5

    property bool replacing: false
    function show(withReplacement) {
        delay.stop()
        replacing = !!withReplacement
        if (!writer.pdf && writer.highlights.length === 1) {
            const selected = writer.selectedText()
            if (selected.length <= 160 && !selected.includes("\n"))
                query.text = selected
        }
        missing = false
        matched = false
        visible = true
        query.forceActiveFocus()
        query.selectAll()
    }
    function run(backward) {
        delay.stop()
        matched = false
        missing = false
        if (query.text.length)
            writer.findText(query.text, backward, matchCase, words)
    }
    function replaceOne() {
        delay.stop()
        if (!matched || !writer.replaceSelection(query.text, substitute.text, matchCase)) {
            run(false)
            return
        }
        bar.dismiss()
    }
    function replaceAll() {
        delay.stop()
        if (writer.replaceAll(query.text, substitute.text, matchCase, words)) {
            bar.dismiss()
            bar.resultMessage(substitute.text.length ? "Zamieniono wszystkie wystąpienia" : "Usunięto wszystkie wystąpienia")
        }
    }
    function dismiss() {
        visible = false
        writer.forceActiveFocus()
    }
    onVisibleChanged: if (!visible) delay.stop()

    Timer {
        id: delay
        interval: 230
        onTriggered: bar.run(false)
    }
    Connections {
        target: bar.writer
        function onSearchResult(term, found) {
            if (query.text === term) {
                bar.missing = !found
                bar.matched = found
            }
        }
        function onFileChanged() {
            query.clear()
            substitute.clear()
            bar.matchCase = false
            bar.words = false
            bar.visible = false
        }
        function onActiveFocusChanged() {
            if (bar.writer.activeFocus) bar.visible = false
        }
    }
    TextField {
        id: query
        objectName: "findQuery"
        width: bar.replacing ? (bar.compact ? 144 : 236) : (bar.compact ? 256 : 332)
        height: 34
        leftPadding: 12
        rightPadding: bar.missing ? (bar.compact ? 24 : 120) : 12
        placeholderText: "Znajdź w dokumencie"
        Accessible.name: placeholderText
        selectByMouse: true
        background: Rectangle {
            radius: 7
            color: "white"
            border.color: bar.missing ? "#b9584b" : query.activeFocus ? Studio.accent : Studio.border
        }
        Label {
            visible: bar.missing
            anchors.right: parent.right
            anchors.rightMargin: 10
            anchors.verticalCenter: parent.verticalCenter
            text: bar.compact ? "∅" : "Brak wyników"
            Accessible.name: "Brak wyników"
            color: "#aa4235"
            font.pixelSize: 13
        }
        onTextEdited: {
            bar.missing = false
            bar.matched = false
            delay.restart()
        }
        Keys.onPressed: event => {
            if (event.key === Qt.Key_Escape) {
                bar.dismiss()
                event.accepted = true
            } else if (event.key === Qt.Key_Enter || event.key === Qt.Key_Return || event.key === Qt.Key_F3) {
                bar.run(!!(event.modifiers & Qt.ShiftModifier))
                event.accepted = true
            }
        }
    }
    ActionButton {
        objectName: "matchCase"
        selected: bar.matchCase
        text: "Aa"
        hint: "Rozróżniaj wielkie i małe litery"
        onClicked: { bar.matchCase = !bar.matchCase; bar.run(false) }
    }
    ActionButton {
        objectName: "wholeWords"
        selected: bar.words
        glyph: "M3 5V15 M17 5V15 M7 11Q10 7 13 10V14 M13 11C6 10 6 16 13 13"
        hint: "Tylko całe słowa"
        onClicked: { bar.words = !bar.words; bar.run(false) }
    }
    ActionButton {
        hint: "Poprzedni wynik  ·  Shift+Enter"
        glyph: "M5 12L10 7L15 12"
        enabled: query.text.length > 0
        onClicked: bar.run(true)
    }
    ActionButton {
        hint: "Następny wynik  ·  Enter"
        glyph: "M5 8L10 13L15 8"
        enabled: query.text.length > 0
        onClicked: bar.run(false)
    }
    TextField {
        id: substitute
        objectName: "replacement"
        visible: bar.replacing
        width: bar.compact ? 114 : 175; height: 34; selectByMouse: true
        placeholderText: "Zamień na…"
        Accessible.name: placeholderText
        background: Rectangle { radius: 7; color: "white"; border.color: substitute.activeFocus ? Studio.accent : Studio.border }
        Keys.onEscapePressed: bar.dismiss()
        onAccepted: if (query.text.length) bar.replaceOne()
    }
    ActionButton {
        objectName: "replaceOne"
        visible: !bar.writer.sheet && !bar.writer.pdf
        enabled: !bar.replacing || !!query.text
        text: bar.replacing ? (substitute.text ? "Zamień" : "Usuń") : "Zamień…"
        hint: "Zamień zaznaczony wynik  ·  Ctrl+H"
        onClicked: {
            if (bar.replacing) bar.replaceOne()
            else {
                bar.replacing = true
                substitute.forceActiveFocus()
            }
        }
    }
    ActionButton {
        objectName: "replaceAll"
        visible: bar.replacing
        enabled: !!query.text && !bar.missing
        text: substitute.text ? "Zamień wszystko" : "Usuń wszystkie"
        hint: "W całym dokumencie  ·  Cofnij przez Ctrl+Z"
        onClicked: bar.replaceAll()
    }
    ActionButton {
        hint: "Zamknij wyszukiwanie  ·  Esc"
        glyph: "M5 5L15 15 M5 15L15 5"
        onClicked: bar.dismiss()
    }
}
