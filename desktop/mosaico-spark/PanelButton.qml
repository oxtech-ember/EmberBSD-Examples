// SPDX-License-Identifier: BSD-2-Clause
// Copyright (c) 2026 EmberBSD contributors.
import QtQuick

Rectangle {
    id: button
    property string label
    property bool strong: false
    signal clicked()
    height: 60; radius: 18
    color: button.strong ? (area.containsPress ? app.cream : app.orange) : (area.containsPress ? app.cardOn : app.card)
    BoldText { anchors.centerIn: parent; text: button.label; color: button.strong ? app.ink : app.cream }
    MouseArea { id: area; anchors.fill: parent; onClicked: button.clicked() }
}
