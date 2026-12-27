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
        spacing: 6

        Repeater {
            model: root.game.maps

            delegate: PushButton {
                required property mapSpec modelData
                required property int index

                text: (index + 1) + "  " + modelData.name + (enabled ? "" : ", win map " + index)
                checked: root.game.map === index + 1
                enabled: index < root.game.mapsOpen
                onClicked: root.game.openMap(index + 1)
            }
        }
    }
}
