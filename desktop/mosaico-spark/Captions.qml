// SPDX-License-Identifier: BSD-2-Clause
// Copyright (c) 2026 EmberBSD contributors.
// The words of the main page and of the camera. The font of the Runtime is not good
// enough for them, so make-art.py draws them as pictures in each language.
import QtQuick

Item {
    width: 480; height: 480
    Text { id: hello; text: qsTr("What shall we explore?") }
    Text { id: free; text: qsTr("The slot is free.\nPower off, then unplug.") }
    Text { id: deaf; text: qsTr("You turned this off.\nThe settings turn it on.") }
    Text { id: talk; text: qsTr("Talk") }
    Text { id: aim; text: qsTr("Show me") }
    Text { id: wait; text: qsTr("Opening my eye") }
    Text { id: none; text: qsTr("I see no camera") }
    Text { id: shot; text: qsTr("Take a photo") }
    Text { id: use; text: qsTr("Use this one") }
    Text { id: retake; text: qsTr("Again") }
}
