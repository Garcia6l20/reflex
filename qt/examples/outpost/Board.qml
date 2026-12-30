pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Shapes
import Reflex.Outpost

Rectangle {
    id: root

    required property Game game

    readonly property real cellSize: Math.min(width / game.columns, height / game.rows)

    color: "#2b3f33"

    function hover(mouse: MouseEvent) {
        game.hovered = {
            column: Math.floor(mouse.x / cellSize),
            row: Math.floor(mouse.y / cellSize)
        }
    }
    clip: true

    component Ring: Rectangle {
        required property Tower tower

        x: (tower.place.column + 0.5) * root.cellSize - radius
        y: (tower.place.row + 0.5) * root.cellSize - radius
        width: 2 * radius
        height: 2 * radius
        radius: tower.reach * root.cellSize
        color: "#18ffffff"
        border.color: "#60ffffff"
    }

    Repeater {
        model: root.game.roads

        delegate: Repeater {
            required property road modelData

            model: modelData.cells

            delegate: Rectangle {
                required property cell modelData

                x: modelData.column * root.cellSize
                y: modelData.row * root.cellSize
                width: root.cellSize
                height: root.cellSize
                color: "#8a7a5c"
            }
        }
    }

    Repeater {
        model: root.game.roads

        delegate: Shape {
            id: way

            required property road modelData

            ShapePath {
                strokeColor: "#a5956f"
                strokeWidth: 4
                fillColor: "transparent"
                joinStyle: ShapePath.RoundJoin

                PathPolyline {
                    path: way.modelData.cells.map(place => Qt.point((place.column + 0.5) * root.cellSize,
                                                                    (place.row + 0.5) * root.cellSize))
                }
            }
        }
    }

    Repeater {
        model: root.game.columns * root.game.rows

        delegate: Rectangle {
            required property int index

            x: index % root.game.columns * root.cellSize
            y: Math.floor(index / root.game.columns) * root.cellSize
            width: root.cellSize
            height: root.cellSize
            color: "transparent"
            border.color: "#14000000"
        }
    }

    MouseArea {
        anchors.fill: parent
        hoverEnabled: true
        onPositionChanged: mouse => root.hover(mouse)
        onPressed: mouse => root.hover(mouse)
        onExited: root.game.hovered = { column: -1, row: -1 }
        onClicked: root.game.selected = root.game.build(root.game.kind, root.game.hovered.column, root.game.hovered.row)
    }

    Rectangle {
        x: root.game.hovered.column * root.cellSize
        y: root.game.hovered.row * root.cellSize
        width: root.cellSize
        height: root.cellSize
        visible: root.game.hovered.column >= 0
        color: root.game.canBuildHere ? "#408fbf6a" : "#40c8553d"
        border.color: root.game.canBuildHere ? "#8fbf6a" : "#c8553d"
    }

    Repeater {
        model: root.game.towers

        delegate: Ring {
            visible: root.game.rangesShown
            opacity: 0.4
        }
    }

    Repeater {
        model: root.game.selected === null ? [] : [root.game.selected]

        delegate: Ring {
            required property Tower modelData

            tower: modelData
            border.width: 2
        }
    }

    Repeater {
        model: root.game.creeps

        delegate: Item {
            id: creepView

            required property Creep creep

            x: creep.column * root.cellSize
            y: creep.row * root.cellSize
            width: root.cellSize
            height: root.cellSize

            Rectangle {
                anchors.centerIn: parent
                width: root.cellSize * creepView.creep.spec.size
                height: width
                radius: width / 2
                color: creepView.creep.slowed ? "#6fa8dc" : "#c8553d"
                border.color: creepView.creep.spec.armour > 0 ? "#d9d9d9" : "#40000000"
                border.width: creepView.creep.spec.armour > 0 ? 3 : 1
            }

            Rectangle {
                anchors.horizontalCenter: parent.horizontalCenter
                y: root.cellSize * 0.12
                width: root.cellSize * 0.42
                height: 4
                color: "#60000000"

                Rectangle {
                    width: parent.width * creepView.creep.healthRatio
                    height: parent.height
                    color: "#8fbf6a"
                }
            }
        }
    }

    Repeater {
        model: root.game.shells

        delegate: Item {
            required property Shell shell

            x: shell.column * root.cellSize
            y: shell.row * root.cellSize
            z: 1
            width: root.cellSize
            height: root.cellSize

            Rectangle {
                anchors.centerIn: parent
                width: root.cellSize * 0.2
                height: width
                radius: width / 2
                color: "#202020"
                border.color: "#c8963d"
            }
        }
    }

    Repeater {
        model: root.game.towers

        delegate: Item {
            id: towerView

            required property Tower tower

            readonly property color tint: tower.kind === Outpost.TowerKind.gun
                                          ? "#d9d9d9"
                                          : tower.kind === Outpost.TowerKind.frost ? "#6fa8dc" : "#c8963d"

            x: tower.place.column * root.cellSize
            y: tower.place.row * root.cellSize
            width: root.cellSize
            height: root.cellSize

            Shape {
                id: shot

                property real toX: 0
                property real toY: 0

                opacity: 0

                ShapePath {
                    strokeColor: towerView.tint
                    strokeWidth: 3
                    startX: root.cellSize / 2
                    startY: root.cellSize / 2

                    PathLine {
                        x: shot.toX
                        y: shot.toY
                    }
                }

                NumberAnimation on opacity {
                    id: fade

                    running: false
                    from: 1
                    to: 0
                    duration: 250
                }
            }

            Rectangle {
                id: ring

                anchors.centerIn: parent
                width: 2 * radius
                height: width
                radius: towerView.tower.reach * root.cellSize
                color: "transparent"
                border.color: towerView.tint
                border.width: 3
                opacity: 0

                NumberAnimation on opacity {
                    id: ripple

                    running: false
                    from: 1
                    to: 0
                    duration: 400
                }
            }

            Rectangle {
                anchors.fill: parent
                anchors.margins: root.cellSize * 0.14
                radius: towerView.tower.kind === Outpost.TowerKind.frost ? width / 2 : 4
                color: towerView.tint
                border.color: root.game.selected === towerView.tower ? "#ffffff" : "#80000000"
                border.width: 2

                Caption {
                    anchors.centerIn: parent
                    color: "#202020"
                    font.bold: true
                    text: towerView.tower.level
                }
            }

            Connections {
                target: towerView.tower as Gun

                function onFired(creep: Creep) {
                    shot.toX = (creep.column - towerView.tower.place.column + 0.5) * root.cellSize
                    shot.toY = (creep.row - towerView.tower.place.row + 0.5) * root.cellSize
                    fade.restart()
                }
            }

            Connections {
                target: towerView.tower as Frost

                function onPulsed() {
                    ripple.restart()
                }
            }

            MouseArea {
                anchors.fill: parent
                onClicked: root.game.selected = towerView.tower
            }
        }
    }
}
