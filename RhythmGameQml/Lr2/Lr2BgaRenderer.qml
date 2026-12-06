pragma ComponentBehavior: Bound
import QtMultimedia
import QtQuick
import RhythmGameQml
import "Lr2SkinUtils.js" as Lr2SkinUtils

Item {
    id: root

    property var dsts: []
    property int skinTime: 0
    property var activeOptionsState: null
    property var activeOptions: []
    property var timers: ({ 0: 0 })
    property int timerFire: -2147483648
    property var srcData: null
    property var chart
    property real scaleOverride: 1.0
    property bool mediaActive: true
    property bool poorVisible: false

    readonly property alias baseSink: videoBase.videoSink
    readonly property alias layerSink: videoLayer.videoSink
    readonly property alias layer2Sink: videoLayer2.videoSink
    readonly property alias poorSink: videoPoor.videoSink
    readonly property bool hasStaticTimelineState: timelineState.canUseStaticState
    readonly property var staticTimelineState: hasStaticTimelineState && timelineState.staticState.valid
        ? timelineState.staticState
        : null
    readonly property var timelineTimers: timelineState.usesDynamicTimer ? timers : null
    property Lr2TimelineState timelineState: Lr2TimelineState {
        enabled: !root.hasStaticTimelineState
        dsts: root.dsts
        skinTime: root.skinTime
        timers: root.timelineTimers
        timerFire: root.timerFire
        activeOptionsState: root.activeOptionsState
        activeOptions: root.activeOptions
    }
    readonly property var currentState: staticTimelineState
        || (timelineState.hasState ? timelineState.state : null)
    readonly property var anchor: Lr2SkinUtils.centerAnchor(currentState ? currentState.center : 0)
    readonly property var bgaContainer: chart && chart.bga ? chart.bga : null
    readonly property bool hasRenderableState: currentState !== null
        && currentState !== undefined
        && currentState.a > 0
        && Math.abs(currentState.w || 0) > 0
        && Math.abs(currentState.h || 0) > 0
    readonly property bool drawBaseLayer: !sourceFlag("noBase")
    readonly property bool drawAdditionalLayers: !sourceFlag("noLayer")
    readonly property bool drawPoorLayer: !sourceFlag("noPoor")
    readonly property real sourceW: Math.max(videoBase.sourceRect.width,
                                             videoLayer.sourceRect.width,
                                             videoLayer2.sourceRect.width,
                                             videoPoor.sourceRect.width,
                                             256)
    readonly property real sourceH: Math.max(videoBase.sourceRect.height,
                                             videoLayer.sourceRect.height,
                                             videoLayer2.sourceRect.height,
                                             videoPoor.sourceRect.height,
                                             256)
    readonly property bool attachOutputs: mediaActive && hasRenderableState
        && !!chart && chart.status !== ChartRunner.Finished

    function sourceFlag(name: string) : bool {
        if (!srcData) {
            return false;
        }
        let value = srcData[name];
        return value !== undefined && value !== null && Number(value) !== 0;
    }

    function bgaLayer(container: var, index: var) : var {
        if (!container || !container.layers || container.layers.length <= index) {
            return null;
        }
        return container.layers[index];
    }

    component LayerOutput: BgaLayerOutput {
        required property bool requested
        property Bga attachedLayer: null
        property var attachedSink: null
        readonly property Bga targetLayer: root.attachOutputs && requested ? bgaLayer : null

        function detach(): void {
            if (attachedLayer && attachedSink)
                attachedLayer.removeVideoSink(attachedSink);
            attachedLayer = null;
            attachedSink = null;
            clearOutput();
        }

        function syncOutput(): void {
            if (targetLayer === attachedLayer && videoSink === attachedSink)
                return;
            detach();
            if (targetLayer && videoSink) {
                attachedLayer = targetLayer;
                attachedSink = videoSink;
                attachedLayer.addVideoSink(attachedSink);
            }
        }

        onTargetLayerChanged: Qt.callLater(syncOutput)
        onVideoSinkChanged: Qt.callLater(syncOutput)
        Component.onCompleted: Qt.callLater(syncOutput)
        Component.onDestruction: detach()
    }

    Item {
        id: bga

        readonly property real dstW: root.currentState ? root.currentState.w * root.scaleOverride : 0
        readonly property real dstH: root.currentState ? root.currentState.h * root.scaleOverride : 0
        readonly property real sizeRatioX: Math.min(1.0, root.sourceW / 256.0)
        readonly property real sizeRatioY: Math.min(1.0, root.sourceH / 256.0)

        x: root.currentState ? (root.currentState.x * root.scaleOverride) + (dstW - width) * 0.5 : 0
        y: root.currentState ? root.currentState.y * root.scaleOverride : 0
        width: dstW * sizeRatioX
        height: dstH * sizeRatioY
        visible: root.mediaActive && root.hasRenderableState
        opacity: root.currentState ? root.currentState.a / 255.0 : 0

        transform: Rotation {
            origin.x: bga.width * root.anchor.x
            origin.y: bga.height * root.anchor.y
            angle: root.currentState ? root.currentState.angle : 0
        }

        LayerOutput {
            id: videoBase
            fillMode: VideoOutput.Stretch
            bgaLayer: root.bgaLayer(root.bgaContainer, 0)

            anchors.fill: parent
            requested: root.drawBaseLayer
            visible: requested
        }

        LayerOutput {
            id: videoLayer
            fillMode: VideoOutput.Stretch
            bgaLayer: root.bgaLayer(root.bgaContainer, 1)

            anchors.fill: parent
            requested: root.drawAdditionalLayers
            visible: requested
            z: 1
        }

        LayerOutput {
            id: videoLayer2
            fillMode: VideoOutput.Stretch
            bgaLayer: root.bgaLayer(root.bgaContainer, 2)

            anchors.fill: parent
            requested: root.drawAdditionalLayers
            visible: requested
            z: 2
        }

        ColorChanger {
            anchors.fill: videoLayer
            from: "black"
            to: "transparent"
            visible: videoLayer.visible
            z: 1

            source: ShaderEffectSource {
                hideSource: true
                sourceItem: videoLayer
            }
        }

        ColorChanger {
            anchors.fill: videoLayer2
            from: "black"
            to: "transparent"
            visible: videoLayer2.visible
            z: 2

            source: ShaderEffectSource {
                hideSource: true
                sourceItem: videoLayer2
            }
        }

        LayerOutput {
            id: videoPoor
            fillMode: VideoOutput.Stretch
            bgaLayer: root.bgaLayer(root.bgaContainer, 3)

            anchors.fill: parent
            requested: root.drawPoorLayer
            visible: requested && root.poorVisible
            z: 3
        }
    }
}

