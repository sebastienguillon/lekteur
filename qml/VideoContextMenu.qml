import QtQuick
import QtQuick.Controls
import Lekteur

Menu {
    id: ctxMenu
    required property PlayerEngine player
    property bool isFullscreen: false
    property bool playlistOpen: false

    signal openFilesRequested()
    signal openFolderRequested()
    signal openUrlRequested()
    signal loadSubtitleRequested()
    signal toggleFullscreenRequested()
    signal togglePlaylistRequested()
    signal openPreferencesRequested()
    signal openShortcutsRequested()

    width: 236
    padding: 4

    background: Rectangle {
        implicitWidth: 236
        radius: 0
        color: Qt.rgba(0.08, 0.10, 0.13, 0.97)
        border.color: "#2C3444"
        border.width: 1
    }

    // Reusable high-contrast dark MenuItem used both as Menu.delegate (for submenu
    // headers) and for every explicit MenuItem child (Qt Quick does not apply Menu.delegate
    // to explicitly declared MenuItem children).
    component DarkMenuItem: MenuItem {
        id: item
        implicitWidth: 228
        implicitHeight: 30
        arrow: Text {
            x: parent.width - width - 10
            anchors.verticalCenter: parent.verticalCenter
            visible: item.subMenu !== null
            text: "▸"
            color: !item.enabled ? "#5A6578" : (item.highlighted ? "#FFFFFF" : "#9AA4B4")
            font.pixelSize: 11
        }
        indicator: Text {
            x: 10
            anchors.verticalCenter: parent.verticalCenter
            visible: item.checkable
            text: item.checked ? "✓" : ""
            color: !item.enabled ? "#5A6578" : (item.highlighted ? "#FFFFFF" : "#6EA3FF")
            font.pixelSize: 12
            font.weight: Font.Bold
        }
        contentItem: Text {
            leftPadding: item.checkable ? 28 : 12
            rightPadding: item.subMenu ? 22 : 12
            text: item.text
            color: !item.enabled ? "#657082" : (item.highlighted ? "#FFFFFF" : "#E6EAF2")
            font.pixelSize: 12
            elide: Text.ElideRight
            verticalAlignment: Text.AlignVCenter
        }
        background: Rectangle {
            radius: 0
            color: item.highlighted && item.enabled ? Qt.rgba(0.31, 0.55, 1.0, 0.30) : "transparent"
        }
    }

    delegate: Component { DarkMenuItem {} }

    component DarkSubMenu: Menu {
        width: 236
        padding: 4
        background: Rectangle {
            implicitWidth: 236
            radius: 0
            color: Qt.rgba(0.08, 0.10, 0.13, 0.97)
            border.color: "#2C3444"
            border.width: 1
        }
        delegate: Component { DarkMenuItem {} }
    }

    component DarkSep: MenuSeparator {
        padding: 4
        contentItem: Rectangle {
            implicitHeight: 1
            color: "#252C38"
        }
    }

    DarkMenuItem {
        text: ctxMenu.player.paused || !ctxMenu.player.hasMedia ? "Play" : "Pause"
        enabled: ctxMenu.player.hasMedia
        onTriggered: ctxMenu.player.togglePlayPause()
    }

    DarkMenuItem {
        text: "Stop"
        enabled: ctxMenu.player.hasMedia
        onTriggered: ctxMenu.player.stop()
    }

    DarkSep {}

    DarkMenuItem {
        text: "Open Files…"
        onTriggered: ctxMenu.openFilesRequested()
    }

    DarkMenuItem {
        text: "Open Folder…"
        onTriggered: ctxMenu.openFolderRequested()
    }

    DarkMenuItem {
        text: "Open Network URL…"
        onTriggered: ctxMenu.openUrlRequested()
    }

    DarkSep {}

    DarkSubMenu {
        id: audioSubMenu
        title: "Audio"
        enabled: ctxMenu.player.hasMedia

        DarkMenuItem {
            text: "Off (No Audio)"
            checkable: true
            checked: ctxMenu.player.currentAudioTrackId === 0
            onTriggered: ctxMenu.player.selectAudioTrack(0)
        }

        Instantiator {
            model: ctxMenu.player.audioTracks
            delegate: DarkMenuItem {
                required property var modelData
                text: modelData.label
                checkable: true
                checked: modelData.id === ctxMenu.player.currentAudioTrackId
                onTriggered: ctxMenu.player.selectAudioTrack(modelData.id)
            }
            onObjectAdded: function(index, obj) { audioSubMenu.insertItem(index + 1, obj) }
            onObjectRemoved: function(index, obj) { audioSubMenu.removeItem(obj) }
        }

        DarkSep {}
        DarkMenuItem { text: "Audio Delay +50 ms"; onTriggered: ctxMenu.player.adjustAudioDelay(0.05) }
        DarkMenuItem { text: "Audio Delay -50 ms"; onTriggered: ctxMenu.player.adjustAudioDelay(-0.05) }
        DarkMenuItem {
            text: "Reset Audio Delay"
            enabled: Math.abs(ctxMenu.player.audioDelay) > 0.005
            onTriggered: ctxMenu.player.resetAudioDelay()
        }
    }

    DarkSubMenu {
        id: subSubMenu
        title: "Subtitles"
        enabled: ctxMenu.player.hasVideo

        DarkMenuItem {
            text: "Off"
            checkable: true
            checked: ctxMenu.player.currentSubtitleTrackId === 0
            onTriggered: ctxMenu.player.selectSubtitleTrack(0)
        }

        Instantiator {
            model: ctxMenu.player.subtitleTracks
            delegate: DarkMenuItem {
                required property var modelData
                text: modelData.label
                checkable: true
                checked: modelData.id === ctxMenu.player.currentSubtitleTrackId
                onTriggered: ctxMenu.player.selectSubtitleTrack(modelData.id)
            }
            onObjectAdded: function(index, obj) { subSubMenu.insertItem(index + 1, obj) }
            onObjectRemoved: function(index, obj) { subSubMenu.removeItem(obj) }
        }

        DarkSep {}
        DarkMenuItem { text: "Load External Subtitle…"; onTriggered: ctxMenu.loadSubtitleRequested() }
        DarkSep {}
        DarkMenuItem { text: "Subtitle Delay +100 ms"; onTriggered: ctxMenu.player.adjustSubDelay(0.1) }
        DarkMenuItem { text: "Subtitle Delay -100 ms"; onTriggered: ctxMenu.player.adjustSubDelay(-0.1) }
        DarkMenuItem {
            text: "Reset Subtitle Delay"
            enabled: Math.abs(ctxMenu.player.subDelay) > 0.005
            onTriggered: ctxMenu.player.resetSubDelay()
        }
        DarkSep {}
        DarkMenuItem { text: "Increase Subtitle Size"; onTriggered: ctxMenu.player.adjustSubScale(0.1) }
        DarkMenuItem { text: "Decrease Subtitle Size"; onTriggered: ctxMenu.player.adjustSubScale(-0.1) }
        DarkMenuItem {
            text: "Reset Subtitle Size"
            enabled: Math.abs(ctxMenu.player.subScale - 1.0) > 0.01
            onTriggered: ctxMenu.player.resetSubScale()
        }
    }

    DarkSubMenu {
        id: videoSubMenu
        title: "Video"
        enabled: ctxMenu.player.hasVideo

        DarkMenuItem { text: "Aspect: Auto"; checkable: true; checked: ctxMenu.player.aspectRatio === "auto"; onTriggered: ctxMenu.player.setAspectRatio("auto") }
        DarkMenuItem { text: "Aspect: 16:9"; checkable: true; checked: ctxMenu.player.aspectRatio === "16:9"; onTriggered: ctxMenu.player.setAspectRatio("16:9") }
        DarkMenuItem { text: "Aspect: 4:3"; checkable: true; checked: ctxMenu.player.aspectRatio === "4:3"; onTriggered: ctxMenu.player.setAspectRatio("4:3") }
        DarkMenuItem { text: "Aspect: 2.35:1"; checkable: true; checked: ctxMenu.player.aspectRatio === "2.35:1"; onTriggered: ctxMenu.player.setAspectRatio("2.35:1") }
        DarkSep {}
        DarkMenuItem { text: "Rotate 90° Clockwise"; onTriggered: ctxMenu.player.rotateVideo(90) }
        DarkMenuItem {
            text: "Reset Rotation"
            enabled: ctxMenu.player.videoRotate !== 0
            onTriggered: ctxMenu.player.setVideoRotate(0)
        }
        DarkSep {}
        DarkMenuItem { text: "Next Frame (.)"; onTriggered: ctxMenu.player.frameStep() }
        DarkMenuItem { text: "Previous Frame (,)"; onTriggered: ctxMenu.player.frameBackStep() }
        DarkMenuItem { text: "Take Screenshot (Shift+S)"; onTriggered: ctxMenu.player.takeScreenshot() }
    }

    DarkSubMenu {
        id: chapterSubMenu
        title: "Chapters"
        enabled: ctxMenu.player.chapters.length > 0

        Instantiator {
            model: ctxMenu.player.chapters
            delegate: DarkMenuItem {
                required property var modelData
                text: modelData.title + " (" + ctxMenu.player.formatTime(modelData.time) + ")"
                checkable: true
                checked: modelData.index === ctxMenu.player.currentChapter
                onTriggered: ctxMenu.player.seekToChapter(modelData.index)
            }
            onObjectAdded: function(index, obj) { chapterSubMenu.insertItem(index, obj) }
            onObjectRemoved: function(index, obj) { chapterSubMenu.removeItem(obj) }
        }
    }

    DarkSep {}

    DarkMenuItem {
        text: ctxMenu.isFullscreen ? "Exit Fullscreen" : "Fullscreen"
        enabled: !ctxMenu.player.isAudioOnly
        onTriggered: ctxMenu.toggleFullscreenRequested()
    }

    DarkMenuItem {
        text: ctxMenu.playlistOpen ? "Hide Playlist" : "Show Playlist"
        onTriggered: ctxMenu.togglePlaylistRequested()
    }

    DarkMenuItem {
        text: "Media Info (I)"
        enabled: ctxMenu.player.hasMedia
        onTriggered: ctxMenu.player.showMediaInfo()
    }

    DarkSep {}

    DarkMenuItem {
        text: "Preferences…"
        onTriggered: ctxMenu.openPreferencesRequested()
    }

    DarkMenuItem {
        text: "Keyboard Shortcuts (?)"
        onTriggered: ctxMenu.openShortcutsRequested()
    }
}
