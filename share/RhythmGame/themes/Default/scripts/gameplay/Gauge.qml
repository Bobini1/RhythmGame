import QtQml
import QtQuick
import QtQuick.Layouts
import RhythmGameQml

Item {
    id: gaugeRoot
    required property string gaugeImage
    required property var score
    readonly property bool pms: score.keymode === 9
    readonly property int segmentCount: pms ? 24 : 50
    readonly property string imageBase: root.iniImagesUrl + (pms ? "gauge9/" : "gauge/") + gaugeImage + "/"
    property int pulseTime: 0
    readonly property real edgeOpacity: Math.max(0, Math.min(pulseTime, 1499 - pulseTime)) / 749
    NumberAnimation on pulseTime {
        running: gaugeRoot.pms && gaugeRoot.visible
        loops: Animation.Infinite
        from: 0
        to: 1500
        duration: 1500
    }

    Repeater {
        model: gaugeRoot.score.gauges

        Item {
            id: gauge

            readonly property double value: modelData.gauge
            readonly property string gaugeName: modelData.name
            readonly property double threshold: modelData.threshold
            readonly property double gaugeMax: modelData.gaugeMax
            readonly property int filledSegments: Math.max(gaugeRoot.pms && value > 0 ? 1 : 0,
                Math.floor(value * gaugeRoot.segmentCount / gaugeMax))

            function segmentEdge(i: int): real {
                return i === gaugeRoot.segmentCount ? width : Math.round(i * width / gaugeRoot.segmentCount);
            }

            function getSource(index) {
                let above = gaugeRoot.pms
                    ? (index + 1) * gauge.gaugeMax >= gauge.threshold * gaugeRoot.segmentCount
                    : index >= gauge.threshold / 2;
                let img = gaugeRoot.imageBase;
                switch (gauge.gaugeName) {
                case "FC":
                    return img + "orange";
                case "EXHARDDAN":
                case "EXDAN":
                case "EXHARD":
                    return img + "yellow";
                case "DAN":
                case "HARD":
                    return img + "red";
                case "NORMAL":
                    return img + (above ? "red" : "blue");
                case "EASY":
                    return img + (above ? "red" : "green");
                case "AEASY":
                    return img + (above ? "red" : "purple");
                default:
                    return img + (above ? "red" : "purple");
                }
            }

            anchors.fill: parent
            visible: (index === gaugeRoot.score.gauges.length - 1) || (modelData.gauge > threshold || (gaugeMax === 120 && modelData.gauge === threshold))
            z: gaugeRoot.score.gauges.length - index - 1

            Timer {
                id: blinking
                property real random
                running: !gaugeRoot.pms
                repeat: true
                interval: 33
                onTriggered: {
                    random = Math.random();
                }
            }
            Row {
                z: 1
                anchors.fill: parent

                Repeater {
                    id: fullChunks
                    model: gaugeRoot.segmentCount

                    Image {
                        id: emptyChunk
                        // Round shared edges, so adjacent PMS segments cannot leave a pixel gap.
                        width: gaugeRoot.pms ? gauge.segmentEdge(index + 1) - gauge.segmentEdge(index)
                                             : parent.width / gaugeRoot.segmentCount
                        height: parent.height

                        source: gauge.getSource(index) + "_empty"

                        Image {
                            id: fullChunk
                            width: parent.width
                            height: parent.height
                            visible: {
                                let count = gauge.filledSegments
                                if (index >= count) {
                                    return false;
                                }
                                if (gaugeRoot.pms)
                                    return true;
                                if (index === count - 4) {
                                    return blinking.random > 0.25;
                                }
                                if (index === count - 3) {
                                    return blinking.random > 0.5
                                }
                                if (index === count - 2) {
                                    return blinking.random > 0.75;
                                }
                                return true;
                            }

                            source: gauge.getSource(index)
                        }
                    }

                }
            }
            Image {
                // Follow the Row's actual segment, including fractional widths.
                parent: gaugeRoot.pms && gauge.filledSegments > 0 && gauge.filledSegments <= fullChunks.count
                    ? fullChunks.itemAt(gauge.filledSegments - 1) : gauge
                anchors.fill: parent
                z: 2
                visible: parent !== gauge && parent !== null
                opacity: gaugeRoot.edgeOpacity
                source: visible ? gauge.getSource(gauge.filledSegments - 1) + "_bright" : ""
            }
        }
    }
}
