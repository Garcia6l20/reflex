import QtQml
import Reflex.Clock

QtObject {
    id: root

    property Clock clock: Clock {
        id: ticker

        onFinished: Qt.exit(root.countdown === "5 10 9 8 7 6 5 4 3 2 1 0 " ? 0 : 1)
        onReported: text => ticker.observe(text)
    }

    property int remaining: ticker.remaining

    property string countdown: ""

    onRemainingChanged: countdown += remaining + " "

    property string caption: ticker.label

    onCaptionChanged: ticker.observe(Settings.title)

    Component.onCompleted: {
        ticker.run = ticker.widen(ticker.run, 5)
        ticker.shade = Palette.Shade.dark
        ticker.report()
        ticker.start(1)
    }
}
