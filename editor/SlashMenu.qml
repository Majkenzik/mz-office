import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import MzOffice

Popup {
    id: box
    objectName: "slashMenu"
    required property OfficePage editor
    signal picture()
    property bool hasPicker: false
    property bool table: false
    property bool literal: true
    readonly property var tableActions: [
        ["↓", "Wiersz poniżej", "dodaj wiersz row", "InsertRowsAfter"],
        ["→", "Kolumna po prawej", "dodaj kolumnę column", "InsertColumnsAfter"],
        ["↑", "Wiersz powyżej", "nad row", "InsertRowsBefore"],
        ["←", "Kolumna po lewej", "przed column", "InsertColumnsBefore"],
        ["−", "Usuń wiersz", "delete row", "DeleteRows"],
        ["−", "Usuń kolumnę", "delete column", "DeleteColumns"]
    ]
    readonly property var textActions: [
        ["H1", "Nagłówek 1", "tytuł heading h1", "Heading 1"],
        ["H2", "Nagłówek 2", "podtytuł heading h2", "Heading 2"],
        ["H3", "Nagłówek 3", "heading h3", "Heading 3"],
        ["▦", "Tabela", "tabela siatka table", "table"],
        ["▧", "Obraz", "zdjęcie obraz grafika image png jpeg", "picture"],
        ["¶", "Zwykły tekst", "akapit normalny paragraph", "Standard"],
        ["•", "Lista punktowana", "punkt bullets", "DefaultBullet"],
        ["1.", "Lista numerowana", "liczby number", "DefaultNumbering"],
        ["↵", "Podział strony", "nowa strona page break", "InsertPagebreak"],
        ["T", "Wyczyść formatowanie", "usuń styl clear", "ResetAttributes"]
    ]
    readonly property var actions: editor.tools.InTable ? tableActions.concat(textActions) : textActions
    function normalize(value) {
        return value.toLowerCase().normalize("NFD").replace(/[\u0300-\u036f]/g, "").replace(/ł/g,"l")
    }
    readonly property var filtered: actions.filter(a => (hasPicker || a[3] !== "picture") && normalize(a[1] + " " + a[2]).includes(normalize(filter.text)))
    function show(asLiteral, tableOnly) {
        if (!editor.ready || editor.pdf || editor.sheet) return
        literal = asLiteral
        table = !!tableOnly
        filter.clear()
        rows.value = 3
        cols.value = 3
        results.currentIndex = 0
        open()
        positionNearCaret()
        if (table) rows.forceActiveFocus()
        else filter.forceActiveFocus()
    }
    function positionNearCaret() {
        const pos = editor.mapToItem(parent, editor.caret.x, editor.caret.y + editor.caret.height)
        x = Math.max(12, Math.min(pos.x, parent.width - width - 12))
        y = Math.max(10, Math.min(pos.y + height + 12 > parent.height ?
                    pos.y - editor.caret.height - height - 6 : pos.y + 6, parent.height - height - 12))
    }
    function choose(index) {
        if (index < 0 || index >= filtered.length) return
        const action = filtered[index][3]
        if (action === "table") {
            table = true
            rows.forceActiveFocus()
            positionNearCaret()
            return
        }
        close()
        if (action === "picture") { picture(); return }
        if (action.startsWith("Heading") || action === "Standard") editor.apply("style", action)
        else editor.command(action)
    }
    function addTable() {
        const r = rows.value, c = cols.value
        close()
        editor.insertTable(r, c)
    }
    function writeLiteral() {
        const value = filter.text
        close()
        editor.typeSlash(value)
    }

    parent: Overlay.overlay
    width: 310
    height: table ? 216 : 330
    padding: 10
    modal: true
    focus: true
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    onClosed: editor.forceActiveFocus()
    background: Rectangle {
        color: "white"; border.color: "#cfdad4"; radius: 11
        Rectangle { z: -1; y: 4; width: parent.width; height: parent.height; radius: 12; color: "#0f163928" }
    }
    Overlay.modal: Item {}
    contentItem: Item {
        ColumnLayout {
            anchors.fill: parent
            visible: !box.table
            spacing: 6
            TextField {
                id: filter
                objectName: "slashQuery"
                Layout.fillWidth: true
                Layout.preferredHeight: 36
                placeholderText: "Wpisz polecenie…"
                Accessible.name: "Wyszukaj polecenie"
                leftPadding: 28
                Label { x: 11; anchors.verticalCenter: parent.verticalCenter; text: "/"; color: "#127552"; font.bold: true }
                background: Rectangle { radius: 6; color: "#f0f5f2" }
                onTextEdited: {
                    results.currentIndex = 0
                    if (box.literal && (!box.filtered.length || text.startsWith(" "))) box.writeLiteral()
                }
                Keys.onPressed: event => {
                    if (event.key === Qt.Key_Down || event.key === Qt.Key_Up) {
                        if (results.count > 0) results.currentIndex = (results.currentIndex + results.count
                                             + (event.key === Qt.Key_Up ? -1 : 1)) % results.count
                    } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter || event.key === Qt.Key_Tab) {
                        box.choose(results.currentIndex)
                    } else if (event.key === Qt.Key_Backspace && !text.length) box.close()
                    else if (event.key === Qt.Key_Escape) {
                        if (box.literal) box.writeLiteral()
                        else box.close()
                    } else return
                    event.accepted = true
                }
            }
            ListView {
                id: results
                Layout.fillWidth: true; Layout.fillHeight: true
                model: box.filtered
                clip: true
                highlightMoveDuration: 0
                ScrollBar.vertical: ScrollBar {}
                delegate: ItemDelegate {
                    required property var modelData
                    required property int index
                    width: ListView.view.width; height: 39
                    Accessible.name: modelData[1]
                    background: Rectangle { radius: 6; color: parent.highlighted || parent.hovered ? "#e9f4ec" : "transparent" }
                    highlighted: ListView.isCurrentItem
                    contentItem: Row {
                        spacing: 6
                        Label { width: 30; text: modelData[0]; font.weight: Font.DemiBold; color: "#137150"; horizontalAlignment: Text.AlignHCenter }
                        Label { text: modelData[1]; color: "#263c32" }
                    }
                    onClicked: box.choose(index)
                }
                Label { anchors.centerIn: parent; visible: !results.count; text: "Brak pasujących poleceń" }
            }
            Label {
                text: "↑ ↓  wybierz      Enter  wstaw      Esc  " + (box.literal ? "wpisz tekst" : "wróć")
                color: "#64746a"; font.pixelSize: 12; leftPadding: 5
            }
        }
        ColumnLayout {
            anchors.fill: parent; anchors.margins: 6
            visible: box.table
            spacing: 8
            Label { text: "Wstaw tabelę"; font.pixelSize: 18; font.bold: true }
            RowLayout {
                Label { text: "Wiersze"; Layout.fillWidth: true }
                SpinBox {
                    id: rows
                    objectName: "tableRows"
                    from: 1; to: 30; value: 3
                    Accessible.name: "Wiersze"
                    KeyNavigation.priority: KeyNavigation.BeforeItem
                    KeyNavigation.tab: cols
                }
            }
            RowLayout {
                Label { text: "Kolumny"; Layout.fillWidth: true }
                SpinBox {
                    id: cols
                    objectName: "tableColumns"
                    from: 1; to: 12; value: 3
                    Accessible.name: "Kolumny"
                    KeyNavigation.priority: KeyNavigation.BeforeItem
                    KeyNavigation.backtab: rows
                    KeyNavigation.tab: insertButton
                }
            }
            RowLayout {
                Item { Layout.fillWidth: true }
                ActionButton { text: "Anuluj"; onClicked: box.close() }
                ActionButton {
                    id: insertButton
                    objectName: "insertTable"
                    primary: true
                    text: "Wstaw " + rows.value + " × " + cols.value
                    onClicked: box.addTable()
                }
            }
        }
    }
    Shortcut { sequence: "Return"; enabled: box.visible && box.table; onActivated: box.addTable() }
}
