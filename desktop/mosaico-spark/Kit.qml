// SPDX-License-Identifier: BSD-2-Clause
// Copyright (c) 2026 EmberBSD contributors.
// Masks for the text and the icons of the settings. No program shows this
// scene: panel.c takes the pixels of its images.
import QtQuick

Item {
    width: 512; height: 512
    Image { id: fontSmall; source: "kit/font-small.png" }
    Image { id: fontBold; source: "kit/font-bold.png" }
    Image { id: fontTitle; source: "kit/font-title.png" }
    Image { id: icons; source: "kit/icons.png" }
    MouseArea { anchors.fill: parent }
}
