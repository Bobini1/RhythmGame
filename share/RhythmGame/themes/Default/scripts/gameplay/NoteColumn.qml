pragma ValueTypeBehavior: Addressable
import QtQuick
import QtQuick.Layouts
import RhythmGameQml
import QtQuick.Controls


Item {
    id: column

    required property var columnState
    required property Player player
    required property string color
    required property string noteImage
    required property int noteFrame
    required property string mineImage
    required property var notes
    required property real heightMultiplier
    required property real noteHeight
    required property bool hideLnEnds
    required property real liftRatio
    required property bool flashing

    required property string noteKey
    readonly property string noteBase: root.iniImagesUrl + column.noteImage + "/"
    readonly property url lnBodyInactive: noteBase + "ln_body_inactive_" + noteKey
    readonly property url lnBodyActive: noteBase + "ln_body_active_" + noteKey
    readonly property url lnBodyFlashing: noteBase + "ln_body_flash_" + noteKey
    readonly property url normalNote: noteBase + (noteFrame ? "note_frame" + noteFrame + "_" : "note_") + noteKey
    readonly property url lnBegin: noteBase + "ln_start_" + noteKey
    readonly property url lnEnd: noteBase + "ln_end_" + noteKey
    readonly property url mine: `${root.iniImagesUrl}mine/${column.mineImage}/mine_${column.color}`;

    // Keep the selected sprites cached between notes.
    Image { visible: false; source: column.normalNote }
    Image { visible: false; source: column.lnBegin }
    Image { visible: false; source: column.lnEnd }
    Image { visible: false; source: column.mine }

    Item {
        id: flickable
        height: parent.height
        anchors {
            left: parent.left
            right: parent.right
            top: parent.top
            topMargin: height * (1 - column.liftRatio)
        }

        Repeater {
            id: repeater
            model: column.columnState

            delegate: Item {
                id: noteObj

                required property var display
                required property int index
                readonly property var hitData: display.hitData
                readonly property bool held: display.note.type === note.Type.LongNoteBegin && hitData && !display.otherEndHitData
                readonly property real nextPosition: column.notes[display.index+1]?.time?.position ?? Infinity
                visible: display.note.type === note.Type.LongNoteBegin || display.note.type === note.Type.LongNoteEnd || !hitData
                readonly property bool shouldShowStatic: display.note.type === note.Type.LongNoteBegin && (wasHeld || display.belowBottom) && nextPosition > column.player.position
                property bool wasHeld: display.note.type === note.Type.LongNoteBegin && hitData && (!display.otherEndHitData || display.otherEndHitData.points.judgement !== Judgement.LnEndSkip)

                anchors {
                    horizontalCenter: parent.horizontalCenter
                    bottom: parent.bottom
                    bottomMargin: (shouldShowStatic ? column.player.position : display.note.time.position) * column.heightMultiplier + flickable.height + noteImg.height
                }
                width: column.width
                z: -index

                Image {
                    id: noteImg
                    height: {
                        switch (noteObj.display.note.type) {
                            case note.Type.LongNoteBegin:
                            case note.Type.LongNoteEnd:
                                return column.noteHeight * 2;
                            default:
                                return column.noteHeight;
                        }
                    }
                    width: column.width

                    source: {
                        switch (noteObj.display.note.type) {
                            case note.Type.Normal:
                                return column.normalNote;
                            case note.Type.LongNoteBegin:
                                return column.lnBegin;
                            case note.Type.LongNoteEnd:
                                if (column.hideLnEnds) {
                                    return "";
                                }
                                return column.lnEnd;
                            case note.Type.Landmine:
                                return column.mine;
                            case note.Type.Invisible:
                                return "";
                            default:
                                console.info("Unknown note type: " + type);
                        }
                    }
                }

                Loader {
                    id: lnBodyLoader

                    active: noteObj.display.note.type === note.Type.LongNoteBegin

                    sourceComponent: Component {
                        Image {
                            id: lnImg

                            fillMode: Image.TileVertically
                            readonly property real bodyLength: (noteObj.nextPosition
                                - (noteObj.shouldShowStatic ? column.player.position : noteObj.display.note.time.position))
                                * column.heightMultiplier
                            height: Math.max(0, Math.abs(bodyLength) - noteImg.height)
                            source: {
                                if (!noteObj.held) {
                                    return column.lnBodyInactive;
                                }
                                return column.flashing ? column.lnBodyFlashing : column.lnBodyActive;
                            }
                            width: noteObj.width
                            y: bodyLength >= 0 ? -height : noteImg.height
                            z: -1
                        }
                    }
                }
            }
        }
    }
}
