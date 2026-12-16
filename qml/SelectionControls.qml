import QtQuick 2.0
import Sailfish.Silica 1.0

Item {
    id: controls
    property Item renderer
    property color previewBackground: "black"
    property rect selection: term.visibleSelection
    property bool extending: false
    readonly property int cellWidth: renderer.fontWidth
    readonly property int cellHeight: renderer.fontHeight
    readonly property real knob: Math.max(cellHeight, Theme.itemSizeExtraSmall / 2)
    visible: selection.height > 0 && height > 0
    clip: true
    onVisibleChanged: if (!visible) extending = false

    function endpoint(first) {
        var col = selection.x + (first ? 0 : selection.width - 1)
        var row = selection.y + (first ? 0 : selection.height - 1)
        var p = renderer.charsToPixels(Qt.point(col, row))
        return Qt.point(p.x + (first ? 0 : cellWidth),
                        p.y + renderer.y - controls.y + (first ? 0 : cellHeight))
    }
    readonly property point start: endpoint(true)
    readonly property point end: endpoint(false)

    function cell(x, y) {
        var p = mapToItem(renderer, x, Math.max(0, Math.min(height - 1, y)))
        var origin = renderer.charsToPixels(Qt.point(1, 1))
        return renderer.cellAt(Qt.point(Math.max(origin.x, p.x), Math.max(origin.y, p.y)))
    }

    // The pointer stays grabbed by a stationary area while the endpoints move.
    MouseArea {
        id: pointer
        anchors.fill: parent
        preventStealing: true
        property int handle: -1
        property real downX
        property real downY
        property real lastY
        property real offsetX
        property real offsetY
        property bool moved: false

        function distance(x, y, item) {
            if (!item.visible) return Infinity
            var dx = x - item.x - item.width / 2
            var dy = y - item.y - item.height / 2
            return Math.sqrt(dx * dx + dy * dy)
        }
        function adjust() {
            term.moveSelectionEnd(handle === 0, controls.cell(mouseX + offsetX, mouseY + offsetY))
        }
        onPressed: {
            var a = distance(mouse.x, mouse.y, firstKnob)
            var b = distance(mouse.x, mouse.y, lastKnob)
            handle = !extending && Math.min(a, b) <= knob * 0.8 ? (a <= b ? 0 : 1) : -1
            if (handle < 0 && !extending) {
                mouse.accepted = false
                return
            }
            downX = mouse.x
            downY = lastY = mouse.y
            moved = false
            var p = handle === 0 ? start : end
            offsetX = p.x + (handle === 0 ? cellWidth / 2 : -cellWidth / 2) - mouse.x
            offsetY = p.y + (handle === 0 ? cellHeight / 2 : -cellHeight / 2) - mouse.y
        }
        onPositionChanged: {
            if (!pressed) return
            moved = moved || (handle >= 0
                    ? Math.abs(mouse.x - downX) >= cellWidth / 2 || Math.abs(mouse.y - downY) >= cellHeight / 2
                    : Math.abs(mouse.y - downY) + Math.abs(mouse.x - downX) > Theme.paddingMedium)
            if (!moved) return
            if (handle >= 0) adjust()
            else if (extending) {
                var rows = (mouse.y - lastY) / Math.max(1, cellHeight)
                rows = rows > 0 ? Math.floor(rows) : Math.ceil(rows)
                if (rows) {
                    term.scrollSelectionView(rows)
                    lastY += rows * cellHeight
                }
            }
        }
        onReleased: {
            if (handle >= 0 && moved) {
                adjust()
                util.finishNewSelection()
            } else if (extending && !moved) {
                term.extendSelection(controls.cell(mouse.x, mouse.y))
                extending = false
                util.finishNewSelection()
            }
            handle = -1
        }
        onCanceled: handle = -1
        Timer {
            interval: 85
            repeat: true
            running: pointer.pressed && pointer.handle >= 0 && pointer.moved &&
                     (pointer.mouseY < knob / 2 || pointer.mouseY > controls.height - knob / 2)
            onTriggered: {
                term.scrollSelectionView(pointer.mouseY < knob / 2 ? 1 : -1)
                pointer.adjust()
            }
        }
    }

    Rectangle {
        id: firstKnob
        visible: !extending && start.y + cellHeight > 0 && start.y < controls.height
        x: Math.max(0, Math.min(parent.width - width, start.x - width))
        y: Math.max(0, Math.min(parent.height - height, start.y - height))
        width: knob
        height: knob
        radius: knob / 2
        color: Theme.highlightColor
        border.color: Theme.primaryColor
    }
    Rectangle {
        id: lastKnob
        visible: !extending && end.y > 0 && end.y - cellHeight < controls.height
        x: Math.max(0, Math.min(parent.width - width, end.x))
        y: Math.max(0, Math.min(parent.height - height, end.y))
        width: knob
        height: knob
        radius: knob / 2
        color: Theme.highlightColor
        border.color: Theme.primaryColor
    }
    Rectangle {
        anchors.fill: actions
        visible: actions.visible
        color: Theme.rgba(Theme.highlightBackgroundColor, 0.95)
    }
    Row {
        id: actions
        anchors.horizontalCenter: parent.horizontalCenter
        // Pick the clearest of three positions so both handles remain reachable.
        function clearance(top) {
            var gap = controls.height
            var handles = [firstKnob, lastKnob]
            for (var i = 0; i < handles.length; ++i) {
                var h = handles[i]
                if (h.visible && h.x + h.width >= x && h.x <= x + width)
                    gap = Math.min(gap, Math.max(h.y - top - height, top - h.y - h.height))
            }
            return gap
        }
        y: {
            var bottom = Math.max(0, controls.height - height)
            var best = end.y < controls.height / 2 ? bottom : 0
            var other = bottom - best
            if (clearance(other) > clearance(best)) best = other
            if (clearance(bottom / 2) > clearance(best)) best = bottom / 2
            return best
        }
        visible: !extending && !pointer.pressed
        Button {
            text: qsTr("Copy")
            width: Math.min(Theme.itemSizeMedium * 1.6, controls.width * 0.32)
            onClicked: {
                term.copySelectionToClipboard()
                term.clearSelection()
            }
        }
        Button {
            text: qsTr("Extend selection here")
            width: Math.min(Theme.itemSizeMedium * 4, controls.width * 0.68)
            onClicked: controls.extending = true
        }
    }

    // Sample the painted terminal only while a handle is held. The finger
    // positions the lens, but the selected cell determines its contents.
    Loader {
        id: lens
        readonly property bool first: pointer.handle === 0
        readonly property point boundary: first ? controls.start : controls.end
        readonly property real rowCenter: boundary.y + (first ? cellHeight / 2 : -cellHeight / 2)
        readonly property real gap: knob * 1.5
        active: controls.visible && pointer.pressed && pointer.handle >= 0 &&
                cellWidth > 0 && cellHeight > 0 && width > 4 && height > 4 &&
                rowCenter + cellHeight / 2 > 0 && rowCenter - cellHeight / 2 < controls.height
        width: Math.min(controls.width, Math.max(Theme.itemSizeMedium * 3, cellWidth * 20))
        height: Math.min(controls.height / 2, cellHeight * 4 + 4)
        x: Math.max(0, Math.min(controls.width - width, boundary.x - width / 2))
        y: {
            var above = pointer.mouseY - gap - height
            var below = pointer.mouseY + gap
            if (above >= 0) return Math.min(controls.height - height, above)
            if (below + height <= controls.height) return Math.max(0, below)
            return pointer.mouseY < controls.height / 2 ? controls.height - height : 0
        }

        sourceComponent: Rectangle {
            color: controls.previewBackground
            border.width: 2
            border.color: Theme.highlightColor
            ShaderEffectSource {
                anchors.fill: parent
                anchors.margins: parent.border.width
                sourceItem: controls.renderer
                sourceRect: Qt.rect(lens.boundary.x - width / 4,
                                    lens.rowCenter + controls.y - controls.renderer.y - height / 4,
                                    width / 2, height / 2)
                smooth: false
            }
            Rectangle {
                anchors.centerIn: parent
                width: 4
                height: Math.min(parent.height - 4, cellHeight * 2)
                color: "white"
                border.color: "black"
            }
        }
    }
}
