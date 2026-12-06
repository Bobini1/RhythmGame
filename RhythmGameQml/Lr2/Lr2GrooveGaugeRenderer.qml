pragma ComponentBehavior: Bound
import QtQuick
import RhythmGameQml

Item {
    id: root

    property var dsts: []
    property var srcData
    property int skinTime: 0
    property var activeOptionsState: null
    property var activeOptions: []
    property var timers: ({ 0: 0 })
    property int timerFire: -2147483648
    property int sourceTimerFire: 0
    property var screenRoot
    property real scaleOverride: 1.0
    property bool mediaActive: true
    property color transColor: "black"
    property int trembleRoll: 0

    readonly property bool hasStaticTimelineState: timelineState.canUseStaticState
    readonly property var staticTimelineState: hasStaticTimelineState && timelineState.staticState.valid
        ? timelineState.staticState
        : null
    readonly property bool sourceAnimates: !!srcData
        && (srcData.cycle || 0) > 0
        && Math.max(1, srcData.div_x || 1) * Math.max(1, srcData.div_y || 1) > 4
    readonly property int spriteSkinTime: sourceAnimates ? skinTime : 0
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
    readonly property real segmentBaseX: (currentState?.x ?? 0) - (wholeBar ? Math.min(0, srcData.op1) : 0)
    readonly property real segmentBaseY: currentState ? currentState.y || 0 : 0
    readonly property bool popn: !!score && score.keymode === 9
    // Only explicit beatoraja gauge definitions use whole-bar coordinates.
    // Ordinary LR2 skins position 50 individual sprites with op1/op2.
    readonly property bool wholeBar: popn && !!srcData && srcData.op3 > 0
    readonly property bool jsonGauge: wholeBar && srcData.imageSetSources?.length > 0
    readonly property int segments: wholeBar ? Math.min(256, srcData.op3) : 50
    readonly property real segmentStepX: wholeBar
        ? (srcData.op1 ? srcData.op1 * 50 : (currentState?.w ?? 0)) / segments
        : (srcData?.op1 ?? 0)
    readonly property real segmentStepY: wholeBar ? 0 : (srcData?.op2 ?? 0)
    readonly property int animationType: wholeBar ? srcData.gaugeAnimationType : 0
    readonly property int animationRange: wholeBar ? Math.max(0, srcData.gaugeAnimationRange) : 0
    readonly property int animationCycle: wholeBar ? Math.max(0, srcData.gaugeAnimationCycle) : 0
    readonly property bool flickering: animationType === 3
    readonly property bool animateGauge: wholeBar && mediaActive && (flickering || animationRange > 0)
    readonly property real tipAlpha: flickering ? pulseAlpha(skinTime, animationCycle) : 0
    property int nextStep: 0
    property int animationStep: 0

    function pulseAlpha(time: int, cycle: int): real {
        if (cycle <= 2 || time < 0)
            return 0;
        const phase = time % cycle;
        return Math.min(1, Math.min(phase, cycle - 1 - phase) / (cycle / 2 - 1));
    }

    onSkinTimeChanged: {
        if (!animateGauge || flickering)
            return;
        if (skinTime < nextStep - animationCycle) {
            nextStep = 0;
            animationStep = 0;
        }
        if (skinTime <= nextStep)
            return;
        const count = animationRange + 1;
        if (animationType === 1)
            animationStep = (animationStep + animationRange) % count;
        else if (animationType === 2)
            animationStep = (animationStep + 1) % count;
        else
            animationStep = Math.floor(Math.random() * count);
        nextStep = skinTime + animationCycle;
    }

    readonly property int side: srcData && srcData.side > 0 ? srcData.side : 1
    readonly property var player: screenRoot
        ? (screenRoot.gameplayPlayer(side)
            || (screenRoot.gameplayLanePlayer ? screenRoot.gameplayLanePlayer(side) : null))
        : null
    readonly property var score: player ? player.score : null
    readonly property real gaugeValue: screenRoot && score ? screenRoot.gameplayGaugeValue(score) : 0
    readonly property int maximum: popn && !survivalGauge ? 120 : 100
    readonly property int borderSegment: popn ? Math.ceil(segments * (activeGaugeName === "AEASY" ? 65 : 85) / 120) : 40
    readonly property int hpSegments: Math.max(wholeBar && gaugeValue > 0 ? 1 : 0,
        Math.min(segments, Math.floor(gaugeValue * segments / maximum)))
    readonly property string activeGaugeName: screenRoot
        ? (side === 2 ? screenRoot.activeGaugeName2 : screenRoot.activeGaugeName1)
        : ""
    readonly property bool survivalGauge: screenRoot
        ? (side === 2 ? screenRoot.activeGaugeSurvival2 : screenRoot.activeGaugeSurvival1)
        : false
    readonly property int exGaugeFrameOffset: srcData
        && srcData.grooveGaugeEx
        && screenRoot
        && (side === 2 ? screenRoot.activeGaugeUsesExSprites2 : screenRoot.activeGaugeUsesExSprites1)
        ? 4
        : 0

    // JSON groups Normal/Hard together. CSV EX uses its second bank only
    // for EX Hard and Hazard. Course gauges use the corresponding survival art.
    readonly property int gaugeType: {
        switch (activeGaugeName) {
        case "AEASY": return 0;
        case "EASY": return 1;
        case "NORMAL": return 2;
        case "DAN":
        case "HARD": return 3;
        case "EXDAN":
        case "EXHARD": return 4;
        default: return 5;
        }
    }
    readonly property int nodeCount: {
        if (!wholeBar)
            return 0;
        if (jsonGauge)
            return srcData.imageSetSources.length;
        const banks = srcData.grooveGaugeEx ? 2 : 1;
        return banks * (flickering && (srcData.div_x * srcData.div_y) % (6 * banks) === 0 ? 6 : 4);
    }
    readonly property bool hasBrightSprite: nodeCount === 6 || nodeCount === 12 || nodeCount === 36
    readonly property int atlasOffset: {
        if (!wholeBar || jsonGauge || !sourceAnimates)
            return 0;
        const frames = Math.floor(srcData.div_x * srcData.div_y / nodeCount);
        const start = srcData.timer ? sourceTimerFire : 0;
        if (frames < 2 || !(start >= 0) || skinTime < start)
            return 0;
        return Math.floor(((skinTime - start) % srcData.cycle) * frames / srcData.cycle) * nodeCount;
    }

    function gaugeNodeIndex(index: int, overlay: bool): int {
        const below = !survivalGauge && index + 1 < borderSegment ? 1 : 0;
        const edge = index + 1 === hpSegments;
        const bright = overlay || (!flickering && edge);
        let state = 0;
        if (!bright && (index >= hpSegments ||
            (!flickering && index + 1 >= hpSegments - animationStep)))
            state = 2;
        if (nodeCount === 36)
            return 6 * gaugeType + (bright ? 4 : state) + below;
        const secondBank = nodeCount >= 8 && (jsonGauge
            ? gaugeType !== 2 && gaugeType !== 3 : gaugeType >= 4);
        if (bright && hasBrightSprite)
            return (nodeCount === 6 ? 4 : 8) + (secondBank ? 2 : 0) + below;
        return (secondBank ? 4 : 0) + state + below;
    }

    function segmentFrame(segmentIndex: var, filledSegments: var, survivalGauge: var) : var {
        let segmentNumber = segmentIndex + 1;
        let trembles = segmentNumber !== 1
            && segmentNumber < filledSegments
            && segmentNumber >= filledSegments - 2;
        if (!trembles) {
            if (survivalGauge || segmentNumber >= root.borderSegment) {
                return segmentNumber <= filledSegments ? 0 : 2;
            }
            return segmentNumber <= filledSegments ? 1 : 3;
        }

        // Only the two segments immediately below the fill boundary can
        // tremble. Keep every other delegate independent of trembleRoll so a
        // 16 ms timer tick does not dirty all 50 sprite materials.
        let trembleBoundary = filledSegments - root.trembleRoll;
        if (!survivalGauge) {
            if (segmentNumber < root.borderSegment) {
                return segmentNumber < trembleBoundary ? 1 : 3;
            }
            return segmentNumber < trembleBoundary ? 0 : 2;
        }
        return segmentNumber < trembleBoundary ? 0 : 2;
    }

    Timer {
        interval: 16
        repeat: true
        triggeredOnStart: true
        running: !root.wholeBar && root.mediaActive && !!root.currentState && !!root.srcData
        onTriggered: {
            // DXLib GetRand(2) returns an integer in the inclusive 0..2 range.
            root.trembleRoll = Math.floor(Math.random() * 3);
        }
    }

    component GaugeSegment: Lr2FastSprite {
        required property int index
        property bool overlay: false
        readonly property int nodeIndex: root.wholeBar ? root.gaugeNodeIndex(index, overlay) : 0
        srcData: root.jsonGauge ? root.srcData.imageSetSources[nodeIndex] : root.srcData
        stateData: root.currentState
        stateXOverride: root.segmentBaseX + index * root.segmentStepX
        stateWidthOverride: root.wholeBar ? root.segmentStepX : NaN
        stateYOverride: root.segmentBaseY + index * root.segmentStepY
        stateHeightOverride: root.wholeBar && root.srcData.op2 ? root.srcData.op2 * 50 : NaN
        asynchronousLoading: !!root.screenRoot && root.screenRoot.customizeMode === true
        skinTime: root.spriteSkinTime
        timers: root.timers
        scaleOverride: root.scaleOverride
        preloadTexture: true
        useAtlasShader: true
        frameOverride: root.wholeBar ? (root.jsonGauge ? 0 : root.atlasOffset + nodeIndex)
            : root.segmentFrame(index, root.hpSegments, root.survivalGauge) + root.exGaugeFrameOffset
    }

    Repeater {
        model: root.srcData ? root.segments : 0
        delegate: GaugeSegment {}
    }

    // With four or eight nodes beatoraja reuses the filled sprite as the
    // overlay. This still affects translucent artwork and destinations.
    Loader {
        active: root.flickering && root.hpSegments > 0
        opacity: root.tipAlpha
        sourceComponent: GaugeSegment {
            index: Math.max(0, root.hpSegments - 1)
            overlay: true
        }
    }
}
