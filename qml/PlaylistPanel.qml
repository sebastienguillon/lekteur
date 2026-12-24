import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Lekteur

Rectangle {
    id: panel
    required property PlayerEngine player
    property bool translucent: false
    property bool detached: false

    signal addFilesRequested()
    signal savePlaylistRequested()
    signal toggleDetachRequested()
    signal closeRequested()

    color: translucent ? Qt.rgba(0.06, 0.07, 0.09, 0.84) : "#12151B"

    // Left hairline divider when docked
    Rectangle {
        visible: !panel.detached
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        width: 1
        color: panel.translucent ? Qt.rgba(1, 1, 1, 0.12) : "#232833"
    }

    component PanelBtn: Button {
        id: pbtn
        implicitHeight: 26
        padding: 0
        focusPolicy: Qt.NoFocus
        background: Rectangle {
            radius: 0
            color: pbtn.down ? "#323C4F"
                 : pbtn.hovered ? "#2C3445"
                 : "transparent"
            border.color: pbtn.hovered ? "#3A4458" : "transparent"
            border.width: 1
        }
        contentItem: Text {
            text: pbtn.text
            color: pbtn.enabled ? "#C2CAD8" : "#4A5260"
            font.pixelSize: 11
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            leftPadding: 6
            rightPadding: 6
        }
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
                spacing: 4

                Text {
                    text: "Playlist"
                    color: "#ECEFF4"
                    font.pixelSize: 13
                    font.weight: Font.DemiBold
                }

                Text {
                    text: panel.player.playlistModel.isFiltered
                        ? ("(" + panel.player.playlistModel.count + "/" + panel.player.playlistModel.totalCount + ")")
                        : ("(" + panel.player.playlistModel.totalCount + ")")
                    color: "#7E8899"
                    font.pixelSize: 12
                }

                Item { Layout.fillWidth: true }

                PanelBtn {
                    text: "+ Add"
                    ToolTip.visible: hovered
                    ToolTip.text: "Add files or playlists"
                    onClicked: panel.addFilesRequested()
                }

                PanelBtn {
                    text: "Save"
                    enabled: panel.player.playlistModel.totalCount > 0
                    ToolTip.visible: hovered
                    ToolTip.text: "Save playlist (.m3u8)"
                    onClicked: panel.savePlaylistRequested()
                }

                PanelBtn {
                    text: "Clear"
                    enabled: panel.player.playlistModel.totalCount > 0
                    onClicked: panel.player.clearPlaylist()
                }

                PanelBtn {
                    implicitWidth: 26
                    text: panel.detached ? "◧" : "⧉"
                    ToolTip.visible: hovered
                    ToolTip.text: panel.detached ? "Dock into main window" : "Pop out playlist window"
                    onClicked: panel.toggleDetachRequested()
                }

                PanelBtn {
                    implicitWidth: 26
                    text: "✕"
                    ToolTip.visible: hovered
                    ToolTip.text: "Close playlist (L)"
                    onClicked: panel.closeRequested()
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

        // Filter bar (shown when playlist has items)
        Rectangle {
            visible: panel.player.playlistModel.totalCount > 0
            Layout.fillWidth: true
            Layout.preferredHeight: 36
            color: "transparent"

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 10
                anchors.rightMargin: 10
                anchors.topMargin: 5
                anchors.bottomMargin: 5
                spacing: 4

                TextField {
                    id: filterField
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    placeholderText: "Filter tracks…"
                    placeholderTextColor: "#616B7D"
                    color: "#E4E9F2"
                    font.pixelSize: 12
                    text: panel.player.playlistModel.filterText
                    onTextChanged: panel.player.playlistModel.filterText = text
                    Keys.onEscapePressed: focus = false
                    leftPadding: 8
                    rightPadding: clearFilterBtn.visible ? 24 : 8
                    topPadding: 0
                    bottomPadding: 0
                    verticalAlignment: TextInput.AlignVCenter
                    background: Rectangle {
                        radius: 6
                        color: Qt.rgba(1, 1, 1, 0.06)
                        border.color: filterField.activeFocus ? Qt.rgba(0.31, 0.55, 1.0, 0.65) : Qt.rgba(1, 1, 1, 0.08)
                        border.width: 1
                    }

                    Button {
                        id: clearFilterBtn
                        visible: filterField.text.length > 0
                        anchors.right: parent.right
                        anchors.rightMargin: 4
                        anchors.verticalCenter: parent.verticalCenter
                        width: 18
                        height: 18
                        padding: 0
                        focusPolicy: Qt.NoFocus
                        text: "×"
                        onClicked: filterField.text = ""
                        background: Rectangle { color: "transparent" }
                        contentItem: Text {
                            text: parent.text
                            color: "#8E98A8"
                            font.pixelSize: 13
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }
                    }
                }
            }

            Rectangle {
                anchors.bottom: parent.bottom
                anchors.left: parent.left
                anchors.right: parent.right
                height: 1
                color: panel.translucent ? Qt.rgba(1, 1, 1, 0.08) : "#1E232D"
            }
        }

        // Virtualized list view with smooth drag-to-reorder
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            ListView {
                id: listView
                anchors.fill: parent
                clip: true
                model: panel.player.playlistModel
                boundsBehavior: Flickable.StopAtBounds

                property int dragFromIndex: -1
                property int dragTargetIndex: -1
                readonly property int rowHeight: 36

                ScrollBar.vertical: ScrollBar {
                    policy: ScrollBar.AsNeeded
                }

                delegate: Rectangle {
                    id: rowItem
                    required property int index
                    required property int sourceIndex
                    required property string title
                    required property bool isCurrent

                    readonly property bool isBeingDragged: listView.dragFromIndex === index

                    width: listView.width
                    height: listView.rowHeight
                    color: isBeingDragged ? Qt.rgba(0.31, 0.55, 1.0, 0.28)
                         : isCurrent ? Qt.rgba(0.31, 0.55, 1.0, 0.18)
                         : rowHover.hovered ? Qt.rgba(1, 1, 1, 0.06)
                         : "transparent"

                    HoverHandler { id: rowHover }

                    MouseArea {
                        id: rowMouse
                        anchors.fill: parent
                        preventStealing: draggingReorder

                        property real pressY: 0
                        property bool draggingReorder: false

                        onPressed: function(mouse) {
                            pressY = mouse.y
                            draggingReorder = false
                        }

                        onPositionChanged: function(mouse) {
                            if (panel.player.playlistModel.isFiltered || panel.player.playlistModel.totalCount <= 1) {
                                return
                            }
                            if (!draggingReorder && Math.abs(mouse.y - pressY) > 6) {
                                draggingReorder = true
                                listView.dragFromIndex = rowItem.index
                                listView.dragTargetIndex = rowItem.index
                            }
                            if (draggingReorder) {
                                var pt = mapToItem(listView.contentItem, 0, mouse.y)
                                var target = Math.floor(pt.y / listView.rowHeight)
                                target = Math.max(0, Math.min(listView.count - 1, target))
                                listView.dragTargetIndex = target
                            }
                        }

                        onReleased: {
                            if (draggingReorder) {
                                var from = listView.dragFromIndex
                                var to = listView.dragTargetIndex
                                draggingReorder = false
                                listView.dragFromIndex = -1
                                listView.dragTargetIndex = -1
                                if (from >= 0 && to >= 0 && from !== to) {
                                    panel.player.moveIndex(from, to)
                                }
                            } else {
                                panel.player.playIndex(rowItem.sourceIndex)
                            }
                        }

                        onCanceled: {
                            draggingReorder = false
                            listView.dragFromIndex = -1
                            listView.dragTargetIndex = -1
                        }
                    }

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 8
                        anchors.rightMargin: 8
                        spacing: 6

                        Text {
                            visible: !panel.player.playlistModel.isFiltered
                            text: "⋮⋮"
                            color: rowHover.hovered || rowItem.isBeingDragged ? "#7B879B" : "transparent"
                            font.pixelSize: 11
                            Layout.preferredWidth: 12
                            horizontalAlignment: Text.AlignHCenter
                        }

                        Text {
                            text: rowItem.isCurrent ? "▶" : (rowItem.sourceIndex + 1)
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
                            visible: rowHover.hovered && listView.dragFromIndex === -1
                            text: "✕"
                            implicitWidth: 22
                            implicitHeight: 22
                            focusPolicy: Qt.NoFocus
                            onClicked: panel.player.removeIndex(rowItem.sourceIndex)
                            background: Rectangle {
                                radius: 0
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

                    // Drop-target insertion bar during drag-to-reorder
                    Rectangle {
                        visible: listView.dragFromIndex !== -1
                            && listView.dragTargetIndex === rowItem.index
                            && listView.dragFromIndex !== rowItem.index
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.leftMargin: 8
                        anchors.rightMargin: 8
                        height: 2
                        radius: 1
                        color: "#4F8CFF"
                        y: listView.dragFromIndex < listView.dragTargetIndex ? (parent.height - 2) : 0
                    }
                }

                Text {
                    anchors.centerIn: parent
                    visible: listView.count === 0
                    text: panel.player.playlistModel.isFiltered
                        ? "No matching tracks."
                        : "No tracks queued.\nDrop files, folders, or .m3u playlists."
                    color: "#687385"
                    font.pixelSize: 12
                    horizontalAlignment: Text.AlignHCenter
                }
            }
        }
    }
}
