// SPDX-License-Identifier: BSD-2-Clause
// Copyright (c) 2026 EmberBSD contributors.
// The settings of Spark. settings.c gives the values and does the work. The
// numbers of the pages are those of enum page there.
import QtQuick

Item {
    x: 0; y: 0; width: 480; height: 480

    ListPage {
        id: menu; number: app.pageMenu; title: qsTr("Settings", "title")
        MenuRow {
            icon: "art/icon-wifi-orange.png"; title: "Wi-Fi"
            value: !app.wifiAvailable ? qsTr("The radio does not answer") :
                app.wifiConnected ? app.wifiName : qsTr("Not connected")
            onClicked: app.openPage(app.pageWifi)
        }
        MenuRow {
            icon: "art/icon-eye-orange.png"; title: qsTr("Eyes and ears", "title")
            value: qsTr("Camera %1 · microphone %2").arg(app.camera ? qsTr("on", "camera") : qsTr("off", "camera"))
                .arg(app.microphone ? qsTr("on", "microphone") : qsTr("off", "microphone"))
            onClicked: app.openPage(app.pageSenses)
        }
        MenuRow {
            icon: "art/icon-speaker-orange.png"; title: qsTr("Voice and character", "title")
            value: (app.aloud ? qsTr("Answers aloud · humor %1 %") : qsTr("Answers in text · humor %1 %")).arg(app.humor)
            onClicked: app.openPage(app.pageVoice)
        }
        MenuRow {
            icon: "art/icon-note-orange.png"; title: qsTr("Volume and sounds", "title")
            value: app.soundLevel == 0 ? qsTr("Volume %1 % · no sounds").arg(app.volume) : qsTr("Volume %1 % · sounds %2 %").arg(app.volume).arg(app.soundLevel)
            onClicked: app.openPage(app.pageSounds)
        }
        MenuRow {
            icon: "art/icon-button-orange.png"; title: qsTr("Orange button", "title")
            value: app.buttonJob == 2 ? qsTr("Turns the screen off") : app.buttonJob == 1 ? qsTr("Takes a photo") : qsTr("Listens to a question")
            onClicked: app.openPage(app.pageButton)
        }
        MenuRow {
            icon: "art/icon-mind-orange.png"; title: qsTr("Mind", "title")
            value: app.ready ? app.model : qsTr("It needs a key for the model")
            onClicked: app.openPage(app.pageMind)
        }
        MenuRow {
            icon: "art/icon-globe-orange.png"; title: qsTr("Language")
            value: app.language == 0 ? "Русский" : "English"
            onClicked: app.openPage(app.pageLanguage)
        }
        MenuRow {
            icon: "art/icon-sun-orange.png"; title: qsTr("Screen", "title")
            value: app.sleep == 0 ? qsTr("Rests after a minute") : app.sleep == 1 ? qsTr("Rests after 5 minutes") :
                app.sleep == 2 ? qsTr("Rests after 15 minutes") : qsTr("Always on")
            onClicked: app.openPage(app.pageScreen)
        }
        MenuRow {
            icon: "art/icon-battery-orange.png"; title: qsTr("Device", "title")
            value: app.battery < 0 ? qsTr("Version and battery") :
                (app.charging ? qsTr("Battery %1 %, charging") : qsTr("Battery %1 %")).arg(app.battery)
            onClicked: app.openPage(app.pageDevice)
        }
    }

    ListPage {
        id: wifi; number: app.pageWifi; title: qsTr("Wi-Fi", "title")
        StateRow {
            visible: app.wifiConnected; title: app.wifiName
            value: app.wifiAddress == "" ? qsTr("Waiting for an address") : app.wifiAddress
        }
        Item { width: 480; height: 36
            SmallText {
                x: 28; y: 7
                text: !app.wifiAvailable ? qsTr("wpa_supplicant does not answer") :
                    app.wifiScanning ? qsTr("Looking for networks…") :
                    app.networkCount == 0 ? qsTr("No networks here") : qsTr("Near you")
            }
            Item { x: 320; y: -8; width: 160; height: 48; visible: !app.wifiScanning
                Rectangle { x: 10; y: 4; width: 130; height: 36; radius: 14; color: app.cardOn; visible: again.containsPress }
                SmallText { x: 12; y: 15; width: 120; horizontalAlignment: Text.AlignRight; color: app.orange; text: qsTr("Refresh") }
                MouseArea { id: again; anchors.fill: parent; onClicked: app.scan() }
            }
        }
        Column { spacing: 8
            Repeater {
                id: networks; model: 24
                NetworkRow { visible: index < app.networkCount; onTouched: app.touchNetwork(index); onClicked: app.chooseNetwork() }
            }
        }
    }

    Item {
        x: 0; y: 0; width: 480; height: 480; visible: app.page == app.pagePassword
        Header { title: app.networkName; plain: true }
        Rectangle { x: 28; y: 92; width: 262; height: 56; radius: 16; color: app.card }
        SmallText { x: 56; y: 110; text: qsTr("Password"); visible: app.password == "" }
        Row {
            x: 46; y: 106; spacing: 2
            BoldText { id: password; text: app.password }
            Rectangle { width: 2; height: 28; color: app.orange }
        }
        Item { x: 238; y: 88; width: 56; height: 64
            Rectangle { x: 6; y: 8; width: 44; height: 48; radius: 14; color: app.cardOn; visible: reveal.containsPress }
            Image { x: 14; y: 18; source: "art/icon-eye-muted.png"; visible: app.reveal }
            Image { x: 14; y: 18; source: "art/icon-eye-off-muted.png"; visible: !app.reveal }
            MouseArea { id: reveal; anchors.fill: parent; onClicked: app.revealPassword() }
        }
        Rectangle {
            x: 302; y: 92; width: 150; height: 56; radius: 16
            color: !app.enough ? app.card : join.containsPress ? app.cream : app.orange
            BoldText { anchors.centerIn: parent; text: qsTr("Join"); color: app.enough ? app.ink : app.muted }
            MouseArea { id: join; anchors.fill: parent; onClicked: { if (app.enough) app.join() } }
        }
        SmallText { x: 28; y: 163; text: app.enough ? qsTr("The password stays on this device.") : qsTr("At least 8 characters.") }
        KeyRow { x: 5; y: 189; width: 470; letters: ["1!", "2@", "3#", "4$", "5%", "6^", "7&", "8*", "9(", "0)"] }
        KeyRow { x: 5; y: 247; width: 470; letters: ["q-", "w_", "e=", "r+", "t[", "y]", "u{", "i}", "o\\", "p|"] }
        KeyRow { x: 28; y: 305; width: 423; letters: ["a;", "s:", "d'", "f\"", "g,", "h.", "j<", "k>", "l?"] }
        KeyRow { x: 75; y: 363; width: 329; letters: ["z ", "x ", "c/", "v`", "b~", "n ", "m "] }
        WideKey { x: 4; y: 363; width: 66; visible: !app.symbols; on: app.shift; onTyped: app.shift = !app.shift
            Image { x: 19; y: 15; source: "art/icon-shift-cream.png"; visible: !app.shift }
            Image { x: 19; y: 15; source: "art/icon-shift-ink.png"; visible: app.shift }
        }
        WideKey { x: 410; y: 363; width: 66; onTyped: app.erase()
            Image { x: 19; y: 15; source: "art/icon-erase-cream.png" }
        }
        WideKey { x: 4; y: 421; width: 114; onTyped: app.symbols = !app.symbols
            BoldText { y: 16; anchors.horizontalCenter: parent.horizontalCenter; text: app.symbols ? "abc" : "#+=" }
        }
        WideKey { x: 120; y: 421; width: 356; onTyped: app.type(32)
            SmallText { y: 18; anchors.horizontalCenter: parent.horizontalCenter; text: qsTr("space") }
        }
    }

    Item {
        x: 0; y: 0; width: 480; height: 480; visible: app.page == app.pageJoin
        Header { title: qsTr("Connection", "title") }
        Image { x: 226; y: 140; source: "art/icon-wifi-orange.png"; visible: app.joinState < app.joined }
        Image { x: 226; y: 140; source: "art/icon-wifi-mint.png"; visible: app.joinState >= app.joined && app.joinState != app.refused }
        Image { x: 226; y: 140; source: "art/icon-wifi-muted.png"; visible: app.joinState == app.refused }
        BoldText { x: 30; y: 187; width: 420; horizontalAlignment: Text.AlignHCenter; elide: Text.ElideRight; text: app.networkName }
        SmallText {
            x: 28; y: 251; width: 424; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap; lineHeight: 1.273
            text: app.joinState < app.joined ? qsTr("Knocking. Ten seconds are usually enough.") :
                app.joinState == app.refused ? qsTr("No entry. The password is probably wrong.\nI go back to the last network.") :
                app.joinState == app.saved ? qsTr("Saved. Next time I will find it.") :
                app.joinState == app.notSaved ? qsTr("Connected, but I could not save it.") :
                qsTr("I am online. Shall I save the network\nand join it after a restart?")
        }
        PanelButton { x: 106; y: 390; width: 268; strong: true; visible: app.joinState == app.refused; label: qsTr("Try again"); onClicked: app.answer(true) }
        PanelButton { x: 106; y: 390; width: 268; strong: true; visible: app.joinState >= app.saved; label: qsTr("Done"); onClicked: app.back() }
        PanelButton { x: 28; y: 390; width: 130; visible: app.joinState == app.joined; label: qsTr("No"); onClicked: app.back() }
        PanelButton { x: 172; y: 390; width: 280; strong: true; visible: app.joinState == app.joined; label: qsTr("Save"); onClicked: app.answer(true) }
    }

    ListPage {
        id: voice; number: app.pageVoice; title: qsTr("Voice and character", "title")
        ToggleRow { title: qsTr("Answer aloud"); on: app.aloud; value: app.aloud ? qsTr("The text stays on the screen") : qsTr("Only text"); onToggled: app.toggle(3) }
        SliderRow { title: qsTr("Humor"); value: app.humor; onMoved: (to) => app.slide(1, to); onDone: app.slid(1) }
        Note {
            text: app.humor == 0 ? qsTr("Facts, numbers, silence.") : app.humor < 50 ? qsTr("I joke rarely, and never about you.") :
                app.humor < 90 ? qsTr("A warning: I enjoy this.") : qsTr("This was your choice.")
        }
    }

    ListPage {
        id: sounds; number: app.pageSounds; title: qsTr("Volume and sounds", "title")
        SliderRow { title: qsTr("Total volume"); value: app.volume; onMoved: (to) => app.slide(0, to); onDone: app.slid(0) }
        SliderRow { title: qsTr("Volume of the sounds"); value: app.soundLevel; onMoved: (to) => app.slide(3, to); onDone: app.slid(3) }
        Note { text: app.soundLevel == 0 ? qsTr("Only the voice, no sounds.") : qsTr("The total volume also changes the voice.\nBelow, turn each sound on or off.") }
        // The numbers are those of enum sound_kind.
        SoundRow { title: qsTr("Charger"); kind: 0; bit: 1 }
        SoundRow { title: qsTr("Low battery"); kind: 1; bit: 2 }
        SoundRow { title: qsTr("Answer is ready"); kind: 2; bit: 4 }
        SoundRow { title: qsTr("Question is sent"); kind: 3; bit: 8 }
        SoundRow { title: qsTr("Errors"); kind: 4; bit: 16 }
        SoundRow { title: qsTr("Camera shutter"); kind: 5; bit: 32 }
        SoundRow { title: qsTr("Connectors"); kind: 6; bit: 64 }
        SoundRow { title: qsTr("Greeting at start"); kind: 7; bit: 128 }
        SoundRow { title: qsTr("Reactions of Spark"); kind: 8; bit: 256 }
        SoundRow { title: qsTr("Touches"); kind: 9; bit: 512 }
        SoundRow { title: qsTr("Keyboard"); kind: 10; bit: 1024 }
        SoundRow { title: qsTr("Switches"); kind: 11; bit: 2048 }
    }

    ListPage {
        id: senses; number: app.pageSenses; title: qsTr("Eyes and ears", "title")
        ToggleRow { title: qsTr("Camera"); on: app.camera; value: app.camera ? qsTr("It works only when you look") : qsTr("Closed until you turn it on"); onToggled: app.toggle(0) }
        ToggleRow { title: qsTr("Microphone"); on: app.microphone; value: app.microphone ? qsTr("It listens only after a button") : qsTr("Off"); onToggled: app.toggle(1) }
        ToggleRow { title: qsTr("Ask before sending"); on: app.askOutside; value: app.askOutside ? qsTr("I send only after a button") : qsTr("I send by myself"); onToggled: app.toggle(2) }
        ToggleRow { title: qsTr("Motion"); on: app.motion; value: app.motion ? qsTr("I notice when you move me") : qsTr("Off"); onToggled: app.toggle(4) }
        Note { text: qsTr("No picture or sound leaves the device\nwithout your permission.") }
    }

    ListPage {
        id: button; number: app.pageButton; title: qsTr("Orange button", "title")
        Item { width: 480; height: 196
            CaseView { x: 155; y: 9; strong: true }
            SmallText { y: 91; anchors.horizontalCenter: parent.horizontalCenter; color: app.cream; text: qsTranslate("Slots", "Press") }
        }
        ChoiceRow { title: qsTr("One press"); names: [qsTr("Question"), qsTr("Photo"), qsTr("Screen")]; count: 3; chosen: app.buttonJob; onChoose: (which) => app.choose(0, which) }
        Note {
            text: app.buttonJob == 2 ? qsTr("Turns the screen off and on. Off, only the\nbutton or a touch wakes it, not a motion.\nA conversation and the camera go on.") :
                app.buttonJob == 1 ? qsTr("The first press opens the camera, the second\ntakes a photo, the third gives it to Spark.") :
                qsTr("Press and speak. Press again to send.\nDuring an answer: a new question.")
        }
    }

    ListPage {
        id: mind; number: app.pageMind; title: qsTr("Mind", "title")
        Column {
            FactRow { title: qsTr("Server"); value: app.server == "" ? qsTr("not set") : app.server }
            FactRow { title: qsTr("Model"); value: app.model == "" ? qsTr("not selected") : app.model }
            FactRow { title: qsTr("Key"); value: app.ready ? qsTr("yes") : qsTr("no") }
            FactRow { title: qsTr("Network"); value: app.wifiConnected ? qsTr("Wi-Fi is on") : qsTr("offline") }
            FactRow { title: qsTr("Clock"); value: app.clockSet ? qsTr("correct") : qsTr("wrong") }
        }
        Note {
            text: app.ready ? qsTr("Your words and the board's readings go to\nthe server only with your question.") :
                qsTr("Use a computer to write the key into\nthe file /etc/spark/key.")
        }
    }

    ListPage {
        id: speech; number: app.pageLanguage; title: qsTr("Language", "title")
        // Each name is in its own language, so that everyone finds it.
        ChoiceRow { title: qsTr("Screen and conversation"); names: ["Русский", "English"]; count: 2; chosen: app.language; onChoose: (which) => app.choose(1, which) }
        Note { text: qsTr("I listen and answer in this language.") }
    }

    ListPage {
        id: light; number: app.pageScreen; title: qsTr("Screen", "title")
        SliderRow { visible: app.canDim; title: qsTr("Brightness"); value: app.brightness; least: 10; onMoved: (to) => app.slide(2, to); onDone: app.slid(2) }
        ChoiceRow {
            visible: app.canDim; title: qsTr("Rest without a touch"); count: 4; chosen: app.sleep
            names: [qsTr("1 min"), qsTr("5 min"), qsTr("15 min"), qsTr("Never")]; onChoose: (which) => app.choose(2, which)
        }
        ChoiceRow {
            visible: app.canDim && app.sleep != 3; title: qsTr("While it rests"); count: 3; chosen: app.rest
            names: [qsTr("USB: clock"), qsTr("Clock"), qsTr("Dark")]; onChoose: (which) => app.choose(3, which)
        }
        Note {
            visible: app.canDim && app.sleep != 3 && app.rest != 2
            text: app.rest == 0 ? qsTr("The clock is on with USB power.\nWith the battery the screen goes dark.") : qsTr("The clock uses the battery, too.\nAt 20 % the screen goes dark.")
        }
        ToggleRow { visible: app.canDim; title: qsTr("Sleep on the battery"); on: app.nap; value: app.nap ? qsTr("A minute after the screen") : qsTr("The network stays"); onToggled: app.toggle(5) }
        Note { visible: app.canDim && app.nap; text: qsTr("A touch or the button ends the sleep.\nThe network comes back in 10 seconds.") }
        Note { text: app.canDim ? qsTr("The first touch only wakes the screen.") : qsTr("This kernel cannot set the brightness.") }
    }

    ListPage {
        id: device; number: app.pageDevice; title: qsTr("Device", "title")
        Column {
            FactRow { title: qsTr("System"); value: app.version }
            FactRow { title: qsTr("Running for"); value: app.uptime }
            FactRow { title: qsTr("Battery"); value: app.batteryState; visible: app.battery >= 0 }
            FactRow { title: qsTr("Address"); value: app.wifiAddress == "" ? qsTr("no") : app.wifiAddress }
        }
        Item { width: 480; height: 104
            Rectangle { x: 106; y: 8; width: 268; height: 60; radius: 18; color: restart.containsPress ? app.cardOn : app.card
                BoldText { anchors.centerIn: parent; text: restart.containsPress ? qsTr("Restarting…") : qsTr("Restart") }
                MouseArea { id: restart; anchors.fill: parent; pressAndHoldInterval: 1500; onPressAndHold: app.restart() }
            }
            SmallText { y: 79; anchors.horizontalCenter: parent.horizontalCenter; text: qsTr("Hold the button") }
        }
    }
}
