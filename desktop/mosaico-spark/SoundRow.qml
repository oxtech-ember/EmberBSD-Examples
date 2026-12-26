// SPDX-License-Identifier: BSD-2-Clause
// Copyright (c) 2026 EmberBSD contributors.
// The switch of one kind of sound. It has one bit in app.soundKinds.
import QtQuick

ToggleRow {
    id: sound
    property int kind
    property int bit
    on: Math.floor(app.soundKinds / sound.bit) > 2 * Math.floor(app.soundKinds / (2 * sound.bit))
    onToggled: app.toggleSound(sound.kind)
}
