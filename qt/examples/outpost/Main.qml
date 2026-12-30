pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Window
import Reflex.Outpost

Window {
    id: root

    property Game game: Game {
        scores: Scores
        onOverChanged: {
            if (over)
                Scores.record(map, wave, gold, phase === Game.Phase.won)
        }
    }

    width: 1110
    height: 750
    visible: true
    title: "Outpost, " + game.summary
    color: "#181d22"

    Hud {
        id: hud

        width: parent.width
        height: 50
        game: root.game
    }

    Board {
        id: board

        anchors.top: hud.bottom
        width: 900
        height: 600
        game: root.game
    }

    NextWave {
        id: nextWave

        anchors.top: board.bottom
        width: board.width
        height: 50
        game: root.game
    }

    MapPicker {
        anchors.top: nextWave.bottom
        anchors.bottom: parent.bottom
        width: board.width
        game: root.game
    }

    Rectangle {
        anchors.top: hud.bottom
        anchors.bottom: parent.bottom
        anchors.left: board.right
        anchors.right: parent.right
        color: "#181d22"
    }

    Column {
        anchors.top: hud.bottom
        anchors.left: board.right
        anchors.right: parent.right
        anchors.margins: 12
        spacing: 24

        Shop {
            width: parent.width
            game: root.game
        }

        Repeater {
            model: root.game.selected === null ? [] : [root.game.selected]

            delegate: TowerPanel {
                required property Tower modelData

                width: parent.width
                game: root.game
                tower: modelData
            }
        }
    }

    HighScores {
        anchors.bottom: parent.bottom
        anchors.left: board.right
        anchors.right: parent.right
        anchors.margins: 12
        map: root.game.map
    }

    Rectangle {
        anchors.centerIn: board
        width: 320
        height: 130
        radius: 8
        visible: root.game.over
        color: "#e020262d"

        Caption {
            anchors.horizontalCenter: parent.horizontalCenter
            y: 14
            horizontalAlignment: Text.AlignHCenter
            font.pixelSize: 22
            text: root.game.summary + "\nscore " + root.game.score
        }

        Row {
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 12
            spacing: 6

            PushButton {
                text: "new game"
                onClicked: root.game.startOver()
            }

            PushButton {
                text: "next map"
                visible: root.game.phase === Game.Phase.won && root.game.map < root.game.mapsOpen
                onClicked: root.game.openMap(root.game.map + 1)
            }
        }
    }

    Shortcut {
        sequence: "1"
        onActivated: root.game.kind = Outpost.TowerKind.gun
    }

    Shortcut {
        sequence: "2"
        onActivated: root.game.kind = Outpost.TowerKind.frost
    }

    Shortcut {
        sequence: "3"
        onActivated: root.game.kind = Outpost.TowerKind.mortar
    }

    Shortcut {
        sequence: "Space"
        onActivated: root.game.startWave()
    }

    Shortcut {
        sequence: "N"
        onActivated: root.game.startOver()
    }

    Shortcut {
        sequence: "Escape"
        onActivated: root.game.selected = null
    }
}
