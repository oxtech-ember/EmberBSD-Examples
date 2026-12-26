// SPDX-License-Identifier: BSD-2-Clause
// Copyright (c) 2026 EmberBSD contributors.
// A value in percent. The scale starts at the left end of the area, so that a
// touch gives the value.
import QtQuick

Rectangle {
    id: row
    property string title
    property int value
    property int least: 0
    signal moved(int to)
    signal done()
    x: 28; width: 424; height: 94; radius: 18; color: app.card
    BoldText { x: 20; y: 15; width: 290; elide: Text.ElideRight; text: row.title }
    BoldText { x: 304; y: 15; width: 100; horizontalAlignment: Text.AlignRight; color: app.muted; text: row.value + " %" }
    Rectangle { x: 20; y: 60; width: 384; height: 8; radius: 4; color: app.cardOn }
    Rectangle { x: 20; y: 60; width: Math.floor(row.value * 384 / 100); height: 8; radius: 4; color: app.orange; visible: row.value > 2 }
    Rectangle { x: 20 + Math.floor(row.value * 356 / 100); y: 50; width: 28; height: 28; radius: 14; color: app.cream }
    MouseArea {
        x: 20; y: 40; width: 384; height: 50; preventStealing: true
        onPressed: (mouse) => row.moved(Math.max(row.least, Math.min(100, Math.floor(mouse.x * 100 / 384))))
        onPositionChanged: (mouse) => row.moved(Math.max(row.least, Math.min(100, Math.floor(mouse.x * 100 / 384))))
        onReleased: row.done()
    }
}
