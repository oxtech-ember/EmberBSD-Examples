// SPDX-License-Identifier: BSD-2-Clause
// Copyright (c) 2026 EmberBSD contributors.
import QtQuick

Rectangle {
    id: row
    property string icon
    property string title
    property string value
    signal clicked()
    x: 28; width: 424; height: 76; radius: 18
    color: area.containsPress ? app.cardOn : app.card
    Image { id: picture; x: 18; y: 24; source: row.icon }
    BoldText { id: name; x: 64; y: 15; width: 310; elide: Text.ElideRight; text: row.title }
    SmallText { id: note; x: 64; y: 43; width: 310; elide: Text.ElideRight; text: row.value }
    Image { id: arrow; x: area.containsPress ? 392 : 384; y: 24; source: "art/icon-next-muted.png"
        Behavior on x { NumberAnimation { duration: 110; easing.type: Easing.OutQuad } }
    }
    MouseArea { id: area; anchors.fill: parent; onClicked: row.clicked() }
}
