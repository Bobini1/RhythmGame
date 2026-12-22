import QtQml
import QtQuick
import QtQuick.Layouts
import RhythmGameQml

Item {
    id: playfield
    clip: true

    required property var columnSizes
    property list<int> columns
    readonly property list<int> columnsReversedMapping: {
        let mapping = [];
        for (let i = 0; i < columns.length; i++) {
            mapping[columns[i]] = i;
        }
        return mapping;
    }
    required property real heightMultiplier
    required property real noteThickness
    required property real spacing
    required property var notes
    required property var columnStates
    required property string noteImage
    required property string mineImage
    required property Player player
    required property bool hideLnEnds
    required property real liftRatio
    readonly property bool flashing: Math.abs(player.position % 0.5) > 0.25

    width: notesRow.width

    SpriteSheet {
        id: noteSheet
        source: root.rootUrl + "images/" + playfield.noteImage
    }

    // All lanes share a clock, even when the cycle doesn't divide evenly
    // into whole milliseconds per frame.
    NumberAnimation {
        id: noteAnimation
        readonly property var metadata: noteSheet.animation
        readonly property real frames: Number(metadata.frames)
        readonly property real cycle: Number(metadata.cycle)
        readonly property bool animated: Number.isInteger(frames) && frames > 1
            && Number.isInteger(cycle) && cycle > 0 && cycle <= 2147483647
        property real progress: 0
        readonly property int frame: running ? Math.min(frames - 1, Math.floor(progress * frames)) : 0
        target: noteAnimation
        property: "progress"
        from: 0
        to: 1
        duration: animated ? cycle : 1
        loops: Animation.Infinite
        running: playfield.visible && animated
        onMetadataChanged: if (running) restart()
    }

    Row {
        id: notesRow

        spacing: playfield.spacing
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        transform: Translate {
            y: playfield.player.position * playfield.heightMultiplier
        }

        Repeater {
            id: noteColumnRepeater

            // take only the columns specified in the columns property
            model: playfield.notes
            height: notesRow.height

            delegate: NoteColumn {
                id: noteColumn

                required property int index
                required property var modelData

                noteKey: playfield.player.score.keymode === 9 ? String(index + 1) : color
                color: {
                    let idx = playfield.columns[index];
                    if (idx === 7 || idx === 15)
                        return "red";
                    else if (idx % 2 === 0)
                        return "white";
                    else
                        return "black";
                }
                height: notesRow.height
                heightMultiplier: playfield.heightMultiplier
                noteHeight: playfield.noteThickness
                notes: modelData
                columnState: playfield.columnStates[index]
                noteImage: playfield.noteImage
                noteFrame: noteAnimation.frame
                mineImage: playfield.mineImage
                hideLnEnds: playfield.hideLnEnds
                width: playfield.columnSizes[playfield.columns[index]]
                player: playfield.player
                flashing: playfield.flashing
                liftRatio: playfield.liftRatio
            }
        }
    }
}
