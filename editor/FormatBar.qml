import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import MzOffice

Row {
    id: tools
    required property OfficePage editor
    required property real available
    signal showMenu(bool table)
    signal requestSum()
    signal find()
    signal renameSheet()
    spacing: available < 970 ? 2 : 5

    component Tool: ActionButton {
        required property string actionName
        objectName: actionName
        selected: tools.editor.tools[actionName] === true && !["Undo","Redo"].includes(actionName)
        onClicked: tools.editor.command(actionName)
    }
    component Divider: Rectangle {
        width: 1; height: 18; color: "#dce2df"
        anchors.verticalCenter: parent.verticalCenter
    }
    component Choice: ComboBox {
        id: choice
        leftPadding: 9; rightPadding: 22
        contentItem: Text {
            text: choice.displayText; font: choice.font; color: "#263f34"
            elide: Text.ElideRight; verticalAlignment: Text.AlignVCenter
        }
        indicator: Label {
            x: choice.width - 18; y: (choice.height - height) / 2 - 2
            font.pixelSize: 13; text: "⌄"; color: "#476457"
        }
        height: 32
        focusPolicy: Qt.ClickFocus
        font.pixelSize: 13
        background: Rectangle {
            radius: 6
            color: parent.hovered ? "#edf2ee" : "white"
            border.color: parent.visualFocus ? "#23845f" : "#dce3df"
        }
    }

    Tool { actionName: "Undo"; hint: "Cofnij  ·  Ctrl+Z"; enabled: editor.tools.Undo === true; glyph: "M7 4L3 8L7 12 M3 8H12A4 4 0 0 1 12 16H9" }
    Tool { actionName: "Redo"; hint: "Ponów  ·  Ctrl+Shift+Z"; enabled: editor.tools.Redo === true; glyph: "M13 4L17 8L13 12 M17 8H8A4 4 0 0 0 8 16H11" }
    Divider {}
    Choice {
        visible: !editor.sheet && tools.available >= 840
        objectName: "paraStyle"
        width: 127
        Accessible.name: "Styl akapitu"
        model: ["Zwykły tekst", "Tytuł", "Nagłówek 1", "Nagłówek 2", "Nagłówek 3"]
        readonly property var styles: ["Standard", "Title", "Heading 1", "Heading 2", "Heading 3"]
        displayText: model[styles.indexOf(editor.tools.StyleApply)] || "Styl akapitu"
        onActivated: editor.apply("style", styles[currentIndex])
    }
    Choice {
        objectName: "fontFace"
        visible: tools.available >= (editor.sheet ? 870 : 1010)
        width: 144
        Accessible.name: "Krój pisma"
        model: ["Adwaita Sans", "Liberation Serif", "Liberation Sans", "Liberation Mono", "Noto Sans", "Noto Serif", "DejaVu Sans", "DejaVu Serif"]
        displayText: editor.tools.CharFontName || "Czcionka"
        onActivated: editor.apply("font", currentText)
    }
    Choice {
        objectName: "fontSize"
        width: 62
        Accessible.name: "Rozmiar w punktach"
        model: ["8","9","10","11","12","14","16","18","20","24","28","32","36","48","60","72"]
        displayText: editor.tools.FontHeight || "–"
        onActivated: editor.apply("size", currentText)
    }
    Divider {}
    Tool { actionName: "Bold"; hint: "Pogrubienie  ·  Ctrl+B"; glyph: "M6 3.5V16.5H11.5A3.5 3.5 0 0 0 14.5 9.5H6 M6 3.5H11A3 3 0 0 1 11 9.5 M6.8 3.5V16.5" }
    Tool { actionName: "Italic"; hint: "Kursywa  ·  Ctrl+I"; glyph: "M9 3.5H16 M4 16.5H11 M12.5 3.5L7.5 16.5" }
    Tool { actionName: "Underline"; hint: "Podkreślenie  ·  Ctrl+U"; glyph: "M5.5 3V9A4.5 4.5 0 0 0 14.5 9V3 M4.5 17H15.5" }
    ActionButton {
        id: paint
        hint: "Kolor tekstu"
        glyph: "M5 13L10 3L15 13 M7 10H13 M4 17H16"
        onClicked: colors.open()
        Popup {
            id: colors
            y: paint.height + 5
            padding: 10
            background: Rectangle { radius: 9; color: "white"; border.color: "#d2ddd6" }
            contentItem: Grid {
                columns: 4; spacing: 5
                Repeater {
                    model: ["#172d21", "#66736c", "#ac253b", "#bb5815", "#0f7653", "#1266a4", "#8144ae", "#ffffff"]
                    delegate: AbstractButton {
                        required property string modelData
                        implicitHeight: 28; implicitWidth: 28
                        Accessible.name: modelData
                        background: Rectangle { color: parent.modelData; radius: 14; border.color: parent.hovered ? "#233426" : "#dce6e1" }
                        onClicked: { colors.close(); editor.apply("color", modelData) }
                    }
                }
            }
        }
    }
    Divider {}
    Tool { actionName: editor.sheet ? "AlignLeft" : "LeftPara"; hint: "Wyrównaj do lewej" + (editor.sheet ? "" : "  ·  Ctrl+L"); glyph: "M3 4H17 M3 8H12 M3 12H17 M3 16H10" }
    Tool { actionName: editor.sheet ? "AlignHorizontalCenter" : "CenterPara"; hint: "Wyśrodkuj" + (editor.sheet ? "" : "  ·  Ctrl+E"); glyph: "M3 4H17 M6 8H14 M3 12H17 M6 16H14" }
    Tool { actionName: editor.sheet ? "AlignRight" : "RightPara"; hint: "Wyrównaj do prawej" + (editor.sheet ? "" : "  ·  Ctrl+R"); glyph: "M3 4H17 M8 8H17 M3 12H17 M10 16H17" }
    Tool { visible: !editor.sheet; actionName: "JustifyPara"; hint: "Wyjustuj  ·  Ctrl+J"; glyph: "M3 4H17 M3 8H17 M3 12H17 M3 16H17" }
    Divider {}
    Tool { visible: !editor.sheet; actionName: "DefaultBullet"; hint: "Lista punktowana"; glyph: "M3 5H3.5 M3 10H3.5 M3 15H3.5 M7.5 5H17 M7.5 10H17 M7.5 15H17" }
    Tool { visible: !editor.sheet; actionName: "DefaultNumbering"; hint: "Lista numerowana"; glyph: "M2 4H3V7 M2 12Q4 10 4 12L2 15H4 M8 5H17 M8 10H17 M8 15H17" }
    ActionButton {
        visible: !editor.sheet
        objectName: "tableTool"
        selected: !!editor.tools.InTable
        hint: editor.tools.InTable ? "Edytuj wiersze i kolumny  ·  Ctrl+/" : "Wstaw tabelę"
        glyph: "M2 3H18V17H2Z M2 8H18 M2 12.5H18 M7 3V17 M12.5 3V17"
        onClicked: tools.showMenu(!editor.tools.InTable)
    }
    ActionButton {
        visible: !editor.sheet
        objectName: "commands"
        hint: "Polecenia  ·  /"
        glyph: "M7 17L13 3"
        onClicked: tools.showMenu(false)
    }
    Tool { visible: editor.sheet; actionName: "NumberFormatPercent"; hint: "Format procentowy"; text: "%" }
    Tool { visible: editor.sheet; actionName: "NumberFormatCurrency"; hint: "Format walutowy"; glyph: "M15 5C7 -2 1 15 11 16Q13 17 15 15 M4 8H12 M4 12H12" }
    ActionButton {
        visible: editor.sheet
        objectName: "autoSum"
        text: "Σ"
        hint: "Autosumowanie  ·  Alt+="
        onClicked: tools.requestSum()
    }
    ActionButton {
        id: more
        visible: editor.sheet
        objectName: "sheetMore"
        hint: "Zakresy, wiersze, kolumny i karty"
        glyph: "M4 10H4.4 M9.8 10H10.2 M15.6 10H16"
        onClicked: sheetOptions.open()
        Menu {
            id: sheetOptions
            y: more.height
            x: more.width - width
            MenuItem { text: "Wypełnij w dół    Ctrl+D"; onTriggered: editor.fillRange(true) }
            MenuItem { text: "Wypełnij w prawo    Ctrl+R"; onTriggered: editor.fillRange(false) }
            MenuSeparator {}
            MenuItem { text: "Wstaw wiersze powyżej"; onTriggered: editor.command("InsertRowsBefore") }
            MenuItem { text: "Wstaw kolumny po lewej"; onTriggered: editor.command("InsertColumnsBefore") }
            MenuItem { text: "Usuń wiersze"; onTriggered: editor.command("DeleteRows") }
            MenuItem { text: "Usuń kolumny"; onTriggered: editor.command("DeleteColumns") }
            MenuSeparator {}
            MenuItem { text: "Format liczbowy"; onTriggered: editor.command("NumberFormatDecimal") }
            MenuItem { text: "Format daty"; onTriggered: editor.command("NumberFormatDate") }
            MenuItem { text: "Format domyślny"; onTriggered: editor.command("NumberFormatStandard") }
            MenuSeparator {}
            MenuItem { text: "Zmień nazwę karty…"; onTriggered: tools.renameSheet() }
        }
    }
    Divider {}
    ActionButton {
        objectName: "find"
        glyph: "M14.4 8.6A5.8 5.8 0 1 1 2.8 8.6A5.8 5.8 0 1 1 14.4 8.6 M12.7 12.7L17 17"
        hint: "Znajdź w dokumencie  ·  Ctrl+F"
        onClicked: tools.find()
    }
}
