import QtQuick
import QtQuick.Layouts
import "../../common/helpers.js" as Helpers
import ".."

RowLayout {
    id: field

    property var definition: ({})
    property var destination
    property string id_: definition.id ?? ""
    property var default_: definition.default
    property var resetValue: default_
    property alias name: label.text
    property alias description: label.description
    property alias settingLabel: label
    default property alias content: controls.data

    spacing: 12
    Layout.fillWidth: true
    Layout.minimumHeight: 34

    SettingsLabel {
        id: label
        text: Helpers.settingLabel(field.definition.name)
        description: Helpers.settingLabel(field.definition.description)
    }

    RowLayout {
        id: controls
        Layout.fillWidth: true
    }

    ResetButton {
        objectName: "resetSetting"
        destination: field.destination
        id_: field.id_
        default_: field.resetValue
        Layout.preferredWidth: 84
        Layout.minimumWidth: 76
    }
}
