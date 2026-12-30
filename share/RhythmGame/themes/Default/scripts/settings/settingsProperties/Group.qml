pragma ComponentBehavior: Bound

import QtQuick
import QtQml.Models
import QtQuick.Layouts
import "../../common/helpers.js" as Helpers
import ".."
import "." as Fields

WorkbenchPanel {
    id: groupFrame

    required property var items
    required property var destination
    required property string themePath

    Layout.fillWidth: true

    // Qt incubates the editors across frames and cancels pending work when
    // a delegate disappears, including nested groups during a theme change.
    component FieldLoader: Loader {
        required property var modelData
        asynchronous: true
        Layout.fillWidth: true
    }

    ColumnLayout {
        spacing: 10
        Layout.fillWidth: true
        Repeater {
            model: groupFrame.items
            delegate: fields
        }
    }

    DelegateChooser {
        id: fields
        role: "type"

        DelegateChoice {
            roleValue: "group"
            FieldLoader {
                id: group
                sourceComponent: WorkbenchPanel {
                    title: Helpers.settingLabel(group.modelData.name)
                    subtitle: Helpers.settingLabel(group.modelData.description)
                    ColumnLayout {
                        spacing: 10
                        Layout.fillWidth: true
                        Repeater {
                            model: group.modelData.items
                            delegate: fields
                        }
                    }
                }
            }
        }
        DelegateChoice { roleValue: "boolean"; delegate: checkBox }
        DelegateChoice { roleValue: "checkbox"; delegate: checkBox }
        DelegateChoice {
            roleValue: "choice"
            FieldLoader {
                id: choiceField
                sourceComponent: Fields.Choice {
                    definition: choiceField.modelData
                    destination: groupFrame.destination
                }
            }
        }
        DelegateChoice {
            roleValue: "color"
            FieldLoader {
                id: colorField
                sourceComponent: Fields.Color {
                    definition: colorField.modelData
                    destination: groupFrame.destination
                }
            }
        }
        DelegateChoice {
            roleValue: "file"
            FieldLoader {
                id: fileField
                sourceComponent: Fields.File {
                    definition: fileField.modelData
                    destination: groupFrame.destination
                    themePath: groupFrame.themePath
                }
            }
        }
        DelegateChoice {
            roleValue: "font"
            FieldLoader {
                id: fontField
                sourceComponent: Fields.Font {
                    definition: fontField.modelData
                    destination: groupFrame.destination
                    themePath: groupFrame.themePath
                }
            }
        }
        DelegateChoice {
            roleValue: "range"
            FieldLoader {
                id: rangeField
                sourceComponent: Fields.Range {
                    definition: rangeField.modelData
                    destination: groupFrame.destination
                }
            }
        }
        DelegateChoice {
            roleValue: "string"
            FieldLoader {
                id: stringField
                sourceComponent: Fields.String {
                    definition: stringField.modelData
                    destination: groupFrame.destination
                }
            }
        }
    }

    Component {
        id: checkBox
        FieldLoader {
            id: booleanField
            sourceComponent: Fields.Boolean {
                definition: booleanField.modelData
                destination: groupFrame.destination
            }
        }
    }
}
