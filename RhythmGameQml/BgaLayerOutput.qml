import QtQuick
import QtMultimedia
import RhythmGameQml

Item {
    id: root

    property alias fillMode: movie.fillMode
    property Bga bgaLayer
    readonly property bool bitmapOnly: bgaLayer?.bitmapOnly ?? false
    readonly property var videoSink: bitmapOnly ? bitmap.videoSink : movie.videoSink
    readonly property rect sourceRect: bitmapOnly
        ? Qt.rect(0, 0, bitmap.implicitWidth, bitmap.implicitHeight) : movie.sourceRect

    function ownsSink(sink): bool {
        return sink === bitmap.videoSink || sink === movie.videoSink;
    }

    function clearOutput(): void {
        bitmap.clearOutput();
        movie.clearOutput();
    }

    Item {
        anchors.fill: parent
        visible: root.bitmapOnly
        clip: root.fillMode === VideoOutput.PreserveAspectCrop

        BgaBitmapOutput {
            id: bitmap
            anchors.centerIn: parent
            anchors.alignWhenCentered: false
            readonly property real aspectScale: {
                if (!implicitWidth || !implicitHeight)
                    return 0;
                const sx = root.width / implicitWidth;
                const sy = root.height / implicitHeight;
                return root.fillMode === VideoOutput.PreserveAspectCrop ? Math.max(sx, sy) : Math.min(sx, sy);
            }
            width: root.fillMode === VideoOutput.Stretch ? root.width : implicitWidth * aspectScale
            height: root.fillMode === VideoOutput.Stretch ? root.height : implicitHeight * aspectScale
        }
    }
    VideoOutput {
        id: movie
        anchors.fill: parent
        visible: !root.bitmapOnly
    }
}
