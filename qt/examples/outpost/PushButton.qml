import QtQuick

Rectangle {
    id: root

    property alias text: caption.text
    property bool checked: false

    signal clicked

    implicitWidth: caption.implicitWidth + 24
    implicitHeight: 30
    radius: 4
    color: checked ? "#c8963d" : pointer.containsMouse ? "#5d7d9c" : "#4d6a86"
    opacity: enabled ? 1 : 0.4

    Caption {
        id: caption

        anchors.centerIn: parent
    }

    MouseArea {
        id: pointer

        anchors.fill: parent
        hoverEnabled: true
        onClicked: root.clicked()
    }
}
