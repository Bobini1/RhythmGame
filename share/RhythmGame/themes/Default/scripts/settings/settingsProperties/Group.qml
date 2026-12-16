pragma ComponentBehavior: Bound

import QtQuick.Layouts
import RhythmGameQml
import QtQuick
import "../../common/helpers.js" as Helpers
import ".."

WorkbenchPanel {
    id: groupFrame

    property string name
    property string description
    property var items
    property var destination

    // One queue per screen. Budget nested groups together and discard any
    // pending controls with the editor when switching themes.
    property var loadQueue: fieldTimer
    Timer {
        id: fieldTimer
        property var pending: []
        interval: 1
        repeat: true

        function enqueue(field) {
            pending.push(field);
            start();
        }

        onTriggered: {
            const deadline = Date.now() + 5;
            while (pending.length > 0) {
                pending.shift().loadField();
                if (Date.now() >= deadline)
                    return;
            }
            stop();
        }
    }

    title: name
    subtitle: description
    Layout.fillWidth: true

    ColumnLayout {
        spacing: 10
        Layout.fillWidth: true

        Repeater {
            model: groupFrame.items

            Loader {
                id: loader
                required property var modelData
                Layout.fillWidth: true

                Component.onCompleted: groupFrame.loadQueue.enqueue(loader)

                function loadField() {
                    let props = {};
                    Object.assign(props, modelData);
                    if ("id" in props) {
                        props.id_ = props.id;
                    }
                    delete props.id;
                    if (props.type === "group") {
                        props.loadQueue = groupFrame.loadQueue;
                    } else {
                        props.default_ = props.default;
                    }
                    delete props.default;
                    if (props.type === "choice") {
                        props.displayStrings = props.choices.map(choice => choice.name[Rg.languages.getClosestLanguage(Rg.languages.selectedLanguage, Object.keys(choice.name))])
                        props.choices = props.choices.map(choice => choice.value);
                    }
                    delete props.type;
                    props.destination = groupFrame.destination;
                    props.description = loader.description;
                    props.name = loader.name;
                    setSource(Helpers.capitalizeFirstLetter(modelData.type) + ".qml", props);
                }
                readonly property string name: modelData.name[Rg.languages.getClosestLanguage(Rg.languages.selectedLanguage, Object.keys(modelData.name))] || "";
                onNameChanged: {
                    if (loader.item) {
                        loader.item.name = name;
                    }
                }
                readonly property string description: modelData.description ? modelData.description[Rg.languages.getClosestLanguage(Rg.languages.selectedLanguage, Object.keys(modelData.description))] || "" : "";
                onDescriptionChanged: {
                    if (loader.item) {
                        loader.item.description = description;
                    }
                }
                readonly property list<string> displayStrings: modelData.type === "choice" ? modelData.choices.map(choice => choice.name[Rg.languages.getClosestLanguage(Rg.languages.selectedLanguage, Object.keys(choice.name))]) : [];
                onDisplayStringsChanged: {
                    if (loader.item) {
                        loader.item.displayStrings = displayStrings;
                    }
                }
            }
        }
    }
}
