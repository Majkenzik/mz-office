import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import MzOffice
import "Studio.js" as Studio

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
    // Keep incomplete dimensions in the menu while the user is still typing.
    readonly property var sizeQuery: /^(?:tab|tabela|table)\s+(\d*)\s*(?:[x×*]\s*(\d*)\s*)?$/.exec(normalize(filter.text))
    readonly property bool badSize: !!sizeQuery && ((!!sizeQuery[1] && (Number(sizeQuery[1]) < 1 || Number(sizeQuery[1]) > rows.to))
                                    || (!!sizeQuery[2] && (Number(sizeQuery[2]) < 1 || Number(sizeQuery[2]) > cols.to)))
    readonly property bool sized: !!sizeQuery && !!sizeQuery[1] && !!sizeQuery[2] && !badSize
    readonly property var filtered: sizeQuery ? textActions.filter(a => a[3] === "table")
        : actions.filter(a => (hasPicker || a[3] !== "picture") && normalize(a[1] + " " + a[2]).includes(normalize(filter.text)))
    function show(asLiteral, tableOnly) {
        if (!editor.ready || editor.pdf || editor.sheet) return
        literal = asLiteral
        table = !!tableOnly
        filter.clear()
        rows.value = 3
        cols.value = 3
        gridPointer.preview = false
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
            if (badSize) { filter.forceActiveFocus(); return }
            if (sizeQuery) {
                rows.value = Number(sizeQuery[1]) || 3
                cols.value = Number(sizeQuery[2]) || 3
                if (sized) { addTable(); return }
            }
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
    function addTable(r = grid.rowCount, c = grid.colCount) {
        close()
        editor.insertTable(r, c)
    }
    function writeLiteral() {
        const value = filter.text
        close()
        editor.typeSlash(value)
    }

    component Step: Rectangle {
        required property string sign
        required property bool hot
        implicitWidth: 30; implicitHeight: 30
        y: 2; radius: 5
        color: hot ? Studio.tint : "transparent"
        Label { anchors.centerIn: parent; text: parent.sign; color: Studio.deep; font.pixelSize: 19 }
    }
    component Dimension: SpinBox {
        id: field
        required property int previewValue
        Layout.fillWidth: true
        from: 1; value: 3
        implicitHeight: 34
        padding: 0
        leftPadding: 34
        rightPadding: 34
        KeyNavigation.priority: KeyNavigation.BeforeItem
        onValueModified: gridPointer.preview = false
        background: Rectangle {
            radius: 6
            color: Studio.canvas
            border.color: field.activeFocus ? Studio.accent : Studio.border
        }
        contentItem: Text {
            text: gridPointer.preview ? field.previewValue : field.value
            verticalAlignment: Text.AlignVCenter
            horizontalAlignment: Text.AlignHCenter
            color: Studio.ink
            font.weight: Font.DemiBold
        }
        up.indicator: Step {
            id: increment
            x: field.width - width - 2
            sign: "+"
            hot: field.up.hovered || field.up.pressed
            opacity: field.value === field.to ? 0.4 : 1
        }
        down.indicator: Step {
            id: decrement
            x: 2
            sign: "−"
            hot: field.down.hovered || field.down.pressed
            opacity: field.value === field.from ? 0.4 : 1
        }
    }

    parent: Overlay.overlay
    width: 310
    height: table ? 344 : 330
    padding: 10
    modal: true
    focus: true
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    onClosed: editor.forceActiveFocus()
    background: Rectangle {
        color: "white"; border.color: Studio.border; radius: 11
        Rectangle { z: -1; y: 4; width: parent.width; height: parent.height; radius: 12; color: "#0f101828" }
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
                Label { x: 11; anchors.verticalCenter: parent.verticalCenter; text: "/"; color: Studio.deep; font.bold: true }
                background: Rectangle { radius: 6; color: Studio.tint }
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
                    enabled: !box.badSize
                    Accessible.name: actionTitle.text
                    background: Rectangle { radius: 6; color: parent.highlighted || parent.hovered ? Studio.tint : "transparent" }
                    highlighted: ListView.isCurrentItem
                    contentItem: Row {
                        spacing: 6
                        Label { width: 30; text: modelData[0]; font.weight: Font.DemiBold; color: Studio.deep; horizontalAlignment: Text.AlignHCenter }
                        Label {
                            id: actionTitle
                            text: modelData[1] + (box.sized ? "  ·  " + Number(box.sizeQuery[1])
                                    + " × " + Number(box.sizeQuery[2]) : "")
                            color: box.badSize ? "#a13330" : Studio.ink
                        }
                    }
                    onClicked: box.choose(index)
                }
                Label { anchors.centerIn: parent; visible: !results.count; text: "Brak pasujących poleceń" }
            }
            Label {
                text: box.badSize ? "Wybierz 1–30 wierszy i 1–12 kolumn."
                      : box.sizeQuery || (box.filtered.length === 1 && box.filtered[0][3] === "table")
                      ? "Wiersze × kolumny   ·   np. /tab 4x3"
                      : "↑ ↓  wybierz      Enter  wstaw      Esc  " + (box.literal ? "wpisz tekst" : "wróć")
                color: box.badSize ? "#a13330" : Studio.muted; font.pixelSize: 12; leftPadding: 5
            }
        }
        ColumnLayout {
            anchors.fill: parent; anchors.margins: 6
            visible: box.table
            spacing: 8
            RowLayout {
                Label { text: "Wstaw tabelę"; font.pixelSize: 18; font.weight: Font.DemiBold; Layout.fillWidth: true }
                Label {
                    objectName: "tableSize"
                    text: grid.rowCount + " × " + grid.colCount
                    font.weight: Font.DemiBold
                    color: Studio.deep
                    Accessible.name: "Wiersze i kolumny  " + text
                }
            }
            Item {
                id: grid
                objectName: "tableGrid"
                Layout.fillWidth: true
                Layout.preferredHeight: 152
                readonly property int rowCount: gridPointer.preview ? gridPointer.row : rows.value
                readonly property int colCount: gridPointer.preview ? gridPointer.column : cols.value
                readonly property int gridRows: 8
                readonly property real dx: width / cols.to
                readonly property real dy: height / gridRows
                Repeater {
                    model: cols.to * grid.gridRows
                    Rectangle {
                        required property int index
                        readonly property int row: Math.floor(index / cols.to)
                        readonly property int column: index % cols.to
                        readonly property bool selected: row < grid.rowCount && column < grid.colCount
                        x: Math.round(column * grid.dx) + 1
                        y: row * grid.dy + 1
                        width: Math.round((column + 1) * grid.dx) - x - 2
                        height: grid.dy - 3
                        radius: 3
                        border.color: selected ? Studio.accent : Studio.border
                        color: selected ? Studio.highlight : Studio.canvas
                    }
                }
                MouseArea {
                    id: gridPointer
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    property bool preview: false
                    readonly property int column: Math.min(cols.to, Math.max(1, Math.floor(mouseX / grid.dx) + 1))
                    readonly property int row: Math.min(grid.gridRows, Math.max(1, Math.floor(mouseY / grid.dy) + 1))
                    onPositionChanged: preview = containsMouse
                    onExited: preview = false
                    onClicked: box.addTable(row, column)
                }
            }
            RowLayout {
                spacing: 12
                ColumnLayout {
                    Label { text: "Wiersze"; font.pixelSize: 13; color: Studio.text }
                    Dimension {
                        id: rows
                        objectName: "tableRows"
                        to: 30
                        previewValue: gridPointer.row
                        Accessible.name: "Wiersze"
                        KeyNavigation.tab: cols
                    }
                }
                ColumnLayout {
                    Label { text: "Kolumny"; font.pixelSize: 13; color: Studio.text }
                    Dimension {
                        id: cols
                        objectName: "tableColumns"
                        to: 12
                        previewValue: gridPointer.column
                        Accessible.name: "Kolumny"
                        KeyNavigation.backtab: rows
                        KeyNavigation.tab: insertButton
                    }
                }
            }
            RowLayout {
                Item { Layout.fillWidth: true }
                ActionButton { text: "Anuluj"; onClicked: box.close() }
                ActionButton {
                    id: insertButton
                    objectName: "insertTable"
                    primary: true
                    text: "Wstaw"
                    onClicked: box.addTable()
                }
            }
        }
    }
    Shortcut { sequence: "Return"; enabled: box.visible && box.table; onActivated: box.addTable() }
}
