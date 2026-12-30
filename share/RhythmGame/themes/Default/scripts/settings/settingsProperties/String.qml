import QtQuick.Controls
import QtQuick
import QtQuick.Layouts

SettingField {
    id: str

    TextField {
        id: textEdit
        text: str.destination[str.id_]
        Layout.fillWidth: true
        Layout.preferredWidth: 460
        Layout.minimumWidth: 220

        onTextEdited: str.destination[str.id_] = text
    }
}
