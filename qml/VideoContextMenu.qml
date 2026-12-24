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

    width: 230
    padding: 5

    background: Rectangle {
        implicitWidth: 230
        radius: 9
        color: Qt.rgba(0.08, 0.10, 0.13, 0.96)
        border.color: Qt.rgba(1, 1, 1, 0.14)
        border.width: 1
    }

    delegate: MenuItem {
        id: item
        implicitWidth: 220
        implicitHeight: 30
        arrow: Text {
            x: parent.width - width - 8
            anchors.verticalCenter: parent.verticalCenter
            visible: item.subMenu !== null
            text: "▸"
            color: "#8E98A8"
            font.pixelSize: 11
        }
        indicator: Text {
            x: 8
            anchors.verticalCenter: parent.verticalCenter
            visible: item.checkable
            text: item.checked ? "✓" : ""
            color: "#6EA3FF"
            font.pixelSize: 12
            font.weight: Font.Bold
        }
        contentItem: Text {
            leftPadding: item.checkable ? 24 : 10
            rightPadding: item.subMenu ? 20 : 10
            text: item.text
            color: !item.enabled ? "#566070" : (item.highlighted ? "#FFFFFF" : "#DCE2EC")
            font.pixelSize: 12
            elide: Text.ElideRight
            verticalAlignment: Text.AlignVCenter
        }
        background: Rectangle {
            radius: 5
            color: item.highlighted ? Qt.rgba(0.31, 0.55, 1.0, 0.28) : "transparent"
        }
    }

    component DarkSubMenu: Menu {
        padding: 5
        background: Rectangle {
            implicitWidth: 230
            radius: 9
            color: Qt.rgba(0.08, 0.10, 0.13, 0.96)
            border.color: Qt.rgba(1, 1, 1, 0.14)
            border.width: 1
        }
        delegate: MenuItem {
            id: subItem
            implicitWidth: 220
            implicitHeight: 30
            indicator: Text {
                x: 8
                anchors.verticalCenter: parent.verticalCenter
                visible: subItem.checkable
                text: subItem.checked ? "✓" : ""
                color: "#6EA3FF"
                font.pixelSize: 12
                font.weight: Font.Bold
            }
            contentItem: Text {
                leftPadding: subItem.checkable ? 24 : 10
                rightPadding: 10
                text: subItem.text
                color: !subItem.enabled ? "#566070" : (subItem.highlighted ? "#FFFFFF" : "#DCE2EC")
                font.pixelSize: 12
                elide: Text.ElideRight
                verticalAlignment: Text.AlignVCenter
            }
            background: Rectangle {
                radius: 5
                color: subItem.highlighted ? Qt.rgba(0.31, 0.55, 1.0, 0.28) : "transparent"
            }
        }
    }

    component DarkSep: MenuSeparator {
        padding: 4
        contentItem: Rectangle {
            implicitHeight: 1
            color: Qt.rgba(1, 1, 1, 0.10)
        }
    }

    MenuItem {
        text: ctxMenu.player.paused || !ctxMenu.player.hasMedia ? "Play" : "Pause"
        enabled: ctxMenu.player.hasMedia
        onTriggered: ctxMenu.player.togglePlayPause()
    }

    MenuItem {
        text: "Stop"
        enabled: ctxMenu.player.hasMedia
        onTriggered: ctxMenu.player.stop()
    }

    DarkSep {}

    MenuItem {
        text: "Open Files…"
        onTriggered: ctxMenu.openFilesRequested()
    }

    MenuItem {
        text: "Open Folder…"
        onTriggered: ctxMenu.openFolderRequested()
    }

    MenuItem {
        text: "Open Network URL…"
        onTriggered: ctxMenu.openUrlRequested()
    }

    DarkSep {}

    DarkSubMenu {
        id: audioSubMenu
        title: "Audio"
        enabled: ctxMenu.player.hasMedia

        MenuItem {
            text: "Off (No Audio)"
            checkable: true
            checked: ctxMenu.player.currentAudioTrackId === 0
            onTriggered: ctxMenu.player.selectAudioTrack(0)
        }

        Instantiator {
            model: ctxMenu.player.audioTracks
            delegate: MenuItem {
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
        MenuItem { text: "Audio Delay +50 ms"; onTriggered: ctxMenu.player.adjustAudioDelay(0.05) }
        MenuItem { text: "Audio Delay -50 ms"; onTriggered: ctxMenu.player.adjustAudioDelay(-0.05) }
        MenuItem {
            text: "Reset Audio Delay"
            enabled: Math.abs(ctxMenu.player.audioDelay) > 0.005
            onTriggered: ctxMenu.player.resetAudioDelay()
        }
    }

    DarkSubMenu {
        id: subSubMenu
        title: "Subtitles"
        enabled: ctxMenu.player.hasVideo

        MenuItem {
            text: "Off"
            checkable: true
            checked: ctxMenu.player.currentSubtitleTrackId === 0
            onTriggered: ctxMenu.player.selectSubtitleTrack(0)
        }

        Instantiator {
            model: ctxMenu.player.subtitleTracks
            delegate: MenuItem {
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
        MenuItem { text: "Load External Subtitle…"; onTriggered: ctxMenu.loadSubtitleRequested() }
        DarkSep {}
        MenuItem { text: "Subtitle Delay +100 ms"; onTriggered: ctxMenu.player.adjustSubDelay(0.1) }
        MenuItem { text: "Subtitle Delay -100 ms"; onTriggered: ctxMenu.player.adjustSubDelay(-0.1) }
        MenuItem {
            text: "Reset Subtitle Delay"
            enabled: Math.abs(ctxMenu.player.subDelay) > 0.005
            onTriggered: ctxMenu.player.resetSubDelay()
        }
        DarkSep {}
        MenuItem { text: "Increase Subtitle Size"; onTriggered: ctxMenu.player.adjustSubScale(0.1) }
        MenuItem { text: "Decrease Subtitle Size"; onTriggered: ctxMenu.player.adjustSubScale(-0.1) }
        MenuItem {
            text: "Reset Subtitle Size"
            enabled: Math.abs(ctxMenu.player.subScale - 1.0) > 0.01
            onTriggered: ctxMenu.player.resetSubScale()
        }
    }

    DarkSubMenu {
        id: videoSubMenu
        title: "Video"
        enabled: ctxMenu.player.hasVideo

        MenuItem { text: "Aspect: Auto"; checkable: true; checked: ctxMenu.player.aspectRatio === "auto"; onTriggered: ctxMenu.player.setAspectRatio("auto") }
        MenuItem { text: "Aspect: 16:9"; checkable: true; checked: ctxMenu.player.aspectRatio === "16:9"; onTriggered: ctxMenu.player.setAspectRatio("16:9") }
        MenuItem { text: "Aspect: 4:3"; checkable: true; checked: ctxMenu.player.aspectRatio === "4:3"; onTriggered: ctxMenu.player.setAspectRatio("4:3") }
        MenuItem { text: "Aspect: 2.35:1"; checkable: true; checked: ctxMenu.player.aspectRatio === "2.35:1"; onTriggered: ctxMenu.player.setAspectRatio("2.35:1") }
        DarkSep {}
        MenuItem { text: "Rotate 90° Clockwise"; onTriggered: ctxMenu.player.rotateVideo(90) }
        MenuItem {
            text: "Reset Rotation"
            enabled: ctxMenu.player.videoRotate !== 0
            onTriggered: ctxMenu.player.setVideoRotate(0)
        }
        DarkSep {}
        MenuItem { text: "Next Frame (.)"; onTriggered: ctxMenu.player.frameStep() }
        MenuItem { text: "Previous Frame (,)"; onTriggered: ctxMenu.player.frameBackStep() }
        MenuItem { text: "Take Screenshot (Shift+S)"; onTriggered: ctxMenu.player.takeScreenshot() }
    }

    DarkSubMenu {
        id: chapterSubMenu
        title: "Chapters"
        enabled: ctxMenu.player.chapters.length > 0

        Instantiator {
            model: ctxMenu.player.chapters
            delegate: MenuItem {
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

    MenuItem {
        text: ctxMenu.isFullscreen ? "Exit Fullscreen" : "Fullscreen"
        enabled: !ctxMenu.player.isAudioOnly
        onTriggered: ctxMenu.toggleFullscreenRequested()
    }

    MenuItem {
        text: ctxMenu.playlistOpen ? "Hide Playlist" : "Show Playlist"
        onTriggered: ctxMenu.togglePlaylistRequested()
    }

    MenuItem {
        text: "Media Info (I)"
        enabled: ctxMenu.player.hasMedia
        onTriggered: ctxMenu.player.showMediaInfo()
    }

    DarkSep {}

    MenuItem {
        text: "Preferences…"
        onTriggered: ctxMenu.openPreferencesRequested()
    }

    MenuItem {
        text: "Keyboard Shortcuts (?)"
        onTriggered: ctxMenu.openShortcutsRequested()
    }
}
