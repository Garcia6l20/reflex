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

    property Game duel: Game {}
    property Game rich: Game {}
    property Game renewed: Game {}
    property Game counted: Game {}
    property Game hasty: Game {}
    property Game listed: Game {}
    property Game paid: Game {}
    property Game eager: Game {}
    property Game greedy: Game {}

    property Game drawn: Game {
        onRangesShownChanged: ++root.rangesTold
    }
    property int rangesTold: 0
    readonly property bool buildable: drawn.canBuildHere
    readonly property string offers: [0, 1, 2].map(
                                              row => drawn.shop[row].name + " " + drawn.shop[row].affordable).join(" ")
    readonly property string stage: [drawn.canStart, drawn.over, drawn.rangesShown].join(" ")

    property int restarts: 0

    property Game timed: Game {
        onIntervalChanged: ++root.restarts
    }

    property Game mortared: Game {
        onPhaseChanged: root.shellsAtPhase.push(shells.count)
    }
    property list<int> shellsAtPhase: []

    property Game armed: Game {}
    readonly property bool affordable: armed.canAfford

    component TowerView: QtObject {
        required property Tower tower

        readonly property bool canUpgrade: tower.canUpgrade
        readonly property int range: tower.range
        readonly property real reach: tower.reach
        readonly property int upgradeCost: tower.upgradeCost
        readonly property int damagePerSecond: tower.damagePerSecond
        readonly property int splashPerSecond: (tower as Mortar)?.splashPerSecond ?? 0

        readonly property int hold: (tower as Frost)?.hold ?? 0

        readonly property string figures: [range, reach, upgradeCost, damagePerSecond, splashPerSecond].join(" ")

        onCanUpgradeChanged: ++root.flips
    }

    property int flips: 0

    property Instantiator armedViews: Instantiator {
        id: towerWatcher

        model: root.armed.towers

        delegate: TowerView {}
    }

    component View: QtObject {
        required property Creep creep
        required property int index

        readonly property int x: creep.x
        readonly property int y: creep.y
        readonly property real column: creep.column
        readonly property real row: creep.row
        readonly property bool slowed: creep.slowed
        readonly property real healthRatio: creep.healthRatio

        onXChanged: ++root.seen.x
        onYChanged: ++root.seen.y
        onColumnChanged: ++root.seen.column
        onRowChanged: ++root.seen.row
        onSlowedChanged: ++root.seen.slowed
        onHealthRatioChanged: root.seen.health = healthRatio
    }

    property var seen: ({ x: 0, y: 0, column: 0, row: 0, slowed: 0, health: 1, added: 0, removed: 0, miscounted: 0 })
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
        for (const paused of [game, whole, split, chained, armed, duel, rich, hasty, eager, greedy, listed, paid, counted, previewed,
                              drawn, mortared])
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
        build()
        upgrade()
        freeze()
        shareTarget()
        look()
        shootTogether()
        land()
        resist()
        spend()
        draw()
        keep()
        explore()
        startOver()
        countWave()
        lookAhead()
        win()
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

    function killAll(game: Game) {
        while (game.playing) {
            game.advance(1)
            while (game.creeps.count > 0)
                game.creeps.at(0).hit(1000)
        }
    }

    function chain() {
        chained.startWave()
        killAll(chained)
        note("chained " + played + chained.summary + " kills " + chained.kills + " gold " + chained.gold
             + " lives " + chained.lives + " left " + left)
    }

    function towerView(row: int): TowerView {
        return towerWatcher.objectAt(row) as TowerView
    }

    function build() {
        const gun = armed.build(Outpost.TowerKind.gun, 2, 2)
        const refused = [armed.build(Outpost.TowerKind.frost, 2, 2), armed.build(Outpost.TowerKind.gun, 0, 1),
                         armed.build(Outpost.TowerKind.gun, 12, 0)]
        note("refused " + refused.every(tower => tower === null) + " gold " + armed.gold)
        armed.build(Outpost.TowerKind.frost, 1, 2)
        armed.build(Outpost.TowerKind.mortar, 4, 2)
        note("poor " + (armed.build(Outpost.TowerKind.gun, 5, 5) === null) + " gold " + armed.gold
             + " towers " + armed.towers.count)

        let wrong = 0
        flips = 0
        armed.kind = Outpost.TowerKind.mortar
        for (let wave = 0; wave < 4; ++wave) {
            armed.startWave()
            while (armed.playing) {
                armed.advance(1)
                for (let row = 0; row < armed.towers.count; ++row) {
                    const view = towerView(row)
                    if (view.canUpgrade !== (view.tower.level < 3 && armed.gold >= view.upgradeCost))
                        ++wrong
                }
                if (affordable !== (armed.gold >= armed.price))
                    ++wrong
            }
            if (wave === 0)
                note("defended killed " + armed.killed + " leaked " + armed.leaked + " gold " + armed.gold)
        }
        note("wrong " + wrong + " flips " + flips + " affordable " + affordable)

        const gold = armed.gold
        armed.sell(gun)
        note("sold " + (armed.gold - gold) + " towers " + armed.towers.count)
    }

    function upgrade() {
        for (let wave = 0; wave < 7; ++wave) {
            rich.startWave()
            killAll(rich)
        }
        const mortar = rich.build(Outpost.TowerKind.mortar, 4, 2)
        const gun = rich.build(Outpost.TowerKind.gun, 5, 2)
        let told = 0
        mortar.statsChanged.connect(() => ++told)
        const views = [mortar, gun].map(tower => towerViews.createObject(root, { tower }) as TowerView)
        const splashes = []
        views[0].splashPerSecondChanged.connect(() => splashes.push(views[0].splashPerSecond))
        const figures = () => views.map(view => view.figures).join(" | ")
        note("level 1 " + figures())
        rich.upgrade(mortar)
        rich.upgrade(gun)
        note("level 2 " + figures() + " told " + told)
        rich.upgrade(mortar)
        const gold = rich.gold
        rich.upgrade(mortar)
        note("level " + mortar.level + " " + figures() + " told " + told + " paid " + (gold - rich.gold)
             + " gold " + rich.gold + " splashes " + splashes.join(" "))
    }

    function look() {
        const [first, second] = [1, 3].map(column => rich.build(Outpost.TowerKind.gun, column, 0))
        const looked = []
        for (const tower of [first, duel.towers.at(0), second]) {
            rich.selected = tower
            looked.push(rich.selected === tower)
        }
        rich.sell(first)
        looked.push(rich.selected === second)
        rich.sell(second)
        note("selected " + looked.join(" ") + " " + rich.selected)
    }

    function freeze() {
        const view = towerViews.createObject(root, { tower: rich.build(Outpost.TowerKind.frost, 6, 2) }) as TowerView
        const holds = [view.hold]
        rich.upgrade(view.tower)
        holds.push(view.hold)
        note("holds " + holds.join(" "))
    }

    property Component towerViews: Component {
        TowerView {}
    }

    function shareTarget() {
        const first = duel.build(Outpost.TowerKind.gun, 1, 0) as Shooter
        const second = duel.build(Outpost.TowerKind.gun, 1, 2) as Shooter
        const spent = duel.gold
        duel.startWave()
        duel.advance(5)
        note("shared " + (first.target !== null && first.target === second.target))
        while (duel.killed === 0)
            duel.advance(1)
        note("bounty " + (duel.gold - spent))

        let told = 0
        duel.shells.countChanged.connect(() => ++told)
        let shots = 0
        first.fired.connect(() => {
            ++shots
            duel.sell(first)
        })
        duel.advance(1000)
        note("sold in its shot " + shots + " towers " + duel.towers.count + " killed " + duel.killed
             + " leaked " + duel.leaked + " phase " + duel.phase + " shells told " + told)
    }

    function healths(game: Game): string {
        const found = []
        for (let row = 0; row < game.creeps.count; ++row)
            found.push(game.creeps.at(row).health)
        return found.join(" ")
    }

    function shootTogether() {
        const creeps = [0, 1, 2].map(row => split.creeps.at(row))
        const frost = split.build(Outpost.TowerKind.frost, 10, 2) as Frost
        let pulses = 0
        frost.pulsed.connect(() => ++pulses)
        split.advance(1)
        note("pulse " + creeps.map(creep => creep.slowed + " " + creep.slowTicks).join(" ") + " health "
             + healths(split))
        creeps.forEach(creep => creep.hit(5))
        note("hit by 5 " + healths(split))

        const [slow, fast] = [creeps[0].y, creeps[2].x]
        creeps[0].slow(60)
        split.advance(1)
        note("steps " + (creeps[0].y - slow) + " " + (creeps[2].x - fast) + " pulses " + pulses)
        split.advance(19)
        note("still slow " + (creeps[0].slowTicks === 40) + " pulses " + pulses)
    }

    function land() {
        mortared.startWave()
        mortared.advance(21)
        const sold = mortared.build(Outpost.TowerKind.mortar, 1, 2)
        mortared.advance(1)
        const shell = mortared.shells.at(0)
        const flight = [[shell.x, shell.y].join("/")]
        mortared.sell(sold)
        mortared.advance(4)
        flight.push([shell.x, shell.y, shell.column, shell.row].join("/"))
        mortared.advance(3)
        flight.push(mortared.shells.count, healths(mortared))
        mortared.advance(1)
        note("shell " + flight.join(" ") + " landed " + mortared.shells.count + " " + healths(mortared))

        mortared.build(Outpost.TowerKind.mortar, 1, 2)
        mortared.advance(1)
        mortared.creeps.at(0).hit(1000)
        mortared.advance(8)
        note("without its target killed " + mortared.killed + " left " + healths(mortared))

        mortared.sell(mortared.towers.at(0))
        mortared.build(Outpost.TowerKind.mortar, 3, 2)
        mortared.advance(1)
        const flying = mortared.shells.count
        shellsAtPhase = []
        mortared.creeps.at(0).hit(1000)
        note("wave ended with " + flying + " told " + shellsAtPhase.join(" ") + " left " + mortared.shells.count)

        mortared.startWave()
        while (mortared.shells.count === 0)
            mortared.advance(1)
        mortared.startOver()
        note("over with " + mortared.shells.count + " shells")
    }

    function resist() {
        killAll(whole)
        whole.startWave()
        killAll(whole)
        whole.startWave()
        whole.advance(41)
        while (whole.creeps.count > 1)
            whole.creeps.at(0).hit(1000)
        const runner = whole.creeps.at(0)
        const mortars = [whole.build(Outpost.TowerKind.mortar, 1, 2)]
        whole.advance(9)
        note("runner missed " + runner.health + " shells " + whole.shells.count)
        runner.slow(20)
        mortars.push(whole.build(Outpost.TowerKind.mortar, 3, 2))
        whole.advance(9)
        note("slowed runner hit " + whole.cleared)
        mortars.forEach(mortar => whole.sell(mortar))

        whole.startWave()
        killAll(whole)
        whole.startWave()
        whole.advance(1)
        const brute = whole.creeps.at(0)
        const left = [3, 6, 16].map(damage => {
            brute.hit(damage)
            return brute.health
        })
        const steps = [brute.x]
        whole.advance(1)
        steps.push(brute.x)
        whole.build(Outpost.TowerKind.frost, 0, 0)
        whole.advance(1)
        whole.advance(1)
        steps.push(brute.x)
        brute.hit(8)
        note("brute " + left.join(" ") + " slowed " + brute.slowed + " " + brute.health + " at " + steps.join(" "))

        const gun = whole.build(Outpost.TowerKind.gun, 1, 0) as Gun
        const modes = [Shooter.TargetMode.last, Shooter.TargetMode.strongest, Shooter.TargetMode.first].map(mode => {
            gun.mode = mode
            return gun.mode
        })
        note("modes " + modes.join(" "))
    }

    function spend() {
        const spenders = [
            [listed, listed.towers.rowsInserted],
            [paid, paid.goldChanged]
        ]
        for (const [game, told] of spenders) {
            let least = game.gold
            game.goldChanged.connect(() => least = Math.min(least, game.gold))
            told.connect(() => {
                game.build(Outpost.TowerKind.mortar, 5, 2)
                game.build(Outpost.TowerKind.mortar, 6, 2)
                game.upgrade(game.towers.at(0))
            })
            game.build(Outpost.TowerKind.gun, 2, 2)
            note("spent " + game.gold + " least " + least + " towers " + game.towers.count + " level "
                 + game.towers.at(0).level)
        }

        hasty.towers.countChanged.connect(() => {
            hasty.build(Outpost.TowerKind.mortar, 5, 2)
            hasty.build(Outpost.TowerKind.mortar, 6, 2)
        })
        hasty.build(Outpost.TowerKind.gun, 2, 2)
        note("hasty " + hasty.towers.count + " towers gold " + hasty.gold)

        const twice = eager.build(Outpost.TowerKind.gun, 2, 2)
        const other = eager.build(Outpost.TowerKind.gun, 3, 2)
        twice.levelChanged.connect(() => {
            eager.upgrade(twice)
            eager.build(Outpost.TowerKind.gun, 4, 2)
        })
        eager.upgrade(twice)
        note("eager level " + twice.level + " gold " + eager.gold)

        const sold = greedy.build(Outpost.TowerKind.gun, 2, 2)
        greedy.towers.rowsRemoved.connect(() => greedy.sell(sold))
        greedy.sell(sold)
        greedy.sell(other)
        greedy.upgrade(other)
        note("greedy gold " + greedy.gold + " eager " + eager.towers.count + " level " + other.level)

        const last = greedy.build(Outpost.TowerKind.frost, 11, 0)
        while (greedy.phase === Game.Phase.building) {
            greedy.startWave()
            greedy.advance(5000)
        }
        const score = greedy.score
        greedy.upgrade(last)
        greedy.sell(last)
        const late = greedy.build(Outpost.TowerKind.gun, 4, 2)
        note("late " + (late === null && last.level === 1 && greedy.towers.count === 1 && greedy.score === score)
             + " gold " + greedy.gold)
    }

    function draw() {
        const answers = [buildable]
        for (const [column, row] of [[2, 1], [2, 2], [12, 2], [2, 2]]) {
            drawn.hovered = { column, row }
            answers.push(buildable)
        }
        const tower = drawn.build(Outpost.TowerKind.gun, 2, 2)
        answers.push(buildable)
        drawn.hovered = { column: 3, row: 2 }
        answers.push(buildable)
        note("buildable " + answers.join(" "))
        note("offers " + offers)
        drawn.build(Outpost.TowerKind.mortar, 3, 2)
        note(offers)
        drawn.hovered = { column: 4, row: 2 }
        drawn.kind = Outpost.TowerKind.mortar
        const poor = buildable
        drawn.kind = Outpost.TowerKind.gun
        note("poor " + poor + " " + buildable)

        const stages = [stage]
        rangesTold = 0
        drawn.startWave()
        stages.push(stage)
        drawn.rangesShown = true
        stages.push(stage)
        drawn.advance(11)
        const creep = drawn.creeps.at(0)
        note("drawn at " + creep.column.toFixed(1) + " " + creep.row + " reach " + tower.reach)
        drawn.advance(1000)
        drawn.rangesShown = false
        stages.push(stage)
        note("stages " + stages.join(", ") + " told " + rangesTold)
        const view = towerViews.createObject(root, { tower }) as TowerView
        while (!drawn.over) {
            drawn.startWave()
            drawn.advance(5000)
        }
        const gold = drawn.gold
        drawn.sell(tower)
        drawn.upgrade(tower)
        const late = drawn.build(Outpost.TowerKind.gun, 4, 2)
        note("end " + stage + " " + buildable + " late " + (late === null && gold === drawn.gold && tower.level === 1
                                                            && !view.canUpgrade && drawn.towers.count === 2))
    }

    function keep() {
        note("broken " + (Scores.problem !== "") + " games " + Scores.best[0].best.length + " player " + Scores.playerName)
        note("earlier " + Scores.earlier.map(table => table.rules + ": " + table.best.map(game => game.wave + "/" + game.gold).join(" ")).join("; "))
        let told = 0
        Scores.bestChanged.connect(() => ++told)
        const name = "\"J\u00fcrgen\" \\"
        Scores.playerName = name
        for (const [wave, gold] of [[2, 10], [4, 5], [4, 90], [1, 0], [3, 7], [2, 60]])
            Scores.record(1, wave, gold, false)
        const games = []
        for (const game of Scores.best[0].best)
            games.push(game.wave + "/" + game.gold)
        note("best " + games.join(" ") + " told " + told + " named " + (Scores.best[0].best[0].player === name))
        Scores.record(1, 0, 0, false)
        note("too low " + told + " problem " + (Scores.problem !== ""))
        Scores.playerName = ""
        const unnamed = Scores.playerName
        Scores.playerName = "last"
        note("unnamed " + unnamed)
    }

    property Game mapped: Game {
        paused: true
        hovered: ({ column: 9, row: 1 })
    }

    component RoadView: QtObject {
        required property road modelData

        readonly property int length: modelData.cells.length
    }

    property Instantiator roadViews: Instantiator {
        model: root.mapped.roads

        delegate: RoadView {}
    }

    readonly property string mapStage: {
        const lengths = mapped.roads.map(road => road.cells.length)
        return [mapped.map, "of", mapped.mapsOpen, "roads", ...lengths, "gold", mapped.gold, "waves", mapped.waveCount,
                "next", mapped.nextWave.length, "free", mapped.canBuildHere].join(" ")
    }

    property MapPicker picker: MapPicker {
        game: root.mapped
    }

    function buttons(): list<PushButton> {
        return picker.children[0].children.filter(child => child instanceof PushButton)
    }

    function picked(): string {
        return buttons().map(button => button.text + (button.checked ? " *" : "")).join(" | ")
    }

    function explore() {
        const seen = [mapStage]
        mapped.openMap(2)
        seen.push(picked())
        mapped.scores = Scores
        mapped.build(Outpost.TowerKind.mortar, 1, 2)
        mapped.startWave()
        mapped.advance(30)
        buttons()[1].clicked()
        seen.push(mapStage + " shown " + roadViews.count + " " + (roadViews.objectAt(0) as RoadView).length, picked())
        mapped.scores = null
        Scores.record(2, 10, 1, true)
        seen.push("without scores " + mapped.mapsOpen)
        mapped.scores = Scores
        seen.push("with them " + mapped.mapsOpen)
        note("maps " + seen.join("; "))
    }

    property var told: ({})

    function countWave() {
        const names = ["alive", "remaining", "cleared", "progress", "score", "rating", "canAfford", "summary",
                       "canBuildHere", "playing", "canStart", "over", "rangesShown"]
        counted.build(Outpost.TowerKind.gun, 1, 2)
        counted.build(Outpost.TowerKind.mortar, 3, 2)
        for (const name of names) {
            told[name] = 0
            counted[name + "Changed"].connect(() => ++told[name])
        }
        counted.startWave()
        counted.advance(5000)
        note("wave " + counted.wave + " leaked " + counted.leaked + " told " + named(told))
    }

    readonly property string preview: previewed.nextWave.map(
                                          group => [group.count, group.creep.name, group.creep.notes].filter(Boolean).join(" ")).join(" + ")

    property Game previewed: Game {}
    property NextWave strip: NextWave {
        game: root.previewed
    }

    function lookAhead() {
        const seen = [preview]
        previewed.startWave()
        seen.push(preview)
        previewed.startOver()
        seen.push(preview)
        while (previewed.wave < previewed.waveCount - 1) {
            previewed.startWave()
            killAll(previewed)
        }
        seen.push(preview)
        previewed.startWave()
        seen.push((preview === "" ? "none" : preview) + " " + strip.title)
        previewed.startOver()
        while (!previewed.over) {
            previewed.startWave()
            previewed.advance(5000)
        }
        seen.push((preview === "" ? "none when lost" : preview) + " " + strip.title)
        previewed.startOver()
        seen.push(preview)
        note("next " + seen.join("; "))
    }

    property var fallen: ({})

    property Instantiator wonCreeps: Instantiator {
        model: root.won.creeps

        delegate: View {}

        onObjectRemoved: (index, object) => {
            const name = (object as View).creep.spec.name
            root.fallen[name] = (root.fallen[name] ?? 0) + 1
        }
    }

    property var tellings: ({ rating: 0, summary: 0, cleared: 0, gold: 0 })

    property Game won: Game {
        onRatingChanged: ++root.tellings.rating
        onSummaryChanged: ++root.tellings.summary
        onClearedChanged: ++root.tellings.cleared
        onGoldChanged: ++root.tellings.gold
    }

    function win() {
        won.paused = true
        won.playThrough()
        const levels = [0, 0, 0]
        for (let row = 0; row < won.towers.count; ++row)
            ++levels[won.towers.at(row).level - 1]
        note(won.summary + " gold " + won.gold + " lives " + won.lives + " " + named(fallen)
             + " towers " + levels.join(" ") + " told " + named(tellings))
    }

    function stateOf(game: Game): string {
        return [game.phase, game.gold, game.lives, game.wave, game.spawned, game.killed, game.leaked, game.kills,
                game.creeps.count, game.towers.count, game.selected].join(" ")
    }

    property Instantiator renewedTowers: Instantiator {
        model: root.renewed.towers

        delegate: TowerView {}
    }

    property Instantiator renewedCreeps: Instantiator {
        model: root.renewed.creeps

        delegate: View {}
    }

    component ShellView: QtObject {
        required property Shell shell

        readonly property real column: shell.column
        readonly property real row: shell.row
    }

    readonly property int renewedCreepCount: renewed.creeps.count
    readonly property int renewedTowerCount: renewed.towers.count
    readonly property int renewedShellCount: renewed.shells.count
    readonly property bool renewedEmpty: renewed.empty

    function renewedCounts(): string {
        return [renewedCreepCount, renewedTowerCount, renewedShellCount, renewedEmpty].join(" ")
    }

    property Instantiator renewedShells: Instantiator {
        model: root.renewed.shells

        delegate: ShellView {}
    }

    property Instantiator mortaredShells: Instantiator {
        model: root.mortared.shells

        delegate: ShellView {}
    }

    function startOverInside() {
        const fresh = stateOf(renewed)
        const over = () => renewed.startOver()
        const acts = [
            over,
            () => renewed.sell(renewed.towers.at(0)),
            () => renewed.creeps.at(0).hit(1000),
            () => killAll(renewed)
        ]
        let sound = 0
        for (const model of [renewed.creeps, renewed.towers, renewed.shells]) {
            for (const [told, act] of [...acts.map(act => [model.modelAboutToBeReset, act]), [model.modelReset, over]]) {
                renewed.build(Outpost.TowerKind.mortar, 1, 2)
                renewed.build(Outpost.TowerKind.gun, 2, 2)
                renewed.startWave()
                renewed.advance(12)
                while (renewed.shells.count === 0)
                    renewed.advance(1)
                let acted = 0
                const once = () => {
                    if (++acted === 1)
                        act()
                }
                told.connect(once)
                const before = renewedCounts()
                renewed.startOver()
                told.disconnect(once)
                if (acted > 0 && /^[1-9] 2 [1-9] false$/.test(before) && renewedCounts() === "0 0 0 true"
                        && stateOf(renewed) === fresh)
                    ++sound
            }
        }
        note("over inside " + sound)
    }

    function startOver() {
        const fresh = stateOf(renewed)
        const states = []
        renewed.speed = 2
        renewed.paused = true
        renewed.kind = Outpost.TowerKind.frost

        renewed.selected = renewed.build(Outpost.TowerKind.gun, 2, 2)
        renewed.startWave()
        renewed.advance(12)
        const aimed = (renewed.towers.at(0) as Shooter).target !== null
        renewed.startOver()
        states.push(stateOf(renewed) === fresh)

        while (!renewed.over) {
            renewed.startWave()
            renewed.advance(5000)
        }
        renewed.startOver()
        states.push(stateOf(renewed) === fresh)

        let renewals = 0
        const again = () => {
            if (renewed.cleared && renewed.wave === 2) {
                ++renewals
                renewed.startOver()
                renewed.build(Outpost.TowerKind.gun, 2, 2)
            }
        }
        renewed.clearedChanged.connect(again)
        renewed.startWave()
        killAll(renewed)
        renewed.startWave()
        killAll(renewed)
        renewed.clearedChanged.disconnect(again)
        states.push(renewals === 1 && renewedTowers.count === 1 && renewed.gold === 75 && renewed.kills === 0)
        note("renewed " + states.join(" ") + " aimed " + aimed + " kind " + renewed.kind + " paused " + renewed.paused)
        renewed.paused = false
        note("speed kept " + renewed.speed)
        renewed.startWave()
        const ticking = renewed.ticking()
        renewed.startOver()
        note("ticking " + ticking + " then " + renewed.ticking())
        startOverInside()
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
