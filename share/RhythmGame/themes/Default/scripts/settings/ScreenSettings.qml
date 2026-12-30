pragma ComponentBehavior: Bound

import QtQuick
import RhythmGameQml
import "../common/helpers.js" as Helpers
import "settingsProperties" as Fields

Loader {
    id: screenSettingsLoader

    required property string screen
    readonly property var profile: Rg.profileList.mainProfile
    readonly property string currentTheme: profile.themeConfig[screen] ?? ""
    readonly property var family: Rg.themes.availableThemeFamilies[currentTheme]
    readonly property var entry: family?.screens[screen]
    readonly property var destination: profile.vars.themeVars[screen]?.[currentTheme]
    readonly property var items: (entry?.settingsDefinition.items ?? []).filter(item => item.type !== "hidden")
    readonly property url script: entry?.settingsScript ?? ""
    readonly property var displayNames: {
        return {
            "k7": QT_TR_NOOP("7k Settings"),
            "k9": QT_TR_NOOP("9k Settings"),
            "k7battle": QT_TR_NOOP("7k Battle Settings"),
            "k14": QT_TR_NOOP("14k Settings"),
            "main": QT_TR_NOOP("Main Menu Settings"),
            "settings": QT_TR_NOOP("Settings Settings"),
            "select": QT_TR_NOOP("Select Settings"),
            "decide": QT_TR_NOOP("Decide Settings"),
            "result": QT_TR_NOOP("Result Settings"),
            "courseResult": QT_TR_NOOP("Course Result Settings")
        };
    }
    readonly property string name: displayNames[screenSettingsLoader.screen] ? qsTr(displayNames[screenSettingsLoader.screen]) : qsTr("%1 Settings").arg(Helpers.capitalizeFirstLetter(screenSettingsLoader.screen))

    sourceComponent: script.toString() ? customEditor : items.length && destination ? editor : empty

    Component {
        id: customEditor
        Loader { source: screenSettingsLoader.script }
    }

    Component {
        id: empty
        EmptyState {
            title: qsTr("No settings for this screen")
            subtitle: qsTr("The selected theme does not expose configurable settings here.")
        }
    }

    Component {
        id: editor
        Fields.Group {
            title: screenSettingsLoader.name
            items: screenSettingsLoader.items
            destination: screenSettingsLoader.destination
            themePath: screenSettingsLoader.family?.path ?? ""
        }
    }
}
