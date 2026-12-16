import RhythmGameQml
import QtQuick
import QtQuick.Layouts
import QtQml
import QtQuick.Controls
import "../common/helpers.js" as Helpers

Loader {
    id: screenSettingsLoader
    active: true
    function refresh() {
        if (screenSettingsLoader.script) {
            setSource(script);
        } else {
            let items = screenSettingsLoader.screenSettings.filter((item) => item.type !== "hidden");
            if (items.length === 0) {
                setSource("EmptyState.qml", {
                    title: qsTr("No settings for this screen"),
                    subtitle: qsTr("The selected theme does not expose configurable settings here.")
                });
                return;
            }
            let props = {
                name: screenSettingsLoader.name,
                items: items,
                destination: screenSettingsLoader.destination
            }
            setSource("settingsProperties/Group.qml", props);
        }
    }
    property var displayNames: {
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
    onNameChanged: {
        if (screenSettingsLoader.item && "name" in screenSettingsLoader.item) {
            screenSettingsLoader.item.name = screenSettingsLoader.name;
        }
    }
    readonly property var destination: {
        let scr = Rg.profileList.mainProfile.vars.themeVars[screen]
        if (scr && scr[currentTheme]) {
            return scr[currentTheme];
        }
        return undefined;
    }

    // Coalesce a theme change into one refresh. The timer belongs to the
    // editor so a pending setSource cannot outlive its QML context.
    Timer {
        id: refreshTimer
        interval: 0
        onTriggered: {
            if (screenSettingsLoader.visible)
                screenSettingsLoader.refresh();
        }
    }
    Component.onCompleted: refreshTimer.restart()
    onVisibleChanged: if (visible) refreshTimer.restart()
    onScriptChanged: refreshTimer.restart()
    onScreenSettingsChanged: refreshTimer.restart()
    onCurrentThemeChanged: refreshTimer.restart()
    onDestinationChanged: refreshTimer.restart()

    function openFile(fileUrl) {
        let request = new XMLHttpRequest();
        request.open("GET", fileUrl, false);
        request.send(null);
        return request.responseText;
    }

    readonly property string script: Rg.themes.availableThemeFamilies[Rg.profileList.mainProfile.themeConfig[screen]].screens[screen].settingsScript
    required property string screen
    readonly property var screenSettings: {
        if (screenSettingsData) {
            return JSON.parse(screenSettingsData).items;
        }
        if (screenSettingsJson) {
            return JSON.parse(openFile(screenSettingsJson)).items;
        }
        return [];
    }
    readonly property string screenSettingsJson: Rg.themes.availableThemeFamilies[Rg.profileList.mainProfile.themeConfig[screen]].screens[screen].settings
    readonly property string screenSettingsData: Rg.themes.availableThemeFamilies[Rg.profileList.mainProfile.themeConfig[screen]].screens[screen].settingsData
    readonly property string currentTheme: Rg.profileList.mainProfile.themeConfig[screen]
}
