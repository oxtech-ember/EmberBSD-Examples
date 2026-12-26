// SPDX-License-Identifier: BSD-2-Clause
// Copyright (c) 2026 EmberBSD contributors.
// The time, the battery and the traffic of the network. status.c gives the values.
import QtQuick

Item {
    id: status
    width: 480; height: 80
    SmallText { x: 28; y: 27; color: app.cream; text: app.time }
    Item { x: 228; y: 24; width: 152; height: 26; visible: app.battery >= 0
        SmallText { y: 3; width: 113; horizontalAlignment: Text.AlignRight; color: app.charging ? app.mint : app.battery <= 20 ? app.orange : app.cream; text: app.battery + " %" }
        Rectangle { x: 119; y: 5; width: 29; height: 16; color: app.muted }
        Rectangle { x: 121; y: 7; width: 25; height: 12; color: app.background }
        Rectangle { x: 148; y: 10; width: 3; height: 6; color: app.muted }
        Rectangle { x: 123; y: 9; width: Math.max(1, Math.round(app.battery * 21 / 100)); height: 8; color: app.charging ? app.mint : app.battery <= 20 ? app.orange : app.cream }
        Image { x: 127; y: 4; source: "art/bolt.png"; visible: app.charging }
    }
    Row {
        id: traffic
        x: 470 - traffic.width; y: 55; spacing: 4
        Row {
            id: rates; spacing: 7
            Row { spacing: 4; visible: app.upload > 0
                Image { y: 4; source: "art/arrow-up-orange.png" }
                SmallText { color: app.cream; text: app.upload }
            }
            Row { spacing: 4; visible: app.download > 0
                Image { y: 4; source: "art/arrow-down-mint.png" }
                SmallText { color: app.cream; text: app.download }
            }
        }
        SmallText { id: unit; visible: rates.width > 0 && rates.width + unit.width <= 121; text: qsTr("KB/s") }
    }
}
