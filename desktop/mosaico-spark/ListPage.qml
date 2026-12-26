// SPDX-License-Identifier: BSD-2-Clause
// Copyright (c) 2026 EmberBSD contributors.
// A page of the settings: its title and a list that the finger moves.
import QtQuick

Item {
    id: page
    property int number
    property string title
    property bool plain: false
    default property alias content: column.data
    x: 0; y: 0; width: 480; height: 480
    visible: app.page == page.number
    Header { title: page.title; plain: page.plain }
    Flickable {
        id: list
        x: 0; y: 84; width: 480; height: 396
        clip: true; boundsBehavior: Flickable.StopAtBounds; contentHeight: column.height + 16
        Column { id: column; x: 0; y: 4; spacing: 10 }
    }
    // The bar shows that there is more.
    Rectangle {
        x: 468; y: 92 + Math.round(list.visibleArea.yPosition * 380)
        width: 4; height: Math.round(list.visibleArea.heightRatio * 380)
        radius: 2; color: app.cardOn; visible: list.visibleArea.heightRatio < 1
    }
}
