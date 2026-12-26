// SPDX-License-Identifier: BSD-2-Clause
// Copyright (c) 2026 EmberBSD contributors.
// The keys have two characters: a letter or digit, and a sign or a space.
import QtQuick

Item {
    id: keys
    property var letters
    height: 58
    Repeater {
        model: keys.letters
        KeyCap {
            x: index * 47; y: 0
            visible: modelData.charAt(1) != " " || !app.symbols
            label: app.symbols ? modelData.charAt(1) : app.shift ? modelData.charAt(0).toUpperCase() : modelData.charAt(0)
            onTyped: app.type(app.symbols ? modelData.charCodeAt(1) :
                app.shift ? modelData.charAt(0).toUpperCase().charCodeAt(0) : modelData.charCodeAt(0))
        }
    }
}
