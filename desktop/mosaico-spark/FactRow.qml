// SPDX-License-Identifier: BSD-2-Clause
// Copyright (c) 2026 EmberBSD contributors.
import QtQuick

Item {
    id: row
    property string title
    property string value
    x: 48; width: 384; height: 44
    SmallText { x: 0; y: 7; text: row.title }
    SmallText { x: 124; y: 7; width: 260; horizontalAlignment: Text.AlignRight; elide: Text.ElideRight; color: app.cream; text: row.value }
    Rectangle { x: 0; y: 38; width: 384; height: 1; color: app.cardOn }
}
