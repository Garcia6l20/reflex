pragma ComponentBehavior: Bound

import QtQuick
import Reflex.Outpost

Rectangle {
    id: root

    required property Game game

    readonly property string title: {
        if (game.nextWave.length > 0)
            return "next: wave " + (game.wave + 1)
        return game.over ? "game over" : "no wave left"
    }

    color: "#20262d"

    Row {
        anchors.verticalCenter: parent.verticalCenter
        x: 12
        spacing: 22

        Caption {
            text: root.title
            font.bold: true
        }

        Repeater {
            model: root.game.nextWave

            delegate: Row {
                id: group

                required property creepGroup modelData

                spacing: 8

                Caption {
                    text: group.modelData.count + " x " + group.modelData.creep.name
                }

                Caption {
                    visible: text !== ""
                    color: "#e6c35c"
                    text: group.modelData.creep.notes
                }
            }
        }
    }
}
