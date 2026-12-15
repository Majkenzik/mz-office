import QtQuick
import QtQuick.Controls
import QtQuick.Shapes
import "Studio.js" as Studio

Button {
    id: control
    property string glyph
    property bool alignLeft: false
    property string keyHint
    property string hint
    property bool primary: false
    property bool selected: false
    property bool outlined: false
    property bool destructive: false
    property color ink: primary ? "white" : selected ? Studio.deep : Studio.text
    implicitWidth: Math.max(34, contentItem.implicitWidth + (text ? 22 : 0))
    implicitHeight: primary ? 36 : 34
    padding: 0
    hoverEnabled: true
    focusPolicy: Qt.TabFocus
    Accessible.name: Studio.shortcut(hint || text)
    ToolTip.visible: hovered && !!hint
    ToolTip.text: Studio.shortcut(hint)
    ToolTip.delay: 550
    opacity: enabled ? 1 : 0.38
    background: Rectangle {
        radius: 8
        color: {
            if (control.primary) {
                if (control.destructive) return control.hovered ? "#a13330" : "#ba4542"
                return control.down ? Studio.pressed : control.hovered ? Studio.deep : Studio.accent
            }
            return control.selected ? Studio.tint : control.down ? Studio.hover
                 : control.hovered ? Studio.hover : control.outlined ? "white" : "transparent"
        }
        border.width: control.visualFocus ? 2 : control.outlined || control.primary ? 1 : 0
        border.color: control.visualFocus ? Studio.accent : control.primary ? "#23000000" : Studio.border
    }
    contentItem: Item {
        implicitWidth: row.implicitWidth + (control.keyHint ? keyCap.width + 10 : 0)
        implicitHeight: row.implicitHeight
        Row {
            id: row
            anchors.verticalCenter: parent.verticalCenter
            x: control.alignLeft ? 10 : (parent.width - parent.implicitWidth) / 2
            spacing: 7
            Shape {
                visible: !!control.glyph
                width: 20
                height: 20
                anchors.verticalCenter: parent.verticalCenter
                preferredRendererType: Shape.CurveRenderer
                ShapePath {
                    strokeColor: control.ink
                    strokeWidth: 1.45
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
                font.pixelSize: control.font.pixelSize
                font.family: control.font.family
                font.weight: control.primary || control.outlined ? Font.DemiBold : Font.Medium
                color: control.ink
            }
        }

        Rectangle {
            id: keyCap
            visible: !!control.keyHint
            anchors.verticalCenter: parent.verticalCenter
            anchors.right: parent.right
            anchors.rightMargin: 9
            width: keyLabel.implicitWidth + 9; height: 19; radius: 4
            border.color: Studio.rule; color: "white"
            Text {
                id: keyLabel
                anchors.centerIn: parent
                text: Studio.shortcut(control.keyHint); font.pixelSize: 12
                color: Studio.muted
            }
        }
    }
}
