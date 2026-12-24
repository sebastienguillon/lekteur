import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Popup {
    id: sheet
    anchors.centerIn: Overlay.overlay
    width: Math.min(680, parent ? parent.width - 40 : 680)
    modal: true
    focus: true
    padding: 20
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    Overlay.modal: Rectangle {
        color: Qt.rgba(0, 0, 0, 0.58)
    }

    background: Rectangle {
        radius: 12
        color: Qt.rgba(0.08, 0.10, 0.13, 0.96)
        border.color: Qt.rgba(1, 1, 1, 0.14)
        border.width: 1
    }

    component ShortcutRow: RowLayout {
        property string keys: ""
        property string desc: ""
        Layout.fillWidth: true
        spacing: 10

        Rectangle {
            radius: 5
            color: Qt.rgba(1, 1, 1, 0.08)
            border.color: Qt.rgba(1, 1, 1, 0.12)
            border.width: 1
            implicitWidth: Math.max(66, keyText.implicitWidth + 14)
            implicitHeight: 22

            Text {
                id: keyText
                anchors.centerIn: parent
                text: keys
                color: "#DCE6F8"
                font.pixelSize: 11
                font.family: Qt.platform.os === "osx" ? "Menlo" : (Qt.platform.os === "windows" ? "Consolas" : "Monospace")
            }
        }

        Text {
            text: desc
            color: "#B4BECE"
            font.pixelSize: 12
            elide: Text.ElideRight
            Layout.fillWidth: true
        }
    }

    component SectionHeading: Text {
        color: "#6EA3FF"
        font.pixelSize: 11
        font.weight: Font.DemiBold
        font.letterSpacing: 1
        Layout.topMargin: 4
    }

    contentItem: ColumnLayout {
        spacing: 12

        RowLayout {
            Layout.fillWidth: true

            Text {
                text: "Keyboard Shortcuts"
                color: "#F2F5FA"
                font.pixelSize: 16
                font.weight: Font.DemiBold
            }

            Item { Layout.fillWidth: true }

            Text {
                text: "Press ? or Esc to close"
                color: "#6E798B"
                font.pixelSize: 11
            }
        }

        Rectangle {
            Layout.fillWidth: true
            height: 1
            color: Qt.rgba(1, 1, 1, 0.08)
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 24
            Layout.alignment: Qt.AlignTop

            ColumnLayout {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignTop
                spacing: 6

                SectionHeading { text: "PLAYBACK & SEEKING" }
                ShortcutRow { keys: "Space"; desc: "Play / Pause" }
                ShortcutRow { keys: "← / →"; desc: "Seek -5s / +5s (Shift: ±30s)" }
                ShortcutRow { keys: ", / ."; desc: "Previous / Next frame" }
                ShortcutRow { keys: "[ / ]"; desc: "Slower / Faster (Backspace: 1.0×)" }
                ShortcutRow { keys: "PgUp / PgDn"; desc: "Previous / Next chapter" }
                ShortcutRow { keys: "N / P"; desc: "Next / Previous track" }
                ShortcutRow { keys: "R / S"; desc: "Cycle Loop / Toggle Shuffle" }
                ShortcutRow { keys: "↑ / ↓"; desc: "Volume ±5% (M: Mute)" }
                ShortcutRow { keys: "G"; desc: "Cycle ReplayGain" }
            }

            ColumnLayout {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignTop
                spacing: 6

                SectionHeading { text: "AUDIO, SUBTITLES & VIDEO" }
                ShortcutRow { keys: "A / V"; desc: "Cycle Audio / Subtitle track" }
                ShortcutRow { keys: "Z / X"; desc: "Subtitle delay -100ms / +100ms" }
                ShortcutRow { keys: "Alt+↑ / ↓"; desc: "Subtitle size +10% / -10%" }
                ShortcutRow { keys: "Ctrl+← / →"; desc: "Audio delay -50ms / +50ms" }
                ShortcutRow { keys: "Shift+A"; desc: "Cycle Aspect Ratio" }
                ShortcutRow { keys: "Shift+R"; desc: "Rotate video 90°" }
                ShortcutRow { keys: "Shift+S"; desc: "Take screenshot (PNG)" }
                ShortcutRow { keys: "F / I"; desc: "Fullscreen / Media Info OSD" }

                SectionHeading { text: "FILES & WINDOWS" }
                ShortcutRow { keys: "O / Shift+O"; desc: "Open Files / Open Folder" }
                ShortcutRow { keys: "Cmd/Ctrl+U"; desc: "Open Network Stream URL" }
                ShortcutRow { keys: "L / Shift+M"; desc: "Playlist / Audio Mini-Player" }
                ShortcutRow { keys: "Cmd/Ctrl+,"; desc: "Preferences" }
            }
        }
    }
}
