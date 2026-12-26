// SPDX-License-Identifier: BSD-2-Clause
// Copyright (c) 2026 EmberBSD contributors.
// The interaction module at one side of the case. The light sensor (yellow)
// shows the direction.
import QtQuick

Item {
    id: plan
    property bool atRight
    x: 0; width: 480; height: 192
    CaseView { x: plan.atRight ? 73 : 237; y: 5 }
    Rectangle {
        x: plan.atRight ? 285 : 73; y: 20; width: 122; height: 154; radius: 12; color: app.card
        Repeater {
            model: 4
            Rectangle { x: plan.atRight ? 6 : 104; y: 18 + index * 35; width: 12; height: 12; radius: 3; color: app.mint }
        }
        Rectangle { x: plan.atRight ? 72 : 6; y: 55; width: 44; height: 44; radius: 22; color: app.cream }
        Rectangle { x: plan.atRight ? 86 : 20; y: plan.atRight ? 16 : 120; width: 18; height: 18; radius: 9; color: app.sand }
    }
    Image { x: plan.atRight ? 251 : 203; y: 89; source: plan.atRight ? "art/arrow-left.png" : "art/arrow-right.png" }
}
