import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import Lekteur

ApplicationWindow {
    id: root
    required property PlayerEngine player
    required property AppSettings appSettings
    required property WindowController windowController

    width: appSettings.windowWidth
    height: appSettings.windowHeight
    minimumWidth: miniMode ? 430 : 640
    minimumHeight: miniMode ? 168 : 420
    visible: true
    color: "#0D0F12"
    title: player.mediaTitle !== "" ? (player.mediaTitle + " — Lekteur") : "Lekteur"

    readonly property bool isFullscreen: Qt.platform.os === "windows"
        ? windowController.fullscreen
        : (visibility === Window.FullScreen)
    readonly property bool fullscreenOverlayActive: isFullscreen && !player.isAudioOnly
    property bool playlistOpen: appSettings.playlistOpen
    property bool playlistDetached: appSettings.playlistDetached
    property bool miniMode: false
    property int preMiniWidth: appSettings.windowWidth
    property int preMiniHeight: appSettings.windowHeight
    property bool preMiniPlaylistDocked: false
    property bool fsPointerActive: true
    property bool addToPlaylistDialog: false
    property bool geometryReady: false

    readonly property bool dockedPlaylistVisible: playlistOpen && !playlistDetached && !miniMode
    readonly property bool modalOpen: openUrlDialog.opened || preferencesDialog.opened || shortcutsOverlay.opened
    readonly property bool shortcutsEnabled: !modalOpen && !(activeFocusItem instanceof TextInput)
    readonly property bool controlsShown: !fullscreenOverlayActive
        || fsPointerActive
        || controlBar.hovered
        || controlBar.anyMenuOpen
        || videoContextMenu.opened
        || dockedPlaylistVisible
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
        if (geometryReady && !miniMode) {
            appSettings.playlistOpen = playlistOpen
        }
        // In mini-player mode, opening the playlist pops it out so the mini-player stays compact.
        if (miniMode && playlistOpen && !playlistDetached) {
            playlistDetached = true
        }
    }

    onPlaylistDetachedChanged: {
        if (geometryReady) {
            appSettings.playlistDetached = playlistDetached
        }
    }

    onXChanged: scheduleGeometrySave()
    onYChanged: scheduleGeometrySave()
    onWidthChanged: scheduleGeometrySave()
    onHeightChanged: scheduleGeometrySave()
    onClosing: {
        detachedPlaylistWindow.close()
        if (!isFullscreen && !miniMode && visibility === Window.Windowed) {
            appSettings.saveWindowGeometry(x, y, width, height)
        }
    }

    function scheduleGeometrySave() {
        if (geometryReady && !isFullscreen && !miniMode && visibility === Window.Windowed) {
            geometrySaveTimer.restart()
        }
    }

    Timer {
        id: geometrySaveTimer
        interval: 400
        onTriggered: {
            if (!root.isFullscreen && !root.miniMode && root.visibility === Window.Windowed) {
                root.appSettings.saveWindowGeometry(root.x, root.y, root.width, root.height)
            }
        }
    }

    function setMiniMode(enabled) {
        if (enabled && !player.isAudioOnly) {
            return
        }
        if (miniMode === enabled) {
            return
        }
        if (enabled) {
            if (isFullscreen) {
                exitFullscreen()
            }
            preMiniWidth = Math.max(640, width)
            preMiniHeight = Math.max(420, height)
            preMiniPlaylistDocked = playlistOpen && !playlistDetached
            if (preMiniPlaylistDocked) {
                playlistOpen = false
            }
            miniMode = true
            width = 480
            height = 172
        } else {
            miniMode = false
            width = Math.max(640, preMiniWidth)
            height = Math.max(420, preMiniHeight)
            if (preMiniPlaylistDocked && !playlistDetached) {
                playlistOpen = true
            }
        }
    }

    function toggleMiniMode() {
        setMiniMode(!miniMode)
    }

    function enterFullscreen() {
        if (player.isAudioOnly || isFullscreen) {
            return
        }
        fsPointerActive = true
        fsHideTimer.restart()
        windowController.enterFullscreen(root)
    }

    function exitFullscreen() {
        if (!isFullscreen) {
            return
        }
        windowController.exitFullscreen(root)
    }

    function toggleFullscreen() {
        if (player.isAudioOnly) {
            return
        }
        if (isFullscreen) {
            exitFullscreen()
        } else {
            enterFullscreen()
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
                    root.exitFullscreen()
                }
            } else if (root.miniMode) {
                // Automatically expand back to full window when a video starts playing.
                root.setMiniMode(false)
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
                && !videoContextMenu.opened
                && !root.dockedPlaylistVisible
                && !root.player.paused) {
                root.fsPointerActive = false
            }
        }
    }

    // Native global menu bar on macOS (loaded lazily only on macOS)
    Loader {
        active: Qt.platform.os === "osx"
        sourceComponent: NativeMenuBar {
            player: root.player
            appSettings: root.appSettings
            isFullscreen: root.isFullscreen
            playlistOpen: root.playlistOpen
            playlistDetached: root.playlistDetached
            miniMode: root.miniMode

            onOpenFilesRequested: {
                root.addToPlaylistDialog = false
                fileDialog.open()
            }
            onOpenFolderRequested: folderDialog.open()
            onOpenUrlRequested: openUrlDialog.open()
            onLoadSubtitleRequested: subtitleDialog.open()
            onSavePlaylistRequested: savePlaylistDialog.open()
            onToggleFullscreenRequested: root.toggleFullscreen()
            onTogglePlaylistRequested: root.playlistOpen = !root.playlistOpen
            onToggleDetachPlaylistRequested: {
                if (!root.playlistOpen) {
                    root.playlistOpen = true
                }
                root.playlistDetached = !root.playlistDetached
            }
            onToggleMiniModeRequested: root.toggleMiniMode()
            onOpenPreferencesRequested: preferencesDialog.open()
            onOpenShortcutsRequested: shortcutsOverlay.open()
        }
    }

    // Modal dialogs & overlays
    OpenUrlDialog {
        id: openUrlDialog
        onUrlSubmitted: function(url, append) {
            root.player.openStreamUrl(url, append)
        }
    }

    PreferencesDialog {
        id: preferencesDialog
        objectName: "preferencesDialog"
        appSettings: root.appSettings
        player: root.player
    }

    ShortcutsOverlay {
        id: shortcutsOverlay
        objectName: "shortcutsOverlay"
    }

    VideoContextMenu {
        id: videoContextMenu
        player: root.player
        isFullscreen: root.isFullscreen
        playlistOpen: root.playlistOpen

        onOpenFilesRequested: {
            root.addToPlaylistDialog = false
            fileDialog.open()
        }
        onOpenFolderRequested: folderDialog.open()
        onOpenUrlRequested: openUrlDialog.open()
        onLoadSubtitleRequested: subtitleDialog.open()
        onToggleFullscreenRequested: root.toggleFullscreen()
        onTogglePlaylistRequested: root.playlistOpen = !root.playlistOpen
        onOpenPreferencesRequested: preferencesDialog.open()
        onOpenShortcutsRequested: shortcutsOverlay.open()
    }

    // Native multi-file picker for media & playlists
    FileDialog {
        id: fileDialog
        title: root.addToPlaylistDialog ? "Add Media to Playlist" : "Open Media Files"
        fileMode: FileDialog.OpenFiles
        nameFilters: [
            "Media & Playlists (*.mp4 *.mkv *.mov *.webm *.avi *.m4v *.ts *.flac *.mp3 *.m4a *.opus *.ogg *.wav *.aac *.aiff *.m3u *.m3u8)",
            "Video files (*.mp4 *.mkv *.mov *.webm *.avi *.m4v *.ts)",
            "Audio files (*.flac *.mp3 *.m4a *.opus *.ogg *.wav *.aac *.aiff)",
            "Playlists (*.m3u *.m3u8)",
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

    // Native folder picker (recursively scans supported media)
    FolderDialog {
        id: folderDialog
        title: "Open Media Folder"
        onAccepted: root.player.openUrls([selectedFolder])
    }

    // Native save dialog for M3U8 playlists
    FileDialog {
        id: savePlaylistDialog
        title: "Save Playlist"
        fileMode: FileDialog.SaveFile
        defaultSuffix: "m3u8"
        nameFilters: [
            "M3U8 Playlist (*.m3u8)",
            "M3U Playlist (*.m3u)"
        ]
        onAccepted: root.player.savePlaylistToUrl(selectedFile)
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

    // Optional detached pop-out playlist window
    Window {
        id: detachedPlaylistWindow
        width: 340
        height: 520
        minimumWidth: 260
        minimumHeight: 320
        visible: root.playlistOpen && root.playlistDetached
        color: "#12151B"
        title: "Playlist — Lekteur"

        onClosing: function(close) {
            close.accepted = true
            if (root.visible) {
                root.playlistOpen = false
            }
        }

        PlaylistPanel {
            anchors.fill: parent
            player: root.player
            detached: true
            translucent: false

            onAddFilesRequested: {
                root.addToPlaylistDialog = true
                fileDialog.open()
            }
            onSavePlaylistRequested: savePlaylistDialog.open()
            onToggleDetachRequested: {
                root.playlistDetached = false
                if (root.miniMode) {
                    root.setMiniMode(false)
                }
            }
            onCloseRequested: root.playlistOpen = false
        }

        DropArea {
            anchors.fill: parent
            onDropped: function(drop) {
                if (drop.hasUrls && drop.urls.length > 0) {
                    root.player.appendUrls(drop.urls)
                }
            }
        }
    }

    // Main viewport stage (video, audio view, or welcome state)
    Item {
        id: stage
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: (!root.fullscreenOverlayActive && root.dockedPlaylistVisible) ? playlistPanel.left : parent.right
        anchors.bottom: root.fullscreenOverlayActive ? parent.bottom : controlBar.top
        clip: true

        // Adaptive Audio Player View (Full + Compact Mini-Player)
        AudioView {
            id: audioView
            anchors.fill: parent
            player: root.player
            miniMode: root.miniMode
            visible: root.player.isAudioOnly
            onToggleMiniModeRequested: root.toggleMiniMode()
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
                    name: "albumArtFull"
                    when: root.player.isAudioOnly && root.player.hasAlbumArt && !root.miniMode
                    ParentChange { target: videoSurface; parent: audioView.fullArtContainer }
                    AnchorChanges {
                        target: videoSurface
                        anchors.top: audioView.fullArtContainer.top
                        anchors.bottom: audioView.fullArtContainer.bottom
                        anchors.left: audioView.fullArtContainer.left
                        anchors.right: audioView.fullArtContainer.right
                    }
                },
                State {
                    name: "albumArtMini"
                    when: root.player.isAudioOnly && root.player.hasAlbumArt && root.miniMode
                    ParentChange { target: videoSurface; parent: audioView.miniArtContainer }
                    AnchorChanges {
                        target: videoSurface
                        anchors.top: audioView.miniArtContainer.top
                        anchors.bottom: audioView.miniArtContainer.bottom
                        anchors.left: audioView.miniArtContainer.left
                        anchors.right: audioView.miniArtContainer.right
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
                text: "Drop files, folders, or playlists here"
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

            RowLayout {
                Layout.alignment: Qt.AlignHCenter
                Layout.topMargin: 6
                spacing: 10

                Button {
                    text: "Open Files..."
                    focusPolicy: Qt.NoFocus
                    implicitHeight: 36
                    onClicked: {
                        root.addToPlaylistDialog = false
                        fileDialog.open()
                    }
                    background: Rectangle {
                        radius: 0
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

                Button {
                    text: "Open Folder..."
                    focusPolicy: Qt.NoFocus
                    implicitHeight: 36
                    onClicked: folderDialog.open()
                    background: Rectangle {
                        radius: 0
                        color: parent.down ? "#323C4F"
                             : parent.hovered ? "#2C3445"
                             : "#1B202A"
                        border.color: "#2A313E"
                        border.width: 1
                    }
                    contentItem: Text {
                        text: parent.text
                        color: "#DCE3EE"
                        font.pixelSize: 13
                        font.weight: Font.Medium
                        leftPadding: 16
                        rightPadding: 16
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                }

                Button {
                    text: "Open URL..."
                    focusPolicy: Qt.NoFocus
                    implicitHeight: 36
                    onClicked: openUrlDialog.open()
                    background: Rectangle {
                        radius: 0
                        color: parent.down ? "#323C4F"
                             : parent.hovered ? "#2C3445"
                             : "#1B202A"
                        border.color: "#2A313E"
                        border.width: 1
                    }
                    contentItem: Text {
                        text: parent.text
                        color: "#DCE3EE"
                        font.pixelSize: 13
                        font.weight: Font.Medium
                        leftPadding: 16
                        rightPadding: 16
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                }
            }

            // Recent Files quick-reopen list
            ColumnLayout {
                visible: root.appSettings.recentFiles.length > 0
                Layout.alignment: Qt.AlignHCenter
                Layout.topMargin: 12
                Layout.preferredWidth: Math.min(440, stage.width - 64)
                spacing: 4

                RowLayout {
                    Layout.fillWidth: true
                    Text {
                        text: "RECENT"
                        color: "#657084"
                        font.pixelSize: 10
                        font.letterSpacing: 1.5
                        font.weight: Font.DemiBold
                    }
                    Item { Layout.fillWidth: true }
                    Text {
                        text: "Clear"
                        color: clearRecentHover.hovered ? "#9BB8EE" : "#657084"
                        font.pixelSize: 11
                        HoverHandler { id: clearRecentHover }
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.appSettings.clearRecentFiles()
                        }
                    }
                }

                Repeater {
                    model: root.appSettings.recentFiles.slice(0, 5)
                    delegate: Rectangle {
                        required property string modelData
                        Layout.fillWidth: true
                        implicitHeight: 30
                        radius: 0
                        color: recentRowHover.hovered ? Qt.rgba(1, 1, 1, 0.08) : Qt.rgba(1, 1, 1, 0.03)
                        HoverHandler { id: recentRowHover }
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.player.openLocalPaths([modelData])
                        }
                        Text {
                            anchors.fill: parent
                            anchors.leftMargin: 10
                            anchors.rightMargin: 10
                            verticalAlignment: Text.AlignVCenter
                            text: root.appSettings.displayNameForPath(modelData)
                            color: recentRowHover.hovered ? "#F0F4FA" : "#B4BECE"
                            font.pixelSize: 12
                            elide: Text.ElideMiddle
                        }
                    }
                }
            }

            Text {
                text: "Space: Play/Pause  •  F: Fullscreen  •  ?: Shortcuts  •  Right-click for menu"
                color: "#5D6676"
                font.pixelSize: 11
                Layout.alignment: Qt.AlignHCenter
                Layout.topMargin: 10
            }
        }

        // Disambiguates single-click Play/Pause from double-click Fullscreen on the video stage
        Timer {
            id: clickPlayPauseTimer
            interval: 220
            onTriggered: {
                if (root.player.hasMedia && !root.player.isAudioOnly && root.appSettings.clickVideoToTogglePlay) {
                    root.player.togglePlayPause()
                }
            }
        }

        // Stage pointer / click-to-play-pause / double-click fullscreen / right-click menu
        MouseArea {
            anchors.fill: parent
            enabled: root.player.hasMedia && !root.player.isAudioOnly
            hoverEnabled: true
            acceptedButtons: Qt.LeftButton | Qt.RightButton
            cursorShape: (root.fullscreenOverlayActive && !root.controlsShown) ? Qt.BlankCursor : Qt.ArrowCursor

            onPositionChanged: root.revealFullscreenOverlay()
            onDoubleClicked: function(mouse) {
                if (mouse.button === Qt.LeftButton) {
                    clickPlayPauseTimer.stop()
                    root.toggleFullscreen()
                }
            }
            onClicked: function(mouse) {
                if (mouse.button === Qt.RightButton) {
                    clickPlayPauseTimer.stop()
                    root.revealFullscreenOverlay()
                    videoContextMenu.popup()
                } else if (mouse.button === Qt.LeftButton
                           && root.appSettings.clickVideoToTogglePlay
                           && !videoContextMenu.opened
                           && !root.modalOpen
                           && !controlBar.anyMenuOpen) {
                    clickPlayPauseTimer.restart()
                }
            }
        }

        // Right-click context menu when idle or in Audio Mode (never swallows left clicks on buttons)
        TapHandler {
            enabled: !root.player.hasMedia || root.player.isAudioOnly
            acceptedButtons: Qt.RightButton
            onTapped: videoContextMenu.popup()
        }

        // Scroll-wheel volume in both Video and Audio modes (never blocks AudioView buttons)
        WheelHandler {
            enabled: root.player.hasMedia
            onWheel: function(event) {
                if (event.angleDelta.y !== 0) {
                    root.player.adjustVolume(event.angleDelta.y > 0 ? 5 : -5)
                }
            }
        }

        // Translucent OSD (volume bar, seek feedback, mute, speed, tracks, info, resume).
        // Top-right in video mode (clear of subtitles); bottom-right in audio mode (clear of RG/Mini toolbar).
        OsdOverlay {
            id: osdOverlay
            anchors.right: parent.right
            anchors.rightMargin: root.miniMode ? 10 : 20
            y: root.player.isAudioOnly
                ? (parent.height - height - (root.miniMode ? 8 : 16))
                : 20
            z: 20
        }
    }

    // Collapsible Docked Playlist Panel (sidebar in windowed/audio mode, translucent drawer in fullscreen)
    PlaylistPanel {
        id: playlistPanel
        player: root.player
        detached: false
        translucent: root.fullscreenOverlayActive
        visible: root.dockedPlaylistVisible
        width: Math.min(320, Math.max(230, root.width * 0.28))
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.bottom: controlBar.top
        z: 15

        onAddFilesRequested: {
            root.addToPlaylistDialog = true
            fileDialog.open()
        }
        onSavePlaylistRequested: savePlaylistDialog.open()
        onToggleDetachRequested: root.playlistDetached = true
        onCloseRequested: root.playlistOpen = false
    }

    // Play Controls: docked below video when windowed/audio; dark translucent overlay in fullscreen
    ControlBar {
        id: controlBar
        player: root.player
        overlayMode: root.fullscreenOverlayActive
        miniMode: root.miniMode
        playlistOpen: root.playlistOpen
        isFullscreen: root.isFullscreen
        z: 25

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom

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

    // Drag-and-drop media, folders, playlists, or external subtitle files onto the window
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
                    : "Drop files, folders, or .m3u to play  (hold Shift to append)"
                color: "#E8F0FF"
                font.pixelSize: 16
                font.weight: Font.Medium
            }
        }
    }

    // Global keyboard shortcuts (disabled while typing in playlist filter)
    Shortcut { sequence: "Space"; enabled: root.shortcutsEnabled; onActivated: root.player.togglePlayPause() }
    Shortcut { sequence: "F"; enabled: root.shortcutsEnabled; onActivated: root.toggleFullscreen() }
    Shortcut { sequence: "Escape"; enabled: root.isFullscreen && root.shortcutsEnabled; onActivated: root.exitFullscreen() }
    Shortcut { sequence: "Left"; enabled: root.shortcutsEnabled; onActivated: root.player.seekRelative(-5) }
    Shortcut { sequence: "Right"; enabled: root.shortcutsEnabled; onActivated: root.player.seekRelative(5) }
    Shortcut { sequence: "Shift+Left"; enabled: root.shortcutsEnabled; onActivated: root.player.seekRelative(-30) }
    Shortcut { sequence: "Shift+Right"; enabled: root.shortcutsEnabled; onActivated: root.player.seekRelative(30) }
    Shortcut { sequence: "Up"; enabled: root.shortcutsEnabled; onActivated: root.player.adjustVolume(5) }
    Shortcut { sequence: "Down"; enabled: root.shortcutsEnabled; onActivated: root.player.adjustVolume(-5) }
    Shortcut { sequence: "M"; enabled: root.shortcutsEnabled; onActivated: root.player.toggleMute() }
    Shortcut { sequence: "Shift+M"; enabled: root.shortcutsEnabled; onActivated: root.toggleMiniMode() }
    Shortcut { sequence: "G"; enabled: root.shortcutsEnabled; onActivated: root.player.cycleReplayGainMode() }
    Shortcut { sequence: "I"; enabled: root.shortcutsEnabled; onActivated: root.player.showMediaInfo() }
    Shortcut { sequence: "."; enabled: root.shortcutsEnabled; onActivated: root.player.frameStep() }
    Shortcut { sequence: ","; enabled: root.shortcutsEnabled; onActivated: root.player.frameBackStep() }
    Shortcut { sequence: "Shift+S"; enabled: root.shortcutsEnabled; onActivated: root.player.takeScreenshot() }
    Shortcut { sequence: "Shift+A"; enabled: root.shortcutsEnabled; onActivated: root.player.cycleAspectRatio() }
    Shortcut { sequence: "Shift+R"; enabled: root.shortcutsEnabled; onActivated: root.player.rotateVideo(90) }
    Shortcut { sequence: "Z"; enabled: root.shortcutsEnabled; onActivated: root.player.adjustSubDelay(-0.1) }
    Shortcut { sequence: "X"; enabled: root.shortcutsEnabled; onActivated: root.player.adjustSubDelay(0.1) }
    Shortcut { sequence: "Alt+Z"; enabled: root.shortcutsEnabled; onActivated: root.player.resetSubDelay() }
    Shortcut { sequence: "Alt+Up"; enabled: root.shortcutsEnabled; onActivated: root.player.adjustSubScale(0.1) }
    Shortcut { sequence: "Alt+Down"; enabled: root.shortcutsEnabled; onActivated: root.player.adjustSubScale(-0.1) }
    Shortcut { sequence: "Ctrl+Left"; enabled: root.shortcutsEnabled; onActivated: root.player.adjustAudioDelay(-0.05) }
    Shortcut { sequence: "Ctrl+Right"; enabled: root.shortcutsEnabled; onActivated: root.player.adjustAudioDelay(0.05) }
    Shortcut { sequence: "["; enabled: root.shortcutsEnabled; onActivated: root.player.stepSpeed(-1) }
    Shortcut { sequence: "]"; enabled: root.shortcutsEnabled; onActivated: root.player.stepSpeed(1) }
    Shortcut { sequence: "Backspace"; enabled: root.shortcutsEnabled; onActivated: root.player.resetSpeed() }
    Shortcut { sequence: "R"; enabled: root.shortcutsEnabled; onActivated: root.player.cycleLoopMode() }
    Shortcut { sequence: "S"; enabled: root.shortcutsEnabled; onActivated: root.player.toggleShuffle() }
    Shortcut { sequence: "A"; enabled: root.shortcutsEnabled; onActivated: root.player.cycleAudioTrack() }
    Shortcut { sequence: "V"; enabled: root.shortcutsEnabled; onActivated: root.player.cycleSubtitleTrack() }
    Shortcut { sequence: "PgUp"; enabled: root.shortcutsEnabled; onActivated: root.player.previousChapter() }
    Shortcut { sequence: "PgDown"; enabled: root.shortcutsEnabled; onActivated: root.player.nextChapter() }
    Shortcut { sequence: "L"; enabled: root.shortcutsEnabled; onActivated: root.playlistOpen = !root.playlistOpen }
    Shortcut { sequence: "N"; enabled: root.shortcutsEnabled; onActivated: root.player.next() }
    Shortcut { sequence: "P"; enabled: root.shortcutsEnabled; onActivated: root.player.previous() }
    Shortcut {
        sequence: "O"
        enabled: root.shortcutsEnabled
        onActivated: {
            root.addToPlaylistDialog = false
            fileDialog.open()
        }
    }
    Shortcut {
        sequence: "Shift+O"
        enabled: root.shortcutsEnabled
        onActivated: folderDialog.open()
    }
    Shortcut {
        sequence: "Ctrl+U"
        enabled: !root.modalOpen
        onActivated: openUrlDialog.open()
    }
    Shortcut {
        sequences: [StandardKey.Preferences, "Ctrl+,"]
        onActivated: {
            if (preferencesDialog.opened) {
                preferencesDialog.close()
            } else {
                preferencesDialog.open()
            }
        }
    }
    Shortcut {
        sequence: "?"
        enabled: !(root.activeFocusItem instanceof TextInput)
        onActivated: {
            if (shortcutsOverlay.opened) {
                shortcutsOverlay.close()
            } else {
                shortcutsOverlay.open()
            }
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
