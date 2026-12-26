// SPDX-License-Identifier: BSD-2-Clause
// Copyright (c) 2026 EmberBSD contributors.
// The object that uses this key gives its sign.
import QtQuick

Item {
    id: key
    property bool on: false
    signal typed()
    height: 58
    Rectangle { x: 2; y: 3; width: parent.width - 4; height: 52; radius: 10; color: key.on ? app.cream : area.pressed ? app.cardOn : app.card }
    MouseArea { id: area; anchors.fill: parent; onPressed: key.typed() }
}
