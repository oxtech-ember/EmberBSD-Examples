// SPDX-License-Identifier: BSD-2-Clause
// Copyright (c) 2026 EmberBSD contributors.
// The view of a side of the case with its 20 contacts, and the other device.
import QtQuick

Item {
    id: plan
    x: 0; width: 480; height: 336
    SmallText { x: 28; y: 1; width: 60; horizontalAlignment: Text.AlignHCenter; text: app.side == 1 ? qsTranslate("Slots", "screen") : qsTranslate("Slots", "back") }
    SmallText { x: 148; y: 1; width: 60; horizontalAlignment: Text.AlignHCenter; text: app.side == 1 ? qsTranslate("Slots", "back") : qsTranslate("Slots", "screen") }
    Rectangle { x: 28; y: 26; width: 180; height: 304; radius: 12; color: app.card }
    Rectangle { x: app.side == 1 ? 28 : 192; y: 38; width: 12; height: 280; radius: 5; color: "#080b0c" }
    Item { x: app.side == 1 ? 58 : 42; y: 36; width: 140; height: 290
        // The left one and then the right one of each row.
        Repeater {
            id: contact; model: 20
            Rectangle {
                id: chip
                x: index % 2 * 74; y: Math.floor(index / 2) * 29; width: 66; height: 23; radius: 7; color: app.background
                SmallText { id: name; y: 2; anchors.horizontalCenter: parent.horizontalCenter; text: "" }
            }
        }
    }
    Rectangle { id: other; x: 300; y: 0; width: 152; height: 0; radius: 14; color: app.card
        SmallText { x: 0; y: 9; width: 152; horizontalAlignment: Text.AlignHCenter; color: app.cream; text: app.portDevice }
    }
    Repeater {
        id: wire; model: 5
        Item {
            id: all
            Rectangle { id: first; height: 3 }
            Rectangle { id: lane; width: 3 }
            Rectangle { id: last; height: 3 }
            Rectangle { id: end; width: 13; height: 13; radius: 6 }
            SmallText { id: label; width: 130; elide: Text.ElideRight; color: app.cream; text: "" }
        }
    }
}
