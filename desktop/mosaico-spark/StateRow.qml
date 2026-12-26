// SPDX-License-Identifier: BSD-2-Clause
// Copyright (c) 2026 EmberBSD contributors.
// What the board sees: a network or a module.
import QtQuick

Rectangle {
    id: row
    property string title
    property string value
    x: 28; width: 424; height: 76; radius: 18; color: app.card
    Image { x: 18; y: 24; source: "art/icon-check-mint.png" }
    BoldText { x: 64; y: 15; width: 340; elide: Text.ElideRight; text: row.title }
    SmallText { x: 64; y: 43; width: 340; elide: Text.ElideRight; text: row.value }
}
