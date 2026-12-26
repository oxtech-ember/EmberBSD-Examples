// SPDX-License-Identifier: BSD-2-Clause
// Copyright (c) 2026 EmberBSD contributors.
// One of some answers to a question.
import QtQuick

Rectangle {
    id: row
    property string title
    property var names
    property int count
    property int chosen
    signal choose(int which)
    x: 28; width: 424; height: 98; radius: 18; color: app.card
    BoldText { x: 20; y: 15; width: 384; elide: Text.ElideRight; text: row.title }
    Rectangle { x: 20; y: 46; width: 384; height: 40; radius: 14; color: app.background }
    // The mark moves to the new choice.
    Rectangle { id: mark; x: 23 + Math.floor(row.chosen * 384 / row.count); y: 49; width: Math.floor(384 / row.count) - 6; height: 34; radius: 12; color: app.orange
        Behavior on x { NumberAnimation { duration: 200; easing.type: Easing.OutCubic } }
    }
    Repeater {
        model: row.names
        Item {
            x: 20 + index * 384 / row.count; y: 40; width: 384 / row.count; height: 54
            SmallText { y: 17; anchors.horizontalCenter: parent.horizontalCenter; text: modelData; color: row.chosen == index ? app.ink : app.muted }
            MouseArea { anchors.fill: parent; onClicked: row.choose(index) }
        }
    }
}
