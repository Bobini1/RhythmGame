import QtQuick.Controls
import QtQuick
import QtQuick.Layouts

SettingField {
    id: booleanProp

    CheckBox {
        id: checkBox

        checked: booleanProp.destination[booleanProp.id_]
        onToggled: booleanProp.destination[booleanProp.id_] = checked
        Layout.fillWidth: true
        Layout.preferredWidth: 400
        Layout.minimumWidth: 200
    }
}
