pragma ComponentBehavior: Bound

import QtQml
import Reflex.Outpost

QtObject {
    id: root

    property string summary: ""

    property Game game: Game {
        onAliveChanged: ++root.signals.alive
        onRemainingChanged: ++root.signals.remaining
        onClearedChanged: ++root.signals.cleared
        onScoreChanged: ++root.signals.score
        onRatingChanged: ++root.signals.rating
        onSummaryChanged: ++root.signals.summary
    }

    property var signals: ({})

    readonly property real progress: game.progress
    readonly property bool empty: game.empty
    property int emptied: 0

    onEmptyChanged: ++emptied

    property Game whole: Game {}
    property Game split: Game {}

    property string played: ""
    property int left: 0

    property Game chained: Game {
        onWaveChanged: root.played += wave + " "
        onClearedChanged: {
            if (cleared)
                root.left = Math.max(root.left, creeps.count)
            if (cleared && phase === Game.Phase.building)
                startWave()
        }
    }

    property int restarts: 0

    property Game timed: Game {
        onIntervalChanged: ++root.restarts
    }

    component View: QtObject {
        required property Creep creep
        required property int index

        readonly property int x: creep.x
        readonly property int y: creep.y
        readonly property bool slowed: creep.slowed
        readonly property real healthRatio: creep.healthRatio

        onXChanged: ++root.seen.x
        onYChanged: ++root.seen.y
        onSlowedChanged: ++root.seen.slowed
        onHealthRatioChanged: root.seen.health = healthRatio
    }

    property var seen: ({ x: 0, y: 0, slowed: 0, health: 1, added: 0, removed: 0, miscounted: 0 })
    property int rows: 0
    property bool watching: false

    function countRows(change: int) {
        rows += change
        if (watching && rows !== game.creeps.count)
            ++seen.miscounted
    }

    property Instantiator views: Instantiator {
        id: watcher

        active: false
        model: root.game.creeps

        delegate: View {}

        onObjectAdded: {
            ++root.seen.added
            root.countRows(1)
        }
        onObjectRemoved: (index, object) => {
            root.countRows(-1)
            if ((object as View).creep !== null)
                ++root.seen.removed
        }
    }

    property Timer collected: Timer {
        interval: 50
        onTriggered: root.play()
    }

    function note(text: string) {
        summary += (summary === "" ? "" : ", ") + text
    }

    function named(numbers: var): string {
        return Object.entries(numbers).map(([name, number]) => name + " " + number).join(" ")
    }

    function resetSignals() {
        signals = { alive: 0, remaining: 0, cleared: 0, score: 0, rating: 0, summary: 0 }
    }

    function noteSignals(event: string) {
        note(event + " " + named(signals))
    }

    function gather() {
        resetSignals()
        for (const paused of [game, whole, split, chained])
            paused.paused = true
        game.startWave()
        game.advance(21)
        for (let row = 0; row < game.creeps.count; ++row)
            game.creeps.at(row).slow(1)
        gc()
        collected.start()
    }

    function play() {
        watcher.active = true
        watching = true
        note("views " + watcher.count)
        leakAll()
        count()
        compare()
        lose()
        chain()
        time()
        Qt.callLater(Qt.exit, 0)
    }

    function leakAll() {
        game.advance(1000)
        note("wave " + game.wave + " lives " + game.lives + " progress " + progress + " empty " + empty)
        note("emptied " + emptied + " seen " + named(seen))
    }

    function count() {
        game.startWave()
        note("restarted progress " + progress)
        resetSignals()
        game.advance(1)
        noteSignals("spawn")

        game.advance(8)
        const first = game.creeps.at(0)
        first.hit(5)
        note("health " + seen.health)
        first.slow(2)
        game.advance(2)

        const gold = game.gold
        resetSignals()
        first.hit(1000)
        noteSignals("kill")
        note("bounty " + (game.gold - gold) + " views " + watcher.count)

        while (game.leaked === 0) {
            resetSignals()
            game.advance(1)
        }
        noteSignals("leak")
        game.advance(1000)
        note("progress " + progress + " slowed " + seen.slowed)
    }

    function compare() {
        whole.startWave()
        split.startWave()
        whole.advance(100)
        for (let i = 0; i < 100; ++i)
            split.advance(1)
        const states = [whole, split].map(g => [g.summary, g.score, g.alive, g.creeps.at(2).x].join(" "))
        note("same " + (states[0] === states[1]) + " " + states[0])
    }

    function lose() {
        while (game.phase === Game.Phase.building) {
            game.startWave()
            game.advance(1000)
        }
        const lost = game.phase === Game.Phase.lost
        game.startWave()
        note("lost " + lost + " " + game.summary + " lives " + game.lives + " alive " + game.alive)

        const before = [game.score, game.killed, game.kills, game.creeps.count]
        game.creeps.at(0).hit(1000)
        note("hit after " + (before[0] === game.score && before[1] === game.killed && before[2] === game.kills)
             + " " + (before[3] - game.creeps.count))
    }

    function chain() {
        chained.startWave()
        while (chained.playing) {
            chained.advance(1)
            while (chained.creeps.count > 0)
                chained.creeps.at(0).hit(1000)
        }
        note("chained " + played + chained.summary + " kills " + chained.kills + " gold " + chained.gold
             + " lives " + chained.lives + " left " + left)
    }

    function time() {
        const ticking = [timed.ticking()]
        timed.startWave()
        ticking.push(timed.ticking())
        timed.speed = 2
        timed.paused = true
        ticking.push(timed.ticking())
        timed.paused = false
        ticking.push(timed.ticking())
        note("ticking " + ticking.join(" ") + " restarts " + restarts + " speed " + timed.speed)

        for (const speed of [9, -1, 1]) {
            timed.speed = speed
            note("speed " + speed + " is " + timed.speed + " every " + timed.interval)
        }
        timed.advance(1000)
        note("over " + timed.leaked + " ticking " + timed.ticking())
    }

    Component.onCompleted: Qt.callLater(gather)
}
