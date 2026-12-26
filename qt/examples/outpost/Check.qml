pragma ComponentBehavior: Bound

import QtQml
import Reflex.Outpost

QtObject {
    id: root

    property string summary: ""

    property CreepModel creeps: CreepModel {}

    component View: QtObject {
        required property Creep creep
        required property int index

        readonly property int x: creep.x
        readonly property int y: creep.y

        onXChanged: root.note("row " + index + " x " + x)
        onYChanged: root.note("row " + index + " y " + y)
    }

    readonly property int count: creeps.count

    onCountChanged: note("count " + count)

    property Instantiator views: Instantiator {
        id: watcher

        active: false
        model: root.creeps

        delegate: View {}

        onObjectAdded: (index, object) => root.note("add " + index + " of " + root.creeps.count)
        onObjectRemoved: (index, object) => root.note("remove " + index + " health " + (object as View).creep.health
                                              + " left " + root.creeps.count)
    }

    function note(text: string) {
        summary += (summary === "" ? "" : ", ") + text
    }

    readonly property int crowd: 20

    property Timer collected: Timer {
        interval: 50
        onTriggered: {
            root.disperse()
            root.play()
        }
    }

    function gather() {
        for (let i = 0; i < crowd; ++i)
            creeps.spawn(0, 0, 1)
        gc()
        collected.start()
    }

    function disperse() {
        watcher.active = true
        let health = 0
        for (let i = 0; i < crowd; ++i)
            health += (watcher.objectAt(i) as View).creep.health
        while (creeps.count > 0)
            creeps.remove(0)
        summary = "kept " + health + ", views " + watcher.count
    }

    function play() {
        creeps.spawn(0, 0, 10)
        const middle = creeps.spawn(0, 1000, 20)
        creeps.spawn(0, 2000, 30)
        middle.moveTo(1500, 500)

        creeps.remove(1)
        creeps.remove(1)
        creeps.remove(0)
        creeps.remove(0)
        note("views " + watcher.count)
        Qt.callLater(Qt.exit, 0)
    }

    Component.onCompleted: Qt.callLater(gather)
}
