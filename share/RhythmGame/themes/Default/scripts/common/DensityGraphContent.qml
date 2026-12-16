import QtQuick

Item {
    id: root

    // --- chart data ---
    required property var  histogramData   // [[normal], [scratch], [ln], [bss]]
    required property var  bpms            // array of { bpm, time: { timestamp } }
    required property real mainBpm
    required property real maxBpm
    required property real minBpm
    required property real length          // song length (same time unit as timestamps)
    required property bool gapsEnabled

    // --- orientation ---
    property bool vertical: false

    // --- visibility toggles ---
    property real notesOpacity: 1.0  // 0 hides the note-density histogram bars
    property real bpmOpacity:   1.0  // 0 hides the BPM overlay lines

    // --- background ---
    property real backgroundOpacity:    0.8
    required property real bpmConnectorOpacity

    property real positionRatio: -1
    property real positionLineOpacity: 1.0

    Item {
        id: inner

        width:  root.vertical ? root.height : root.width
        height: root.vertical ? root.width  : root.height

        transformOrigin: Item.TopLeft
        rotation: root.vertical ? -90 : 0
        transform: Translate { y: root.vertical ? inner.width : 0 }

        // Semi-transparent black background
        Rectangle {
            anchors.fill: parent
            color: "black"
            opacity: root.backgroundOpacity
            z: -2
        }

        Canvas {
            id: histogram

            anchors.fill: parent
            anchors.leftMargin: 1
            anchors.rightMargin: 1
            visible: root.notesOpacity > 0
            opacity: root.notesOpacity
            antialiasing: false
            smooth: false

            onPaint: {
                const ctx = getContext("2d");
                ctx.clearRect(0, 0, width, height);
                const data = root.histogramData;
                if (!data || width < 1 || height < 1)
                    return;

                // Stack from the bottom up: BSS, scratches, long notes, normal notes.
                const series = [data[3] || [], data[1] || [], data[2] || [], data[0] || []];
                const colors = ["#3BDC3B", "#FF4444", "#4444FF", "#CCCCCC"];
                const count = Math.max(series[0].length, series[1].length, series[2].length, series[3].length);
                const columns = Math.min(count, Math.floor(width));
                const gap = root.gapsEnabled && width > count * 2 ? 1 : 0;

                // Keep the tallest complete stack in each pixel so short bursts survive downsampling.
                const peaks = [];
                let maximum = 15;
                let start = 0;
                for (let col = 0; col < columns; ++col) {
                    const end = Math.floor((col + 1) * count / columns);
                    let peak = start;
                    let best = 0;
                    for (let i = start; i < end; ++i) {
                        const total = (series[0][i] || 0) + (series[1][i] || 0)
                                    + (series[2][i] || 0) + (series[3][i] || 0);
                        if (total > best) {
                            best = total;
                            peak = i;
                        }
                    }
                    maximum = Math.max(maximum, best);
                    peaks.push(peak);
                    start = end;
                }

                for (let col = 0; col < columns; ++col) {
                    const left = Math.round(col * (width + gap) / columns);
                    const right = Math.round((col + 1) * (width + gap) / columns) - gap;
                    let bottom = height;
                    let total = 0;
                    for (let layer = 0; layer < series.length; ++layer) {
                        const notes = series[layer][peaks[col]];
                        if (!notes)
                            continue;
                        total += notes;
                        const top = height - Math.ceil(height * total / maximum);
                        ctx.fillStyle = colors[layer];
                        ctx.fillRect(left, top, right - left, bottom - top);
                        bottom = top;
                    }
                }
            }

            onVisibleChanged: if (visible) requestPaint()
            Connections {
                target: root
                function onHistogramDataChanged() { histogram.requestPaint(); }
                function onGapsEnabledChanged() { histogram.requestPaint(); }
            }
        }

        Canvas {
            id: bpmCanvas

            anchors.fill: parent
            visible: root.bpmOpacity > 0
            opacity: root.bpmOpacity
            antialiasing: false

            onPaint: {
                const ctx = getContext("2d");
                ctx.clearRect(0, 0, width, height);
                const changes = root.bpms;
                const main = root.mainBpm;
                const minimum = root.minBpm;
                if (!changes || !changes.length || main <= 0) {
                    bpmConnectorCanvas.lines = [];
                    return;
                }

                const scale = width / Math.max(root.length, 1);
                const maxDisplayBpm = 2 * main;
                let start = 0;
                let level = -1;
                let color = "";
                const connectors = [];
                const count = changes.length;
                for (let i = 0; i < count; ++i) {
                    const change = changes[i];
                    const bpm = change.bpm;
                    const y = Math.round(1 + (height - 2) * (1 - Math.min(bpm, maxDisplayBpm) / maxDisplayBpm));
                    const nextColor = bpm === main ? "#00FF00" : bpm === minimum ? "#0000FF" : "#FFFF00";
                    if (y === level && nextColor === color)
                        continue;

                    const x = Math.round(change.time.timestamp * scale);
                    if (i > 0) {
                        ctx.fillStyle = color;
                        ctx.fillRect(start - 1, level - 1, x - start + 2, 2);
                        if (y !== level) {
                            const top = Math.min(y, level) + 1;
                            const bottom = Math.max(y, level) - 1;
                            const last = connectors[connectors.length - 1];
                            if (last && last.x === x) {
                                last.top = Math.min(last.top, top);
                                last.bottom = Math.max(last.bottom, bottom);
                            } else {
                                connectors.push({ x, top, bottom });
                            }
                        }
                    }
                    start = x;
                    color = nextColor;
                    level = y;
                }
                ctx.fillStyle = color;
                ctx.fillRect(start - 1, level - 1, width - start + 2, 2);

                bpmConnectorCanvas.lines = connectors;
            }

            onVisibleChanged: if (visible) requestPaint()
            Connections {
                target: root
                function onBpmsChanged() { bpmCanvas.requestPaint(); }
                function onMainBpmChanged() { bpmCanvas.requestPaint(); }
                function onMinBpmChanged() { bpmCanvas.requestPaint(); }
                function onLengthChanged() { bpmCanvas.requestPaint(); }
            }
        }

        // Composite the connectors once so overlapping transitions keep the same opacity.
        Canvas {
            id: bpmConnectorCanvas

            property var lines: []

            anchors.fill: parent
            visible: root.bpmOpacity > 0
            opacity: root.bpmOpacity * root.bpmConnectorOpacity
            antialiasing: false
            onLinesChanged: requestPaint()
            onVisibleChanged: if (visible) requestPaint()
            onPaint: {
                const ctx = getContext("2d");
                ctx.clearRect(0, 0, width, height);
                ctx.fillStyle = "#7F7F7F";
                for (const line of lines) {
                    if (line.bottom > line.top)
                        ctx.fillRect(line.x - 1, line.top, 2, line.bottom - line.top);
                }
            }
        }

        Rectangle {
            antialiasing: true
            color: "#FF0000"
            height: parent.height
            width: 1.5
            x: root.positionRatio * parent.width - width / 2
            visible: root.positionRatio >= 0 && root.positionLineOpacity > 0
            opacity: root.positionLineOpacity
            z: 1
        }
    }
}
