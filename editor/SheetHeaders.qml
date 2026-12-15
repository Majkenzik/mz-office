import QtQuick
import QtQuick.Controls
import MzOffice

Item {
    required property OfficePage editor
    required property Flickable viewport
    id: headers
    readonly property real gutter: 52
    readonly property real headerHeight: 26
    Rectangle {
        x: headers.gutter; width: parent.width - x; height: headers.headerHeight; color: "#f5f8f6"; clip: true
        Repeater {
            model: headers.editor.columns
            delegate: Rectangle {
                required property var modelData
                x: modelData.start - headers.viewport.contentX
                width: modelData.extent; height: headers.headerHeight
                readonly property bool current: (editor.caret.x + editor.caret.width / 2) > modelData.start && (editor.caret.x + editor.caret.width / 2) <= modelData.start + width
                color: current ? "#cfeadd" : "#f5f8f6"
                Label { anchors.centerIn: parent; text: modelData.label; font.pixelSize: 12; color: "#305547" }
                Rectangle { anchors.right: parent.right; width: 1; height: parent.height; color: "#d1dcd6" }
            }
        }
    }
    Rectangle {
        y: headers.headerHeight; width: headers.gutter; height: parent.height - y; color: "#f5f8f6"; clip: true
        Repeater {
            model: headers.editor.rows
            delegate: Rectangle {
                required property var modelData
                y: modelData.start - headers.viewport.contentY
                width: headers.gutter; height: modelData.extent
                readonly property bool current: (editor.caret.y + editor.caret.height / 2) > modelData.start && (editor.caret.y + editor.caret.height / 2) <= modelData.start + height
                color: current ? "#cfeadd" : "#f5f8f6"
                Label { anchors.centerIn: parent; text: modelData.label; font.pixelSize: 12; color: "#305547" }
                Rectangle { anchors.bottom: parent.bottom; height: 1; width: parent.width; color: "#d1dcd6" }
            }
        }
    }
    Rectangle { width: headers.gutter; height: headers.headerHeight; color: "#edf3ef" }
    Rectangle { x: headers.gutter - 1; width: 1; height: parent.height; color: "#ccd9d1" }
    Rectangle { y: headers.headerHeight - 1; width: parent.width; height: 1; color: "#ccd9d1" }
}
