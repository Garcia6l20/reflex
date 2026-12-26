pragma ComponentBehavior: Bound

import QtQuick
import Reflex.Outpost

Rectangle {
    id: root

    required property Game game

    color: "#20262d"

    Row {
        anchors.verticalCenter: parent.verticalCenter
        x: 12
        spacing: 22

        Caption {
            text: "gold " + root.game.gold
            color: "#e6c35c"
        }

        Caption {
            text: "lives " + root.game.lives
        }

        Caption {
            text: "wave " + root.game.wave + " of " + root.game.waveCount
        }

        Rectangle {
            anchors.verticalCenter: parent.verticalCenter
            width: 120
            height: 8
            radius: 4
            color: "#39424c"

            Rectangle {
                width: parent.width * root.game.progress
                height: parent.height
                radius: 4
                color: "#8fbf6a"
            }
        }

        Caption {
            text: "score " + root.game.score
        }
    }

    Row {
        anchors.verticalCenter: parent.verticalCenter
        anchors.right: parent.right
        anchors.rightMargin: 12
        spacing: 6

        PushButton {
            text: "ranges"
            enabled: root.game.playing
            checked: root.game.rangesShown
            onClicked: root.game.rangesShown = !root.game.rangesShown
        }

        PushButton {
            text: "pause"
            checked: root.game.paused
            onClicked: root.game.paused = !root.game.paused
        }

        Repeater {
            model: [1, 2, 4]

            delegate: PushButton {
                required property int modelData

                text: modelData + "x"
                checked: root.game.speed === modelData
                onClicked: root.game.speed = modelData
            }
        }

        PushButton {
            text: "new game"
            onClicked: root.game.startOver()
        }

        PushButton {
            text: "next wave"
            enabled: root.game.canStart
            onClicked: root.game.startWave()
        }
    }
}
