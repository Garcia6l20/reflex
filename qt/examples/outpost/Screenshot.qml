import QtQuick
import Reflex.Outpost

Main {
    id: root

    required property string file

    property int map: 1
    property int flying: 0
    property int moved: 0

    function endInFlight() {
        game.startOver()
        game.build(Outpost.TowerKind.mortar, 1, 2)
        game.startWave()
        game.advance(21)
        while (game.creeps.count > 1)
            game.creeps.at(0).hit(1000)
        while (game.playing && game.shells.count === 0)
            game.advance(1)
        if (game.playing)
            game.creeps.at(0).hit(1000)
    }

    function playAll() {
        const shells = game.shells
        const count = () => flying += shells.count > 0 ? 1 : 0
        shells.modelAboutToBeReset.connect(count)
        game.playThrough()
        endInFlight()
        shells.modelAboutToBeReset.disconnect(count)
        game.startOver()
    }

    /** where the towers of the picture stand on each map: gun, frost, mortar, another gun and the pointer */
    readonly property var places: [
        [[2, 2], [5, 2], [8, 2], [7, 0], [5, 5]],
        [[6, 2], [3, 2], [7, 4], [5, 5], [2, 4]],
        [[4, 3], [7, 3], [5, 4], [3, 1], [8, 4]]
    ]

    function tour() {
        for (let won = 1; won < places.length; ++won)
            Scores.record(won, 10, 0, true)
        for (const next of [2, 3, 1, 3, 2, 1]) {
            const [gun, frost, mortar] = places[game.map - 1]
            game.selected = game.build(Outpost.TowerKind.mortar, ...mortar)
            game.build(Outpost.TowerKind.frost, ...frost)
            game.build(Outpost.TowerKind.gun, ...gun)
            game.hovered = { column: gun[0], row: gun[1] }
            game.startWave()
            while (game.playing && game.shells.count === 0)
                game.advance(1)
            flying += game.shells.count > 0 ? 1 : 0
            game.openMap(next)
            moved += game.map === next && game.creeps.count === 0 && game.selected === null ? 1 : 0
        }
    }

    function pose() {
        game.paused = true
        playAll()
        const played = flying
        flying = 0
        tour()
        if (played === 0 || flying !== 6 || moved !== 6) {
            console.error("the tour of the maps does not hold any more")
            Qt.exit(1)
            return
        }
        game.openMap(map)
        const [first, second, third, last, pointer] = places[map - 1]
        game.build(Outpost.TowerKind.gun, ...first)
        game.build(Outpost.TowerKind.frost, ...second)
        const mortar = game.build(Outpost.TowerKind.mortar, ...third)
        for (let wave = 0; wave < 4; ++wave) {
            game.startWave()
            game.advance(1000)
        }
        game.build(Outpost.TowerKind.gun, ...last)
        game.startWave()
        game.advance(70)
        game.kind = Outpost.TowerKind.mortar
        game.hovered = { column: pointer[0], row: pointer[1] }
        game.selected = mortar
        if (game.map !== map || game.towers.count !== 4 || !game.playing || game.selected === null) {
            console.error("the pose of the picture does not hold any more")
            Qt.exit(1)
            return
        }
        contentItem.grabToImage(result => Qt.exit(result.saveToFile(file) ? 0 : 1))
    }

    Timer {
        interval: 200
        running: true
        onTriggered: root.pose()
    }
}
