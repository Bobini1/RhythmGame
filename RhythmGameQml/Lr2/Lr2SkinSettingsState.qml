pragma ValueTypeBehavior: Addressable
import QtQuick
import RhythmGameQml

QtObject {
    id: root

    required property var host

    property string previewScreenKey: ""
    property int customOffset: 0
    property var metadata: ({})
    property var items: []
    property bool suppressNextClockRestart: false
    readonly property var screenKeyBySkinType: ({
        0: "k7",
        1: "k5",
        2: "k14",
        3: "k10",
        4: "k9",
        5: "select",
        6: "decide",
        7: "result",
        10: "soundset",
        12: "k7battle",
        13: "k5battle",
        15: "courseResult"
    })

    function localizedName(value: var) : var {
        if (value === undefined || value === null) {
            return "";
        }
        if (typeof value === "string") {
            return value;
        }
        return value.en || value.ja || value[Qt.locale().name] || "";
    }

    function skinTypeScreenKey(type: var) : var {
        return root.screenKeyBySkinType[type] || "";
    }

    function choiceAfterDelta(choices: var, current: var, delta: var) : var {
        if (!choices || choices.length <= 0) {
            return "";
        }
        let index = choices.indexOf(current);
        if (index < 0) {
            index = 0;
        }
        return choices[root.host.wrapValue(index + delta, choices.length)];
    }

    function profileRoot() : var {
        return Rg.profileList ? Rg.profileList.mainProfile : null;
    }

    function configuredThemeName(screen: var) : var {
        let profile = root.profileRoot();
        return profile && profile.themeConfig ? (profile.themeConfig[screen] || "") : "";
    }

    function themeFamilyForScreen(screen: var) : var {
        let themeName = root.configuredThemeName(screen);
        return themeName ? Rg.themes.availableThemeFamilies[themeName] : null;
    }

    function screenObject(screen: var) : var {
        let family = root.themeFamilyForScreen(screen);
        return family && family.screens ? family.screens[screen] : null;
    }

    function availableThemeNamesForScreen(screen: var) : var {
        let result = [];
        let families = Rg.themes.availableThemeFamilies || {};
        for (let [name, family] of Object.entries(families)) {
            if (family && family.screens && family.screens[screen]) {
                result.push(name);
            }
        }
        return result;
    }

    function settingDestinationForScreen(screen: var) : var {
        let profile = root.profileRoot();
        let themeName = root.configuredThemeName(screen);
        if (!profile || !profile.vars || !profile.vars.themeVars || !themeName) {
            return null;
        }
        let screenVars = profile.vars.themeVars[screen];
        return screenVars ? screenVars[themeName] : null;
    }

    function initializeScreen() : void {
        const screen = root.screenObject(root.host.screenKey);
        // Keep this screen's configuration when another screen changes the profile.
        // Set options before the CSV path starts loading the skin.
        root.host.skinSettings = root.host.copyObject(
            root.settingDestinationForScreen(root.host.screenKey));
        root.host.skinSettingsData = screen.settingsData || "";
        root.host.csvPath = screen.csvPath;
    }

    function currentPreviewScreen() : var {
        return root.previewScreenKey.length > 0
            ? root.previewScreenKey
            : root.defaultPreviewScreen();
    }

    function defaultPreviewScreen() : var {
        if (root.host.effectiveScreenKey === "select" && root.screenObject("k7")) {
            return "k7";
        }
        return root.host.effectiveScreenKey || "select";
    }

    function setPreviewScreen(screen: var) : var {
        if (screen.length === 0) {
            return false;
        }
        if (screen !== "soundset" && !root.screenObject(screen)) {
            return false;
        }
        if (root.previewScreenKey === screen) {
            return true;
        }
        root.previewScreenKey = screen;
        root.customOffset = 0;
        root.refreshItems();
        return true;
    }

    function previewTitle() : var {
        let screen = root.currentPreviewScreen();
        if (screen === "soundset") {
            let vars = root.host.mainGeneralVarsRef;
            return vars ? (vars.soundset || "") : "";
        }
        let themeName = root.configuredThemeName(screen);
        if (root.metadata.title) {
            return root.metadata.title;
        }
        return themeName.length > 0 ? themeName : screen.toUpperCase();
    }

    function previewMaker() : var {
        return root.metadata.maker || "";
    }

    function normalizeSetting(item: var, family: var) : var {
        if (!item || !item.id) {
            return null;
        }

        let result = {
            id: item.id,
            type: item.type || "",
            name: root.localizedName(item.name) || item.id,
            choices: [],
            labels: [],
            defaultValue: item.default || ""
        };

        if (result.type === "choice") {
            let choices = item.choices || [];
            for (let i = 0; i < choices.length; ++i) {
                let choice = choices[i];
                let value = choice.value !== undefined ? choice.value : choice;
                let label = root.localizedName(choice.name) || String(value);
                result.choices.push(String(value));
                result.labels.push(label);
            }
        } else if (result.type === "file") {
            let directory = family && item.path !== undefined
                ? family.path + "/" + item.path
                : "";
            if (directory.length > 0) {
                let filters = item.filters || [];
                let files = Rg.fileQuery.getSelectableFilesForDirectory(directory, filters) || [];
                for (let j = 0; j < files.length; ++j) {
                    result.choices.push(String(files[j]));
                    result.labels.push(String(files[j]));
                }
            }
        }

        if (result.defaultValue === "" && result.choices.length > 0) {
            result.defaultValue = result.choices[0];
        }
        if (result.defaultValue !== "" && result.choices.indexOf(result.defaultValue) < 0) {
            result.choices.unshift(result.defaultValue);
            result.labels.unshift(result.defaultValue);
        }
        return result;
    }

    function settingsObjectForScreen(screen: var) : var {
        if (screen === "soundset") {
            return null;
        }
        let screenObject = root.screenObject(screen);
        if (!screenObject || !screenObject.settingsData || screenObject.settingsData.length === 0) {
            return null;
        }

        try {
            return JSON.parse(screenObject.settingsData);
        } catch (error) {
            console.warn("Failed to parse LR2 settings data for " + screen + ": " + error);
            return null;
        }
    }

    function titleForScreen(screen: var) : var {
        let parsed = root.settingsObjectForScreen(screen);
        return parsed ? (parsed.title || "") : "";
    }

    function buildItemsForScreen(screen: var, updateMetadata: var) : var {
        let parsed = root.settingsObjectForScreen(screen);
        if (!parsed) {
            return [];
        }
        if (updateMetadata !== false) {
            root.metadata = parsed;
        }

        let family = root.themeFamilyForScreen(screen);
        let sourceItems = parsed.items || [];
        let result = [];
        for (let i = 0; i < sourceItems.length; ++i) {
            let normalized = root.normalizeSetting(sourceItems[i], family);
            if (normalized) {
                result.push(normalized);
            }
        }
        return result;
    }

    function buildItems() : var {
        return root.buildItemsForScreen(root.currentPreviewScreen(), true);
    }

    function refreshItems() : void {
        root.metadata = ({});
        root.items = root.buildItems();
        root.customOffset = Math.max(0, Math.min(root.maxOffset(), root.customOffset));
    }

    function maxOffset() : var {
        return Math.max(0, root.items.length - 5);
    }

    function position() : var {
        let max = root.maxOffset();
        return max > 0 ? root.customOffset / max : 0;
    }

    function setPosition(position: var) : var {
        let max = root.maxOffset();
        let next = Math.max(0, Math.min(max, Math.round(position * max)));
        if (next === root.customOffset) {
            return false;
        }
        root.customOffset = next;
        return true;
    }

    function settingAtVisibleRow(row: var) : var {
        let index = root.customOffset + row;
        return index >= 0 && index < root.items.length ? root.items[index] : null;
    }

    function currentValueForScreen(screen: var, item: var) : var {
        let destination = root.settingDestinationForScreen(screen);
        let value = destination && destination[item.id] !== undefined ? destination[item.id] : undefined;
        if ((value === undefined || value === null || value === "") && root.host.skinSettings) {
            value = root.host.skinSettings[item.id];
        }
        if (value === undefined || value === null || value === "") {
            value = item.defaultValue;
        }
        return value === undefined || value === null ? "" : String(value);
    }

    function currentValue(item: var) : var {
        return root.currentValueForScreen(root.currentPreviewScreen(), item);
    }

    function settingName(row: var) : var {
        let item = root.settingAtVisibleRow(row);
        return item ? item.name : "";
    }

    function settingValueText(row: var) : var {
        let item = root.settingAtVisibleRow(row);
        if (!item) {
            return "";
        }
        let value = root.currentValue(item);
        let index = item.choices.indexOf(value);
        return index >= 0 && index < item.labels.length ? item.labels[index] : value;
    }

    function setSettingValueForScreen(screen: var, item: var, nextValue: var) : var {
        if (!item) {
            return false;
        }

        let current = root.currentValueForScreen(screen, item);
        nextValue = String(nextValue);
        if (nextValue === current) {
            return false;
        }

        let destination = root.settingDestinationForScreen(screen);
        if (destination) {
            destination[item.id] = nextValue;
        }
        if (screen === root.host.effectiveScreenKey || screen === root.host.screenKey) {
            let refreshed = root.host.copyObject(destination || root.host.skinSettings);
            refreshed[item.id] = nextValue;
            root.suppressNextClockRestart = true;
            root.host.skinSettings = refreshed;
        }
        root.items = root.items.slice();
        return true;
    }

    function changeSetting(row: var, delta: var) : var {
        let item = root.settingAtVisibleRow(row);
        if (!item || item.choices.length <= 0) {
            return false;
        }

        let current = root.currentValue(item);
        let nextValue = root.choiceAfterDelta(item.choices, current, delta);
        return root.setSettingValueForScreen(
                    root.currentPreviewScreen(), item, nextValue);
    }

    function changeSoundset(delta: var) : var {
        let vars = root.host.mainGeneralVarsRef;
        if (!vars) {
            return false;
        }
        let choices = vars.getAvailableSoundsets ? vars.getAvailableSoundsets() : [];
        if (!choices || choices.length <= 0) {
            return false;
        }
        let current = vars.soundset || "";
        let next = root.choiceAfterDelta(choices, current, delta);
        if (next === current) {
            return false;
        }
        vars.soundset = next;
        root.refreshItems();
        return true;
    }

    function changeSelectedTheme(delta: var) : var {
        let screen = root.currentPreviewScreen();
        if (screen === "soundset") {
            return root.changeSoundset(delta);
        }

        let profile = root.profileRoot();
        if (!profile || !profile.themeConfig) {
            return false;
        }
        let choices = root.availableThemeNamesForScreen(screen);
        if (choices.length <= 0) {
            return false;
        }

        let current = root.configuredThemeName(screen);
        let next = root.choiceAfterDelta(choices, current, delta);
        if (next === current) {
            return false;
        }

        profile.themeConfig[screen] = next;
        root.customOffset = 0;
        root.refreshItems();
        return true;
    }

    function queueSkinClockRestartAfterLoad() : var {
        if (root.suppressNextClockRestart) {
            root.suppressNextClockRestart = false;
            return;
        }
        Qt.callLater(() => {
            if (root.host && root.host.skinTimingRef) {
                root.host.skinTimingRef.restartSkinClock();
            }
        });
    }
}
