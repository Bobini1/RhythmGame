import QtQuick
import "../common"

Text {
    id: lifeText

    required property var score
    property string fontFile: "file:NotoSans-VariableFont_wdth,wght.ttf"

    ThemeFont {
        id: lifeNumberFont
        fileName: lifeText.fontFile
    }

    function getLifeText() {
        let gauges = lifeText.score.gauges;
        let active = gauges[gauges.length - 1];
        for (let gauge of gauges) {
            if (gauge.gauge > gauge.threshold || (gauge.gaugeMax === 120 && gauge.gauge === gauge.threshold)) {
                active = gauge;
                break;
            }
        }
        return active.gauge.toFixed(1) + "%";
    }

    TextMetrics {
        id: textMetrics
        text: "100%"
        font: lifeText.font
    }
    readonly property real hundredPercentWidth: textMetrics.width
    color: "white"
    font: lifeNumberFont.uiFont({
        weight: lifeNumberFont.fontWeight,
        variableAxes: lifeNumberFont.variableAxes,
        italic: lifeNumberFont.italic,
        pixelSize: 32
    })
    fontSizeMode: Text.Fit
    text: lifeText.getLifeText()
    horizontalAlignment: Text.AlignHCenter
    verticalAlignment: Text.AlignVCenter
}
