// SPDX-License-Identifier: BSD-2-Clause
// Copyright (c) 2026 EmberBSD contributors.
// The user connected or removed the charger, or the battery is almost empty. spark.c moves the card.
import QtQuick

Rectangle {
    id: card
    width: 340; height: 92; radius: 30; color: app.cardOn
    Rectangle { x: 22; y: 24; width: 78; height: 44; radius: 12; color: app.muted
        Rectangle { x: 3; y: 3; width: 72; height: 38; radius: 9; color: app.background }
        Rectangle { x: 6; y: 6; width: 14 + Math.round(Math.max(0, app.battery) * 52 / 100); height: 32; radius: 7; color: app.charging ? app.mint : app.battery <= 20 ? app.orange : app.cream }
        Rectangle { x: 80; y: 14; width: 5; height: 16; radius: 2; color: app.muted }
        Image { x: 33; y: 13; source: "art/bolt.png"; visible: app.charging }
    }
    BoldText { x: 122; y: 22; text: app.battery + " %" }
    SmallText {
        x: 122; y: 50; width: 200; elide: Text.ElideRight; color: app.charging ? app.mint : app.battery <= 10 ? app.orange : app.cream
        text: app.charging ? (app.battery >= 100 ? qsTr("Charged") : qsTr("Charging")) : app.battery <= 10 ? qsTr("Please charge me") : qsTr("On battery")
    }
}
