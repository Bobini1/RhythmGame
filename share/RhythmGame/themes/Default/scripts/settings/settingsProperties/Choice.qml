pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../../common/helpers.js" as Helpers

SettingField {
    id: choice

    // for global vars only
    property bool assignIndex: false
    property var choices: (definition.choices ?? []).map(option => option.value)
    property var displayStrings: definition.choices
        ? definition.choices.map(option => Helpers.settingLabel(option.name))
        : choices
    property var fontForIndex: null
    readonly property bool hasPerItemFonts: typeof fontForIndex === "function"

    Component {
        id: fontAwareDelegate

        ItemDelegate {
            required property var model
            required property int index

            width: ListView.view.width
            text: model[choiceComboBox.textRole]
            font: choice.fontForIndex(index)
            palette.text: choiceComboBox.palette.text
            palette.highlightedText: choiceComboBox.palette.highlightedText
            highlighted: choiceComboBox.highlightedIndex === index
            hoverEnabled: choiceComboBox.hoverEnabled
        }
    }

    ComboBox {
        id: choiceComboBox
        model: choice.displayStrings
        Binding on font.family {
            when: !choice.hasPerItemFonts && choice.settingLabel.useCjkFont(choice.name + choiceComboBox.displayText)
            value: "Noto Sans CJK JP"
        }
        Layout.fillWidth: true
        Layout.preferredWidth: 460
        Layout.minimumWidth: 220

        Binding {
            target: choiceComboBox
            property: "delegate"
            value: fontAwareDelegate
            when: choice.hasPerItemFonts
        }

        Binding {
            target: choiceComboBox
            property: "font"
            value: choice.hasPerItemFonts && choiceComboBox.currentIndex >= 0
                ? choice.fontForIndex(choiceComboBox.currentIndex)
                : Application.font
            when: choice.hasPerItemFonts && choiceComboBox.currentIndex >= 0
        }

        Binding {
            delayed: true
            choiceComboBox.currentIndex: Helpers.getIndex(
                choice.assignIndex ? Object.keys(choice.choices) : choice.choices,
                choice.destination[choice.id_],
                choiceComboBox.currentIndex) || 0;
        }
        onModelChanged: {
            choiceComboBox.currentIndex = Helpers.getIndex(
                choice.assignIndex ? Object.keys(choice.choices) : choice.choices,
                choice.destination[choice.id_],
                choiceComboBox.currentIndex) || 0;
        }

        onActivated: (_) => {
            let old = choice.destination[choice.id_];
            choice.destination[choice.id_] = choice.assignIndex ? currentIndex : choice.choices[currentIndex];
            if (old === choice.destination[choice.id_]) {
                choiceComboBox.currentIndex = Helpers.getIndex(
                    choice.assignIndex ? Object.keys(choice.choices) : choice.choices,
                    choice.destination[choice.id_],
                    choiceComboBox.currentIndex) || 0;
            }
        }
    }
}
