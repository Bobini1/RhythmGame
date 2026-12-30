import QtQuick
import QtQuick.Controls
import RhythmGameQml
import QtQuick.Layouts
import "../../common/helpers.js" as Helpers

SettingField {
    id: file

    resetValue: default_ ?? fileComboBox.files[0]
    required property string themePath
    property string path: definition.path ?? ""
    property var filters: definition.filters ?? []

    ComboBox {
        id: fileComboBox
        property var files: Rg.fileQuery.files(
                                file.themePath + "/" + file.path,
                                file.filters || []).files
        model: files
        Binding on font.family {
            when: file.settingLabel.useCjkFont(file.name + fileComboBox.displayText)
            value: "Noto Sans CJK JP"
        }
        Layout.fillWidth: true
        Layout.preferredWidth: 460
        Layout.minimumWidth: 220

        Binding {
            delayed: true
            fileComboBox.currentIndex: Helpers.getIndex(fileComboBox.files, file.destination[file.id_], fileComboBox.currentIndex);
        }

        onActivated: (_) => {
            file.destination[file.id_] = currentText;
        }
    }
}
