import QtQuick
import QtQuick.Controls
import QtQuick.Shapes
import MzOffice
import "Studio.js" as Studio

Rectangle {
    id: side
    objectName: "studioSidebar"
    required property OfficePage editor
    signal openFile(string fileName)
    signal browse()
    signal search()
    signal focusMode()
    signal shortcuts()
    signal sheet(int index)
    signal navigated()

    color: "white"
    width: 232
    clip: true
    property var recent: []
    property bool expanded: true
    property int lastHeading: -1
    function updateFiles() {
        recent = editor.ready ? editor.files().filter(file => file !== editor.fileName).slice(0, 2) : []
    }
    Connections {
        target: side.editor
        function onSaved() { side.updateFiles() }
        function onHeadingsChanged() { side.lastHeading = -1 }
        function onOpened() {
            side.updateFiles()
            side.expanded = true
            items.positionViewAtBeginning()
        }
    }
    onVisibleChanged: if (visible && editor) updateFiles()
    Rectangle { width: 1; height: parent.height; anchors.right: parent.right; color: Studio.rule }
    ActionButton {
        id: searchButton
        x: 18; y: 5; width: side.width - 36; height: 38
        objectName: "sidebarSearch"
        text: "Szukaj"; keyHint: "Ctrl F"
        glyph: "M14.4 8.6A5.8 5.8 0 1 1 2.8 8.6A5.8 5.8 0 1 1 14.4 8.6 M12.7 12.7L17 17"
        ink: Studio.muted; outlined: true; alignLeft: true
        onClicked: side.search()
    }

    component Entry: AbstractButton {
        id: entry
        required property string extension
        property bool current: false
        width: side.width - 30; height: 42
        focusPolicy: Qt.TabFocus
        Accessible.name: text + ", " + extension
        ToolTip.visible: hovered && name.truncated
        ToolTip.text: text + "." + extension.toLowerCase()
        ToolTip.delay: 400
        background: Rectangle {
            radius: 7
            color: entry.current ? Studio.tint : entry.hovered ? Studio.hover : "transparent"
            border.color: entry.visualFocus ? Studio.accent : "transparent"
        }
        contentItem: Item {
            Shape {
                x: 14; y: 9; width: 20; height: 24
                preferredRendererType: Shape.CurveRenderer
                ShapePath {
                    strokeColor: "#a4a7ae"; strokeWidth: 1.3; fillColor: "white"
                    joinStyle: ShapePath.RoundJoin
                    PathSvg { path: "M1 3Q1 1 3 1H11L18 8V20H1Z M11 1V7Q11 8 12 8H18" }
                }
            }
            Rectangle {
                x: 10; y: 22; height: 11; width: Math.max(23, ext.implicitWidth + 4)
                radius: 2; color: Studio.fileColor(entry.extension)
                Text {
                    id: ext
                    anchors.centerIn: parent
                    text: entry.extension; textFormat: Text.PlainText
                    font.pixelSize: 8; font.weight: Font.Bold; color: "white"
                }
            }
            Text {
                id: name
                x: 45; width: parent.width - x - 10
                anchors.verticalCenter: parent.verticalCenter
                text: entry.text; textFormat: Text.PlainText
                elide: Text.ElideMiddle
                color: entry.current ? Studio.deep : Studio.text
                font.pixelSize: 14
                font.weight: entry.current ? Font.DemiBold : Font.Medium
            }
        }
    }
    Column {
        id: files
        x: 15; y: side.height < 500 ? 49 : 65
        spacing: 3
        Item {
            width: side.width - 30; height: 34
            Label {
                x: 11; anchors.verticalCenter: parent.verticalCenter
                text: "Pliki"; font.pixelSize: 13; font.weight: Font.DemiBold
                color: Studio.muted
            }
            ActionButton {
                objectName: "browseFiles"
                anchors.right: parent.right
                glyph: "M4 10H16 M10 4V16"
                hint: "Otwórz inny plik  ·  Ctrl+O"
                ink: Studio.subtle
                onClicked: side.browse()
            }
        }
        Entry {
            objectName: "currentDocument"
            current: true
            extension: side.editor.format.toUpperCase()
            text: side.editor.title
            onClicked: { side.editor.forceActiveFocus(); side.navigated() }
        }
        Repeater {
            model: side.recent.slice(0, side.height < 480 ? 0 : side.height < 570 ? 1 : 2)
            Entry {
                required property string modelData
                required property int index
                objectName: "recentFile" + index
                extension: modelData.split(".").pop().toUpperCase()
                text: modelData.slice(0, -(extension.length + 1))
                onClicked: side.openFile(modelData)
            }
        }
    }

    Rectangle {
        id: divider
        x: 18; width: side.width - 36; height: 1
        y: files.y + files.height + (side.height < 500 ? 6 : 16)
        color: Studio.rule
    }
    AbstractButton {
        id: section
        objectName: "outlineToggle"
        x: 15; width: side.width - 30; height: 38
        y: divider.y + (side.height < 500 ? 1 : 10)
        text: side.editor.sheet ? "Arkusze" : side.editor.pdf ? "Strony" : "Spis treści"
        focusPolicy: Qt.TabFocus
        onClicked: side.expanded = !side.expanded
        background: Rectangle { radius: 6; color: section.hovered || section.visualFocus ? Studio.hover : "transparent" }
        contentItem: Item {
            Label {
                text: section.text; x: 11; anchors.verticalCenter: parent.verticalCenter
                font.pixelSize: 13; font.weight: Font.DemiBold; color: Studio.muted
            }
            Label {
                x: parent.width - 26; anchors.verticalCenter: parent.verticalCenter
                text: "›"; rotation: side.expanded ? 90 : 0
                color: Studio.subtle; font.pixelSize: 18
            }
        }
    }
    ListView {
        id: items
        objectName: "outline"
        visible: side.expanded
        clip: true
        x: 18; width: side.width - 32
        y: section.y + section.height + 4
        height: Math.max(0, bottom.y - y - 10)
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}
        model: side.editor.sheet ? side.editor.sheets.length
               : side.editor.pdf ? side.editor.pageCount : side.editor.headings.length + 1
        currentIndex: side.editor.sheet ? side.editor.currentSheet : side.editor.pdf ? side.editor.pageNumber - 1 : side.lastHeading + 1
        delegate: AbstractButton {
            id: item
            required property int index
            objectName: "outlineEntry" + index
            width: items.width - 6; height: 37
            focusPolicy: Qt.TabFocus
            readonly property var heading: !side.editor.sheet && !side.editor.pdf && index > 0 ? side.editor.headings[index - 1] : null
            text: side.editor.sheet ? side.editor.sheets[index] || ""
                  : side.editor.pdf ? "Strona " + (index + 1)
                  : heading ? heading.title : side.editor.title
            ToolTip.visible: hovered && caption.truncated
            ToolTip.text: text
            onClicked: {
                if (side.editor.sheet) side.sheet(index)
                else if (side.editor.pdf) side.editor.goToPage(index + 1)
                else if (index === 0 ? side.editor.goToPage(1) : side.editor.goToHeading(index - 1))
                    side.lastHeading = index - 1
                side.navigated()
            }
            background: Rectangle {
                radius: 5
                color: item.hovered || item.visualFocus ? Studio.hover : "transparent"
                Rectangle {
                    x: 15; height: parent.height
                    width: item.ListView.isCurrentItem ? 2 : 1
                    color: item.ListView.isCurrentItem ? Studio.accent : Studio.rule
                }
            }
            contentItem: Text {
                id: caption
                leftPadding: 31 + (item.heading ? Math.min(item.heading.level, 4) * 13 : 0)
                color: item.ListView.isCurrentItem ? Studio.deep : Studio.text
                textFormat: Text.PlainText; text: item.text
                font.pixelSize: 14
                font.weight: item.ListView.isCurrentItem ? Font.DemiBold : Font.Medium
                verticalAlignment: Text.AlignVCenter
                elide: Text.ElideRight
            }
        }
    }
    Column {
        id: bottom
        x: 15; y: parent.height - height
        spacing: 3
        Rectangle { width: side.width - 30; height: 1; color: Studio.rule }
        Item { width: 1; height: 5 }
        ActionButton {
            objectName: "focusMode"
            width: side.width - 30; alignLeft: true
            glyph: "M3 7V3H7 M13 3H17V7 M17 13V17H13 M7 17H3V13"
            text: "Tryb skupienia"; keyHint: "F8"
            onClicked: side.focusMode()
        }
        ActionButton {
            objectName: "keyboardHelp"
            width: side.width - 30; alignLeft: true
            glyph: "M4 4.5H16Q18 4.5 18 6.5V13.5Q18 15.5 16 15.5H4Q2 15.5 2 13.5V6.5Q2 4.5 4 4.5 M5 7.5h.2 M8 7.5h.2 M11 7.5h.2 M14 7.5h.2 M5 10h.2 M8 10h.2 M11 10h.2 M14 10h.2 M7 12.5H13"
            text: "Skróty klawiszowe"
            onClicked: side.shortcuts()
        }
    }
}
