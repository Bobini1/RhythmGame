import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import RhythmGameQml
import QtQml.Models

GameplayPopup {
    id: popup

    required property var generalVars
    required property var themeVars
    property bool dp: false
    property bool fiveKeys: false
    panelTitle: qsTr("Play area")
    panelSubtitle: qsTr("Lane layout, covers, and note images.")

    model: ObjectModel {
        PopupSectionHeader {
            showTopLine: false
            text: qsTr("Position and lanes")
            description: qsTr("Placement, layering, and note lane appearance.")
        }
        NumberWithSlider {
            from: -15
            src: popup.generalVars
            prop: "offset"
            text: qsTr("Offset")
            to: 15
            decimals: 0
            enforceRange: false
        }
        NumberWithSlider {
            from: -10
            src: popup.themeVars
            prop: "playAreaZ"
            text: qsTr("Z-index")
            to: 10
        }
        BooleanOption {
            description: qsTr("Hide LN Ends")
            src: popup.themeVars
            prop: "hideLnEnds"
        }
        NumberWithSlider {
            from: -1
            src: popup.themeVars
            prop: "laneBrightness"
            text: qsTr("Lane Brightness")
            to: 1
        }
        NumberWithSlider {
            from: 0
            src: popup.themeVars
            prop: "thickness"
            text: qsTr("Note Thickness")
            to: 200
        }
        NumberWithSlider {
            from: 0
            src: popup.themeVars
            prop: "judgeLineThickness"
            text: qsTr("Judge Line Thickness")
            to: 200
        }
        ColorChoice {
            src: popup.themeVars
            description: qsTr("Judge Line Color")
            prop: "judgeLineColor"
        }
        PopupSectionHeader {
            text: qsTr("Covers and modifiers")
            description: root.screen === "k9" ? "" : qsTr("Lane cover, lift, hidden, and scratch behavior.")
        }
        Loader {
            width: ListView.view ? ListView.view.width : 414
            active: !popup.dp && root.screen !== "k9"
            sourceComponent: Component {
                BooleanOption {
                    src: popup.themeVars
                    description: qsTr("Flip Scratch Lane")
                    prop: "scratchOnRightSide"
                }
            }
        }
        Loader {
            width: ListView.view ? ListView.view.width : 414
            active: popup.fiveKeys
            sourceComponent: Component {
                BooleanOption {
                    src: popup.themeVars
                    description: qsTr("Enable 5 Keys Cover")
                    prop: "fiveKeysCoverEnabled"
                }
            }
        }
        BooleanOption {
            description: qsTr("Enable Lane Cover")
            src: popup.generalVars
            prop: "laneCoverOn"
        }
        NumberWithSlider {
            from: 0
            src: popup.generalVars
            prop: "laneCoverRatio"
            text: qsTr("Lane Cover Ratio")
            to: 1
        }
        BooleanOption {
            description: qsTr("Enable Lift")
            src: popup.generalVars
            prop: "liftOn"
        }
        NumberWithSlider {
            from: 0
            src: popup.generalVars
            prop: "liftRatio"
            text: qsTr("Lift Ratio")
            to: 1
        }
        BooleanOption {
            description: qsTr("Enable Hidden")
            src: popup.generalVars
            prop: "hiddenOn"
        }
        NumberWithSlider {
            from: 0
            src: popup.generalVars
            prop: "hiddenRatio"
            text: qsTr("Hidden Ratio")
            to: 1
        }
        PopupSectionHeader {
            text: qsTr("Images")
            description: qsTr("Theme assets used by notes, covers, and effects.")
        }
        Loader {
            active: popup.fiveKeys
            sourceComponent: Component {
                ImageSelection {
                    src: popup.themeVars
                    propertyId: "fiveKeysCover"
                    dirName: "5keyscover"
                    label: qsTr("5 Keys Cover")
                }
            }
        }
        ImageSelection {
            src: popup.themeVars
            propertyId: root.screen === "k9" ? "notes9" : "notes"
            label: qsTr("Notes")
        }
        ImageSelection {
            src: popup.themeVars
            propertyId: "lanecover"
            label: qsTr("Lane Cover")
        }
        ImageSelection {
            src: popup.themeVars
            propertyId: "liftcover"
            label: qsTr("Lift Cover")
        }
        ImageSelection {
            src: popup.themeVars
            propertyId: "mine"
            label: qsTr("Mine")
        }
        ImageSelection {
            src: popup.themeVars
            propertyId: "keybeam"
            label: qsTr("Key Beam")
        }
        NumberWithSlider {
            from: 0
            src: popup.themeVars
            prop: "keybeamSize"
            text: qsTr("Key Beam Size")
            to: 1
        }
        ImageSelection {
            src: popup.themeVars
            propertyId: "bomb"
            label: qsTr("Bomb")
        }
        ImageSelection {
            src: popup.themeVars
            propertyId: "glow"
            label: qsTr("Glow")
        }
    }
}
