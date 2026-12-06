pragma ComponentBehavior: Bound
import QtQuick
import RhythmGameQml

Item {
    id: root

    required property var track
    required property var host
    required property var dsts
    required property int timerFire
    required property real skinScale
    required property Lr2SkinElementActiveOptionsState options

    readonly property int frameIndex: {
        if (!timeline.hasState || !track.frames || timerFire < 0)
            return 0;
        const index = Math.max(0, Math.floor((host.renderSkinTime - timerFire) / track.interval));
        const count = track.frames.length;
        return index < count ? index : track.loop + (index - count) % (count - track.loop);
    }
    readonly property var frame: track.frames ? track.frames[frameIndex] : null
    readonly property rect area: frame ? frame.area : track.area
    readonly property rect placement: frame ? frame.position : Qt.rect(0, 0, 1, 1)
    readonly property real scaleX: timeline.stateW * skinScale / (frame ? track.canvas.width : 1)
    readonly property real scaleY: timeline.stateH * skinScale / (frame ? track.canvas.height : 1)

    Lr2TimelineState {
        id: timeline
        dsts: root.dsts
        activeOptionsState: root.options
        timerFire: root.timerFire
        skinTime: root.dsts.length > 1 || root.timerFire > 0 ? root.host.renderSkinTime : 0
        dstOffsetsEnabled: true
        dstOffsetLiftY: root.host.gameplayDstOffsetLiftY1
        dstOffsetLaneCoverY: root.host.gameplayDstOffsetLaneCoverY1
        dstOffsetHiddenY: root.host.gameplayDstOffsetHiddenY1
        dstOffsetHiddenA: root.host.gameplayDstOffsetHiddenA1
    }

    visible: timeline.hasState && area.width > 0 && area.height > 0
    x: timeline.stateX * skinScale + placement.x * scaleX
    y: timeline.stateY * skinScale + placement.y * scaleY
    width: placement.width * scaleX
    height: placement.height * scaleY
    opacity: timeline.stateA / 255 * (frame ? frame.alpha / 255 : 1)
    rotation: -(timeline.stateAngle + (frame ? frame.angle : 0))

    Image {
        id: atlas
        source: root.track.url
        visible: false
        smooth: false
    }
    ShaderEffect {
        anchors.fill: parent
        supportsAtlasTextures: true
        property var source: atlas
        property color tint: Qt.rgba(timeline.stateR / 255, timeline.stateG / 255, timeline.stateB / 255, 1)
        property color transColor: root.track.key
        property real blendMode: 1
        property real colorKeyEnabled: root.track.keyed ? 1 : 0
        property real tolerance: 0.001
        property real nearestMode: 1
        property size sourceSize: root.track.size
        property rect sourceRect: Qt.rect(root.area.x / sourceSize.width, root.area.y / sourceSize.height,
                                          root.area.width / sourceSize.width, root.area.height / sourceSize.height)
        fragmentShader: "qrc:/Lr2/Lr2SpriteAtlas.frag.qsb"
    }
}
