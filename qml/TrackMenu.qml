import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Popup {
    id: menu
    property string headerTitle: ""
    property var items: []
    property string footerActionText: ""
    property int menuWidth: 260

    signal itemSelected(var itemData)
    signal footerActionTriggered()

    width: menuWidth
    padding: 6
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    background: Rectangle {
        radius: 10
        color: Qt.rgba(0.07, 0.08, 0.11, 0.94)
        border.color: Qt.rgba(1, 1, 1, 0.14)
        border.width: 1
    }

    contentItem: ColumnLayout {
        spacing: 4

        Text {
            visible: menu.headerTitle !== ""
            text: menu.headerTitle
            color: "#8E98A8"
            font.pixelSize: 11
            font.weight: Font.DemiBold
            leftPadding: 8
            topPadding: 2
            bottomPadding: 2
            Layout.fillWidth: true
        }

        Rectangle {
            visible: menu.headerTitle !== ""
            Layout.fillWidth: true
            height: 1
            color: Qt.rgba(1, 1, 1, 0.08)
        }

        ListView {
            id: list
            Layout.fillWidth: true
            Layout.preferredHeight: Math.min(260, Math.max(32, contentHeight))
            clip: true
            model: menu.items
            boundsBehavior: Flickable.StopAtBounds

            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

            delegate: Rectangle {
                id: row
                required property var modelData
                readonly property bool isSelected: Boolean(modelData.selected)

                width: list.width
                height: 32
                radius: 6
                color: isSelected ? Qt.rgba(0.31, 0.55, 1.0, 0.22)
                     : rowHover.hovered ? Qt.rgba(1, 1, 1, 0.10)
                     : "transparent"

                HoverHandler { id: rowHover }

                MouseArea {
                    anchors.fill: parent
                    onClicked: {
                        menu.itemSelected(row.modelData)
                        menu.close()
                    }
                }

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 8
                    anchors.rightMargin: 8
                    spacing: 8

                    Text {
                        text: row.isSelected ? "✓" : ""
                        color: "#6EA3FF"
                        font.pixelSize: 12
                        font.weight: Font.Bold
                        Layout.preferredWidth: 14
                        horizontalAlignment: Text.AlignHCenter
                    }

                    Text {
                        text: row.modelData.label !== undefined ? String(row.modelData.label) : ""
                        color: row.isSelected ? "#F4F7FC" : "#D2D9E5"
                        font.pixelSize: 12
                        font.weight: row.isSelected ? Font.Medium : Font.Normal
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }

                    Text {
                        visible: row.modelData.detail !== undefined && String(row.modelData.detail) !== ""
                        text: row.modelData.detail !== undefined ? String(row.modelData.detail) : ""
                        color: "#7E8899"
                        font.pixelSize: 11
                        font.family: Qt.platform.os === "osx" ? "Menlo" : (Qt.platform.os === "windows" ? "Consolas" : "Monospace")
                    }
                }
            }
        }

        Rectangle {
            visible: menu.footerActionText !== ""
            Layout.fillWidth: true
            height: 1
            color: Qt.rgba(1, 1, 1, 0.08)
        }

        Rectangle {
            visible: menu.footerActionText !== ""
            Layout.fillWidth: true
            height: 32
            radius: 6
            color: footerHover.hovered ? Qt.rgba(1, 1, 1, 0.10) : "transparent"

            HoverHandler { id: footerHover }

            MouseArea {
                anchors.fill: parent
                onClicked: {
                    menu.close()
                    menu.footerActionTriggered()
                }
            }

            Text {
                anchors.verticalCenter: parent.verticalCenter
                anchors.left: parent.left
                anchors.leftMargin: 10
                text: menu.footerActionText
                color: "#8AB4FF"
                font.pixelSize: 12
                font.weight: Font.Medium
            }
        }
    }
}
