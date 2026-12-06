import QtQuick
import RhythmGameQml

QtObject {
    id: root

    required property var host
    required property var cycles
    property int lastJudge: -1
    property int hitCount: 0
    property var players: []

    function reset(): void {
        lastJudge = -1;
        hitCount = 0;
        players = [];
    }

    function hit(judge: int, removed: bool): void {
        lastJudge = judge;
        if (removed)
            ++hitCount;
    }

    function start(now: int): void {
        players = [];
        for (const neutral of [900, 905]) {
            players.push({neutral: neutral, timer: neutral, start: now, seen: hitCount});
            host.setGameplayTimerValue(neutral, now);
        }
    }

    function stop(): void {
        for (const player of players)
            host.clearGameplayTimerValue(player.timer);
        players = [];
    }

    function addTimers(result: var): void {
        for (const player of players)
            result[player.timer] = player.start;
    }

    function reaction(neutral: int): int {
        if (neutral === 905)
            return lastJudge >= Judgement.Good ? 907 : 906;
        if (lastJudge >= Judgement.Great) {
            const gauge = host.gameplayActiveGauge(host.gameplayScore(1));
            return gauge && gauge.gauge >= gauge.gaugeMax ? 901 : 902;
        }
        return lastJudge === Judgement.Good ? 903 : 904;
    }

    function advance(now: int): void {
        for (const player of players) {
            const elapsed = now - player.start;
            const duration = cycles[player.timer - 900] || 1;
            if (elapsed < duration)
                continue;
            let next = player.neutral;
            if (player.timer === player.neutral) {
                // A reaction is chosen at the neutral loop boundary, not on each press.
                if (player.seen === hitCount || lastJudge < 0 || elapsed % duration >= 17)
                    continue;
                next = reaction(player.neutral);
            } else {
                player.seen = hitCount;
            }
            host.clearGameplayTimerValue(player.timer);
            player.start = now;
            player.timer = next;
            host.setGameplayTimerValue(next, now);
        }
    }
}
