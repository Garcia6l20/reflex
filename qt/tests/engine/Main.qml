import QtQml
import Reflex.EngineTest

QtObject {
    id: root

    property int heard: 0

    property int reach: probe.offset.dx + probe.offset.dy

    property int offsetNorm2: probe.offset.norm2()

    property int sizeArea: probe.size.width + probe.size.area()

    property int boxVolume: probe.box.area() * probe.box.depth + probe.box.width

    property int coverSum: probe.cover.area() + probe.cover.width + probe.cover.height

    property int trunkSum: probe.trunk.area() + probe.trunk.depth * 10 + probe.trunk.height

    property bool shifted: probe.running === Engine.Gear.top

    property bool inGear: false

    property int paint: Engine.Gloss

    property int following: probe.next(5)

    property Probe probe: Probe {
        id: probe

        level: 41

        onPinged: value => root.heard = value
        onLevelChanged: level => root.levels.push(level)
        onLimitedChanged: value => root.limits.push(value)
        onSpeedChanged: value => root.speeds.push(value)
        onGaugeChanged: value => root.gauges.push(value)
    }

    property var levels: []

    property int boundSpeed: probe.speed

    property var speeds: []

    property int boundReachable: probe.reachable

    property int boundDouble: probe.doubleSpeed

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
        probe.running = Engine.Gear.top
        root.inGear = probe.in_gear(Engine.Gear.top)
        root.levels = []
        probe.raise()
        probe.level = 50
        probe.gauge = 9
        probe.speed = 12
        probe.doubleSpeed = 30
        probe.limited = 40
        probe.limited = 50
        probe.limited = undefined
        holder.twice()
        probe.box.width = 8
        probe.box.depth = 9
        probe.cover.width = 5
        probe.cover.height = 6
        probe.trunk.width = 7
        probe.trunk.depth = 8
        probe.trunk.height = 9
    }
}
