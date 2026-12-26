// SPDX-License-Identifier: BSD-2-Clause
// Copyright (c) 2026 EmberBSD contributors.
// The top of a page with the way back. A name that the user gave is not a title.
import QtQuick

Item {
    id: header
    property string title
    property bool plain: false
    x: 0; y: 0; width: 480; height: 84
    Rectangle { x: 16; y: 14; width: 56; height: 56; radius: 18; color: app.cardOn; visible: back.containsPress }
    Image { x: 30; y: 28; source: "art/icon-back-cream.png" }
    Text {
        x: 92; y: 24; width: 360; elide: Text.ElideRight; color: app.cream; visible: !header.plain
        text: header.plain ? "" : header.title
        font { family: serif.name; pixelSize: 30; weight: 420; variableAxes: { "opsz": 30 } }
    }
    BoldText { x: 92; y: 32; width: 360; elide: Text.ElideRight; visible: header.plain; text: header.plain ? header.title : "" }
    MouseArea { id: back; x: 0; y: 0; width: 84; height: 84; onClicked: app.back() }
}
