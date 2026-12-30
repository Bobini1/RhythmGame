import QtQuick.Dialogs
import QtQuick.Layouts
import QtQuick

SettingField {
    id: colorPicker

    property var colorPickers

    Rectangle {
        id: colorPickerRectangle

        Layout.preferredHeight: 30
        border {
            color: palette.shadow
            width: 1
        }
        Layout.fillWidth: true
        Layout.preferredWidth: 400
        Layout.minimumWidth: 200

        color: colorPicker.destination[colorPicker.id_]

        MouseArea {
            anchors.fill: parent
            onClicked: colorDialog.open()
        }

        ColorDialog {
            id: colorDialog

            selectedColor: colorPicker.destination[colorPicker.id_]
            title: colorPicker.name

            onAccepted: {
                colorPicker.destination[colorPicker.id_] = colorDialog.selectedColor;
            }
        }
    }
}
