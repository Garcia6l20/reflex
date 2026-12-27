pragma ComponentBehavior: Bound

import QtQuick
import Reflex.Outpost

Column {
    id: root

    property int map: 1
    readonly property list<scoreTable> versions: Scores.earlier.filter(table => table.map === map)

    /** the place in versions of the games shown, -1 for those of today's rules */
    property int earlier: -1

    onMapChanged: earlier = -1

    spacing: 6

    Caption {
        text: root.earlier < 0 ? "Best games" : "Best games, rules " + root.versions[root.earlier].rules
        font.bold: true
    }

    Repeater {
        model: root.earlier < 0 ? Scores.best[root.map - 1].best : root.versions[root.earlier].best

        delegate: Caption {
            required property score modelData

            width: root.width
            elide: Text.ElideRight
            text: modelData.player + "  wave " + modelData.wave + "  gold " + modelData.gold
        }
    }

    PushButton {
        width: root.width
        visible: root.versions.length > 0
        text: root.earlier === root.versions.length - 1 ? "back" : "earlier rules"
        onClicked: root.earlier = root.earlier === root.versions.length - 1 ? -1 : root.earlier + 1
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
