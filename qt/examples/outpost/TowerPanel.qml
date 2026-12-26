pragma ComponentBehavior: Bound

import QtQuick
import Reflex.Outpost

Column {
    id: root

    required property Game game
    required property Tower tower

    readonly property Shooter shooter: tower as Shooter
    readonly property Mortar mortar: tower as Mortar
    readonly property Frost frost: tower as Frost

    spacing: 8

    Caption {
        text: root.tower.name + ", level " + root.tower.level
        font.bold: true
    }

    Caption {
        text: "range " + root.tower.reach
    }

    Caption {
        visible: root.frost === null
        text: "damage " + root.tower.damagePerSecond + " per second"
    }

    Caption {
        visible: root.mortar !== null
        text: "splash " + (root.mortar?.splashPerSecond ?? 0) + " per second"
    }

    Caption {
        visible: root.frost !== null
        text: "slows for " + (root.frost?.hold ?? 0) + " ticks"
    }

    Row {
        visible: root.shooter !== null
        spacing: 4

        Repeater {
            model: [
                { name: "first", mode: Shooter.TargetMode.first },
                { name: "last", mode: Shooter.TargetMode.last },
                { name: "strong", mode: Shooter.TargetMode.strongest }
            ]

            delegate: PushButton {
                required property var modelData

                width: (root.width - 8) / 3
                text: modelData.name
                checked: root.shooter?.mode === modelData.mode
                onClicked: root.shooter.mode = modelData.mode
            }
        }
    }

    PushButton {
        width: root.width
        text: root.tower.upgradeCost > 0 ? "upgrade  " + root.tower.upgradeCost : "last level"
        enabled: root.tower.canUpgrade
        onClicked: root.game.upgrade(root.tower)
    }

    PushButton {
        width: root.width
        text: "sell  " + root.tower.sellValue
        enabled: !root.game.over
        onClicked: root.game.sell(root.tower)
    }
}
