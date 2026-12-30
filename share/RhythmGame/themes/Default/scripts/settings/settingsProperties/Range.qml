pragma ComponentBehavior: Bound

import QtQuick.Controls
import RhythmGameQml
import QtQuick
import QtQuick.Layouts
import "../../common/helpers.js" as Helpers

SettingField {
    id: range

    property real min: definition.min ?? -Infinity
    property real max: definition.max ?? Infinity
    property real sliderMax: definition.sliderMax ?? max
    property real sliderMin: definition.sliderMin ?? min
    property int decimals: definition.decimals ?? (min < -1 || max > 1 ? 0 : 2)
    property real increment: definition.increment ?? 10 ** -decimals
    property real displayMultiplier: definition.displayMultiplier ?? 1

    RowLayout {
        id: rangeRow
        Layout.fillWidth: true
        Layout.preferredWidth: 460
        Layout.minimumWidth: 220

        Loader {
            active: range.sliderMin !== -Infinity && range.sliderMax !== Infinity
            Layout.fillWidth: true
            Layout.minimumWidth: 120 - rangeRow.spacing
            Layout.preferredWidth: 120 - rangeRow.spacing
            sourceComponent: Component {
                Slider {
                    from: range.sliderMin
                    to: range.sliderMax
                    Layout.fillHeight: true
                    value: range.destination[range.id_] * range.displayMultiplier

                    onMoved: range.destination[range.id_] = value / range.displayMultiplier;
                }
            }
        }
        SpinBox {
            id: textField

            value: range.destination[range.id_] * range.displayMultiplier * 10 ** range.decimals
            Layout.fillHeight: true
            Layout.fillWidth: true
            Layout.maximumWidth: 180
            Layout.minimumWidth: 120
            Layout.preferredWidth: 120
            Layout.alignment: Qt.AlignRight
            IntValidator {
                id: intRange
            }
            from: range.min === -Infinity ? intRange.bottom : range.min * 10 ** range.decimals
            to: range.max === Infinity ? intRange.top : range.max * 10 ** range.decimals
            stepSize: range.increment / 10 ** -range.decimals
            editable: true
            validator: DoubleValidator {
                id: doubleValidator
                bottom: range.min
                top: range.max
                locale: Rg.languages.selectedLanguage
            }
            inputMethodHints: Qt.ImhFormattedNumbersOnly
            onValueModified: {
                range.destination[range.id_] = value * 10 ** -range.decimals / range.displayMultiplier;
            }
            valueFromText: function(text, locale) {
                return Number.fromLocaleString(locale, text) * 10 ** range.decimals;
            }
            textFromValue: function(value, locale) {
                return Helpers.getFormattedNumber(locale, value * 10 ** -range.decimals, range.decimals);
            }
            HoverHandler {
                id: hoverHandler
            }
            ToolTip.visible: hoverHandler.hovered
            ToolTip.text: "Limits: " + Qt.locale(Rg.languages.selectedLanguage).toString(doubleValidator.bottom, "f", -128) + " - " + Qt.locale(Rg.languages.selectedLanguage).toString(doubleValidator.top, "f", -128)
        }

    }
}
