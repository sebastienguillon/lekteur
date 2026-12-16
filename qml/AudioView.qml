import QtQuick
import QtQuick.Layouts
import Lekteur

Rectangle {
    id: audioView
    required property PlayerEngine player
    readonly property alias artContainer: artBox

    gradient: Gradient {
        GradientStop { position: 0.0; color: "#151A24" }
        GradientStop { position: 1.0; color: "#0D0F14" }
    }

    ColumnLayout {
        anchors.centerIn: parent
        width: Math.min(parent.width - 48, 420)
        spacing: 18

        // Album art slot: when embedded cover art exists, Main.qml positions
        // the single VideoSurface over this box; otherwise a clean music emblem shows.
        Rectangle {
            id: artBox
            Layout.alignment: Qt.AlignHCenter
            Layout.preferredWidth: Math.min(240, Math.max(140, audioView.height * 0.45))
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
            spacing: 5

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
        }
    }
}
