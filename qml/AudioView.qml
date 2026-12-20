import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Lekteur

Rectangle {
    id: audioView
    required property PlayerEngine player
    property bool miniMode: false

    readonly property alias fullArtContainer: fullArtBox
    readonly property alias miniArtContainer: miniArtBox

    signal toggleMiniModeRequested()

    gradient: Gradient {
        GradientStop { position: 0.0; color: "#151A24" }
        GradientStop { position: 1.0; color: "#0D0F14" }
    }

    function replayGainLabel(mode) {
        if (mode === 1) {
            return "RG: Track"
        }
        if (mode === 2) {
            return "RG: Album"
        }
        return "RG: Off"
    }

    // Top-right Audio Mode toolbar (ReplayGain + Mini-Player toggle)
    RowLayout {
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.topMargin: audioView.miniMode ? 8 : 14
        anchors.rightMargin: audioView.miniMode ? 10 : 16
        spacing: 6
        z: 10

        Button {
            id: rgBtn
            implicitHeight: 26
            padding: 0
            focusPolicy: Qt.NoFocus
            text: audioView.replayGainLabel(audioView.player.replayGainMode)
            onClicked: audioView.player.cycleReplayGainMode()
            ToolTip.visible: hovered
            ToolTip.text: "Cycle ReplayGain: Off / Track / Album (G)"

            background: Rectangle {
                radius: 6
                color: rgBtn.hovered ? Qt.rgba(1, 1, 1, 0.12)
                     : audioView.player.replayGainMode !== 0 ? Qt.rgba(0.31, 0.55, 1.0, 0.20)
                     : Qt.rgba(1, 1, 1, 0.05)
                border.color: audioView.player.replayGainMode !== 0
                    ? Qt.rgba(0.31, 0.55, 1.0, 0.50)
                    : Qt.rgba(1, 1, 1, 0.09)
                border.width: 1
            }

            contentItem: Text {
                text: rgBtn.text
                color: audioView.player.replayGainMode !== 0 ? "#8AB4FF" : "#A7B2C4"
                font.pixelSize: 11
                font.weight: Font.Medium
                leftPadding: 8
                rightPadding: 8
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
            }
        }

        Button {
            id: miniBtn
            implicitHeight: 26
            padding: 0
            focusPolicy: Qt.NoFocus
            text: audioView.miniMode ? "Expand" : "Mini"
            onClicked: audioView.toggleMiniModeRequested()
            ToolTip.visible: hovered
            ToolTip.text: audioView.miniMode ? "Restore full window (Shift+M)" : "Compact mini-player (Shift+M)"

            background: Rectangle {
                radius: 6
                color: miniBtn.hovered ? Qt.rgba(1, 1, 1, 0.12) : Qt.rgba(1, 1, 1, 0.05)
                border.color: Qt.rgba(1, 1, 1, 0.09)
                border.width: 1
            }

            contentItem: Text {
                text: miniBtn.text
                color: "#D0D7E4"
                font.pixelSize: 11
                font.weight: Font.Medium
                leftPadding: 8
                rightPadding: 8
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
            }
        }
    }

    // Full Audio Layout
    ColumnLayout {
        visible: !audioView.miniMode
        anchors.centerIn: parent
        width: Math.min(parent.width - 48, 440)
        spacing: 16

        Rectangle {
            id: fullArtBox
            Layout.alignment: Qt.AlignHCenter
            Layout.preferredWidth: Math.min(240, Math.max(130, audioView.height * 0.44))
            Layout.preferredHeight: Layout.preferredWidth
            radius: 14
            color: "#1B212D"
            border.color: Qt.rgba(1, 1, 1, 0.09)
            border.width: 1
            clip: true

            ColumnLayout {
                anchors.centerIn: parent
                visible: !audioView.player.hasAlbumArt
                spacing: 8

                Text {
                    text: "♫"
                    color: "#4F8CFF"
                    font.pixelSize: 64
                    Layout.alignment: Qt.AlignHCenter
                }

                Text {
                    text: "AUDIO MODE"
                    color: "#6E7B90"
                    font.pixelSize: 11
                    font.letterSpacing: 2
                    font.weight: Font.DemiBold
                    Layout.alignment: Qt.AlignHCenter
                }
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 6

            Text {
                text: audioView.player.mediaTitle !== "" ? audioView.player.mediaTitle : "Audio Track"
                color: "#F2F5FA"
                font.pixelSize: 20
                font.weight: Font.DemiBold
                elide: Text.ElideRight
                horizontalAlignment: Text.AlignHCenter
                Layout.fillWidth: true
            }

            Text {
                visible: text !== ""
                text: {
                    if (audioView.player.artist !== "" && audioView.player.album !== "") {
                        return audioView.player.artist + "  •  " + audioView.player.album
                    }
                    return audioView.player.artist !== "" ? audioView.player.artist : audioView.player.album
                }
                color: "#9AA5B7"
                font.pixelSize: 14
                elide: Text.ElideRight
                horizontalAlignment: Text.AlignHCenter
                Layout.fillWidth: true
            }

            // Subtle audio format / quality badge (e.g. FLAC • 24-bit / 96 kHz • Stereo)
            Rectangle {
                visible: audioView.player.audioFormatBadge !== ""
                Layout.alignment: Qt.AlignHCenter
                Layout.topMargin: 4
                radius: 6
                color: Qt.rgba(1, 1, 1, 0.05)
                border.color: Qt.rgba(1, 1, 1, 0.08)
                border.width: 1
                implicitWidth: fullBadgeText.implicitWidth + 16
                implicitHeight: 24

                Text {
                    id: fullBadgeText
                    anchors.centerIn: parent
                    text: audioView.player.audioFormatBadge
                    color: "#8D99AE"
                    font.pixelSize: 11
                    font.family: Qt.platform.os === "osx" ? "Menlo" : (Qt.platform.os === "windows" ? "Consolas" : "Monospace")
                }
            }
        }
    }

    // Compact Mini-Player Layout
    RowLayout {
        visible: audioView.miniMode
        anchors.fill: parent
        anchors.leftMargin: 14
        anchors.rightMargin: 14
        anchors.topMargin: 10
        anchors.bottomMargin: 10
        spacing: 12

        Rectangle {
            id: miniArtBox
            Layout.preferredWidth: 68
            Layout.preferredHeight: 68
            Layout.alignment: Qt.AlignVCenter
            radius: 10
            color: "#1B212D"
            border.color: Qt.rgba(1, 1, 1, 0.10)
            border.width: 1
            clip: true

            Text {
                anchors.centerIn: parent
                visible: !audioView.player.hasAlbumArt
                text: "♫"
                color: "#4F8CFF"
                font.pixelSize: 28
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignVCenter
            Layout.rightMargin: 130
            spacing: 3

            Text {
                text: audioView.player.mediaTitle !== "" ? audioView.player.mediaTitle : "Audio Track"
                color: "#F2F5FA"
                font.pixelSize: 14
                font.weight: Font.DemiBold
                elide: Text.ElideRight
                Layout.fillWidth: true
            }

            Text {
                visible: text !== ""
                text: {
                    if (audioView.player.artist !== "" && audioView.player.album !== "") {
                        return audioView.player.artist + "  •  " + audioView.player.album
                    }
                    return audioView.player.artist !== "" ? audioView.player.artist : audioView.player.album
                }
                color: "#9AA5B7"
                font.pixelSize: 12
                elide: Text.ElideRight
                Layout.fillWidth: true
            }

            Text {
                visible: audioView.player.audioFormatBadge !== ""
                text: audioView.player.audioFormatBadge
                color: "#738096"
                font.pixelSize: 10
                font.family: Qt.platform.os === "osx" ? "Menlo" : (Qt.platform.os === "windows" ? "Consolas" : "Monospace")
                elide: Text.ElideRight
                Layout.fillWidth: true
            }
        }
    }
}
