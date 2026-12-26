// SPDX-License-Identifier: BSD-2-Clause
// Copyright (c) 2026 EmberBSD contributors.
// Spark, a companion for the board. spark.c moves between the pages, and settings.c gives the values of the properties. make-art.py writes this file from Spark.qml.in.
import QtQuick

Rectangle {
    id: app
    width: 480; height: 480; color: "#141b1d"
    FontLoader { id: inter; source: "fonts/Inter.ttf" }
    FontLoader { id: serif; source: "fonts/SourceSerif4.ttf" }
    readonly property color background: "#141b1d"
    readonly property color card: "#222c2f"
    readonly property color cardOn: "#344245"
    readonly property color orange: "#ff9560"
    readonly property color cream: "#f8f3e8"
    readonly property color muted: "#9aa8a6"
    readonly property color mint: "#a8f0b8"
    readonly property color sand: "#ffd27a"
    readonly property color ink: "#1d1512"

    // The page of the settings, or 0 for another part of the program.
    property int page: 0
    readonly property int pageMenu: 1
    readonly property int pageWifi: 2
    readonly property int pagePassword: 3
    readonly property int pageJoin: 4
    readonly property int pageVoice: 5
    readonly property int pageSenses: 6
    readonly property int pageButton: 7
    readonly property int pageMind: 8
    readonly property int pageLanguage: 9
    readonly property int pageScreen: 10
    readonly property int pageDevice: 11
    readonly property int pageSlot: 12
    readonly property int pagePort: 13
    // The progress of a new connection.
    property int joinState: 0
    readonly property int joined: 2
    readonly property int refused: 3
    readonly property int saved: 4
    readonly property int notSaved: 5

    property bool wifiAvailable: false
    property bool wifiConnected: false
    property bool wifiScanning: false
    property string wifiName
    property string wifiAddress
    property int networkCount: 0
    property string networkName
    property string password
    property bool enough: false
    property bool reveal: false
    property bool shift: false
    property bool symbols: false
    property bool camera: true
    property bool microphone: true
    property bool askOutside: true
    property bool aloud: true
    property int volume: 0
    property int humor: 0
    property int buttonJob: 0
    property int language: 0
    property bool canDim: true
    property int brightness: 100
    property int sleep: 0
    property bool ready: false
    property bool clockSet: false
    property string model
    property string server
    property string version
    property string uptime
    property int battery: -1
    property bool charging: false
    property string batteryState
    // The slots.
    property int side: 0
    property int module: 0
    property string moduleName
    property int portCount: 0
    property int plan: 0
    property string portName
    property string portDevice
    property string portNotes
    property string portState
    property bool portWorks: false
    property bool portUsed: false

    signal talk()
    signal tapLeft()
    signal tapRight()
    signal freeLeft()
    signal freeRight()
    signal closePage()
    signal shot()
    signal retake()
    signal use()
    signal poke()
    signal settings()
    // From the pages of the settings.
    signal openPage(int number)
    signal back()
    signal scan()
    signal touchNetwork(int row)
    signal chooseNetwork()
    signal type(int letter)
    signal erase()
    signal revealPassword()
    signal join()
    signal answer(bool yes)
    signal toggle(int what)
    signal slide(int what, int to)
    signal slid(int what)
    signal choose(int what, int which)
    signal restart()
    signal showPort(int row)
    signal attach()

    // The ring is Spark: it listens, looks and works, always at one place.
    Item { id: stage; x: 0; y: 0; width: 480; height: 480
        Image { id: statusClock; x: 28; y: 24; source: "art/status-clock.png" }
        Image { id: wifiOff; x: 388; y: 24; source: "art/wifi-off.png" }
        Image { id: wifiOn; x: 388; y: 24; source: "art/wifi.png"; visible: false }
        Image { x: 430; y: 23; source: "art/gear.png" }
        Image { id: statusPower; x: 290; y: 24; source: "art/status-power.png" }
        Image { id: statusTraffic; x: 340; y: 54; source: "art/status-traffic.png" }
        Item { x: 372; y: 0; width: 108; height: 74
            MouseArea { anchors.fill: parent; onClicked: app.settings() }
        }
        Item { id: ring; x: 142; y: 54; width: 196; height: 196
            Image { id: ring0; x: 0; y: 0; source: "art/ring0.png" }
            Image { id: ring1; visible: false; x: 0; y: 0; source: "art/ring1.png" }
            Image { id: ring2; visible: false; x: 0; y: 0; source: "art/ring2.png" }
            Image { id: ring3; visible: false; x: 0; y: 0; source: "art/ring3.png" }
            Item { id: face; x: 61; y: 76; width: 74; height: 44
                Image { id: eyesOpen; x: 0; y: 0; source: "art/eyes-open.png" }
                Image { id: eyesHalf; visible: false; x: 0; y: 0; source: "art/eyes-half.png" }
                Image { id: eyesShut; visible: false; x: 0; y: 0; source: "art/eyes-shut.png" }
                Image { id: eyesHappy; visible: false; x: 0; y: 0; source: "art/eyes-happy.png" }
            }
            Item { id: waveStill; x: 45; y: 58; width: 106; height: 80; visible: false
                Rectangle { x: 0; y: 42; width: 9; height: 4; color: "#9aa8a6" }
                Rectangle { x: 16; y: 42; width: 9; height: 4; color: "#9aa8a6" }
                Rectangle { x: 32; y: 42; width: 9; height: 4; color: "#9aa8a6" }
                Rectangle { x: 48; y: 42; width: 9; height: 4; color: "#9aa8a6" }
                Rectangle { x: 64; y: 42; width: 9; height: 4; color: "#9aa8a6" }
                Rectangle { x: 80; y: 42; width: 9; height: 4; color: "#9aa8a6" }
                Rectangle { x: 96; y: 42; width: 9; height: 4; color: "#9aa8a6" }
            }
            Item { id: wave; x: 45; y: 58; width: 106; height: 80; visible: false
                Rectangle { x: 0; y: 37; width: 9; height: 14; color: "#ff9560"
                    SequentialAnimation on y {
                        loops: Animation.Infinite
                        NumberAnimation { to: 29; duration: 330; easing.type: Easing.InOutSine }
                        NumberAnimation { to: 37; duration: 330; easing.type: Easing.InOutSine }
                    }
                }
                Rectangle { x: 16; y: 36; width: 9; height: 24; color: "#ff9560"
                    SequentialAnimation on y {
                        loops: Animation.Infinite
                        NumberAnimation { to: 20; duration: 270; easing.type: Easing.InOutSine }
                        NumberAnimation { to: 36; duration: 270; easing.type: Easing.InOutSine }
                    }
                }
                Rectangle { x: 32; y: 35; width: 9; height: 30; color: "#ff9560"
                    SequentialAnimation on y {
                        loops: Animation.Infinite
                        NumberAnimation { to: 15; duration: 390; easing.type: Easing.InOutSine }
                        NumberAnimation { to: 35; duration: 390; easing.type: Easing.InOutSine }
                    }
                }
                Rectangle { x: 48; y: 34; width: 9; height: 34; color: "#ff9560"
                    SequentialAnimation on y {
                        loops: Animation.Infinite
                        NumberAnimation { to: 12; duration: 300; easing.type: Easing.InOutSine }
                        NumberAnimation { to: 34; duration: 300; easing.type: Easing.InOutSine }
                    }
                }
                Rectangle { x: 64; y: 35; width: 9; height: 28; color: "#ff9560"
                    SequentialAnimation on y {
                        loops: Animation.Infinite
                        NumberAnimation { to: 17; duration: 360; easing.type: Easing.InOutSine }
                        NumberAnimation { to: 35; duration: 360; easing.type: Easing.InOutSine }
                    }
                }
                Rectangle { x: 80; y: 36; width: 9; height: 22; color: "#ff9560"
                    SequentialAnimation on y {
                        loops: Animation.Infinite
                        NumberAnimation { to: 22; duration: 280; easing.type: Easing.InOutSine }
                        NumberAnimation { to: 36; duration: 280; easing.type: Easing.InOutSine }
                    }
                }
                Rectangle { x: 96; y: 38; width: 9; height: 12; color: "#ff9560"
                    SequentialAnimation on y {
                        loops: Animation.Infinite
                        NumberAnimation { to: 30; duration: 410; easing.type: Easing.InOutSine }
                        NumberAnimation { to: 38; duration: 410; easing.type: Easing.InOutSine }
                    }
                }
            }
            MouseArea { anchors.fill: parent; onClicked: app.poke() }
        }
    }

    // The two connectors of the case, at their real sides.
    Item { id: slots; x: 0; y: 0; width: 480; height: 480
        Item { id: leftSlot; x: -12; y: 96; width: 72; height: 112
            Image { id: leftEmpty; x: 0; y: 0; source: "art/left-empty.png"; opacity: leftArea.containsPress ? 0.6 : 1.0 }
            Item { id: leftUsed; x: 0; y: 0; width: 72; height: 112; visible: false; opacity: leftArea.containsPress ? 0.6 : 1.0
                Image { x: 0; y: 0; source: "art/left-tab.png" }
                Image { id: leftPicture; x: 14; y: 24; source: "art/slot-picture.png" }
            }
            MouseArea { id: leftArea; anchors.fill: parent; onClicked: app.tapLeft(); onPressAndHold: app.freeLeft() }
        }
        Item { id: rightSlot; x: 420; y: 96; width: 72; height: 112
            Image { id: rightEmpty; x: 0; y: 0; source: "art/right-empty.png"; opacity: rightArea.containsPress ? 0.6 : 1.0 }
            Item { id: rightUsed; x: 0; y: 0; width: 72; height: 112; visible: false; opacity: rightArea.containsPress ? 0.6 : 1.0
                Image { x: 0; y: 0; source: "art/right-tab.png" }
                Image { id: rightPicture; x: 2; y: 24; source: "art/slot-picture.png" }
            }
            MouseArea { id: rightArea; anchors.fill: parent; onClicked: app.tapRight(); onPressAndHold: app.freeRight() }
        }
    }

    Item { id: homePage; x: 0; y: 0; width: 480; height: 480
        Item { id: speech; x: 0; y: 0; width: 480; height: 480
            Text {
                id: sayHello; y: 285; anchors.horizontalCenter: parent.horizontalCenter; color: "#f8f3e8"
                text: qsTr("What shall we explore?")
                font { family: serif.name; pixelSize: 29; weight: 420; variableAxes: { "opsz": 29 } }
            }
            Text {
                id: sayFree; y: 265; anchors.horizontalCenter: parent.horizontalCenter; color: "#f8f3e8"; visible: false
                text: qsTr("The slot is free.\nPower off, then unplug."); horizontalAlignment: Text.AlignHCenter; lineHeight: 0.86
                font { family: serif.name; pixelSize: 29; weight: 420; variableAxes: { "opsz": 29 } }
            }
            Text {
                id: sayDeaf; y: 265; anchors.horizontalCenter: parent.horizontalCenter; color: "#f8f3e8"; visible: false
                text: qsTr("You turned this off.\nThe settings turn it on."); horizontalAlignment: Text.AlignHCenter; lineHeight: 0.86
                font { family: serif.name; pixelSize: 29; weight: 420; variableAxes: { "opsz": 29 } }
            }
        }
        Item { x: 106; y: 390; width: 268; height: 70
            Item { x: 0; y: 0; width: 268; height: 70; opacity: talkArea.containsPress ? 0.6 : 1.0
                Image { x: 0; y: 0; source: "art/talk.png" }
                Text { anchors.centerIn: parent; color: "#1d1512"; text: qsTr("Talk"); font { family: inter.name; pixelSize: 22; weight: 620; variableAxes: { "opsz": 22 } } }
            }
            MouseArea { id: talkArea; anchors.fill: parent; onClicked: app.talk() }
        }
    }

    Item { id: lookPage; x: 0; y: 0; width: 480; height: 480; visible: false
        Text { x: 28; y: 21; color: "#f8f3e8"; text: qsTr("Show me"); font { family: inter.name; pixelSize: 22; weight: 620; variableAxes: { "opsz": 22 } } }
        Text {
            id: cameraWait; y: 179; anchors.horizontalCenter: parent.horizontalCenter; color: "#9aa8a6"; text: qsTr("Opening my eye")
            font { family: serif.name; pixelSize: 24; weight: 420; variableAxes: { "opsz": 24 } }
        }
        Text {
            id: cameraNone; y: 179; anchors.horizontalCenter: parent.horizontalCenter; color: "#9aa8a6"; visible: false; text: qsTr("I see no camera")
            font { family: serif.name; pixelSize: 24; weight: 420; variableAxes: { "opsz": 24 } }
        }
        Image { id: cameraPicture; visible: false; x: 96; y: 70; source: "art/camera-slot.png" }
        Item { id: aimButtons; x: 0; y: 0; width: 480; height: 480
            Item { x: 106; y: 386; width: 268; height: 66
                Item { x: 0; y: 0; width: 268; height: 66; opacity: shotArea.containsPress ? 0.6 : 1.0
                    Image { x: 0; y: 0; source: "art/shot.png" }
                    Text { anchors.centerIn: parent; color: "#1d1512"; text: qsTr("Take a photo"); font { family: inter.name; pixelSize: 22; weight: 620; variableAxes: { "opsz": 22 } } }
                }
                MouseArea { id: shotArea; anchors.fill: parent; onClicked: app.shot() }
            }
        }
        Item { id: useButtons; x: 0; y: 0; width: 480; height: 480; visible: false
            Item { x: 28; y: 386; width: 126; height: 66
                Item { x: 0; y: 0; width: 126; height: 66; opacity: retakeArea.containsPress ? 0.6 : 1.0
                    Image { x: 0; y: 0; source: "art/retake.png" }
                    Text { anchors.centerIn: parent; color: "#f8f3e8"; text: qsTr("Again"); font { family: inter.name; pixelSize: 19; weight: 620; variableAxes: { "opsz": 19 } } }
                }
                MouseArea { id: retakeArea; anchors.fill: parent; onClicked: app.retake() }
            }
            Item { x: 172; y: 386; width: 268; height: 66
                Item { x: 0; y: 0; width: 268; height: 66; opacity: useArea.containsPress ? 0.6 : 1.0
                    Image { x: 0; y: 0; source: "art/use.png" }
                    Text { anchors.centerIn: parent; color: "#1d1512"; text: qsTr("Use this one"); font { family: inter.name; pixelSize: 22; weight: 620; variableAxes: { "opsz": 22 } } }
                }
                MouseArea { id: useArea; anchors.fill: parent; onClicked: app.use() }
            }
        }
        Item { x: 406; y: 12; width: 58; height: 58
            Image { source: "art/close.png"; opacity: closeArea.containsPress ? 0.6 : 1.0 }
            MouseArea { id: closeArea; anchors.fill: parent; onClicked: app.closePage() }
        }
    }

    Settings { id: pages; visible: app.page != 0 && app.page < app.pageSlot }
    Slots { id: slotPages; visible: app.page >= app.pageSlot }

    // The lower part of a conversation: panel.c puts its own pixels there.
    Item { id: panelPage; x: 0; y: 280; width: 480; height: 200; visible: false
        Image { id: strip0; x: 0; y: 0; source: "art/strip.png" }
        Image { id: strip1; x: 0; y: 40; source: "art/strip.png" }
        Image { id: strip2; x: 0; y: 80; source: "art/strip.png" }
        Image { id: strip3; x: 0; y: 120; source: "art/strip.png" }
        Image { id: strip4; x: 0; y: 160; source: "art/strip.png" }
    }

    // Nobody sees this. The program takes the fonts and the images from here.
    Item { id: kit; visible: false
        SmallText { id: small; text: "" }
        BoldText { id: bold; text: "" }
        Image { id: icons; source: "kit/icons.png" }
        Image { id: signalStrong; source: "art/icon-wifi-mint.png" }
        Image { id: signalGood; source: "art/icon-wifi-cream.png" }
        Image { id: signalWeak; source: "art/icon-wifi-muted.png" }
        Image { id: portCamera; source: "art/icon-camera-orange.png" }
        Image { id: portChip; source: "art/icon-chip-orange.png" }
        Image { id: portPlug; source: "art/icon-plug-orange.png" }
        Image { id: portButton; source: "art/icon-button-orange.png" }
        Image { id: portMind; source: "art/icon-mind-orange.png" }
        Image { id: portSpeaker; source: "art/icon-speaker-orange.png" }
        Image { id: portBattery; source: "art/icon-battery-orange.png" }
    }
}
