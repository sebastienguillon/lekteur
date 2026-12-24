import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Popup {
    id: dlg
    anchors.centerIn: Overlay.overlay
    width: Math.min(520, parent ? parent.width - 40 : 520)
    modal: true
    focus: true
    padding: 20
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    signal urlSubmitted(string url, bool append)

    onOpened: {
        urlInput.text = ""
        urlInput.forceActiveFocus()
    }

    Overlay.modal: Rectangle {
        color: Qt.rgba(0, 0, 0, 0.58)
    }

    background: Rectangle {
        radius: 12
        color: "#151922"
        border.color: Qt.rgba(1, 1, 1, 0.14)
        border.width: 1
    }

    function submit(append) {
        var trimmed = urlInput.text.trim()
        if (trimmed.length === 0) {
            return
        }
        dlg.close()
        dlg.urlSubmitted(trimmed, append)
    }

    contentItem: ColumnLayout {
        spacing: 14

        Text {
            text: "Open Network Stream"
            color: "#F2F5FA"
            font.pixelSize: 16
            font.weight: Font.DemiBold
        }

        Text {
            text: "Paste an HTTP(S), HLS (.m3u8), RTSP, or internet radio stream URL."
            color: "#8E98A8"
            font.pixelSize: 12
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
        }

        TextField {
            id: urlInput
            Layout.fillWidth: true
            implicitHeight: 38
            placeholderText: "https://example.com/stream.m3u8"
            placeholderTextColor: "#5E687B"
            color: "#ECEFF4"
            font.pixelSize: 13
            selectByMouse: true
            leftPadding: 10
            rightPadding: 10
            onAccepted: dlg.submit(false)

            background: Rectangle {
                radius: 7
                color: "#0E1117"
                border.color: urlInput.activeFocus ? "#4F8CFF" : Qt.rgba(1, 1, 1, 0.12)
                border.width: 1
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Item { Layout.fillWidth: true }

            Button {
                text: "Cancel"
                implicitHeight: 32
                focusPolicy: Qt.NoFocus
                onClicked: dlg.close()
                background: Rectangle {
                    radius: 0
                    color: parent.hovered ? "#2C3445" : "#1B202A"
                    border.color: "#2A313E"
                    border.width: 1
                }
                contentItem: Text {
                    text: parent.text
                    color: "#C4CDD9"
                    font.pixelSize: 12
                    leftPadding: 12
                    rightPadding: 12
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
            }

            Button {
                text: "Append"
                enabled: urlInput.text.trim().length > 0
                implicitHeight: 32
                focusPolicy: Qt.NoFocus
                onClicked: dlg.submit(true)
                background: Rectangle {
                    radius: 0
                    color: parent.hovered ? "#2C3445" : "#222936"
                    border.color: "#2A313E"
                    border.width: 1
                }
                contentItem: Text {
                    text: parent.text
                    color: parent.enabled ? "#E6EAF2" : "#5A6373"
                    font.pixelSize: 12
                    leftPadding: 12
                    rightPadding: 12
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
            }

            Button {
                text: "Play Now"
                enabled: urlInput.text.trim().length > 0
                implicitHeight: 32
                focusPolicy: Qt.NoFocus
                onClicked: dlg.submit(false)
                background: Rectangle {
                    radius: 0
                    color: !parent.enabled ? "#2B3C5E"
                         : parent.down ? "#3A74DF"
                         : parent.hovered ? "#5C96FF"
                         : "#4F8CFF"
                }
                contentItem: Text {
                    text: parent.text
                    color: parent.enabled ? "#FFFFFF" : "#8E9BB2"
                    font.pixelSize: 12
                    font.weight: Font.Medium
                    leftPadding: 14
                    rightPadding: 14
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
            }
        }
    }
}
