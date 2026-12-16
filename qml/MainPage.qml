/*
    ThumbTerm Copyright Olli Vanhoja
    FingerTerm Copyright 2011-2012 Heikki Holstila <heikki.holstila@gmail.com>
    ToeTerm Copyright 2018 ROZZ, 2019-2022 Matti Viljanen <matti.viljanen@kapsi.fi>

    This file is part of ToeTerm.

    ToeTerm is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 2 of the License, or
    (at your option) any later version.

    ToeTerm is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with ToeTerm.  If not, see <http://www.gnu.org/licenses/>.
*/

import QtQuick 2.0
import "TerminalTaps.js" as TerminalTaps
import TextRender 1.0
import Sailfish.Silica 1.0
import Nemo.Notifications 1.0

Page {
    id: page
    property Item windowItem: window
    property Item textRenderItem: textrender
    property Item lineViewItem: lineView
    property Item keyboardItem: vkb
    allowedOrientations: Orientation.All
    property bool settingsActionsOpened: false
    property bool settingsUrlsOpened: false
    property bool settingsLayoutsOpened: false
    property bool settingsColorsOpened: false
    property bool settingsSettingsOpened: false
    property Item bgDrawItem: bgDraw
    property Timer bgTimerItem: bgColorTimer
    property string settingsPagePath: Qt.resolvedUrl("SettingsMenu.qml")

    onStatusChanged: {
        if(status === PageStatus.Active) {
            multiTouchArea.doubleTapSelect = util.settingsValueBool("ui/doubleTapSelect");
            allowedOrientations = (parseInt(util.settingsValue("ui/allowedOrientations")) & Orientation.All)
            lineView.anchorToTop = util.settingsValueBool("ui/dockLineviewToTop")
            fadeTimer.interval = util.settingsValue("ui/keyboardFadeOutDelay")
        }
    }

    Rectangle {
        property int fontSize: 14*pixelRatio

        property int fadeOutTime: 80
        property int fadeInTime: 350
        property real pixelRatio: appWindow.width / 540

        // layout constants
        property int buttonWidthSmall: 60*pixelRatio
        property int buttonWidthLarge: 180*pixelRatio
        property int buttonWidthHalf: 90*pixelRatio

        property int buttonHeightSmall: 48*pixelRatio
        property int buttonHeightLarge: 68*pixelRatio

        property int headerHeight: 20*pixelRatio

        property int radiusSmall: 5*pixelRatio
        property int radiusMedium: 10*pixelRatio
        property int radiusLarge: 15*pixelRatio

        property int paddingSmall: 5*pixelRatio
        property int paddingMedium: 10*pixelRatio

        property int fontSizeSmall: 14*pixelRatio
        property int fontSizeLarge: 24*pixelRatio

        property int uiFontSize: util.uiFontSize()*pixelRatio

        property int scrollBarWidth: 6*pixelRatio

        anchors.fill: parent

        id: window
        objectName: "window"

        color: "transparent"

        property string hcolor: Theme.highlightColor

        Rectangle {
            id: bgDraw
            anchors.fill: parent
            visible: false
            z: 0
        }

        Timer {
            id: bgColorTimer
            running: true
            repeat: false
            interval: 0
            onTriggered: {
                bgDraw.color = "#" + textrender.getColor("colors/bgColor");
                bgDraw.visible = util.settingsValueBool("ui/showBackground");
                if (util.settingsValueBool("ui/showBackground")) {
                    vkb.backgroundColorActive = Theme.rgba("#" + textrender.getColor("colors/vkbBgColor"), Theme.highlightBackgroundOpacity * 1.5);
                    vkb.keyHilightBgColor = Theme.rgba("#" + textrender.getColor("colors/vkbBgColor"), Theme.highlightBackgroundOpacity * 2.25);
                    lineView.color = Theme.rgba("#" + textrender.getColor("colors/vkbBgColor"), Theme.highlightBackgroundOpacity * 1.5);
                    lineView.fgColor = "#" + textrender.getColor("colors/fgColor");
                } else {
                    vkb.backgroundColorActive = Theme.rgba(Theme.highlightBackgroundColor, Theme.highlightBackgroundOpacity * 0.5);
                    vkb.keyHilightBgColor = Theme.rgba(Theme.highlightBackgroundColor, Theme.highlightBackgroundOpacity);
                    lineView.color = Theme.rgba(Theme.highlightBackgroundColor, Theme.highlightBackgroundOpacity * 0.5);
                    lineView.fgColor = "#ffffff";
                }
            }
        }

        Image {
            // terminal buffer scroll indicator
            source: "image://theme/icon-m-enter-close"
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
            visible: textrender.showBufferScrollIndicator
            z: 5
        }

        Rectangle {
            // bell
            id: bellBg
            anchors.fill: parent
            color: "white"
            opacity: 0
            Behavior on opacity {
                NumberAnimation { duration: 80; easing.type: Easing.InOutQuad }
            }
            z: 1
        }

        TextRender {
            id: textrender
            objectName: "textrender"
            x: 0
            y: 0
            height: parent.height
            width: parent.width
            myWidth: width
            myHeight: height
            opacity: 1.0
            property int duration: 0;
            property int cutAfter: height

            Behavior on opacity {
                NumberAnimation { duration: textrender.duration; easing.type: Easing.InOutQuad }
            }

            Behavior on y {
                NumberAnimation { duration: textrender.duration; easing.type: Easing.InOutQuad }
            }

            onFontSizeChanged: {
                lineView.fontPointSize = textrender.fontPointSize;
            }

            onCutAfterChanged: {
                // this property is used in the paint function, so make sure that the element gets
                // painted with the updated value (might not otherwise happen because of caching)
                textrender.redraw();
            }

            z: 10
        }

        Timer {
            id: fadeTimer
            running: false
            repeat: false
            interval: util.settingsValue("ui/keyboardFadeOutDelay")
            onTriggered: {
                window.sleepVKB();
            }
        }

        Timer {
            id: bellTimer
            running: false
            repeat: false
            interval: 80
            onTriggered: {
                bellBg.opacity = 0
            }
        }

        Connections {
            target: util
            onVisualBell: {
                window.visualBell();
            }
            onGestureNotify: {
                textNotify.text = msg.replace("_"," ");
                textNotifyAnim.enabled = false;
                textNotify.opacity = 1.0;
                textNotifyAnim.enabled = true;
                textNotify.opacity = 0;
            }
            onWindowTitleChanged: {
                appWindow.windowTitle = util.currentWindowTitle()
            }
        }

        function vkbKeypress(key,modifiers) {

            // Keep the terminal visible when scrolling with arrows or page keys.
            if (vkb.active || !vkb.isNavigationKey(key))
                wakeVKB();
            term.keyPress(key,modifiers);
        }

        function wakeVKB()
        {
            if(!vkb.visibleSetting)
                return;

            lineView.duration = window.fadeOutTime;
            textrender.duration = window.fadeOutTime;

            if (util.settingsValue("ui/keyboardFadeOutDelay") > 0)
            {
                fadeTimer.restart();
            }

            vkb.active = true;
            lineView.setVisibility(vkb.active);
            util.updateSwipeLock(!vkb.active);
            setTextRenderAttributes();
            updateGesturesAllowed();
        }

        function sleepVKB()
        {
            textrender.duration = window.fadeInTime;
            lineView.duration = window.fadeInTime;
            vkb.active = false;
            lineView.setVisibility(vkb.active);
            util.updateSwipeLock(!vkb.active);
            setTextRenderAttributes();
            updateGesturesAllowed();
        }

        function setTextRenderAttributes()
        {
            if(util.settingsValue("ui/vkbShowMethod")==="move")
            {
                vkb.visibleSetting = true;
                textrender.opacity = 1.0;
                if(vkb.active) {
                    var move = textrender.cursorPixelPos().y + textrender.fontHeight/2 + textrender.fontHeight;//*util.settingsValue("ui/showExtraLinesFromCursor");
                    if(move < vkb.y) {
                        textrender.y = 0;
                        textrender.cutAfter = vkb.y;
                    } else {
                        textrender.y = 0 - move + vkb.y
                        textrender.cutAfter = move;
                    }
                } else {
                    textrender.cutAfter = textrender.height;
                    textrender.y = 0;
                }
            }
            else if(util.settingsValue("ui/vkbShowMethod")==="fade")
            {
                vkb.visibleSetting = true;
                textrender.cutAfter = textrender.height;
                textrender.y = 0;
                if(vkb.active)
                    textrender.opacity = 0.5;
                else
                    textrender.opacity = 1.0;
            }
            else // "off" (vkb disabled)
            {
                vkb.visibleSetting = false;
                textrender.cutAfter = textrender.height;
                textrender.y = 0;
                textrender.opacity = 1.0;
            }
        }

        function displayBufferChanged()
        {
            lineView.lines = term.printableLinesFromCursor(util.settingsValue("ui/showExtraLinesFromCursor"), false);
            appWindow.lines = term.printableLinesFromCursor(30, true);
            lineView.cursorX = textrender.cursorPixelPos().x;
            lineView.cursorWidth = textrender.cursorPixelSize().width;
            lineView.cursorHeight = textrender.cursorPixelSize().height;
            setTextRenderAttributes();
        }

        Component.onCompleted: {
            util.updateSwipeLock(vkb.active);
        }

        Notification {
            id: errorNotification
            summary: qsTr("An error occurred")
        }

        function showErrorMessage(string)
        {
            errorNotification.body = string;
            errorNotification.publish()
        }

        function visualBell()
        {
            bellBg.opacity = 0.1;
            bellTimer.start();
        }

        function updateGesturesAllowed()
        {
            if(vkb.active)
                util.allowGestures = false;
            else
                util.allowGestures = true;
        }

        function lockModeStringToQtEnum(stringMode) {
            switch (stringMode) {
            case "auto":
                return Orientation.Automatic
            case "landscape":
                return Orientation.LockLandscape
            case "portrait":
                return Orientation.LockPortrait
            }
        }

        function getOrientationLockMode()
        {
            var stringMode = util.settingsValue("ui/orientationLockMode");
            page.orientation = lockModeStringToQtEnum(stringMode)
        }

        function setOrientationLockMode(mode_) {
            util.setSettingsValue("ui/orientationLockMode", mode_);
            page.orientation = lockModeStringToQtEnum(mode_)
        }
    }

    Text {
        // shows large text notification in the middle of the screen (for gestures)
        id: textNotify
        anchors.centerIn: parent
        color: Theme.highlightColor
        z: 100
        opacity: 0
        text: ""
        font.pointSize: 40*window.pixelRatio
        Behavior on opacity {
            id: textNotifyAnim
            NumberAnimation { duration: 500; }
        }
    }

    Text {
        // visual key press feedback...
        // easier to work with the coordinates if it's here and not under keyboard element
        id: visualKeyFeedbackRect
        color: bgDraw.visible ? bgDraw.color : Theme.primaryColor
        font.pointSize: Theme.fontSizeLarge
        visible: false
        z: 200

        property int newX
        onNewXChanged: {
            // Language box? Always center.
            if(text.length > 1) {
                x = (parent.width / 2) - (width / 2)
                return
            }

            // One key? Make sure it's shown fully.
            if(newX - Theme.paddingLarge < 0)
                x = Theme.paddingLarge
            else if(newX + width + Theme.paddingLarge > parent.width)
                x = parent.width - width - Theme.paddingLarge
            else
                x = newX
            return
        }

        // Use newY for consistency
        property int newY
        y: newY

        Rectangle {
            anchors.centerIn: parent
            height: parent.height + Theme.paddingLarge
            width: Math.max(parent.width + Theme.paddingLarge, height * 0.8)
            radius: 5
            color: bgDraw.visible ? vkb.keyFgColor : Theme.highlightBackgroundColor
            clip: false
            z: -1
        }
    }

    Lineview {
        id: lineView

        states: [
            State {
                name: 'landscape';
                when: lineView.anchorToTop === false
                AnchorChanges {
                    target: lineView
                    anchors.top: undefined
                    anchors.bottom: vkb.top
                }
            }
        ]

        property bool anchorToTop: true
        anchors.top: parent.top
        anchors.topMargin: undefined
        z: 20
        property int duration: 0;
        onFontPointSizeChanged: lineView.setVisibility(vkb.active)
    }

    Keyboard {
        id: vkb
        keyFgColor: bgDraw.visible ? lineView.fgColor : Theme.primaryColor
        property bool visibleSetting: true
        x: 0
        y: parent.height-vkb.height
        visible: visibleSetting
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
    }

    function showLayoutSwitcher(key) {
        var mappedCoord = window.mapFromItem(key, 0, 0);
        visualKeyFeedbackRect.newX = mappedCoord.x - (visualKeyFeedbackRect.width-key.width)/2
        visualKeyFeedbackRect.newY = mappedCoord.y - key.height*2.5
        visualKeyFeedbackRect.visible = true;
    }

    function setLayoutSwitcherText(kbdl) {
        kbdl = kbdl.charAt(0).toUpperCase() + kbdl.slice(1).replace("_"," ")
        visualKeyFeedbackRect.text = kbdl
        window.wakeVKB();
    }

    // area that handles gestures/select/scroll modes and vkb-keypresses
    MultiPointTouchArea {
        id: multiTouchArea
        anchors.fill: parent
        property int firstTouchId: -1
        property bool trackTerminalGesture: false
        property var pressedKeys: ({})
        property bool doubleTapSelect: false
        property var taps: new TerminalTaps.Sequence()
        readonly property real tapDistance: Math.max(12, 16 * window.pixelRatio)

        Timer {
            id: singleTap
            interval: 350
            onTriggered: multiTouchArea.toggleKeyboard()
        }

        function toggleKeyboard() {
            if (vkb.active)
                window.sleepVKB();
            else if (util.settingsValue("ui/dragMode") !== "select")
                window.wakeVKB();
        }

        function terminalArea(y) {
            return (!vkb.visible || y < vkb.y) &&
                    !(lineView.visible && y >= lineView.y && y < lineView.y + lineView.height);
        }

        Connections {
            target: page
            onStatusChanged: {
                if (page.status !== PageStatus.Active)
                    multiTouchArea.taps.cancel(singleTap);
            }
        }

        property real spaceXswipe;
        property int spaceTouchId: -1
        onPressed: {
            touchPoints.forEach(function (touchPoint) {
                var t_y = touchPoint.y + y;
                var key = vkb.visible ? vkb.keyAt(touchPoint.x, t_y) : null;
                if (multiTouchArea.firstTouchId == -1) {
                    multiTouchArea.firstTouchId = touchPoint.pointId;

                    if (Object.keys(pressedKeys).length === 0) {
                        var eligible = doubleTapSelect && terminalArea(t_y);
                        if (taps.press(eligible, touchPoint.x, t_y, Date.now(), tapDistance, singleTap))
                            toggleKeyboard();
                        if (eligible && vkb.active && fadeTimer.running)
                            fadeTimer.restart();
                    }

                    // Sliding off Backspace or Enter cancels the tap, even in gesture mode.
                    trackTerminalGesture = !key || !vkb.isEnterOrBackspace(key.currentCode);
                    if (trackTerminalGesture)
                        util.mousePress(touchPoint.x, t_y);
                } else {
                    taps.cancel(singleTap);
                }

                if (key !== null) {
                    if (key.code === 0x20 && spaceTouchId === -1) {
                        if (vkb.previewKey)
                            vkb.hideKeyPreview(vkb.previewKey);
                        spaceXswipe = touchPoint.x;
                        spaceTouchId = touchPoint.pointId;
                    }
                    key.handlePress(multiTouchArea, touchPoint.x, t_y);
                }
                multiTouchArea.pressedKeys[touchPoint.pointId] = key;
            });
        }
        onUpdated: {
            touchPoints.forEach(function (touchPoint) {
                var t_y = touchPoint.y + y;
                if (multiTouchArea.firstTouchId === touchPoint.pointId) {
                    taps.move(terminalArea(t_y), touchPoint.x, t_y, tapDistance);
                    if (trackTerminalGesture && !taps.tracking)
                        util.mouseMove(touchPoint.x, t_y);
                }

                var key = multiTouchArea.pressedKeys[touchPoint.pointId];
                if (!key)
                    return;
                if (spaceTouchId === touchPoint.pointId) {
                    var hoveredKey = vkb.keyAt(touchPoint.x, t_y);
                    if (hoveredKey !== key)
                        key.handleCancel();
                    var dx = touchPoint.x - spaceXswipe;
                    if (hoveredKey && keyLoader.availableLayouts().length > 1) {
                        if (Math.abs(dx) > 50) {
                            setLayoutSwitcherText(vkb.getLayoutNameAtPos(dx > 0 ? -1 : 1));
                            showLayoutSwitcher(key);
                        } else if (visualKeyFeedbackRect.visible) {
                            setLayoutSwitcherText(util.settingsValue("ui/keyboardLayout"));
                        }
                    }
                } else if (!key.handleMove(multiTouchArea, touchPoint.x, t_y)) {
                    key = vkb.keyAt(touchPoint.x, t_y);
                    if (key)
                        key.handlePress(multiTouchArea, touchPoint.x, t_y);
                    pressedKeys[touchPoint.pointId] = key;
                }
            });
        }
        onCanceled: {
            taps.cancel(singleTap);
            for (var pointId in pressedKeys) {
                var key = pressedKeys[pointId];
                if (key)
                    key.handleCancel();
            }
            pressedKeys = ({});
            firstTouchId = -1;
            spaceTouchId = -1;
            visualKeyFeedbackRect.visible = false;
        }
        onReleased: {
            touchPoints.forEach(function (touchPoint) {
                var t_y = touchPoint.y + y;
                var t_y2 = touchPoint.startY + y;
                if (multiTouchArea.firstTouchId === touchPoint.pointId) {
                    taps.move(terminalArea(t_y), touchPoint.x, t_y, tapDistance);
                    var action = taps.release(Date.now(), touchPoint.x, t_y, singleTap);
                    if (action === "double") {
                        util.selectToken(textrender.cellAt(mapToItem(textrender, touchPoint.x, t_y)));
                    } else if (action === "single") {
                        toggleKeyboard();
                    } else if (action === "drag") {
                        if ((!doubleTapSelect || !terminalArea(t_y2)) &&
                                t_y < vkb.y && t_y2 < vkb.y && Math.abs(t_y - t_y2) < 20)
                            toggleKeyboard();
                        if (trackTerminalGesture)
                            util.mouseRelease(touchPoint.x, t_y);
                    }
                    multiTouchArea.firstTouchId = -1;
                }

                var key = multiTouchArea.pressedKeys[touchPoint.pointId];
                if (spaceTouchId === touchPoint.pointId) {
                    var dx = touchPoint.x - spaceXswipe;
                    var swiped = Math.abs(dx) > 50;
                    var switchLayout = swiped && vkb.keyAt(touchPoint.x, t_y) &&
                                       keyLoader.availableLayouts().length > 1;
                    if (key)
                        key.handleRelease(multiTouchArea, touchPoint.x, t_y, swiped);
                    spaceTouchId = -1;
                    visualKeyFeedbackRect.visible = false;
                    if (switchLayout) {
                        if (dx > 0)
                            vkb.nextLayout();
                        else
                            vkb.prevLayout();
                    }
                } else if (key) {
                    key.handleRelease(multiTouchArea, touchPoint.x, t_y);
                }
                delete multiTouchArea.pressedKeys[touchPoint.pointId];
            });
        }
    }

    SelectionControls {
        id: selectionControls
        z: 25
        renderer: textrender
        previewBackground: bgDraw.color
        width: parent.width
        y: lineView.visible && lineView.anchorToTop ? lineView.height : 0
        height: Math.max(0, (lineView.visible && !lineView.anchorToTop ? lineView.y :
                            vkb.visible ? vkb.y : parent.height) - y)
        Connections {
            target: page
            onStatusChanged: if (page.status !== PageStatus.Active) selectionControls.extending = false
        }
    }

    // Top right corner light item.
    // Inspired by /usr/lib/qt5/qml/Sailfish/Silica/TextSwitch.qml
    Item {
        width: Theme.iconSizeExtraLarge / 2
        height: Theme.iconSizeExtraLarge
        z: 100
        y: -height * 0.075
        anchors.right: parent.right
        GlassItem {
            id: glass
            z: 1
            anchors {
                left: parent.left
                top: parent.top
            }
            width: Theme.iconSizeExtraLarge
            height: Theme.iconSizeExtraLarge
        }
        MouseArea {
            z: 2
            anchors.fill: parent
            onClicked: pageStack.push(settingsPagePath)
        }
    }
}
