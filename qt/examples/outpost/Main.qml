pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Window
import Reflex.Outpost

Window {
    id: root

    readonly property int cell: 60

    property CreepModel creeps: CreepModel {}

    width: 12 * cell
    height: 8 * cell
    visible: true
    title: "Outpost, " + root.creeps.count + " creeps"
    color: "#20262d"

    Component.onCompleted: {
        for (let row = 1; row < 7; row += 2)
            root.creeps.spawn(row * 1000, row * 1000, 10 * row)
    }

    Repeater {
        model: root.creeps

        delegate: Rectangle {
            id: view

            required property Creep creep
            required property int index

            x: creep.x / 1000 * root.cell
            y: creep.y / 1000 * root.cell
            width: root.cell
            height: root.cell
            radius: root.cell / 2
            color: "#c8553d"

            Text {
                anchors.centerIn: parent
                color: "#f2f2f2"
                text: "" + view.creep.health
            }

            MouseArea {
                anchors.fill: parent
                acceptedButtons: Qt.LeftButton | Qt.RightButton
                onClicked: mouse => {
                    if (mouse.button === Qt.RightButton)
                        root.creeps.remove(view.index)
                    else
                        view.creep.moveTo(view.creep.x + 1000, view.creep.y)
                }
            }
        }
    }
}
