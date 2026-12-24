import QtQuick

// Resolution-independent monochrome vector icons drawn on a 16x16 coordinate grid.
// Avoids OS emoji font substitution (such as Windows Segoe UI Emoji blue keycaps)
// so transport and utility controls look crisp and identical on Windows, macOS, and Linux.
Canvas {
    id: icon
    property string name: ""
    property color color: "#E6EAF2"
    property string badge: ""

    implicitWidth: 16
    implicitHeight: 16
    antialiasing: true

    onNameChanged: requestPaint()
    onColorChanged: requestPaint()
    onBadgeChanged: requestPaint()
    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()

    onPaint: {
        var ctx = getContext("2d")
        ctx.reset()
        ctx.clearRect(0, 0, width, height)
        if (width <= 0 || height <= 0) {
            return
        }

        ctx.save()
        ctx.scale(width / 16.0, height / 16.0)
        ctx.fillStyle = color.toString()
        ctx.strokeStyle = color.toString()
        ctx.lineCap = "square"
        ctx.lineJoin = "miter"

        switch (name) {
        case "prev":
            ctx.fillRect(2.0, 3.0, 2.0, 10.0)
            ctx.beginPath()
            ctx.moveTo(13.5, 3.0)
            ctx.lineTo(5.0, 8.0)
            ctx.lineTo(13.5, 13.0)
            ctx.closePath()
            ctx.fill()
            break

        case "play":
            ctx.beginPath()
            ctx.moveTo(4.0, 2.5)
            ctx.lineTo(13.5, 8.0)
            ctx.lineTo(4.0, 13.5)
            ctx.closePath()
            ctx.fill()
            break

        case "pause":
            ctx.fillRect(3.0, 2.5, 3.5, 11.0)
            ctx.fillRect(9.5, 2.5, 3.5, 11.0)
            break

        case "stop":
            ctx.fillRect(3.5, 3.5, 9.0, 9.0)
            break

        case "next":
            ctx.beginPath()
            ctx.moveTo(2.5, 3.0)
            ctx.lineTo(11.0, 8.0)
            ctx.lineTo(2.5, 13.0)
            ctx.closePath()
            ctx.fill()
            ctx.fillRect(12.0, 3.0, 2.0, 10.0)
            break

        case "loop":
            ctx.lineWidth = 1.6
            // Top path -> right arrow
            ctx.beginPath()
            ctx.moveTo(2.5, 8.0)
            ctx.lineTo(2.5, 5.0)
            ctx.lineTo(12.8, 5.0)
            ctx.stroke()
            ctx.beginPath()
            ctx.moveTo(10.3, 2.6)
            ctx.lineTo(13.0, 5.0)
            ctx.lineTo(10.3, 7.4)
            ctx.stroke()
            // Bottom path -> left arrow
            ctx.beginPath()
            ctx.moveTo(13.5, 8.0)
            ctx.lineTo(13.5, 11.0)
            ctx.lineTo(3.2, 11.0)
            ctx.stroke()
            ctx.beginPath()
            ctx.moveTo(5.7, 8.6)
            ctx.lineTo(3.0, 11.0)
            ctx.lineTo(5.7, 13.4)
            ctx.stroke()
            break

        case "shuffle":
            ctx.lineWidth = 1.6
            // Top-left to bottom-right
            ctx.beginPath()
            ctx.moveTo(2.0, 4.5)
            ctx.lineTo(5.2, 4.5)
            ctx.lineTo(10.8, 11.5)
            ctx.lineTo(13.2, 11.5)
            ctx.stroke()
            ctx.beginPath()
            ctx.moveTo(11.2, 9.3)
            ctx.lineTo(13.5, 11.5)
            ctx.lineTo(11.2, 13.7)
            ctx.stroke()
            // Bottom-left to top-right (broken around crossing)
            ctx.beginPath()
            ctx.moveTo(2.0, 11.5)
            ctx.lineTo(5.2, 11.5)
            ctx.lineTo(6.9, 9.4)
            ctx.stroke()
            ctx.beginPath()
            ctx.moveTo(9.1, 6.6)
            ctx.lineTo(10.8, 4.5)
            ctx.lineTo(13.2, 4.5)
            ctx.stroke()
            ctx.beginPath()
            ctx.moveTo(11.2, 2.3)
            ctx.lineTo(13.5, 4.5)
            ctx.lineTo(11.2, 6.7)
            ctx.stroke()
            break

        case "volume":
            ctx.beginPath()
            ctx.moveTo(2.0, 6.0)
            ctx.lineTo(5.5, 6.0)
            ctx.lineTo(9.5, 2.5)
            ctx.lineTo(9.5, 13.5)
            ctx.lineTo(5.5, 10.0)
            ctx.lineTo(2.0, 10.0)
            ctx.closePath()
            ctx.fill()
            ctx.lineWidth = 1.5
            ctx.beginPath()
            ctx.arc(9.8, 8.0, 2.8, -0.75, 0.75, false)
            ctx.stroke()
            ctx.beginPath()
            ctx.arc(9.8, 8.0, 5.2, -0.82, 0.82, false)
            ctx.stroke()
            break

        case "volume-mute":
            ctx.beginPath()
            ctx.moveTo(2.0, 6.0)
            ctx.lineTo(5.5, 6.0)
            ctx.lineTo(9.5, 2.5)
            ctx.lineTo(9.5, 13.5)
            ctx.lineTo(5.5, 10.0)
            ctx.lineTo(2.0, 10.0)
            ctx.closePath()
            ctx.fill()
            ctx.lineWidth = 1.6
            ctx.beginPath()
            ctx.moveTo(11.4, 5.8)
            ctx.lineTo(14.8, 10.2)
            ctx.moveTo(14.8, 5.8)
            ctx.lineTo(11.4, 10.2)
            ctx.stroke()
            break

        case "fullscreen":
            ctx.lineWidth = 1.6
            ctx.beginPath()
            ctx.moveTo(2.5, 6.2); ctx.lineTo(2.5, 2.5); ctx.lineTo(6.2, 2.5)
            ctx.moveTo(9.8, 2.5); ctx.lineTo(13.5, 2.5); ctx.lineTo(13.5, 6.2)
            ctx.moveTo(13.5, 9.8); ctx.lineTo(13.5, 13.5); ctx.lineTo(9.8, 13.5)
            ctx.moveTo(6.2, 13.5); ctx.lineTo(2.5, 13.5); ctx.lineTo(2.5, 9.8)
            ctx.stroke()
            break

        case "exit-fullscreen":
            ctx.lineWidth = 1.6
            ctx.beginPath()
            ctx.moveTo(6.2, 2.5); ctx.lineTo(6.2, 6.2); ctx.lineTo(2.5, 6.2)
            ctx.moveTo(9.8, 2.5); ctx.lineTo(9.8, 6.2); ctx.lineTo(13.5, 6.2)
            ctx.moveTo(13.5, 9.8); ctx.lineTo(9.8, 9.8); ctx.lineTo(9.8, 13.5)
            ctx.moveTo(2.5, 9.8); ctx.lineTo(6.2, 9.8); ctx.lineTo(6.2, 13.5)
            ctx.stroke()
            break
        }

        ctx.restore()
    }

    // Optional compact corner badge (e.g. "1" or "A" on the Loop icon)
    Text {
        visible: icon.badge !== ""
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.rightMargin: -5
        anchors.bottomMargin: -4
        text: icon.badge
        color: icon.color
        font.pixelSize: 8
        font.weight: Font.Bold
    }
}
