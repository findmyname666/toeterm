// Modified 2026-12-12 for the ToeTerm fork.
import QtQuick 2.0
import Sailfish.Silica 1.0

Dialog {
    allowedOrientations: Orientation.All

    property string title
    property string command
    property string disableOn
    property int index: -1
    property Item actionWorker

    signal updateActions

    canAccept: titleField.acceptableInput && commandField.acceptableInput

    onAccepted: {
        if(index === -1) {
            term.addAction(titleField.text, commandField.text, disableOnField.text)
        }
        else {
            term.updateAction(index, titleField.text, commandField.text, disableOnField.text)
        }
        actionWorker.updateActions()
    }

    SilicaFlickable {
        anchors.fill: parent

        Column {
            width: parent.width
            DialogHeader {
                title: (index < 0) ? qsTr("Add new action") : qsTr("Edit action")
            }
            TextField {
                id: titleField
                text: title
                label: qsTr("Name of the action")
                clip: true
            }
            TextField {
                id: commandField
                text: command
                font.family: "monospace"
                label: qsTr("Command to run")
            }
            TextField {
                id: disableOnField
                text: disableOn
                label: qsTr("Disable action by window title")
            }
            Column {
                x: Theme.paddingLarge
                width: parent.width - (2 * x)
                Label {
                    width: parent.width
                    text: qsTr("Enter the command in one line of text.") + "\n" + qsTr("Here are some helpers:")
                    wrapMode: Text.Wrap
                }

                Label {
                    width: parent.width
                    anchors.horizontalCenter: parent.horizontalCenter
                    font.pixelSize: Theme.fontSizeSmall
                    wrapMode: Text.Wrap
                    text: "Enter: \\n\n\n"+
                          "Ctrl-A: \\x01, Ctrl-B: \\x02, Ctrl-C: \\x03 [...] Ctrl-X: \\x18, Ctrl-Y: \\x19, Ctrl-Z: \\x20 (hex)\n\n"+
                          qsTr("Detach tmux with its default prefix:") + " \\x02d\n\n" +
                          qsTr("In order to pass the ASCii 'escape' \"%1\" to terminal as a string, write it as \"%2\" instead.").arg("\\033").arg("\\!033")
                }
            }
        }
    }
}
