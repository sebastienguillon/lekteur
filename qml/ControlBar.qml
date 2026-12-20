import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Lekteur

Rectangle {
    id: bar
    required property PlayerEngine player
    property bool overlayMode: false
    property bool miniMode: false
    property bool playlistOpen: false
    property bool isFullscreen: false
    property bool hovered: hoverTracker.hovered
    readonly property bool anyMenuOpen: speedMenu.opened || chaptersMenu.opened || audioMenu.opened || subMenu.opened

    signal openFilesRequested()
    signal loadSubtitleRequested()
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

    function formatSpeedBadge(spd) {
        var s = Number(spd).toFixed(2)
        while (s.endsWith("0") && !s.endsWith(".0")) {
            s = s.slice(0, -1)
        }
        return s + "×"
    }

    function openMenuAbove(menu, anchorItem) {
        var pt = anchorItem.mapToItem(bar, 0, 0)
        var targetX = pt.x + anchorItem.width / 2 - menu.width / 2
        menu.x = Math.max(8, Math.min(bar.width - menu.width - 8, targetX))
        menu.y = -menu.implicitHeight - 10
        menu.open()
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
            font.pixelSize: 12
            font.weight: Font.Medium
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
    }

    // Hover timestamp + chapter tooltip above the seek bar
    Rectangle {
        id: seekPreviewPill
        visible: seekHover.hovered && bar.player.hasMedia && bar.player.duration > 0
        z: 30
        radius: 6
        color: Qt.rgba(0.05, 0.06, 0.09, 0.90)
        border.color: Qt.rgba(1, 1, 1, 0.14)
        border.width: 1
        implicitWidth: previewText.implicitWidth + 16
        implicitHeight: 26

        readonly property real hoverRatio: seekSlider.availableWidth > 0
            ? Math.max(0.0, Math.min(1.0, (seekHover.point.position.x - seekSlider.leftPadding) / seekSlider.availableWidth))
            : 0.0
        readonly property double hoverSeconds: hoverRatio * bar.player.duration
        readonly property string hoverChapter: bar.player.chapterTitleAt(hoverSeconds)

        x: {
            var sliderOrigin = seekSlider.mapToItem(bar, seekSlider.leftPadding, 0)
            var rawX = sliderOrigin.x + hoverRatio * seekSlider.availableWidth - width / 2
            return Math.max(8, Math.min(bar.width - width - 8, rawX))
        }
        y: -height - 8

        Text {
            id: previewText
            anchors.centerIn: parent
            text: seekPreviewPill.hoverChapter !== ""
                ? (bar.player.formatTime(seekPreviewPill.hoverSeconds) + "  •  " + seekPreviewPill.hoverChapter)
                : bar.player.formatTime(seekPreviewPill.hoverSeconds)
            color: "#F2F4F8"
            font.pixelSize: 11
            font.weight: Font.Medium
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.leftMargin: 14
        anchors.rightMargin: 14
        anchors.topMargin: 6
        anchors.bottomMargin: 8
        spacing: 2

        // Seek row with chapter ticks and hover preview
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

                HoverHandler {
                    id: seekHover
                }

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

                    // Chapter marker ticks
                    Repeater {
                        model: bar.player.duration > 0 ? bar.player.chapters : []
                        delegate: Rectangle {
                            required property var modelData
                            readonly property real ratio: Math.max(0.0, Math.min(1.0, modelData.time / bar.player.duration))
                            visible: modelData.time > 0.2 && ratio < 0.995
                            x: ratio * parent.width - 1
                            y: -2
                            width: 2
                            height: 8
                            radius: 1
                            color: Qt.rgba(1, 1, 1, 0.65)
                        }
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
            spacing: 5

            IconBtn {
                text: "⏮"
                enabled: bar.player.playlistModel.totalCount > 1
                ToolTip.visible: hovered
                ToolTip.text: "Previous (P)"
                onClicked: bar.player.previous()
            }

            IconBtn {
                implicitWidth: 36
                text: bar.player.paused || !bar.player.hasMedia ? "▶" : "⏸"
                enabled: bar.player.hasMedia
                ToolTip.visible: hovered
                ToolTip.text: bar.player.paused ? "Play (Space)" : "Pause (Space)"
                onClicked: bar.player.togglePlayPause()
            }

            IconBtn {
                visible: !bar.miniMode
                text: "⏹"
                enabled: bar.player.hasMedia
                ToolTip.visible: hovered
                ToolTip.text: "Stop"
                onClicked: bar.player.stop()
            }

            IconBtn {
                text: "⏭"
                enabled: bar.player.playlistModel.totalCount > 1
                ToolTip.visible: hovered
                ToolTip.text: "Next (N)"
                onClicked: bar.player.next()
            }

            IconBtn {
                implicitWidth: 36
                text: bar.player.loopMode === 1 ? "↻1" : (bar.player.loopMode === 2 ? "↻A" : "↻")
                activeState: bar.player.loopMode !== 0
                ToolTip.visible: hovered
                ToolTip.text: bar.player.loopMode === 1 ? "Loop: Track (R)"
                            : bar.player.loopMode === 2 ? "Loop: Playlist (R)"
                            : "Loop: Off (R)"
                onClicked: bar.player.cycleLoopMode()
            }

            IconBtn {
                visible: bar.player.playlistModel.totalCount > 1 && !bar.miniMode
                implicitWidth: 34
                text: "⇄"
                activeState: bar.player.shuffleEnabled
                ToolTip.visible: hovered
                ToolTip.text: bar.player.shuffleEnabled ? "Shuffle: On (S)" : "Shuffle: Off (S)"
                onClicked: bar.player.toggleShuffle()
            }

            Item { width: bar.miniMode ? 2 : 6 }

            // Volume cluster
            IconBtn {
                implicitWidth: 40
                text: bar.player.muted || bar.player.volume <= 0 ? "MUTE" : "VOL"
                activeState: bar.player.muted
                ToolTip.visible: hovered
                ToolTip.text: "Mute (M)"
                onClicked: bar.player.toggleMute()
            }

            Slider {
                id: volSlider
                Layout.preferredWidth: bar.miniMode ? 58 : 82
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
                visible: !bar.miniMode
                text: Math.round(bar.player.muted ? 0 : bar.player.volume) + "%"
                color: "#8E98A8"
                font.pixelSize: 11
                Layout.preferredWidth: 32
            }

            Item { Layout.fillWidth: true }

            // Subtle video format badge (shown when playing video with room)
            Text {
                visible: !bar.miniMode && bar.player.hasVideo && bar.player.videoFormatBadge !== "" && bar.width >= 900
                text: bar.player.videoFormatBadge.replace(/  •  /g, " · ")
                color: "#738096"
                font.pixelSize: 10
                font.family: Qt.platform.os === "osx" ? "Menlo" : (Qt.platform.os === "windows" ? "Consolas" : "Monospace")
                elide: Text.ElideRight
                Layout.maximumWidth: 320
                Layout.rightMargin: 6
            }

            // Playback speed menu
            IconBtn {
                id: speedBtn
                visible: bar.player.hasMedia && !bar.miniMode
                implicitWidth: 46
                text: bar.formatSpeedBadge(bar.player.speed)
                activeState: Math.abs(bar.player.speed - 1.0) > 0.01 || speedMenu.opened
                ToolTip.visible: hovered
                ToolTip.text: "Playback Speed ([ / ] / Backspace)"
                onClicked: {
                    if (speedMenu.opened) {
                        speedMenu.close()
                    } else {
                        bar.openMenuAbove(speedMenu, speedBtn)
                    }
                }
            }

            // Chapters menu
            IconBtn {
                id: chaptersBtn
                visible: bar.player.chapters.length > 0 && !bar.miniMode
                implicitWidth: 38
                text: "CH"
                activeState: chaptersMenu.opened
                ToolTip.visible: hovered
                ToolTip.text: "Chapters (PgUp / PgDown)"
                onClicked: {
                    if (chaptersMenu.opened) {
                        chaptersMenu.close()
                    } else {
                        bar.openMenuAbove(chaptersMenu, chaptersBtn)
                    }
                }
            }

            // Audio tracks menu
            IconBtn {
                id: audioBtn
                visible: bar.player.audioTrackCount > 0 && !bar.miniMode
                implicitWidth: 40
                text: "AUD"
                activeState: audioMenu.opened
                ToolTip.visible: hovered
                ToolTip.text: "Audio Tracks (A)"
                onClicked: {
                    if (audioMenu.opened) {
                        audioMenu.close()
                    } else {
                        bar.openMenuAbove(audioMenu, audioBtn)
                    }
                }
            }

            // Subtitles menu (always available during video so external subs can be loaded)
            IconBtn {
                id: subBtn
                visible: bar.player.hasVideo
                implicitWidth: 40
                text: "SUB"
                activeState: bar.player.currentSubtitleTrackId > 0 || subMenu.opened
                ToolTip.visible: hovered
                ToolTip.text: "Subtitles (V)"
                onClicked: {
                    if (subMenu.opened) {
                        subMenu.close()
                    } else {
                        bar.openMenuAbove(subMenu, subBtn)
                    }
                }
            }

            IconBtn {
                visible: !bar.miniMode
                implicitWidth: 48
                text: "Open"
                ToolTip.visible: hovered
                ToolTip.text: "Open Files (O) • Open Folder (Shift+O)"
                onClicked: bar.openFilesRequested()
            }

            IconBtn {
                implicitWidth: 62
                text: "List (" + bar.player.playlistModel.totalCount + ")"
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

    // --- Popup Menus ---

    TrackMenu {
        id: speedMenu
        headerTitle: "Playback Speed"
        menuWidth: 160
        footerActionText: Math.abs(bar.player.speed - 1.0) > 0.01 ? "Reset to 1.0×" : ""
        items: {
            var presets = [0.5, 0.75, 1.0, 1.25, 1.5, 1.75, 2.0, 2.5, 3.0]
            var out = []
            for (var i = 0; i < presets.length; ++i) {
                out.push({
                    value: presets[i],
                    label: bar.formatSpeedBadge(presets[i]),
                    selected: Math.abs(bar.player.speed - presets[i]) < 0.01
                })
            }
            return out
        }
        onItemSelected: function(item) { bar.player.setSpeed(item.value, true) }
        onFooterActionTriggered: bar.player.resetSpeed()
    }

    TrackMenu {
        id: chaptersMenu
        headerTitle: "Chapters"
        menuWidth: 280
        items: {
            var out = []
            var list = bar.player.chapters
            for (var i = 0; i < list.length; ++i) {
                out.push({
                    index: list[i].index,
                    label: list[i].title,
                    detail: bar.player.formatTime(list[i].time),
                    selected: list[i].index === bar.player.currentChapter
                })
            }
            return out
        }
        onItemSelected: function(item) { bar.player.seekToChapter(item.index) }
    }

    TrackMenu {
        id: audioMenu
        headerTitle: "Audio Tracks"
        menuWidth: 270
        items: {
            var out = [{
                id: 0,
                label: "Off (No Audio)",
                selected: bar.player.currentAudioTrackId === 0
            }]
            var list = bar.player.audioTracks
            for (var i = 0; i < list.length; ++i) {
                out.push({
                    id: list[i].id,
                    label: list[i].label,
                    selected: list[i].id === bar.player.currentAudioTrackId
                })
            }
            return out
        }
        onItemSelected: function(item) { bar.player.selectAudioTrack(item.id) }
    }

    TrackMenu {
        id: subMenu
        headerTitle: "Subtitles"
        menuWidth: 270
        footerActionText: "+ Load External Subtitle…"
        items: {
            var out = [{
                id: 0,
                label: "Off",
                selected: bar.player.currentSubtitleTrackId === 0
            }]
            var list = bar.player.subtitleTracks
            for (var i = 0; i < list.length; ++i) {
                out.push({
                    id: list[i].id,
                    label: list[i].label,
                    selected: list[i].id === bar.player.currentSubtitleTrackId
                })
            }
            return out
        }
        onItemSelected: function(item) { bar.player.selectSubtitleTrack(item.id) }
        onFooterActionTriggered: bar.loadSubtitleRequested()
    }
}
