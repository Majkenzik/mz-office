import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Studio.js" as Studio

Popup {
    id: help
    objectName: "shortcutHelp"
    required property bool sheet
    required property bool pdf
    anchors.centerIn: Overlay.overlay
    width: 424; padding: 22
    modal: true; focus: true
    background: Rectangle { radius: 14; color: "white"; border.color: Studio.border }
    Overlay.modal: Rectangle { color: "#50101828" }
    contentItem: ColumnLayout {
        spacing: 9
        RowLayout {
            Label { text: "Skróty klawiszowe"; font.pixelSize: 20; font.weight: Font.DemiBold; Layout.fillWidth: true }
            ActionButton {
                glyph: "M5 5L15 15 M5 15L15 5"; hint: "Zamknij  ·  Esc"
                onClicked: help.close()
            }
        }
        Repeater {
            model: [
                ["Nowy dokument", "Ctrl N"], ["Nowy arkusz", "Ctrl Shift N"],
                ["Otwórz plik", "Ctrl O"],
                ...((help.pdf && Qt.platform.os === "osx") ? [] : [[help.pdf ? "Zapisz kopię" : "Zapisz", "Ctrl S"]]),
                ...(!help.pdf ? [["Zapisz jako", "Ctrl Shift S"], ["Eksportuj PDF", "Ctrl Shift E"]] : []),
                ["Znajdź", "Ctrl F"], [help.sheet ? "Przejdź do komórki" : "Przejdź do strony", "Ctrl G"],
                ...(help.sheet ? [["Edytuj komórkę", "F2"], ["Autosumowanie", "Alt ="]]
                    : help.pdf ? [["Następna strona", "Ctrl PgDn"], ["Poprzednia strona", "Ctrl PgUp"]]
                    : [["Znajdź i zamień", "Ctrl H"], ["Wstaw element", "Ctrl /"]]),
                ["Panel boczny", "Ctrl \\"], ["Tryb skupienia", "F8"]
            ]
            RowLayout {
                required property var modelData
                Label { text: modelData[0]; color: Studio.text; Layout.fillWidth: true }
                Label {
                    text: Studio.shortcut(modelData[1]); color: Studio.muted; font.pixelSize: 13
                    leftPadding: 8; rightPadding: 8; topPadding: 2; bottomPadding: 2
                    background: Rectangle { radius: 5; border.color: Studio.rule; color: Studio.canvas }
                }
            }
        }
    }
}
