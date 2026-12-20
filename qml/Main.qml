import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import Lekteur

ApplicationWindow {
    id: root
    required property PlayerEngine player
    required property AppSettings appSettings

    width: appSettings.windowWidth
    height: appSettings.windowHeight
    minimumWidth: 640
    minimumHeight: 420
    visible: true
    color: "#0D0F12"
    title: player.mediaTitle !== "" ? (player.mediaTitle + " — Lekteur") : "Lekteur"

    readonly property bool isFullscreen: visibility === Window.FullScreen
    readonly property bool fullscreenOverlayActive: isFullscreen && !player.isAudioOnly
    property bool playlistOpen: appSettings.playlistOpen
    property bool fsPointerActive: true
    property bool addToPlaylistDialog: false
    property bool geometryReady: false

    readonly property bool controlsShown: !fullscreenOverlayActive
        || fsPointerActive
        || controlBar.hovered
        || controlBar.anyMenuOpen
        || playlistOpen
        || player.paused
        || !player.hasMedia

    Component.onCompleted: {
        if (appSettings.hasSavedWindowPos) {
            x = appSettings.windowX
            y = appSettings.windowY
        }
        geometryReady = true
    }

    onPlaylistOpenChanged: {
        if (geometryReady) {
            appSettings.playlistOpen = playlistOpen
        }
    }

    onXChanged: scheduleGeometrySave()
    onYChanged: scheduleGeometrySave()
    onWidthChanged: scheduleGeometrySave()
    onHeightChanged: scheduleGeometrySave()
    onClosing: {
        if (!isFullscreen && visibility === Window.Windowed) {
            appSettings.saveWindowGeometry(x, y, width, height)
        }
    }

    function scheduleGeometrySave() {
        if (geometryReady && !isFullscreen && visibility === Window.Windowed) {
            geometrySaveTimer.restart()
        }
    }

    Timer {
        id: geometrySaveTimer
        interval: 400
        onTriggered: {
            if (!root.isFullscreen && root.visibility === Window.Windowed) {
                root.appSettings.saveWindowGeometry(root.x, root.y, root.width, root.height)
            }
        }
    }

    function toggleFullscreen() {
        if (player.isAudioOnly) {
            return
        }
        if (isFullscreen) {
            showNormal()
        } else {
            fsPointerActive = true
            fsHideTimer.restart()
            showFullScreen()
        }
    }

    function revealFullscreenOverlay() {
        if (!fullscreenOverlayActive) {
            return
        }
        fsPointerActive = true
        fsHideTimer.restart()
    }

    function areAllSubtitles(urls) {
        if (!urls || urls.length === 0) {
            return false
        }
        for (var i = 0; i < urls.length; ++i) {
            if (!root.player.isSubtitleUrl(urls[i])) {
                return false
            }
        }
        return true
    }

    onIsFullscreenChanged: {
        if (isFullscreen) {
            fsPointerActive = true
            fsHideTimer.restart()
        } else {
            fsHideTimer.stop()
            fsPointerActive = true
        }
    }

    Connections {
        target: root.player

        function onOsdRequested(text, barValue, showBar) {
            osdOverlay.show(text, barValue, showBar)
        }

        function onMediaModeChanged() {
            if (root.player.isAudioOnly) {
                if (root.isFullscreen) {
                    root.showNormal()
                }
                if (root.player.playlistModel.count > 1) {
                    root.playlistOpen = true
                }
            }
        }
    }

    Timer {
        id: fsHideTimer
        interval: 2500
        onTriggered: {
            if (root.fullscreenOverlayActive
                && !controlBar.hovered
                && !controlBar.anyMenuOpen
                && !root.playlistOpen
                && !root.player.paused) {
                root.fsPointerActive = false
            }
        }
    }

    // Native multi-file picker for media
    FileDialog {
        id: fileDialog
        title: root.addToPlaylistDialog ? "Add Media to Playlist" : "Open Media Files"
        fileMode: FileDialog.OpenFiles
        nameFilters: [
            "Media files (*.mp4 *.mkv *.mov *.webm *.avi *.m4v *.ts *.flac *.mp3 *.m4a *.opus *.ogg *.wav *.aac *.aiff *.m3u *.m3u8)",
            "Video files (*.mp4 *.mkv *.mov *.webm *.avi *.m4v *.ts)",
            "Audio files (*.flac *.mp3 *.m4a *.opus *.ogg *.wav *.aac *.aiff)",
            "All files (*)"
        ]
        onAccepted: {
            if (root.addToPlaylistDialog) {
                root.player.appendUrls(selectedFiles)
            } else {
                root.player.openUrls(selectedFiles)
            }
        }
    }

    // Native file picker for external subtitles
    FileDialog {
        id: subtitleDialog
        title: "Load External Subtitle"
        fileMode: FileDialog.OpenFiles
        nameFilters: [
            "Subtitle files (*.srt *.ass *.ssa *.vtt *.sub *.sup *.mks *.lrc)",
            "All files (*)"
        ]
        onAccepted: root.player.addSubtitleUrls(selectedFiles)
    }

    // Main viewport stage (video, audio view, or welcome state)
    Item {
        id: stage
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: (!root.fullscreenOverlayActive && root.playlistOpen) ? playlistPanel.left : parent.right
        anchors.bottom: root.fullscreenOverlayActive ? parent.bottom : controlBar.top
        clip: true

        // Adaptive Audio Player View
        AudioView {
            id: audioView
            anchors.fill: parent
            player: root.player
            visible: root.player.isAudioOnly
        }

        // Single libmpv VideoSurface (isolated OpenGL Render API boundary).
        // Kept visible so Qt initializes the OpenGL mpv_render_context on frame 1;
        // opacity hides it (with zero redraws) during idle or pure-audio playback.
        VideoSurface {
            id: videoSurface
            player: root.player
            visible: true
            opacity: (root.player.hasVideo || (root.player.isAudioOnly && root.player.hasAlbumArt)) ? 1.0 : 0.0
            onOpacityChanged: {
                if (opacity > 0.0) {
                    requestRedraw()
                }
            }

            states: [
                State {
                    name: "videoMode"
                    when: !root.player.isAudioOnly
                    ParentChange { target: videoSurface; parent: stage }
                    AnchorChanges {
                        target: videoSurface
                        anchors.top: stage.top
                        anchors.bottom: stage.bottom
                        anchors.left: stage.left
                        anchors.right: stage.right
                    }
                },
                State {
                    name: "albumArtMode"
                    when: root.player.isAudioOnly && root.player.hasAlbumArt
                    ParentChange { target: videoSurface; parent: audioView.artContainer }
                    AnchorChanges {
                        target: videoSurface
                        anchors.top: audioView.artContainer.top
                        anchors.bottom: audioView.artContainer.bottom
                        anchors.left: audioView.artContainer.left
                        anchors.right: audioView.artContainer.right
                    }
                }
            ]
        }

        // Empty / idle landing state
        ColumnLayout {
            anchors.centerIn: parent
            visible: !root.player.hasMedia
            spacing: 14

            Text {
                text: "Drop video or audio files here"
                color: "#E5E9F0"
                font.pixelSize: 20
                font.weight: Font.Medium
                Layout.alignment: Qt.AlignHCenter
            }

            Text {
                text: "Powered by libmpv & FFmpeg  •  Adapts automatically for video & audio"
                color: "#7E8899"
                font.pixelSize: 13
                Layout.alignment: Qt.AlignHCenter
            }

            Button {
                text: "Open Files..."
                focusPolicy: Qt.NoFocus
                Layout.alignment: Qt.AlignHCenter
                Layout.topMargin: 6
                implicitHeight: 36
                onClicked: {
                    root.addToPlaylistDialog = false
                    fileDialog.open()
                }
                background: Rectangle {
                    radius: 8
                    color: parent.down ? "#3A74DF" : (parent.hovered ? "#5C96FF" : "#4F8CFF")
                }
                contentItem: Text {
                    text: parent.text
                    color: "#FFFFFF"
                    font.pixelSize: 13
                    font.weight: Font.Medium
                    leftPadding: 18
                    rightPadding: 18
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
            }

            Text {
                text: "Space: Play/Pause  •  F: Fullscreen  •  [ / ]: Speed  •  R: Loop  •  L: Playlist"
                color: "#5D6676"
                font.pixelSize: 11
                Layout.alignment: Qt.AlignHCenter
                Layout.topMargin: 10
            }
        }

        // Stage pointer / double-click / wheel / fullscreen cursor auto-hide
        MouseArea {
            anchors.fill: parent
            enabled: root.player.hasMedia
            hoverEnabled: true
            acceptedButtons: Qt.LeftButton
            cursorShape: (root.fullscreenOverlayActive && !root.controlsShown) ? Qt.BlankCursor : Qt.ArrowCursor

            onPositionChanged: root.revealFullscreenOverlay()
            onDoubleClicked: root.toggleFullscreen()
            onWheel: function(wheel) {
                if (wheel.angleDelta.y !== 0) {
                    root.player.adjustVolume(wheel.angleDelta.y > 0 ? 5 : -5)
                }
            }
        }

        // Translucent OSD (volume bar, seek feedback, mute, speed, tracks, resume)
        OsdOverlay {
            id: osdOverlay
            anchors.top: parent.top
            anchors.right: parent.right
            anchors.topMargin: 20
            anchors.rightMargin: 20
            z: 20
        }
    }

    // Collapsible Playlist Panel (docked in windowed/audio mode, translucent drawer in fullscreen)
    PlaylistPanel {
        id: playlistPanel
        player: root.player
        translucent: root.fullscreenOverlayActive
        visible: root.playlistOpen
        width: Math.min(310, Math.max(220, root.width * 0.28))
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.bottom: root.fullscreenOverlayActive ? parent.bottom : controlBar.top
        z: 15

        onAddFilesRequested: {
            root.addToPlaylistDialog = true
            fileDialog.open()
        }
        onCloseRequested: root.playlistOpen = false
    }

    // Play Controls: docked below video when windowed/audio; dark translucent overlay in fullscreen
    ControlBar {
        id: controlBar
        player: root.player
        overlayMode: root.fullscreenOverlayActive
        playlistOpen: root.playlistOpen
        isFullscreen: root.isFullscreen
        z: 25

        anchors.bottom: parent.bottom
        anchors.bottomMargin: root.fullscreenOverlayActive ? 22 : 0
        anchors.horizontalCenter: root.fullscreenOverlayActive ? parent.horizontalCenter : undefined
        anchors.left: root.fullscreenOverlayActive ? undefined : parent.left
        anchors.right: root.fullscreenOverlayActive ? undefined : parent.right
        width: root.fullscreenOverlayActive ? Math.min(parent.width - 48, 980) : parent.width

        opacity: root.controlsShown ? 1.0 : 0.0
        visible: opacity > 0.01

        Behavior on opacity {
            NumberAnimation { duration: 180; easing.type: Easing.OutCubic }
        }

        onOpenFilesRequested: {
            root.addToPlaylistDialog = false
            fileDialog.open()
        }
        onLoadSubtitleRequested: subtitleDialog.open()
        onTogglePlaylistRequested: root.playlistOpen = !root.playlistOpen
        onToggleFullscreenRequested: root.toggleFullscreen()
    }

    // Drag-and-drop media or external subtitle files onto the window
    DropArea {
        id: dropArea
        anchors.fill: parent
        z: 40

        property bool draggingSubtitles: false

        onEntered: function(drag) {
            draggingSubtitles = root.player.hasMedia && drag.hasUrls && root.areAllSubtitles(drag.urls)
        }
        onExited: draggingSubtitles = false

        onDropped: function(drop) {
            draggingSubtitles = false
            if (!drop.hasUrls || drop.urls.length === 0) {
                return
            }
            if (root.player.hasMedia && root.areAllSubtitles(drop.urls)) {
                root.player.addSubtitleUrls(drop.urls)
                return
            }
            if (drop.modifiers & Qt.ShiftModifier) {
                root.player.appendUrls(drop.urls)
            } else {
                root.player.openUrls(drop.urls)
            }
        }

        Rectangle {
            anchors.fill: parent
            anchors.margins: 10
            radius: 12
            visible: dropArea.containsDrag
            color: Qt.rgba(0.31, 0.55, 1.0, 0.12)
            border.color: "#4F8CFF"
            border.width: 2

            Text {
                anchors.centerIn: parent
                text: dropArea.draggingSubtitles
                    ? "Drop subtitle file to load onto current video"
                    : "Drop files to play  (hold Shift to append to playlist)"
                color: "#E8F0FF"
                font.pixelSize: 16
                font.weight: Font.Medium
            }
        }
    }

    // Global keyboard shortcuts
    Shortcut { sequence: "Space"; onActivated: root.player.togglePlayPause() }
    Shortcut { sequence: "F"; onActivated: root.toggleFullscreen() }
    Shortcut { sequence: "Escape"; enabled: root.isFullscreen; onActivated: root.showNormal() }
    Shortcut { sequence: "Left"; onActivated: root.player.seekRelative(-5) }
    Shortcut { sequence: "Right"; onActivated: root.player.seekRelative(5) }
    Shortcut { sequence: "Shift+Left"; onActivated: root.player.seekRelative(-30) }
    Shortcut { sequence: "Shift+Right"; onActivated: root.player.seekRelative(30) }
    Shortcut { sequence: "Up"; onActivated: root.player.adjustVolume(5) }
    Shortcut { sequence: "Down"; onActivated: root.player.adjustVolume(-5) }
    Shortcut { sequence: "M"; onActivated: root.player.toggleMute() }
    Shortcut { sequence: "["; onActivated: root.player.stepSpeed(-1) }
    Shortcut { sequence: "]"; onActivated: root.player.stepSpeed(1) }
    Shortcut { sequence: "Backspace"; onActivated: root.player.resetSpeed() }
    Shortcut { sequence: "R"; onActivated: root.player.cycleLoopMode() }
    Shortcut { sequence: "S"; onActivated: root.player.toggleShuffle() }
    Shortcut { sequence: "A"; onActivated: root.player.cycleAudioTrack() }
    Shortcut { sequence: "V"; onActivated: root.player.cycleSubtitleTrack() }
    Shortcut { sequence: "PgUp"; onActivated: root.player.previousChapter() }
    Shortcut { sequence: "PgDown"; onActivated: root.player.nextChapter() }
    Shortcut { sequence: "L"; onActivated: root.playlistOpen = !root.playlistOpen }
    Shortcut { sequence: "N"; onActivated: root.player.next() }
    Shortcut { sequence: "P"; onActivated: root.player.previous() }
    Shortcut {
        sequence: "O"
        onActivated: {
            root.addToPlaylistDialog = false
            fileDialog.open()
        }
    }
    Shortcut {
        sequences: [StandardKey.Open]
        onActivated: {
            root.addToPlaylistDialog = false
            fileDialog.open()
        }
    }
    Shortcut {
        sequences: [StandardKey.Quit]
        onActivated: Qt.quit()
    }
}
