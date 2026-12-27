import QtQml
import Reflex.Outpost

QtObject {
    id: root

    property string summary: ""

    property HighScores scores: HighScores {}

    function texts(): string {
        return scores.children.filter(child => child.visible && child instanceof Caption).map(child => child.text).join(", ")
    }

    Component.onCompleted: {
        const button = scores.children.find(child => child instanceof PushButton)
        const seen = [texts() + " [" + button.text + "]"]
        for (let press = 0; press <= Scores.earlier.length; ++press) {
            button.clicked()
            seen.push(texts() + " [" + button.text + "]")
        }
        button.clicked()
        scores.map = 2
        seen.push("map 2 " + texts() + " " + button.visible)
        scores.map = 1
        seen.push(texts() + " [" + button.text + "]")
        summary = seen.join("; ")
    }
}
