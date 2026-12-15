import QtQuick
import QtQuick.Controls
import MzOffice
import "Studio.js" as Studio

Item {
    required property OfficePage editor
    required property Flickable viewport
    id: headers
    readonly property real gutter: 52
    readonly property real headerHeight: 26
    Rectangle {
        x: headers.gutter; width: parent.width - x; height: headers.headerHeight; color: Studio.canvas; clip: true
        Repeater {
            model: headers.editor.columns
            delegate: Rectangle {
                required property var modelData
                x: modelData.start - headers.viewport.contentX
                width: modelData.extent; height: headers.headerHeight
                readonly property bool current: (editor.caret.x + editor.caret.width / 2) > modelData.start && (editor.caret.x + editor.caret.width / 2) <= modelData.start + width
                color: current ? Studio.highlight : Studio.canvas
                Label { anchors.centerIn: parent; text: modelData.label; font.pixelSize: 12; color: Studio.text }
                Rectangle { anchors.right: parent.right; width: 1; height: parent.height; color: Studio.border }
            }
        }
    }
    Rectangle {
        y: headers.headerHeight; width: headers.gutter; height: parent.height - y; color: Studio.canvas; clip: true
        Repeater {
            model: headers.editor.rows
            delegate: Rectangle {
                required property var modelData
                y: modelData.start - headers.viewport.contentY
                width: headers.gutter; height: modelData.extent
                readonly property bool current: (editor.caret.y + editor.caret.height / 2) > modelData.start && (editor.caret.y + editor.caret.height / 2) <= modelData.start + height
                color: current ? Studio.highlight : Studio.canvas
                Label { anchors.centerIn: parent; text: modelData.label; font.pixelSize: 12; color: Studio.text }
                Rectangle { anchors.bottom: parent.bottom; height: 1; width: parent.width; color: Studio.border }
            }
        }
    }
    Rectangle { width: headers.gutter; height: headers.headerHeight; color: Studio.hover }
    Rectangle { x: headers.gutter - 1; width: 1; height: parent.height; color: Studio.border }
    Rectangle { y: headers.headerHeight - 1; width: parent.width; height: 1; color: Studio.border }
}
