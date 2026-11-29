import QtQml
import RhythmGameQml

QtObject {
    id: root

    required property var screen
    required property var tables
    required property var arena

    readonly property var gameplay: screen?.gameplay ?? null
    readonly property var result: screen?.result ?? null
    readonly property var chart: gameplay?.chartData ?? result?.chartData ?? null
    readonly property bool running: screen?.kind === "gameplay" && gameplay?.status === ChartRunner.Running
    readonly property double startedAt: running && chart ? Math.floor(Date.now() / 1000) : 0
    readonly property double roomStartedAt: arena?.state === ArenaSession.InRoom && arena.roomId
        ? Math.floor(Date.now() / 1000) : 0
    property string tableLevel: ""

    function refreshLevel(): void {
        let label = "";
        if (chart && tables) {
            for (const id of [chart.md5, chart.sha256 ? "sha256/" + chart.sha256 : ""]) {
                if (!id)
                    continue;
                for (const match of tables.search(id)) {
                    const level = match.levelName.trim();
                    if (level) {
                        const symbol = match.symbol.trim();
                        label = level.startsWith(symbol) ? level : symbol + level;
                        break;
                    }
                }
                if (label)
                    break;
            }
        }
        tableLevel = label;
    }

    onChartChanged: refreshLevel()
    onTablesChanged: refreshLevel()
    property Connections tableChanges: Connections {
        target: root.tables
        function onContentsChanged(): void { root.refreshLevel(); }
    }

    readonly property var screenActivity: {
        const kind = screen?.kind;
        if ((kind === "select" || kind === "arena") && arena?.state === ArenaSession.InRoom)
            return {details: arena.roomName || qsTr("Arena"), state: qsTr("Selecting a chart")};
        if (kind === "select")
            return {details: qsTr("Browsing songs")};
        if (!chart) {
            if (kind === "result")
                return {details: qsTr("Viewing course results"), state: result?.course?.name || ""};
            return {details: qsTr("In the menu")};
        }

        const title = [chart.title, chart.subtitle].filter(Boolean).join(" ").trim();
        const artist = [chart.artist, chart.subartist].filter(Boolean).join(" ").trim();
        const song = [title, artist].filter(Boolean).join(" · ");
        const keymode = gameplay?.keymode ?? result?.players?.[0]?.score?.result?.keymode ?? chart.keymode;
        const mode = keymode === ChartData.K5 || keymode === ChartData.K7 ? "SP"
                   : keymode === ChartData.K10 || keymode === ChartData.K14 ? "DP" : "";
        const level = tableLevel || (chart.playLevel > 0 ? qsTr("Lv. %1").arg(chart.playLevel) : "");
        const status = kind === "result" ? qsTr("Viewing results")
                     : gameplay?.status === ChartRunner.Finished ? qsTr("Finished playing")
                     : running ? qsTr("Playing") : qsTr("Preparing to play");
        const presence = {details: song || status, state: [status, mode, level].filter(Boolean).join(" · ")};
        if (startedAt)
            presence.timestamps = {start: startedAt};
        return presence;
    }

    readonly property var activity: {
        if (arena?.state !== ArenaSession.InRoom || !arena.roomId)
            return screenActivity;
        const size = arena.members.count;
        const capacity = arena.roomCapacity;
        if (size < 1 || capacity < size)
            return screenActivity;
        const presence = Object.assign({}, screenActivity, {
            party: {id: Qt.md5("RhythmGame:Arena:" + arena.roomId), size: [size, capacity], privacy: 1},
            instance: true,
            supported_platforms: ["desktop"]
        });
        if (!presence.timestamps && roomStartedAt)
            presence.timestamps = {start: roomStartedAt};
        if (size < capacity)
            presence.secrets = {join: arena.roomId};
        return presence;
    }
}
