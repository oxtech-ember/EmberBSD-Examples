// SPDX-License-Identifier: BSD-2-Clause
// Copyright (c) 2026 EmberBSD contributors.
import QtQuick

Rectangle {
    id: row
    property string title
    property string value
    property bool on
    signal toggled()
    x: 28; width: 424; height: row.value == "" ? 60 : 76; radius: 18; color: app.card
    BoldText { x: 20; y: row.value == "" ? 19 : 15; width: 310; elide: Text.ElideRight; text: row.title }
    SmallText { x: 20; y: 43; width: 310; elide: Text.ElideRight; text: row.value }
    Rectangle { x: 348; y: row.value == "" ? 14 : 22; width: 58; height: 32; radius: 16; color: row.on ? app.mint : app.cardOn }
    Rectangle { id: knob; x: row.on ? 377 : 351; y: row.value == "" ? 17 : 25; width: 26; height: 26; radius: 13; color: row.on ? app.ink : app.muted
        Behavior on x { NumberAnimation { duration: 160; easing.type: Easing.OutCubic } }
    }
    MouseArea { anchors.fill: parent; onClicked: row.toggled() }
}
