import QtQml
import Reflex.EngineTest

QtObject {
    id: root

    property int heard: 0

    property int reach: probe.offset.dx + probe.offset.dy

    property int offsetNorm2: probe.offset.norm2()

    property int sizeArea: probe.size.width + probe.size.area()

    property int boxVolume: probe.box.area() * probe.box.depth + probe.box.width

    property int following: probe.next(5)

    property Probe probe: Probe {
        id: probe

        level: 41

        onPinged: value => root.heard = value
        onLevelChanged: level => root.levels.push(level)
        onLimitedChanged: value => root.limits.push(value)
        onGaugeChanged: value => root.gauges.push(value)
    }

    property var levels: []

    property int boundLevel: probe.level

    property var gauges: []

    property var limits: []

    property int boundLimit: probe.limited

    property int boundGauge: probe.gauge

    property int held: 0

    property IntHolder holder: IntHolder {
        id: holder

        value: 20

        onDoubled: value => root.held = value
    }

    Component.onCompleted: {
        probe.ping()
        root.levels = []
        probe.raise()
        probe.level = 50
        probe.gauge = 9
        probe.limited = 40
        probe.limited = 50
        probe.limited = undefined
        holder.twice()
        probe.box.width = 8
        probe.box.depth = 9
    }
}
