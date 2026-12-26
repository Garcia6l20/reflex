pragma ComponentBehavior: Bound

import QtQuick
import Reflex.Outpost

Column {
    id: root

    spacing: 6

    Caption {
        text: "Best games"
        font.bold: true
    }

    Repeater {
        model: Scores.best

        delegate: Caption {
            required property score modelData

            width: root.width
            elide: Text.ElideRight
            text: modelData.player + "  wave " + modelData.wave + "  gold " + modelData.gold
        }
    }

    Caption {
        width: root.width
        visible: Scores.problem !== ""
        wrapMode: Text.Wrap
        color: "#e07a5f"
        font.pixelSize: 12
        text: Scores.problem
    }

    Rectangle {
        width: root.width
        height: 30
        radius: 4
        color: "#39424c"

        TextInput {
            anchors.fill: parent
            anchors.margins: 6
            color: "#f2f2f2"
            font.pixelSize: 15
            clip: true
            maximumLength: 20
            text: Scores.playerName
            onEditingFinished: {
                Scores.playerName = text
                focus = false
            }
        }
    }
}
