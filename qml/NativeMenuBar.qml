import QtQuick
import Qt.labs.platform as Platform
import Lekteur

Platform.MenuBar {
    id: menuBar
    required property PlayerEngine player
    required property AppSettings appSettings
    property bool isFullscreen: false
    property bool playlistOpen: false
    property bool playlistDetached: false
    property bool miniMode: false

    signal openFilesRequested()
    signal openFolderRequested()
    signal openUrlRequested()
    signal loadSubtitleRequested()
    signal savePlaylistRequested()
    signal toggleFullscreenRequested()
    signal togglePlaylistRequested()
    signal toggleDetachPlaylistRequested()
    signal toggleMiniModeRequested()
    signal openPreferencesRequested()
    signal openShortcutsRequested()

    Platform.Menu {
        title: qsTr("File")

        Platform.MenuItem {
            text: qsTr("Open Files…")
            shortcut: StandardKey.Open
            onTriggered: menuBar.openFilesRequested()
        }

        Platform.MenuItem {
            text: qsTr("Open Folder…")
            shortcut: "Shift+Ctrl+O"
            onTriggered: menuBar.openFolderRequested()
        }

        Platform.MenuItem {
            text: qsTr("Open Network URL…")
            shortcut: "Ctrl+U"
            onTriggered: menuBar.openUrlRequested()
        }

        Platform.Menu {
            id: recentMenu
            title: qsTr("Open Recent")
            enabled: menuBar.appSettings.recentFiles.length > 0

            Instantiator {
                model: menuBar.appSettings.recentFiles
                delegate: Platform.MenuItem {
                    required property string modelData
                    text: menuBar.appSettings.displayNameForPath(modelData)
                    onTriggered: menuBar.player.openLocalPaths([modelData])
                }
                onObjectAdded: function(index, item) { recentMenu.insertItem(index, item) }
                onObjectRemoved: function(index, item) { recentMenu.removeItem(item) }
            }

            Platform.MenuSeparator {}

            Platform.MenuItem {
                text: qsTr("Clear Recent")
                enabled: menuBar.appSettings.recentFiles.length > 0
                onTriggered: menuBar.appSettings.clearRecentFiles()
            }
        }

        Platform.MenuSeparator {}

        Platform.MenuItem {
            text: qsTr("Load External Subtitle…")
            enabled: menuBar.player.hasVideo
            onTriggered: menuBar.loadSubtitleRequested()
        }

        Platform.MenuItem {
            text: qsTr("Save Playlist…")
            enabled: menuBar.player.playlistModel.totalCount > 0
            onTriggered: menuBar.savePlaylistRequested()
        }

        Platform.MenuSeparator {}

        Platform.MenuItem {
            text: qsTr("Preferences…")
            role: Platform.MenuItem.PreferencesRole
            shortcut: StandardKey.Preferences
            onTriggered: menuBar.openPreferencesRequested()
        }

        Platform.MenuItem {
            text: qsTr("Quit Lekteur")
            role: Platform.MenuItem.QuitRole
            shortcut: StandardKey.Quit
            onTriggered: Qt.quit()
        }
    }

    Platform.Menu {
        title: qsTr("Playback")

        Platform.MenuItem {
            text: menuBar.player.paused ? qsTr("Play") : qsTr("Pause")
            enabled: menuBar.player.hasMedia
            onTriggered: menuBar.player.togglePlayPause()
        }

        Platform.MenuItem {
            text: qsTr("Stop")
            enabled: menuBar.player.hasMedia
            onTriggered: menuBar.player.stop()
        }

        Platform.MenuSeparator {}

        Platform.MenuItem {
            text: qsTr("Previous Track")
            enabled: menuBar.player.playlistModel.totalCount > 1
            onTriggered: menuBar.player.previous()
        }

        Platform.MenuItem {
            text: qsTr("Next Track")
            enabled: menuBar.player.playlistModel.totalCount > 1
            onTriggered: menuBar.player.next()
        }

        Platform.MenuSeparator {}

        Platform.MenuItem {
            text: qsTr("Next Frame")
            enabled: menuBar.player.hasVideo
            onTriggered: menuBar.player.frameStep()
        }

        Platform.MenuItem {
            text: qsTr("Previous Frame")
            enabled: menuBar.player.hasVideo
            onTriggered: menuBar.player.frameBackStep()
        }

        Platform.MenuItem {
            text: qsTr("Take Screenshot")
            enabled: menuBar.player.hasVideo
            onTriggered: menuBar.player.takeScreenshot()
        }

        Platform.MenuSeparator {}

        Platform.MenuItem {
            text: qsTr("Slower")
            enabled: menuBar.player.hasMedia
            onTriggered: menuBar.player.stepSpeed(-1)
        }

        Platform.MenuItem {
            text: qsTr("Faster")
            enabled: menuBar.player.hasMedia
            onTriggered: menuBar.player.stepSpeed(1)
        }

        Platform.MenuItem {
            text: qsTr("Reset Speed (1.0×)")
            enabled: menuBar.player.hasMedia && Math.abs(menuBar.player.speed - 1.0) > 0.01
            onTriggered: menuBar.player.resetSpeed()
        }

        Platform.MenuSeparator {}

        Platform.Menu {
            title: qsTr("Audio & Subtitle Sync")
            enabled: menuBar.player.hasMedia

            Platform.MenuItem { text: qsTr("Audio Delay +50 ms"); onTriggered: menuBar.player.adjustAudioDelay(0.05) }
            Platform.MenuItem { text: qsTr("Audio Delay -50 ms"); onTriggered: menuBar.player.adjustAudioDelay(-0.05) }
            Platform.MenuItem { text: qsTr("Reset Audio Delay"); onTriggered: menuBar.player.resetAudioDelay() }
            Platform.MenuSeparator {}
            Platform.MenuItem { text: qsTr("Subtitle Delay +100 ms"); enabled: menuBar.player.hasVideo; onTriggered: menuBar.player.adjustSubDelay(0.1) }
            Platform.MenuItem { text: qsTr("Subtitle Delay -100 ms"); enabled: menuBar.player.hasVideo; onTriggered: menuBar.player.adjustSubDelay(-0.1) }
            Platform.MenuItem { text: qsTr("Reset Subtitle Delay"); enabled: menuBar.player.hasVideo; onTriggered: menuBar.player.resetSubDelay() }
            Platform.MenuSeparator {}
            Platform.MenuItem { text: qsTr("Subtitle Size +10%"); enabled: menuBar.player.hasVideo; onTriggered: menuBar.player.adjustSubScale(0.1) }
            Platform.MenuItem { text: qsTr("Subtitle Size -10%"); enabled: menuBar.player.hasVideo; onTriggered: menuBar.player.adjustSubScale(-0.1) }
            Platform.MenuItem { text: qsTr("Reset Subtitle Size"); enabled: menuBar.player.hasVideo; onTriggered: menuBar.player.resetSubScale() }
        }

        Platform.MenuSeparator {}

        Platform.MenuItem {
            text: menuBar.player.loopMode === 1 ? qsTr("Loop: Track")
                : menuBar.player.loopMode === 2 ? qsTr("Loop: Playlist")
                : qsTr("Loop: Off")
            onTriggered: menuBar.player.cycleLoopMode()
        }

        Platform.MenuItem {
            text: menuBar.player.shuffleEnabled ? qsTr("Shuffle: On") : qsTr("Shuffle: Off")
            enabled: menuBar.player.playlistModel.totalCount > 1
            onTriggered: menuBar.player.toggleShuffle()
        }

        Platform.MenuItem {
            text: menuBar.player.replayGainMode === 1 ? qsTr("ReplayGain: Track")
                : menuBar.player.replayGainMode === 2 ? qsTr("ReplayGain: Album")
                : qsTr("ReplayGain: Off")
            onTriggered: menuBar.player.cycleReplayGainMode()
        }
    }

    Platform.Menu {
        title: qsTr("View")

        Platform.MenuItem {
            text: menuBar.isFullscreen ? qsTr("Exit Fullscreen") : qsTr("Enter Fullscreen")
            enabled: !menuBar.player.isAudioOnly
            onTriggered: menuBar.toggleFullscreenRequested()
        }

        Platform.MenuItem {
            text: qsTr("Cycle Aspect Ratio")
            enabled: menuBar.player.hasVideo
            onTriggered: menuBar.player.cycleAspectRatio()
        }

        Platform.MenuItem {
            text: qsTr("Rotate 90° Clockwise")
            enabled: menuBar.player.hasVideo
            onTriggered: menuBar.player.rotateVideo(90)
        }

        Platform.MenuSeparator {}

        Platform.MenuItem {
            text: menuBar.playlistOpen ? qsTr("Hide Playlist") : qsTr("Show Playlist")
            onTriggered: menuBar.togglePlaylistRequested()
        }

        Platform.MenuItem {
            text: menuBar.playlistDetached ? qsTr("Dock Playlist") : qsTr("Pop Out Playlist")
            onTriggered: menuBar.toggleDetachPlaylistRequested()
        }

        Platform.MenuItem {
            text: menuBar.miniMode ? qsTr("Expand Audio Player") : qsTr("Audio Mini-Player")
            enabled: menuBar.player.isAudioOnly
            onTriggered: menuBar.toggleMiniModeRequested()
        }

        Platform.MenuSeparator {}

        Platform.MenuItem {
            text: qsTr("Show Media Info")
            enabled: menuBar.player.hasMedia
            onTriggered: menuBar.player.showMediaInfo()
        }

        Platform.MenuItem {
            text: qsTr("Keyboard Shortcuts…")
            onTriggered: menuBar.openShortcutsRequested()
        }
    }
}
