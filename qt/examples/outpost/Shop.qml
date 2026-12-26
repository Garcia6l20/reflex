pragma ComponentBehavior: Bound

import QtQuick
import Reflex.Outpost

Column {
    id: root

    required property Game game

    spacing: 8

    Caption {
        text: "Build"
        font.bold: true
    }

    Repeater {
        model: root.game.shop

        delegate: PushButton {
            required property Offer modelData
            required property int index

            width: root.width
            text: (index + 1) + "  " + modelData.name + "  " + modelData.price
            checked: root.game.kind === modelData.kind
            opacity: modelData.affordable ? 1 : 0.4
            onClicked: root.game.kind = modelData.kind
        }
    }
}
