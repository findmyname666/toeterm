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
import Sailfish.Silica 1.0

Rectangle {
    id: keyboard
    color: "transparent"

    width: parent.width
    height: childrenRect.height

    property int keyModifiers: 0
    property Key resetSticky: null
    property Key currentStickyPressed: null
    property Key previewKey: null

    property string keyFgColor: Theme.primaryColor
    property string keyHilightBgColor: Theme.rgba(Theme.highlightBackgroundColor, Theme.highlightBackgroundOpacity)
    property string backgroundColorActive: Theme.rgba(Theme.highlightBackgroundColor, Theme.highlightBackgroundOpacity * 0.5)

    property bool active: false

    property int keysPerRow: keyLoader.vkbColumns()
    property real keywidth: keyboard.width/keysPerRow;

    // icon hack
    property var iconReference: {
        ":backspace": "icon-m-enter-next", // mirrored
        ":down": "icon-m-enter-close",
        ":enter": "icon-m-redirect", // mirrored
        ":left": "icon-m-enter-close", // rotated
        ":right": "icon-m-enter-close", // rotated
        ":shift": "icon-m-autocaps",
        ":tab": "icon-m-transfer", // rotated
        ":up": "icon-m-enter-close", // rotated
        "pgdn": "icon-m-page-down",
        "pgup": "icon-m-page-up"
    }

    Component {
        id: keyboardContents
        Column {
            id: col
            x: (keyboard.width-width)/2
            Repeater {
                id: rowRepeater
                model: keyLoader.vkbRows()
                delegate: Row {
                    Repeater {
                        id: colRepeater
                        property int rowIndex: index
                        model: keyLoader.vkbColumns()
                        delegate: Key {
                            property variant keydata: keyLoader.keyAt(colRepeater.rowIndex, index)
                            label: keydata[0]
                            code: keydata[1]
                            label_alt: keydata[2]
                            code_alt: keydata[3]
                            width: keyboard.keywidth * keydata[4]
                            sticky: keydata[5]
                        }
                    }
                }
            }
        }
    }

    Loader {
        id: keyboardLoader
    }

    Component.onCompleted: {
        keyboardLoader.sourceComponent = keyboardContents;
    }

    onActiveChanged: {
        if (!active && previewKey)
            hideKeyPreview(previewKey);
    }

    function showKeyPreview(key) {
        if (multiTouchArea.spaceTouchId !== -1)
            return;
        if (active && key.currentLabel.length === 1 && key.currentLabel !== " ") {
            previewKey = key;
            visualKeyFeedbackRect.text = key.currentLabel;
            var mappedCoord = window.mapFromItem(key, 0, 0);
            visualKeyFeedbackRect.newX = mappedCoord.x - (visualKeyFeedbackRect.width-key.width)/2;
            visualKeyFeedbackRect.newY = mappedCoord.y - key.height*1.5;
            visualKeyFeedbackRect.visible = true;
        } else {
            previewKey = null;
            visualKeyFeedbackRect.visible = false;
        }
    }

    function hideKeyPreview(key) {
        if (previewKey === key) {
            previewKey = null;
            visualKeyFeedbackRect.visible = false;
        }
    }

    function isNavigationKey(key) {
        return key === Qt.Key_Left || key === Qt.Key_Right ||
               key === Qt.Key_Up || key === Qt.Key_Down ||
               key === Qt.Key_PageUp || key === Qt.Key_PageDown;
    }

    function isEnterOrBackspace(key) {
        return key === Qt.Key_Return || key === Qt.Key_Enter || key === Qt.Key_Backspace;
    }

    function reloadLayout()
    {
        if (previewKey)
            hideKeyPreview(previewKey);
        resetSticky = null;
        keyModifiers = 0;
        var ret = keyLoader.loadLayout(util.settingsValue("ui/keyboardLayout"));
        if (!ret) {
            window.showErrorMessage("There was an error loading the keyboard layout. Using the default one instead.");
            util.setSettingsValue("ui/keyboardLayout", "english");
            ret = keyLoader.loadLayout(":/data/english.layout"); //try the default as a fallback (load from resources to ensure it will succeed)
            if (!ret) {
                console.log("keyboard layout fail");
                Qt.quit();
            }
        }
        // makes the keyboard component reload itself with new data
        keyboardLoader.sourceComponent = undefined
        keyboardLoader.sourceComponent = keyboardContents
        updateWidth()
    }

    onWidthChanged: updateWidth()

    function updateWidth() {
        keysPerRow = keyLoader.vkbColumns()
        keywidth = keyboard.width/keysPerRow;
    }

    //borrowed from nemo-keyboard
    //Parameters: (x, y) in view coordinates
    function keyAt(x, y) {
        var item = keyboard
        x -= keyboard.x
        y -= keyboard.y

        while ((item = item.childAt(x, y)) !== null) {
            //return the first "Key" element we find
            if (typeof item.currentCode !== 'undefined') {
                return item
            }

            // Cheaper mapToItem, assuming we're not using anything fancy.
            x -= item.x
            y -= item.y
        }

        return null
    }

    function nextLayout() {
        var layoutName = getLayoutNameAtPos(-1);
        util.setSettingsValue("ui/keyboardLayout", layoutName);
        vkb.reloadLayout();
        layoutName = layoutName.charAt(0).toUpperCase() + layoutName.slice(1);
        util.notifyText(layoutName);
    }

    function prevLayout() {
        var layoutName = getLayoutNameAtPos(1);
        util.setSettingsValue("ui/keyboardLayout", layoutName);
        vkb.reloadLayout();
        layoutName = layoutName.charAt(0).toUpperCase() + layoutName.slice(1);
        util.notifyText(layoutName);
    }

    function getLayoutNameAtPos(pos) {
        var layoutsList = keyLoader.availableLayouts();
        var layoutIndex = layoutsList.indexOf(util.settingsValue("ui/keyboardLayout")) + pos;
        if (layoutIndex < 0) {
            layoutIndex = layoutsList.length - 1;
        } else if (layoutIndex >= layoutsList.length) {
            layoutIndex = 0;
        }
        return layoutsList[layoutIndex];
    }
}
