import QtQuick
import Reflex.Outpost

Main {
    id: root

    required property string file

    property int flying: 0

    function endInFlight() {
        game.startOver()
        game.build(Tower.Kind.mortar, 1, 2)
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

    function pose() {
        game.paused = true
        playAll()
        game.build(Tower.Kind.gun, 2, 2)
        game.build(Tower.Kind.frost, 5, 2)
        const mortar = game.build(Tower.Kind.mortar, 8, 2)
        for (let wave = 0; wave < 4; ++wave) {
            game.startWave()
            game.advance(1000)
        }
        game.build(Tower.Kind.gun, 7, 0)
        game.startWave()
        game.advance(70)
        game.kind = Tower.Kind.mortar
        game.hovered = { column: 5, row: 5 }
        game.selected = mortar
        if (flying === 0 || game.towers.count !== 4 || !game.playing || game.selected === null) {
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
