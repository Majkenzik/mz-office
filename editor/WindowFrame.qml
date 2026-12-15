import QtQuick
import QtQuick.Controls
import "Studio.js" as Studio

Rectangle {
    id: frame
    required property ApplicationWindow host
    readonly property bool expanded: host.visibility === Window.Maximized || host.visibility === Window.FullScreen
    readonly property int corner: host.mac || expanded ? 0 : 12
    readonly property int controlsWidth: host.mac ? 0 : controls.width

    color: "white"
    height: 66
    topLeftRadius: corner
    topRightRadius: corner
    Rectangle { width: parent.width; height: 1; anchors.bottom: parent.bottom; color: Studio.rule }

    function toggleSize() {
        if (expanded) host.showNormal()
        else host.showMaximized()
    }

    // Behind the document actions. Wait for a drag so the compositor doesn't
    // take the first press of a double click away from the title bar.
    MouseArea {
        objectName: "titleBar"
        anchors.fill: parent
        property point origin
        property bool moving: false
        onPressed: mouse => {
            moving = false
            origin = Qt.point(mouse.x, mouse.y)
        }
        onPositionChanged: mouse => {
            if (pressed && !moving && Math.hypot(mouse.x - origin.x, mouse.y - origin.y) >= Qt.styleHints.startDragDistance) {
                moving = true
                frame.host.startSystemMove()
            }
        }
        onDoubleClicked: frame.toggleSize()
    }

    component WindowButton: ActionButton {
        id: control
        width: 38
        height: frame.height
        property bool closeButton: false
        ink: closeButton && hovered ? "#b83232" : hovered ? Studio.ink : frame.host.active ? Studio.text : Studio.subtle
        background: Item {
            Rectangle {
                anchors.centerIn: parent
                width: 32; height: 32; radius: 8
                border.width: control.visualFocus ? 2 : 0
                border.color: Studio.accent
                color: control.closeButton
                    ? (control.down ? "#f8cdcb" : control.hovered ? "#fce8e7" : "transparent")
                    : (control.down ? Studio.hover : control.hovered ? Studio.hover : "transparent")
            }
        }
    }

    Row {
        id: controls
        visible: !frame.host.mac
        z: 1
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        Item {
            width: 12; height: frame.height
            Rectangle { width: 1; height: 22; anchors.verticalCenter: parent.verticalCenter; color: Studio.rule }
        }
        WindowButton {
            objectName: "minimizeWindow"
            hint: "Minimalizuj"
            glyph: "M4.5 10.5H15.5"
            onClicked: frame.host.showMinimized()
        }
        WindowButton {
            objectName: "maximizeWindow"
            hint: frame.expanded ? "Przywróć rozmiar" : "Maksymalizuj"
            glyph: frame.expanded
                ? "M7.5 5V4Q7.5 3 8.5 3H16Q17 3 17 4V11.5Q17 12.5 16 12.5H15 M4 7H12Q13 7 13 8V16Q13 17 12 17H4Q3 17 3 16V8Q3 7 4 7Z"
                : "M6 4.5H14Q15.5 4.5 15.5 6V14Q15.5 15.5 14 15.5H6Q4.5 15.5 4.5 14V6Q4.5 4.5 6 4.5Z"
            onClicked: frame.toggleSize()
        }
        WindowButton {
            objectName: "closeWindow"
            closeButton: true
            hint: "Zamknij  ·  Alt+F4"
            glyph: "M5 5L15 15 M5 15L15 5"
            onClicked: frame.host.close()
        }
        Item { width: frame.expanded ? 0 : 10; height: 1 }
    }

    // The header, footer and content have a common parent. Keep the four
    // edges above all three, but below the modal overlay.
    Rectangle {
        id: outline
        objectName: "windowOutline"
        parent: frame.parent
        anchors.fill: parent
        z: 5
        visible: !frame.host.mac && !frame.expanded
        color: "transparent"
        border.width: 1
        border.color: frame.host.active ? "#29101828" : "#20101828"
        radius: frame.corner

        Repeater {
            model: [Qt.LeftEdge, Qt.TopEdge, Qt.RightEdge, Qt.BottomEdge,
                    Qt.TopEdge | Qt.LeftEdge, Qt.TopEdge | Qt.RightEdge,
                    Qt.BottomEdge | Qt.LeftEdge, Qt.BottomEdge | Qt.RightEdge]
            MouseArea {
                required property int modelData
                objectName: "resizeEdge" + modelData
                readonly property bool side: !!(modelData & (Qt.LeftEdge | Qt.RightEdge))
                readonly property bool end: !!(modelData & (Qt.TopEdge | Qt.BottomEdge))
                readonly property int reach: 12
                width: side ? (end ? reach : 5) : outline.width - 2 * reach
                height: end ? (side ? reach : 5) : outline.height - 2 * reach
                x: !side ? reach : modelData & Qt.RightEdge ? outline.width - width : 0
                y: !end ? reach : modelData & Qt.BottomEdge ? outline.height - height : 0
                cursorShape: !side ? Qt.SizeVerCursor : !end ? Qt.SizeHorCursor
                    : !!(modelData & Qt.TopEdge) === !!(modelData & Qt.LeftEdge) ? Qt.SizeFDiagCursor : Qt.SizeBDiagCursor
                onPressed: frame.host.startSystemResize(modelData)
            }
        }
    }
}
