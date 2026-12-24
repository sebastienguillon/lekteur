import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import Lekteur

Popup {
    id: prefs
    required property AppSettings appSettings
    required property PlayerEngine player

    anchors.centerIn: Overlay.overlay
    width: Math.min(540, parent ? parent.width - 40 : 540)
    modal: true
    focus: true
    padding: 20
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    Overlay.modal: Rectangle {
        color: Qt.rgba(0, 0, 0, 0.58)
    }

    background: Rectangle {
        radius: 12
        color: "#151922"
        border.color: Qt.rgba(1, 1, 1, 0.14)
        border.width: 1
    }

    FolderDialog {
        id: screenshotFolderDialog
        title: "Choose Screenshot Folder"
        onAccepted: prefs.appSettings.setScreenshotDirectoryFromUrl(selectedFolder)
    }

    component ToggleSwitch: Switch {
        id: sw
        focusPolicy: Qt.NoFocus
        padding: 0
        implicitWidth: 40
        implicitHeight: 22
        contentItem: Item {}
        indicator: Rectangle {
            width: 40
            height: 22
            x: 0
            y: (parent.height - height) / 2
            radius: 11
            color: sw.checked ? "#4F8CFF" : "#2A3140"
            border.color: sw.checked ? "#6EA3FF" : Qt.rgba(1, 1, 1, 0.12)
            border.width: 1

            Rectangle {
                x: sw.checked ? parent.width - width - 3 : 3
                y: 3
                width: 16
                height: 16
                radius: 8
                color: "#FFFFFF"
                Behavior on x { NumberAnimation { duration: 120; easing.type: Easing.OutCubic } }
            }
        }
    }

    component SecondaryBtn: Button {
        id: sbtn
        implicitHeight: 28
        focusPolicy: Qt.NoFocus
        background: Rectangle {
            radius: 0
            color: sbtn.down ? "#323C4F"
                 : sbtn.hovered ? "#2C3445"
                 : "#1B202A"
            border.color: "#2A313E"
            border.width: 1
        }
        contentItem: Text {
            text: sbtn.text
            color: sbtn.enabled ? "#DCE3EE" : "#5A6373"
            font.pixelSize: 11
            leftPadding: 10
            rightPadding: 10
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
    }

    contentItem: ColumnLayout {
        spacing: 14

        RowLayout {
            Layout.fillWidth: true

            Text {
                text: "Preferences"
                color: "#F2F5FA"
                font.pixelSize: 16
                font.weight: Font.DemiBold
            }

            Item { Layout.fillWidth: true }

            Button {
                text: "✕"
                implicitWidth: 26
                implicitHeight: 26
                focusPolicy: Qt.NoFocus
                onClicked: prefs.close()
                background: Rectangle {
                    radius: 0
                    color: parent.hovered ? Qt.rgba(1, 1, 1, 0.12) : "transparent"
                }
                contentItem: Text {
                    text: parent.text
                    color: "#9AA4B4"
                    font.pixelSize: 12
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            height: 1
            color: Qt.rgba(1, 1, 1, 0.08)
        }

        // Resume playback toggle
        RowLayout {
            Layout.fillWidth: true
            spacing: 12

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2
                Text {
                    Layout.fillWidth: true
                    text: "Resume playback where left off"
                    color: "#E6EAF2"
                    font.pixelSize: 13
                }
                Text {
                    Layout.fillWidth: true
                    text: "Remembers position for files longer than 30 seconds"
                    color: "#7E8899"
                    font.pixelSize: 11
                }
            }

            ToggleSwitch {
                Layout.alignment: Qt.AlignVCenter
                checked: prefs.appSettings.resumeEnabled
                onToggled: prefs.appSettings.resumeEnabled = checked
            }
        }

        // Hardware decoding toggle
        RowLayout {
            Layout.fillWidth: true
            spacing: 12

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2
                Text {
                    Layout.fillWidth: true
                    text: "Hardware video decoding (auto-safe)"
                    color: "#E6EAF2"
                    font.pixelSize: 13
                }
                Text {
                    Layout.fillWidth: true
                    text: "Uses VideoToolbox, VA-API, NVDEC, or D3D11VA when available"
                    color: "#7E8899"
                    font.pixelSize: 11
                }
            }

            ToggleSwitch {
                Layout.alignment: Qt.AlignVCenter
                checked: prefs.appSettings.hwdecEnabled
                onToggled: prefs.appSettings.hwdecEnabled = checked
            }
        }

        // Click video to play/pause toggle
        RowLayout {
            Layout.fillWidth: true
            spacing: 12

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2
                Text {
                    Layout.fillWidth: true
                    text: "Click video to play / pause"
                    color: "#E6EAF2"
                    font.pixelSize: 13
                }
                Text {
                    Layout.fillWidth: true
                    text: "Single-click toggles playback; double-click still toggles fullscreen"
                    color: "#7E8899"
                    font.pixelSize: 11
                }
            }

            ToggleSwitch {
                Layout.alignment: Qt.AlignVCenter
                checked: prefs.appSettings.clickVideoToTogglePlay
                onToggled: prefs.appSettings.clickVideoToTogglePlay = checked
            }
        }

        // Preferred audio & subtitle languages
        GridLayout {
            Layout.fillWidth: true
            columns: 2
            columnSpacing: 12
            rowSpacing: 8

            Text {
                text: "Preferred Audio Languages"
                color: "#C8D0DC"
                font.pixelSize: 12
            }

            TextField {
                Layout.fillWidth: true
                implicitHeight: 32
                text: prefs.appSettings.preferredAudioLang
                placeholderText: "e.g. eng,en,fre,fr"
                placeholderTextColor: "#5E687B"
                color: "#ECEFF4"
                font.pixelSize: 12
                selectByMouse: true
                leftPadding: 8
                rightPadding: 8
                onEditingFinished: prefs.appSettings.preferredAudioLang = text
                background: Rectangle {
                    radius: 6
                    color: "#0E1117"
                    border.color: parent.activeFocus ? "#4F8CFF" : Qt.rgba(1, 1, 1, 0.12)
                    border.width: 1
                }
            }

            Text {
                text: "Preferred Subtitle Languages"
                color: "#C8D0DC"
                font.pixelSize: 12
            }

            TextField {
                Layout.fillWidth: true
                implicitHeight: 32
                text: prefs.appSettings.preferredSubLang
                placeholderText: "e.g. eng,en"
                placeholderTextColor: "#5E687B"
                color: "#ECEFF4"
                font.pixelSize: 12
                selectByMouse: true
                leftPadding: 8
                rightPadding: 8
                onEditingFinished: prefs.appSettings.preferredSubLang = text
                background: Rectangle {
                    radius: 6
                    color: "#0E1117"
                    border.color: parent.activeFocus ? "#4F8CFF" : Qt.rgba(1, 1, 1, 0.12)
                    border.width: 1
                }
            }
        }

        // Screenshot directory
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 5

            Text {
                text: "Screenshot Folder"
                color: "#C8D0DC"
                font.pixelSize: 12
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: 30
                    radius: 6
                    color: "#0E1117"
                    border.color: Qt.rgba(1, 1, 1, 0.10)
                    border.width: 1

                    Text {
                        anchors.fill: parent
                        anchors.leftMargin: 8
                        anchors.rightMargin: 8
                        verticalAlignment: Text.AlignVCenter
                        text: prefs.appSettings.screenshotDirectory
                        color: "#A7B2C4"
                        font.pixelSize: 11
                        elide: Text.ElideMiddle
                    }
                }

                SecondaryBtn {
                    text: "Choose…"
                    onClicked: screenshotFolderDialog.open()
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            height: 1
            color: Qt.rgba(1, 1, 1, 0.08)
        }

        // History maintenance & About footer
        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            SecondaryBtn {
                text: "Clear Recent Files"
                enabled: prefs.appSettings.recentFiles.length > 0
                onClicked: prefs.appSettings.clearRecentFiles()
            }

            SecondaryBtn {
                text: "Clear Resume History"
                onClicked: prefs.appSettings.clearResumeHistory()
            }

            Item { Layout.fillWidth: true }

            Text {
                text: "Lekteur " + prefs.appSettings.appVersion + "  •  GPLv3"
                color: "#6C7789"
                font.pixelSize: 11
            }
        }
    }
}
