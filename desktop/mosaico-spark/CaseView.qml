// SPDX-License-Identifier: BSD-2-Clause
// Copyright (c) 2026 EmberBSD contributors.
// The case from the front: the screen, the USB port and the orange button.
import QtQuick

Item {
    id: view
    property bool strong: false
    width: 170; height: 180
    Rectangle { x: 108; y: 0; width: 40; height: 14; radius: 5; color: view.strong ? app.orange : "#b8603a" }
    Rectangle { x: 0; y: 7; width: 170; height: 170; radius: 24; color: app.cream }
    Rectangle { x: 9; y: 16; width: 152; height: 152; radius: 18; color: "#080b0c" }
    Rectangle { x: 68; y: 171; width: 34; height: 9; radius: 4; color: app.muted }
}
