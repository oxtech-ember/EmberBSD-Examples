// SPDX-License-Identifier: BSD-2-Clause
// Copyright (c) 2026 EmberBSD contributors.
// settings.c gives the name, the strength, and whether the board can join.
import QtQuick

Rectangle {
    id: row
    signal touched()
    signal clicked()
    x: 28; width: 424; height: 60; radius: 16
    color: area.containsPress ? app.cardOn : app.card
    Image { id: strength; x: 18; y: 15; source: "art/icon-wifi-muted.png" }
    BoldText { id: name; x: 64; y: 17; width: 290; elide: Text.ElideRight; text: "" }
    SmallText { id: strange; x: 302; y: 20; width: 104; horizontalAlignment: Text.AlignRight; text: qsTranslate("Settings", "not for me") }
    Image { id: lock; x: 380; y: 16; source: "art/icon-lock-muted.png" }
    MouseArea { id: area; anchors.fill: parent; onPressed: row.touched(); onClicked: row.clicked() }
}
