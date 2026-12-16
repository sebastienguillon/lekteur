import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Lekteur

Rectangle {
    id: panel
    required property PlayerEngine player
    property bool translucent: false

    signal addFilesRequested()
    signal closeRequested()

    color: translucent ? Qt.rgba(0.06, 0.07, 0.09, 0.84) : "#12151B"

    // Left hairline divider
    Rectangle {
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        width: 1
        color: translucent ? Qt.rgba(1, 1, 1, 0.12) : "#232833"
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // Header
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 42
            color: "transparent"

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 12
                anchors.rightMargin: 8
                spacing: 6

                Text {
                    text: "Playlist"
                    color: "#ECEFF4"
                    font.pixelSize: 13
                    font.weight: Font.DemiBold
                }

                Text {
                    text: "(" + panel.player.playlistModel.count + ")"
                    color: "#7E8899"
                    font.pixelSize: 12
                }

                Item { Layout.fillWidth: true }

                Button {
                    text: "+ Add"
                    implicitHeight: 26
                    focusPolicy: Qt.NoFocus
                    onClicked: panel.addFilesRequested()
                    background: Rectangle {
                        radius: 5
                        color: parent.hovered ? Qt.rgba(1, 1, 1, 0.12) : Qt.rgba(1, 1, 1, 0.06)
                    }
                    contentItem: Text {
                        text: parent.text
                        color: "#D8DEE9"
                        font.pixelSize: 11
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                        leftPadding: 6
                        rightPadding: 6
                    }
                }

                Button {
                    text: "Clear"
                    enabled: panel.player.playlistModel.count > 0
                    implicitHeight: 26
                    focusPolicy: Qt.NoFocus
                    onClicked: panel.player.clearPlaylist()
                    background: Rectangle {
                        radius: 5
                        color: parent.hovered ? Qt.rgba(1, 1, 1, 0.12) : "transparent"
                    }
                    contentItem: Text {
                        text: parent.text
                        color: parent.enabled ? "#A0AAB8" : "#4A5260"
                        font.pixelSize: 11
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                        leftPadding: 6
                        rightPadding: 6
                    }
                }

                Button {
                    text: "✕"
                    implicitWidth: 26
                    implicitHeight: 26
                    focusPolicy: Qt.NoFocus
                    onClicked: panel.closeRequested()
                    background: Rectangle {
                        radius: 5
                        color: parent.hovered ? Qt.rgba(1, 1, 1, 0.12) : "transparent"
                    }
                    contentItem: Text {
                        text: parent.text
                        color: "#9AA4B4"
                        font.pixelSize: 11
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                }
            }

            Rectangle {
                anchors.bottom: parent.bottom
                anchors.left: parent.left
                anchors.right: parent.right
                height: 1
                color: panel.translucent ? Qt.rgba(1, 1, 1, 0.10) : "#232833"
            }
        }

        // Virtualized list view
        ListView {
            id: listView
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: panel.player.playlistModel
            boundsBehavior: Flickable.StopAtBounds

            ScrollBar.vertical: ScrollBar {
                policy: ScrollBar.AsNeeded
            }

            delegate: Rectangle {
                id: rowItem
                required property int index
                required property string title
                required property bool isCurrent

                width: listView.width
                height: 36
                color: isCurrent ? Qt.rgba(0.31, 0.55, 1.0, 0.18)
                     : rowHover.hovered ? Qt.rgba(1, 1, 1, 0.06)
                     : "transparent"

                HoverHandler { id: rowHover }

                MouseArea {
                    anchors.fill: parent
                    onClicked: panel.player.playIndex(rowItem.index)
                }

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 12
                    anchors.rightMargin: 8
                    spacing: 8

                    Text {
                        text: rowItem.isCurrent ? "▶" : (rowItem.index + 1)
                        color: rowItem.isCurrent ? "#6EA3FF" : "#657082"
                        font.pixelSize: 11
                        Layout.preferredWidth: 20
                        horizontalAlignment: Text.AlignHCenter
                    }

                    Text {
                        text: rowItem.title
                        color: rowItem.isCurrent ? "#F4F7FC" : "#C8D0DC"
                        font.pixelSize: 12
                        font.weight: rowItem.isCurrent ? Font.Medium : Font.Normal
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }

                    Button {
                        visible: rowHover.hovered
                        text: "✕"
                        implicitWidth: 22
                        implicitHeight: 22
                        focusPolicy: Qt.NoFocus
                        onClicked: panel.player.removeIndex(rowItem.index)
                        background: Rectangle {
                            radius: 4
                            color: parent.hovered ? Qt.rgba(1, 0.35, 0.35, 0.25) : "transparent"
                        }
                        contentItem: Text {
                            text: parent.text
                            color: "#9AA4B4"
                            font.pixelSize: 10
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }
                    }
                }
            }

            Text {
                anchors.centerIn: parent
                visible: listView.count === 0
                text: "No tracks queued.\nDrop files anywhere or click + Add."
                color: "#687385"
                font.pixelSize: 12
                horizontalAlignment: Text.AlignHCenter
            }
        }
    }
}
