pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Shapes

Item {
    id: graph

    required property var history
    required property double maxGauge
    required property double songLength

    // Keep each triangulated stroke within the scene graph's 16-bit index range.
    readonly property int entriesPerPath: 1024

    function pointsForPath(index: int): var {
        const entries = graph.history;
        const count = entries.length;
        const start = index * graph.entriesPerPath;
        const end = start + graph.entriesPerPath;
        const duration = graph.songLength + 3E9;
        const maximum = graph.maxGauge;
        const first = entries[start];
        let y = 1 - first.gauge / maximum;
        const points = [Qt.point(first.offsetFromStart / duration, y)];

        // Include the next path's first point so the step at the boundary stays connected.
        for (let i = start + 1; i <= end && i < count; ++i) {
            const entry = entries[i];
            const x = entry.offsetFromStart / duration;
            points.push(Qt.point(x, y));
            y = 1 - entry.gauge / maximum;
            points.push(Qt.point(x, y));
        }
        if (end >= count)
            points.push(Qt.point(1, y));
        return points;
    }

    Repeater {
        model: graph.visible && graph.maxGauge > 0 ? Math.ceil(graph.history.length / graph.entriesPerPath) : 0

        Shape {
            id: section

            required property int index

            anchors.fill: parent

            ShapePath {
                fillColor: "transparent"
                joinStyle: ShapePath.MiterJoin
                miterLimit: 10
                scale: Qt.size(section.width, section.height)
                startX: line.start.x
                startY: line.start.y
                strokeColor: "red"
                strokeWidth: 4

                PathPolyline {
                    id: line

                    path: graph.pointsForPath(section.index)
                }
            }
        }
    }
}
