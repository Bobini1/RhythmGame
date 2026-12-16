import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import RhythmGameQml

Control {
    id: root

    property alias text: titleLabel.text
    property alias description: descriptionLabel.text

    // Legacy settings may contain Japanese even in an English UI. Avoid
    // DirectWrite scanning installed fonts for the first missing glyph.
    function useCjkFont(label) {
        return Qt.platform.os === "windows" && root.font.family === "Noto Sans"
            && !["Jpan", "Hans", "Hant", "Kore"].includes(Rg.languages.selectedScript)
            && FontResolver.containsCjkScript(label);
    }

    Layout.fillWidth: true
    Layout.minimumWidth: 200
    Layout.maximumWidth: 1000
    Layout.preferredWidth: 300
    padding: 0

    HoverHandler {
        id: hoverHandler
    }

    ToolTip.text: root.description
    ToolTip.visible: hoverHandler.hovered && root.description.length > 0

    contentItem: ColumnLayout {
        spacing: 2

        Label {
            id: titleLabel
            Binding on font.family {
                when: root.useCjkFont(titleLabel.text)
                value: "Noto Sans CJK JP"
            }
            color: root.palette.windowText
            font.pixelSize: 16
            font.bold: true
            elide: Text.ElideRight
            maximumLineCount: 1
            Layout.fillWidth: true
        }

        Label {
            id: descriptionLabel
            visible: text.length > 0
            color: Qt.rgba(root.palette.windowText.r, root.palette.windowText.g, root.palette.windowText.b, 0.68)
            font.pixelSize: 12
            // Noto Sans lacks the arrow in graph descriptions. Avoid a full
            // DirectWrite fallback scan without overriding custom UI fonts.
            Binding on font.family {
                when: Qt.platform.os === "windows" && root.font.family === "Noto Sans"
                    && descriptionLabel.text.includes("\u2192")
                value: "Segoe UI"
            }
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
        }
    }
}
