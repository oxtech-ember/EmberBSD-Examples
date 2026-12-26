// SPDX-License-Identifier: BSD-2-Clause
// Copyright (c) 2026 EmberBSD contributors.
// The pages about the two connectors. slots.c knows what they can have, and it
// colors the contacts and leads the wires.
import QtQuick

Item {
    x: 0; y: 0; width: 480; height: 480

    ListPage {
        id: slot; number: app.pageSlot
        title: app.side == 0 ? qsTr("Left slot", "title") : qsTr("Right slot", "title")
        StateRow {
            visible: app.module != 0
            title: app.module == 1 ? qsTr("I see the camera module") : qsTr("I see a module")
            value: app.moduleName == "" ? qsTr("I do not know this one") : app.moduleName
        }
        Item { width: 480; height: 28
            SmallText { x: 28; y: 7; text: qsTr("What shall we connect?") }
        }
        Repeater {
            id: ports; model: 10
            MenuRow { icon: "art/icon-chip-orange.png"; visible: index < app.portCount; onClicked: app.showPort(index) }
        }
    }

    ListPage {
        id: port; number: app.pagePort; title: app.portName; plain: true
        Rectangle {
            x: 28; width: 424; height: 134; radius: 18; color: app.card
            Rectangle { x: 0; y: 14; width: 4; height: 106; radius: 2; color: app.orange }
            Image { x: 18; y: 14; source: "art/icon-warning-orange.png" }
            BoldText { x: 60; y: 15; width: 350; elide: Text.ElideRight; color: app.orange; text: app.plan == 1 ? qsTr("Do not unplug a live camera") : qsTr("Turn the board off first") }
            Note {
                x: 20; y: 47; width: 416; color: app.cream
                text: app.plan == 1 ? qsTr("You can plug it in live, but not unplug it.\nIt is safer to turn the board off: a short\npress on the button right of the USB port.") :
                    qsTr("Short press on the button right of USB.\nWithout USB the battery still powers it.\nSignals are 3.3 V, and 5 V can burn them.")
            }
        }
        Note {
            text: app.plan == 0 ? (app.side == 1 ? qsTr("Turn the right side of the board to you,\nwith the orange button on top:") :
                qsTr("Turn the left side of the board to you,\nwith the orange button on top:")) :
                app.side == 1 ? qsTr("The screen to you, the module at the right:") : qsTr("The screen to you, the module at the left:")
        }
        WirePlan { id: wires; visible: app.plan == 0 }
        Item { width: 480; height: 192; visible: app.plan == 1
            CaseView { x: 213; y: 5 }
            Rectangle { x: 97; y: 20; width: 74; height: 154; radius: 12; color: app.cream
                Rectangle { x: 10; y: 40; width: 54; height: 54; radius: 27; color: app.orange }
                Rectangle { x: 23; y: 53; width: 28; height: 28; radius: 14; color: "#080b0c" }
            }
            Image { x: 179; y: 89; source: "art/arrow-right.png" }
        }
        ModulePlan { atRight: false; visible: app.plan == 2 && app.side == 0 }
        ModulePlan { atRight: true; visible: app.plan == 2 && app.side == 1 }
        Note { color: app.cream; text: app.portNotes }
        Row { x: 28
            SmallText { text: qsTr("Now: ") }
            SmallText { text: app.portState; color: app.portWorks ? app.mint : app.sand }
        }
        ToggleRow {
            visible: app.pinsOpen; title: qsTr("LED at pin %1").arg(app.ledPin); on: app.pinLit
            value: app.pinLit ? qsTr("on, the pin is at GND") : qsTr("off")
            onToggled: app.light()
        }
        Rectangle {
            x: 28; width: 424; height: 76; radius: 18; color: app.card; visible: app.pinsOpen
            BoldText { x: 20; y: 15; width: 310; elide: Text.ElideRight; text: qsTr("Button at pin %1").arg(app.keyPin) }
            SmallText { x: 20; y: 43; width: 310; elide: Text.ElideRight; text: app.pinPressed ? qsTr("pressed, the pin is at GND") : qsTr("not pressed") }
            Rectangle { x: 364; y: 25; width: 26; height: 26; radius: 13; color: app.pinPressed ? app.mint : app.cardOn }
        }
        Rectangle {
            x: 28; width: 424; height: 84; radius: 18; color: app.card; visible: app.meterOpen
            BoldText { x: 20; y: 15; width: 250; elide: Text.ElideRight; text: qsTr("Voltage at pin %1").arg(app.meterPin) }
            BoldText { x: 270; y: 15; width: 134; horizontalAlignment: Text.AlignRight; color: app.mint; text: app.meterText }
            Rectangle { x: 20; y: 54; width: 384; height: 10; radius: 5; color: app.cardOn }
            Rectangle { x: 20; y: 54; width: 10 + Math.round(app.meterMillivolts * 374 / 2000); height: 10; radius: 5; color: app.mint }
        }
        PanelButton { x: 28; width: 424; strong: true; visible: !app.portUsed; label: qsTr("Connected"); onClicked: app.attach() }
        PanelButton { x: 28; width: 424; visible: app.portUsed; label: qsTr("Free the slot"); onClicked: app.attach() }
        Note { visible: !app.portUsed; text: qsTr("It comes to the main page, at its side.\nHold its icon there to free the slot.") }
    }
}
