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

    BgaBitmapOutput {
        id: bitmap
        anchors.fill: parent
        visible: root.bitmapOnly
    }
    VideoOutput {
        id: movie
        anchors.fill: parent
        visible: !root.bitmapOnly
    }
}
