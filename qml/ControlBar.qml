import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Lekteur

Rectangle {
    id: bar
    required property PlayerEngine player
    property bool overlayMode: false
    property bool playlistOpen: false
    property bool isFullscreen: false
    property bool hovered: hoverTracker.hovered

    signal openFilesRequested()
    signal togglePlaylistRequested()
    signal toggleFullscreenRequested()

    implicitHeight: overlayMode ? 78 : 74
    radius: overlayMode ? 12 : 0
    color: overlayMode ? Qt.rgba(0.06, 0.07, 0.09, 0.72) : "#14171D"
    border.color: overlayMode ? Qt.rgba(1, 1, 1, 0.11) : "#232833"
    border.width: overlayMode ? 1 : 0

    // Top hairline divider in docked mode
    Rectangle {
        visible: !bar.overlayMode
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        height: 1
        color: "#232833"
    }

    HoverHandler {
        id: hoverTracker
    }

    component IconBtn: Button {
        id: btn
        property bool activeState: false
        implicitWidth: 32
        implicitHeight: 30
        padding: 0
        focusPolicy: Qt.NoFocus

        background: Rectangle {
            radius: 6
            color: btn.down ? Qt.rgba(1, 1, 1, 0.18)
                 : btn.hovered ? Qt.rgba(1, 1, 1, 0.10)
                 : btn.activeState ? Qt.rgba(0.31, 0.55, 1.0, 0.22)
                 : "transparent"
            border.color: btn.activeState ? Qt.rgba(0.31, 0.55, 1.0, 0.55) : "transparent"
            border.width: 1
        }

        contentItem: Text {
            text: btn.text
            color: !btn.enabled ? "#555E6D"
                 : btn.activeState ? "#8AB4FF"
                 : "#E6EAF2"
            font.pixelSize: 13
            font.weight: Font.Medium
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.leftMargin: 14
        anchors.rightMargin: 14
        anchors.topMargin: 6
        anchors.bottomMargin: 8
        spacing: 2

        // Seek row
        RowLayout {
            Layout.fillWidth: true
            spacing: 10

            Text {
                text: bar.player.formatTime(seekSlider.pressed ? seekSlider.value : bar.player.position)
                color: "#B4BCCB"
                font.pixelSize: 11
                font.family: Qt.platform.os === "osx" ? "Menlo" : (Qt.platform.os === "windows" ? "Consolas" : "Monospace")
                Layout.preferredWidth: 50
            }

            Slider {
                id: seekSlider
                Layout.fillWidth: true
                implicitHeight: 20
                focusPolicy: Qt.NoFocus
                enabled: bar.player.hasMedia && bar.player.duration > 0
                from: 0
                to: Math.max(1, bar.player.duration)
                value: pressed ? value : bar.player.position

                onMoved: bar.player.seekAbsolute(value)

                background: Rectangle {
                    x: seekSlider.leftPadding
                    y: seekSlider.topPadding + seekSlider.availableHeight / 2 - height / 2
                    width: seekSlider.availableWidth
                    height: 4
                    radius: 2
                    color: Qt.rgba(1, 1, 1, 0.18)

                    Rectangle {
                        width: seekSlider.visualPosition * parent.width
                        height: parent.height
                        radius: 2
                        color: "#4F8CFF"
                    }
                }

                handle: Rectangle {
                    x: seekSlider.leftPadding + seekSlider.visualPosition * (seekSlider.availableWidth - width)
                    y: seekSlider.topPadding + seekSlider.availableHeight / 2 - height / 2
                    width: seekSlider.hovered || seekSlider.pressed ? 13 : 10
                    height: width
                    radius: width / 2
                    color: "#FFFFFF"
                    opacity: seekSlider.enabled ? 1.0 : 0.35

                    Behavior on width { NumberAnimation { duration: 90 } }
                }
            }

            Text {
                text: bar.player.formatTime(bar.player.duration)
                color: "#8E98A8"
                font.pixelSize: 11
                font.family: Qt.platform.os === "osx" ? "Menlo" : (Qt.platform.os === "windows" ? "Consolas" : "Monospace")
                Layout.preferredWidth: 50
                horizontalAlignment: Text.AlignRight
            }
        }

        // Transport + Volume + Utility buttons
        RowLayout {
            Layout.fillWidth: true
            spacing: 6

            IconBtn {
                text: "⏮"
                enabled: bar.player.playlistModel.count > 1
                ToolTip.visible: hovered
                ToolTip.text: "Previous (P)"
                onClicked: bar.player.previous()
            }

            IconBtn {
                implicitWidth: 38
                text: bar.player.paused || !bar.player.hasMedia ? "▶" : "⏸"
                enabled: bar.player.hasMedia
                ToolTip.visible: hovered
                ToolTip.text: bar.player.paused ? "Play (Space)" : "Pause (Space)"
                onClicked: bar.player.togglePlayPause()
            }

            IconBtn {
                text: "⏹"
                enabled: bar.player.hasMedia
                ToolTip.visible: hovered
                ToolTip.text: "Stop"
                onClicked: bar.player.stop()
            }

            IconBtn {
                text: "⏭"
                enabled: bar.player.playlistModel.count > 1
                ToolTip.visible: hovered
                ToolTip.text: "Next (N)"
                onClicked: bar.player.next()
            }

            Item { width: 8 }

            // Volume cluster
            IconBtn {
                implicitWidth: 38
                text: bar.player.muted || bar.player.volume <= 0 ? "MUTE" : "VOL"
                activeState: bar.player.muted
                ToolTip.visible: hovered
                ToolTip.text: "Mute (M)"
                onClicked: bar.player.toggleMute()
            }

            Slider {
                id: volSlider
                Layout.preferredWidth: 88
                implicitHeight: 20
                focusPolicy: Qt.NoFocus
                from: 0
                to: 130
                value: pressed ? value : (bar.player.muted ? 0 : bar.player.volume)

                onMoved: bar.player.setVolume(value, true)

                background: Rectangle {
                    x: volSlider.leftPadding
                    y: volSlider.topPadding + volSlider.availableHeight / 2 - height / 2
                    width: volSlider.availableWidth
                    height: 4
                    radius: 2
                    color: Qt.rgba(1, 1, 1, 0.18)

                    Rectangle {
                        width: volSlider.visualPosition * parent.width
                        height: parent.height
                        radius: 2
                        color: bar.player.volume > 100 ? "#F59E0B" : "#4F8CFF"
                    }
                }

                handle: Rectangle {
                    x: volSlider.leftPadding + volSlider.visualPosition * (volSlider.availableWidth - width)
                    y: volSlider.topPadding + volSlider.availableHeight / 2 - height / 2
                    width: 10
                    height: 10
                    radius: 5
                    color: "#FFFFFF"
                }
            }

            Text {
                text: Math.round(bar.player.muted ? 0 : bar.player.volume) + "%"
                color: "#8E98A8"
                font.pixelSize: 11
                Layout.preferredWidth: 34
            }

            Item { Layout.fillWidth: true }

            // Track selectors (shown only when relevant)
            IconBtn {
                visible: bar.player.audioTrackCount > 1
                implicitWidth: 42
                text: "AUD"
                ToolTip.visible: hovered
                ToolTip.text: "Cycle Audio Track"
                onClicked: bar.player.cycleAudioTrack()
            }

            IconBtn {
                visible: bar.player.subtitleTrackCount > 0
                implicitWidth: 42
                text: "SUB"
                ToolTip.visible: hovered
                ToolTip.text: "Cycle Subtitles"
                onClicked: bar.player.cycleSubtitleTrack()
            }

            IconBtn {
                implicitWidth: 52
                text: "Open"
                ToolTip.visible: hovered
                ToolTip.text: "Open Files (O)"
                onClicked: bar.openFilesRequested()
            }

            IconBtn {
                implicitWidth: 64
                text: "List (" + bar.player.playlistModel.count + ")"
                activeState: bar.playlistOpen
                ToolTip.visible: hovered
                ToolTip.text: "Toggle Playlist (L)"
                onClicked: bar.togglePlaylistRequested()
            }

            IconBtn {
                visible: !bar.player.isAudioOnly
                text: bar.isFullscreen ? "⤡" : "⤢"
                ToolTip.visible: hovered
                ToolTip.text: "Fullscreen (F)"
                onClicked: bar.toggleFullscreenRequested()
            }
        }
    }
}
