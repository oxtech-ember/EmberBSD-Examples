// SPDX-License-Identifier: BSD-2-Clause
// Copyright (c) 2026 EmberBSD contributors.
// A key works when the finger comes: it can leave the small key before it goes up.
import QtQuick

Item {
    id: key
    property string label
    signal typed()
    width: 47; height: 58
    Rectangle { x: 2; y: 3; width: 43; height: 52; radius: 10; color: area.pressed ? app.orange : app.card }
    BoldText { y: 17; anchors.horizontalCenter: parent.horizontalCenter; text: key.label; color: area.pressed ? app.ink : app.cream }
    MouseArea { id: area; anchors.fill: parent; onPressed: key.typed() }
}
