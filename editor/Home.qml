import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import MzOffice
import "Studio.js" as Studio

Rectangle {
    id: home
    required property OfficePage editor
    signal openFile(string name)
    signal browse()
    color: Studio.canvas
    property var recent: []
    property var drafts: []
    function refresh() {
        recent = editor.files()
        drafts = editor.drafts()
    }
    onVisibleChanged: if (visible) refresh()
    Component.onCompleted: refresh()

    component Entry: AbstractButton {
        id: entry
        required property string heading
        required property string detail
        required property string tint
        required property string shade
        required property string symbol
        Layout.fillWidth: true
        Layout.preferredWidth: 1
        Layout.preferredHeight: 140
        hoverEnabled: true
        Accessible.name: heading
        background: Rectangle {
            radius: 14
            color: entry.down ? entry.tint : "#ffffff"
            border.color: entry.hovered || entry.visualFocus ? entry.shade : Studio.rule
            border.width: entry.visualFocus ? 2 : 1
        }
        contentItem: Column {
            x: 18; y: 17; spacing: 5
            Rectangle {
                width: 42; height: 42; color: entry.tint; radius: 11
                ActionButton {
                    anchors.centerIn: parent; glyph: entry.symbol; ink: entry.shade; enabled: false
                    opacity: 1; background: Item {}
                    Accessible.ignored: true
                }
            }
            Label { topPadding: 8; text: entry.heading; font.pixelSize: home.width < 880 ? 16 : 18; font.weight: Font.DemiBold; color: Studio.ink }
            Label { text: entry.detail; font.pixelSize: 13; color: Studio.muted }
        }
        leftPadding: 19; topPadding: 17
    }

    Flickable {
        anchors.fill: parent
        contentHeight: body.implicitHeight + body.y + 48
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}
        ColumnLayout {
            id: body
            anchors.horizontalCenter: parent.horizontalCenter
            width: Math.min(878, home.width - 80)
            y: Math.min(72, home.height * 0.075)
            spacing: 20
            RowLayout {
                Layout.fillWidth: true
                Column {
                    spacing: 5
                    Label { text: "Zacznij pracę"; font.pixelSize: 34; font.weight: Font.DemiBold; color: Studio.ink }
                    Label { text: "Utwórz dokument lub otwórz plik z tego komputera."; color: Studio.muted; font.pixelSize: 15 }
                }
                Item { Layout.fillWidth: true }
                ActionButton {
                    text: "Otwórz plik"; primary: true
                    glyph: "M2 15V5Q2 3.5 3.5 3.5H7L9 6H15Q16.5 6 16.5 7.5V9 M2 15L4.5 9H18L15.5 16H3Q2 16 2 15"
                    onClicked: home.browse()
                }
            }
            RowLayout {
                spacing: 14
                Entry {
                    objectName: "homeNew"
                    heading: "Dokument"; detail: "ODT   ·   DOCX"; tint: Studio.tint; shade: Studio.deep
                    symbol: "M4 2H12L16 6V18H4Z M11 2V7H16 M7 10H13 M7 14H11"
                    onClicked: home.openFile(":blank")
                }
                Entry {
                    objectName: "homeSheet"
                    heading: "Arkusz"; detail: "ODS   ·   XLSX"; tint: "#def5e9"; shade: Studio.success
                    symbol: "M2 3H18V17H2Z M2 8H18 M2 12.5H18 M7 8V17 M12.5 8V17"
                    onClicked: home.openFile(":sheet")
                }
                Entry {
                    objectName: "homePdf"
                    heading: "Otwórz PDF"; detail: Qt.platform.os === "osx" ? "Podgląd i wyszukiwanie" : "Tekst i adnotacje"; tint: "#ffebe3"; shade: "#b15339"
                    symbol: "M4 11V2H16V6 M3 15V18H6L17 7L14 4Z M12 6L15 9 M10 18H17"
                    onClicked: home.browsePdf()
                }
            }
            RowLayout {
                spacing: 8
                Label { text: "Przykłady"; color: Studio.muted; font.pixelSize: 13 }
                ActionButton { text: "Plan na środę"; ink: Studio.deep; onClicked: home.openFile(":plan") }
                ActionButton { text: "Budżet pracowni"; ink: Studio.deep; onClicked: home.openFile(":budget") }
            }
            Label {
                visible: home.drafts.length > 0
                text: "Odzyskiwanie dokumentów"; color: "#985321"; font.pixelSize: 17; font.weight: Font.DemiBold
            }
            Repeater {
                model: home.drafts
                ItemDelegate {
                    required property string modelData
                    Layout.fillWidth: true
                    text: modelData
                    onClicked: home.openFile(":draft/" + modelData)
                }
            }
            RowLayout {
                Layout.topMargin: 12
                Label { text: "Pliki lokalne"; font.pixelSize: 21; font.weight: Font.DemiBold; color: Studio.ink }
                Item { Layout.fillWidth: true }
                Label { text: "Ostatnio zmienione"; color: Studio.muted; font.pixelSize: 13 }
                ActionButton { hint: "Odśwież"; glyph: "M16.5 9A7 7 0 1 0 15.5 14M16.5 4V9H11.5"; onClicked: home.refresh() }
            }
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: Math.max(100, fileList.height + 16)
                color: "white"; border.color: Studio.rule; radius: 12
                Column {
                    id: fileList
                    x: 8; y: 8; width: parent.width - 16
                    Repeater {
                        model: home.recent.slice(0, 12)
                        ItemDelegate {
                            id: entry
                            required property string modelData
                            width: fileList.width
                            height: 50
                            text: modelData
                            onClicked: home.openFile(modelData)
                            contentItem: RowLayout {
                                spacing: 16
                                Label {
                                    text: entry.modelData.split(".").pop().toUpperCase()
                                    color: text === "PDF" ? "#b15339" : ["ODS", "XLSX"].includes(text) ? Studio.success : Studio.deep
                                    font.weight: Font.DemiBold; font.pixelSize: 12; Layout.preferredWidth: 48
                                }
                                Label {
                                    textFormat: Text.PlainText
                                    text: entry.modelData; Layout.fillWidth: true; elide: Text.ElideMiddle
                                }
                                Label { text: "›"; color: Studio.muted; font.pixelSize: 20 }
                            }
                            background: Rectangle { radius: 7; color: entry.hovered || entry.visualFocus ? Studio.tint : "#ffffff" }
                        }
                    }
                }
                Label {
                    visible: home.recent.length === 0
                    anchors.centerIn: parent
                    text: "Zapisane pliki pojawią się tutaj. Możesz też dodać je do katalogu roboczego."
                    color: Studio.muted; font.pixelSize: 14
                }
            }
            Label { text: "Katalog roboczy   ·   " + home.location; color: Studio.muted; font.pixelSize: 13
                Layout.fillWidth: true; elide: Text.ElideMiddle; textFormat: Text.PlainText }
        }
    }
    signal browsePdf()
    required property string location
}
