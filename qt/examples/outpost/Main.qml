pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Window
import Reflex.Outpost

Window {
    id: root

    readonly property int cell: 60

    property Game game: Game {}

    width: 12 * cell
    height: 8 * cell
    visible: true
    title: "Outpost, " + game.summary
    color: "#20262d"

    component Label: Text {
        color: "#f2f2f2"
        font.pixelSize: 16
    }

    component Button: Rectangle {
        id: button

        property alias text: caption.text

        signal clicked

        width: caption.width + 24
        height: 30
        radius: 4
        color: enabled ? "#4d6a86" : "#39424c"

        Label {
            id: caption

            anchors.centerIn: parent
        }

        MouseArea {
            anchors.fill: parent
            onClicked: button.clicked()
        }
    }

    Repeater {
        model: root.game.path

        delegate: Rectangle {
            required property cell modelData

            x: modelData.column * root.cell
            y: modelData.row * root.cell
            width: root.cell
            height: root.cell
            color: "#39424c"
        }
    }

    Repeater {
        model: root.game.creeps

        delegate: Item {
            id: view

            required property Creep creep

            x: creep.x / 1000 * root.cell
            y: creep.y / 1000 * root.cell
            width: root.cell
            height: root.cell

            Rectangle {
                anchors.centerIn: parent
                width: root.cell / 2
                height: width
                radius: width / 2
                color: view.creep.slowed ? "#6fa8dc" : "#c8553d"
            }

            Rectangle {
                x: root.cell / 4
                y: 6
                width: root.cell / 2 * view.creep.healthRatio
                height: 4
                color: "#8fbf6a"
            }

            MouseArea {
                anchors.fill: parent
                onClicked: view.creep.hit(10)
            }
        }
    }

    Row {
        x: 10
        y: 10
        spacing: 12

        Button {
            text: "next wave"
            enabled: root.game.phase === Game.Phase.building
            onClicked: root.game.startWave()
        }

        Button {
            text: root.game.paused ? "resume" : "pause"
            onClicked: root.game.paused = !root.game.paused
        }

        Repeater {
            model: [1, 2, 4]

            delegate: Button {
                required property int modelData

                text: modelData + "x"
                enabled: root.game.speed !== modelData
                onClicked: root.game.speed = modelData
            }
        }

        Label {
            text: "gold " + root.game.gold + "  lives " + root.game.lives + "  score " + root.game.score
        }

        Label {
            text: root.game.summary + ", " + Math.round(100 * root.game.progress) + "%"
        }
    }
}
