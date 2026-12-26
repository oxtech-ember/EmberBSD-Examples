// SPDX-License-Identifier: BSD-2-Clause
// Copyright (c) 2026 EmberBSD contributors.
// The fonts and the masks of the icons for the pages that the program draws
// itself. No program shows this scene: panel.c takes its fonts and its image.
import QtQuick

Item {
    width: 512; height: 512
    FontLoader { id: inter; source: "fonts/Inter.ttf" }
    FontLoader { id: serif; source: "fonts/SourceSerif4.ttf" }
    Text { id: small; font { family: inter.name; pixelSize: 18; weight: 450; variableAxes: { "opsz": 18 } } }
    Text { id: bold; font { family: inter.name; pixelSize: 21; weight: 620; variableAxes: { "opsz": 21 } } }
    Text { id: title; font { family: serif.name; pixelSize: 30; weight: 420; variableAxes: { "opsz": 30 } } }
    Image { id: icons; source: "kit/icons.png" }
    MouseArea { anchors.fill: parent }
}
