import QtQuick
import QtQuick.Layouts

Item {
    id: osd
    implicitWidth: Math.max(180, pillRow.implicitWidth + 28)
    implicitHeight: barVisible ? 56 : 38

    property string text: ""
    property real barValue: 0.0
    property bool barVisible: false
    property bool shown: false

    opacity: shown ? 1.0 : 0.0
    visible: opacity > 0.01

    Behavior on opacity {
        NumberAnimation { duration: 160; easing.type: Easing.OutCubic }
    }

    function show(message, value, showBar) {
        text = message
        barValue = Math.max(0.0, Math.min(1.0, value))
        barVisible = showBar
        shown = true
        hideTimer.restart()
    }

    Timer {
        id: hideTimer
        interval: 1250
        onTriggered: osd.shown = false
    }

    Rectangle {
        anchors.fill: parent
        radius: 10
        color: Qt.rgba(0.05, 0.06, 0.08, 0.76)
        border.color: Qt.rgba(1, 1, 1, 0.12)
        border.width: 1

        ColumnLayout {
            id: pillRow
            anchors.fill: parent
            anchors.margins: 12
            spacing: 7

            Text {
                text: osd.text
                color: "#F2F4F8"
                font.pixelSize: 13
                font.weight: Font.Medium
                Layout.alignment: Qt.AlignVCenter
            }

            Rectangle {
                visible: osd.barVisible
                Layout.fillWidth: true
                Layout.preferredHeight: 5
                radius: 3
                color: Qt.rgba(1, 1, 1, 0.16)

                Rectangle {
                    width: parent.width * osd.barValue
                    height: parent.height
                    radius: 3
                    color: "#4F8CFF"

                    Behavior on width {
                        NumberAnimation { duration: 70; easing.type: Easing.OutQuad }
                    }
                }
            }
        }
    }
}
