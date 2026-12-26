// SPDX-License-Identifier: BSD-2-Clause
// Copyright (c) 2026 EmberBSD contributors.
// The clock while nobody uses the board. A black pixel of the panel needs no power, and the picture moves a little
// each minute, so that it does not burn in. status.c gives the values.
import QtQuick

Rectangle {
    id: rest
    width: 480; height: 480; color: "#000000"
    Item {
        x: app.restX; y: app.restY; width: 480; height: 480
        Image { x: 166; y: 58; source: "art/ring-rest.png" }
        Item { x: 88; y: 232; width: 304; height: 96; visible: app.time != ""
            Image { id: restDigit0; x: 0; y: 0; source: "art/digit-0.png" }
            Image { id: restDigit1; x: 68; y: 0; source: "art/digit-0.png" }
            Rectangle { x: 147; y: 32; width: 10; height: 10; radius: 5; color: "#c9c4ba" }
            Rectangle { x: 147; y: 68; width: 10; height: 10; radius: 5; color: "#c9c4ba" }
            Image { id: restDigit2; x: 172; y: 0; source: "art/digit-0.png" }
            Image { id: restDigit3; x: 240; y: 0; source: "art/digit-0.png" }
        }
        SmallText { y: 346; anchors.horizontalCenter: parent.horizontalCenter; text: app.date }
        SmallText { y: 382; anchors.horizontalCenter: parent.horizontalCenter; color: app.charging ? app.mint : app.muted; text: app.battery + " %"; visible: app.battery >= 0 }
    }
}
