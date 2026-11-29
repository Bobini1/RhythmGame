import QtQml
import QtQuick
import QtQuick.Layouts
import RhythmGameQml
import "../common/helpers.js" as Helpers
import "../common"

Item {
    id: judgementCountsContainer

    Rectangle {
        anchors.fill: parent
        color: "black"
        opacity: 0.6
    }
    Rectangle {
        anchors.fill: parent
        color: "transparent"
        border.color: "grey"
        border.width: 2
    }

    property var score
    property string fontFile: "file:NotoSans-VariableFont_wdth,wght.ttf"

    ThemeFont {
        id: judgementCountsFont
        fileName: judgementCountsContainer.fontFile
    }

    Repeater {
        id: judgementCountsModel

        model: judgementCountsContainer.score.judgementCounts
        delegate: Item {
            required property var judgement
            required property int count
        }
    }
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 8
        spacing: 4

        Text {
            id: gradeText
            Layout.fillWidth: true
            Layout.fillHeight: true
            horizontalAlignment: Text.AlignRight
            color: "white"
            fontSizeMode: Text.VerticalFit
            textFormat: Text.PlainText
            minimumPixelSize: 3
            font: judgementCountsFont.uiFont({
                weight: judgementCountsFont.fontWeight,
                variableAxes: judgementCountsFont.variableAxes,
                italic: judgementCountsFont.italic,
                pixelSize: 60,
                capitalization: Font.AllUppercase
            })
            Binding {
                target: gradeText
                property: "text"
                value: Helpers.getGrade(judgementCountsContainer.score.points, judgementCountsContainer.score.maxPointsNow)
                delayed: true
            }
        }
        Text {
            id: percentageText
            Layout.fillWidth: true
            Layout.fillHeight: true
            horizontalAlignment: Text.AlignRight
            color: "white"
            fontSizeMode: Text.VerticalFit
            textFormat: Text.PlainText
            minimumPixelSize: 3
            font: judgementCountsFont.uiFont({
                weight: judgementCountsFont.fontWeight,
                variableAxes: judgementCountsFont.variableAxes,
                italic: judgementCountsFont.italic,
                pixelSize: 60,
                capitalization: Font.AllUppercase
            })
            Binding {
                target: percentageText
                property: "text"
                value: {
                    let points = judgementCountsContainer.score.points;
                    let maxPoints = judgementCountsContainer.score.maxPointsNow;
                    let ratio = percentageText.width / percentageText.height;
                    let digits = 0;
                    if (ratio > 2.5) {
                        digits = 1;
                    }
                    if (ratio > 2.9) {
                        digits = 2;
                    }
                    if (maxPoints > 0) {
                        return (points * 100 / maxPoints).toFixed(digits) + "%";
                    } else {
                        return (100).toFixed(digits) + "%";
                    }
                }
                delayed: true
            }
        }
        Repeater {
            id: judgementCounts

            model: 6
            readonly property var modelWide: ["PERFECT", "GREAT",  "GOOD",  "BAD", "E. POOR", "POOR"]
            readonly property var modelNarrow: ["PG", "GR",  "GD",  "BD", "EP", "PR"]

            delegate: RowLayout {
                id: judgementRow
                required property int index
                required property string modelData
                Layout.fillWidth: true
                Layout.fillHeight: true

                Text {
                    color: "white"
                    fontSizeMode: Text.VerticalFit
                    textFormat: Text.PlainText
                    minimumPixelSize: 3
                    font: judgementCountsFont.uiFont({
                        weight: judgementCountsFont.fontWeight,
                        variableAxes: judgementCountsFont.variableAxes,
                        italic: judgementCountsFont.italic,
                        pixelSize: 60
                    })
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.preferredWidth: 2
                    text: {
                        if (width / height < 3) {
                            return judgementCounts.modelNarrow[index];
                        } else {
                            return judgementCounts.modelWide[index];
                        }
                    }
                }

                Text {
                    color: "white"
                    fontSizeMode: Text.VerticalFit
                    textFormat: Text.PlainText
                    minimumPixelSize: 3
                    font: judgementCountsFont.uiFont({
                        weight: judgementCountsFont.fontWeight,
                        variableAxes: judgementCountsFont.variableAxes,
                        italic: judgementCountsFont.italic,
                        pixelSize: 60
                    })
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    horizontalAlignment: Text.AlignRight
                    Layout.preferredWidth: 1
                    text: {
                        let row = (judgementCountsModel.count, judgementCountsModel.itemAt(judgementCounts.modelWide.length - judgementRow.index - 1));
                        if (!row) {
                            return "";
                        }
                        return row.count;
                    }
                }
            }
        }
    }
}
