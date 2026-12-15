import QtQuick
import QtQuick.Controls
import QtQuick.Shapes

Button {
    id: control
    property string glyph
    property string hint
    property bool primary: false
    property bool selected: false
    property bool destructive: false
    property color ink: primary ? "white" : selected ? "#08764d" : "#37413e"
    implicitWidth: Math.max(34, contentItem.implicitWidth + (text ? 22 : 0))
    implicitHeight: 34
    padding: 0
    hoverEnabled: true
    focusPolicy: Qt.TabFocus
    Accessible.name: hint || text
    ToolTip.visible: hovered && !!hint
    ToolTip.text: Qt.platform.os === "osx" ? hint.replace(/Ctrl\+Shift\+/g, "⇧⌘").replace(/Ctrl\+H/g, "⌥⌘F").replace(/Ctrl\+/g, "⌘").replace(/Alt\+/g, "⌥") : hint
    ToolTip.delay: 550
    opacity: enabled ? 1 : 0.38
    background: Rectangle {
        radius: 7
        color: {
            if (control.primary) {
                if (control.destructive) return control.hovered ? "#a13330" : "#ba4542"
                return control.down ? "#075c40" : control.hovered ? "#096a49" : "#107c55"
            }
            return control.selected ? "#d9f2e5" : control.down ? "#dfe5e2"
                 : control.hovered ? "#e9eeeb" : "transparent"
        }
        border.width: control.visualFocus ? 2 : 0
        border.color: "#38ab80"
    }
    contentItem: Item {
        implicitWidth: row.implicitWidth
        implicitHeight: row.implicitHeight
        Row {
            id: row
            anchors.centerIn: parent
            spacing: 7
            Shape {
                visible: !!control.glyph
                width: 20
                height: 20
                anchors.verticalCenter: parent.verticalCenter
                preferredRendererType: Shape.CurveRenderer
                ShapePath {
                    strokeColor: control.ink
                    strokeWidth: 1.65
                    fillColor: "transparent"
                    capStyle: ShapePath.RoundCap
                    joinStyle: ShapePath.RoundJoin
                    PathSvg { path: control.glyph }
                }
            }
            Text {
                visible: !!control.text
                text: control.text
                textFormat: Text.PlainText
                anchors.verticalCenter: parent.verticalCenter
                font.pixelSize: 14
                font.family: control.font.family
                font.weight: Font.Medium
                color: control.ink
            }
        }
    }
}
