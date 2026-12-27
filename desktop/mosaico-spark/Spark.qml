// SPDX-License-Identifier: BSD-2-Clause
// Copyright (c) 2026 EmberBSD contributors.
// Spark, a companion for the board. spark.c moves between the pages. settings.c, talk.c and status.c give the values of the properties. make-art.py writes this file from Spark.qml.in.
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
    readonly property int pageSounds: 12
    readonly property int pageSlot: 13
    readonly property int pagePort: 14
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
    property bool motion: true
    // One bit for each kind of sound, see enum sound_kind.
    property int soundKinds: 0
    property int soundLevel: 0
    property bool aloud: true
    property int volume: 0
    property int humor: 0
    property int buttonJob: 0
    property int language: 0
    property bool canDim: true
    property int brightness: 100
    property int sleep: 0
    property int rest: 0
    property bool nap: true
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
    // The LED and the button of the page about the digital pins.
    property bool pinsOpen: false
    property int ledPin: 0
    property int keyPin: 0
    property bool pinLit: false
    property bool pinPressed: false
    // The voltage of the page about the analog input.
    property bool meterOpen: false
    property int meterPin: 0
    property int meterMillivolts: 0
    property string meterText
    // What the slots have on the main page. The tag is empty for a free slot.
    property string leftTag
    property string rightTag
    property bool leftLive: false
    property bool rightLive: false
    // Above the ring. The rates are in KB per second.
    property string time
    // The page of the clock.
    property bool resting: false
    property string date
    property int restX: 0
    property int restY: 0
    property int upload: 0
    property int download: 0
    // The conversation.
    property int talkState: 0
    readonly property int talkAsks: 0
    readonly property int talkConfirms: 1
    readonly property int talkWorks: 2
    readonly property int talkAnswers: 3
    property bool listening: false
    property int loudness: 8
    property bool photo: false
    property bool photoLost: false
    property bool written: false
    property int seconds: 0
    property string question
    property int stepCount: 0
    property int network: 0
    property int networkAmount: 0
    property string answerText
    property bool failed: false
    property bool mute: false
    property bool speaking: false
    property int reserve: 0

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
    signal toggleSound(int kind)
    signal slide(int what, int to)
    signal slid(int what)
    signal choose(int what, int which)
    signal restart()
    signal showPort(int row)
    signal attach()
    signal light()
    // From the conversation.
    signal pickQuestion(int row)
    signal talkNext()
    signal stopSpeech()
    signal leaveTalk()

    // The ring is Spark: it listens, looks and works, always at one place.
    Item { id: stage; x: 0; y: 0; width: 480; height: 480
        Image { id: wifiOff; x: 388; y: 24; source: "art/wifi-off.png" }
        Image { id: wifiOn; x: 388; y: 24; source: "art/wifi.png"; visible: false }
        Image { x: 430; y: 23; source: "art/gear.png" }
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
                Image { id: eyesDizzy; visible: false; x: 0; y: 0; source: "art/eyes-dizzy.png" }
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
        // Above the ring: its image is opaque, and a jump brings its corner here.
        Status { }
    }

    // The two connectors of the case, at their real sides.
    Item { id: slots; x: 0; y: 0; width: 480; height: 480
        Item { id: leftSlot; x: -12; y: 96; width: 72; height: 112
            Image { x: 0; y: 0; source: "art/left-empty.png"; visible: app.leftTag == ""; opacity: leftArea.containsPress ? 0.6 : 1.0 }
            Item { x: 0; y: 0; width: 72; height: 112; visible: app.leftTag != ""; opacity: leftArea.containsPress ? 0.6 : 1.0
                Image { x: 0; y: 0; source: "art/left-tab.png" }
                Image { id: leftPicture; x: 28; y: 26; source: "art/icon-chip-cream.png" }
                SmallText { x: 14; y: 63; width: 56; horizontalAlignment: Text.AlignHCenter; color: app.leftLive ? app.mint : app.muted; text: app.leftTag }
            }
            MouseArea { id: leftArea; anchors.fill: parent; onClicked: app.tapLeft(); onPressAndHold: app.freeLeft() }
        }
        Item { id: rightSlot; x: 420; y: 96; width: 72; height: 112
            Image { x: 0; y: 0; source: "art/right-empty.png"; visible: app.rightTag == ""; opacity: rightArea.containsPress ? 0.6 : 1.0 }
            Item { x: 0; y: 0; width: 72; height: 112; visible: app.rightTag != ""; opacity: rightArea.containsPress ? 0.6 : 1.0
                Image { x: 0; y: 0; source: "art/right-tab.png" }
                Image { id: rightPicture; x: 16; y: 26; source: "art/icon-chip-cream.png" }
                SmallText { x: 2; y: 63; width: 56; horizontalAlignment: Text.AlignHCenter; color: app.rightLive ? app.mint : app.muted; text: app.rightTag }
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
                id: sayMoved; y: 285; anchors.horizontalCenter: parent.horizontalCenter; color: "#f8f3e8"; visible: false
                text: qsTr("Are we going somewhere?")
                font { family: serif.name; pixelSize: 29; weight: 420; variableAxes: { "opsz": 29 } }
            }
            Text {
                id: sayDizzy; y: 285; anchors.horizontalCenter: parent.horizontalCenter; color: "#f8f3e8"; visible: false
                text: qsTr("Oh, my head is spinning")
                font { family: serif.name; pixelSize: 29; weight: 420; variableAxes: { "opsz": 29 } }
            }
            Text {
                id: sayPeek; y: 285; anchors.horizontalCenter: parent.horizontalCenter; color: "#f8f3e8"; visible: false
                text: qsTr("Peekaboo!")
                font { family: serif.name; pixelSize: 29; weight: 420; variableAxes: { "opsz": 29 } }
            }
            Text {
                id: sayDeaf; y: 265; anchors.horizontalCenter: parent.horizontalCenter; color: "#f8f3e8"; visible: false
                text: qsTr("You turned this off.\nThe settings turn it on."); horizontalAlignment: Text.AlignHCenter; lineHeight: 0.86
                font { family: serif.name; pixelSize: 29; weight: 420; variableAxes: { "opsz": 29 } }
            }
        }
        Item { id: talkButton; x: 106; y: 390; width: 268; height: 70
            Item { id: talkFace; x: 0; y: talkArea.containsPress ? 5 : 0; width: 268; height: 70
                Behavior on y { NumberAnimation { duration: 90; easing.type: Easing.OutQuad } }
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

    Talk { id: talkPage; y: 280; visible: false }
    Rest { id: restPage; visible: app.resting }
    PowerCard { id: powerCard; x: 70; y: -130; visible: false }

    // Nobody sees this. The program takes images from here.
    Item { id: kit; visible: false
        Image { id: signalStrong; source: "art/icon-wifi-mint.png" }
        Image { id: signalGood; source: "art/icon-wifi-cream.png" }
        Image { id: signalWeak; source: "art/icon-wifi-muted.png" }
        // In the order of enum icon in slots.c, for the list and for the tabs.
        Repeater { id: listIcons; model: ["art/icon-camera-orange.png", "art/icon-chip-orange.png", "art/icon-plug-orange.png", "art/icon-button-orange.png", "art/icon-mind-orange.png", "art/icon-speaker-orange.png", "art/icon-battery-orange.png"]
            Image { source: modelData }
        }
        Repeater { id: digits; model: ["art/digit-0.png", "art/digit-1.png", "art/digit-2.png", "art/digit-3.png", "art/digit-4.png", "art/digit-5.png", "art/digit-6.png", "art/digit-7.png", "art/digit-8.png", "art/digit-9.png"]
            Image { source: modelData }
        }
        Repeater { id: tabIcons; model: ["art/icon-camera-cream.png", "art/icon-chip-cream.png", "art/icon-plug-cream.png", "art/icon-button-cream.png", "art/icon-mind-cream.png", "art/icon-speaker-cream.png", "art/icon-battery-cream.png"]
            Image { source: modelData }
        }
    }
}
