pragma ComponentBehavior: Bound

import QtQuick
import Reflex.Outpost

Column {
    id: root

    /** the place in Scores.earlier of the games shown, -1 for those of today's rules */
    property int earlier: -1

    spacing: 6

    Caption {
        text: root.earlier < 0 ? "Best games" : "Best games, rules " + Scores.earlier[root.earlier].rules
        font.bold: true
    }

    Repeater {
        model: root.earlier < 0 ? Scores.best : Scores.earlier[root.earlier].best

        delegate: Caption {
            required property score modelData

            width: root.width
            elide: Text.ElideRight
            text: modelData.player + "  wave " + modelData.wave + "  gold " + modelData.gold
        }
    }

    PushButton {
        width: root.width
        visible: Scores.earlier.length > 0
        text: root.earlier === Scores.earlier.length - 1 ? "back" : "earlier rules"
        onClicked: root.earlier = root.earlier === Scores.earlier.length - 1 ? -1 : root.earlier + 1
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
