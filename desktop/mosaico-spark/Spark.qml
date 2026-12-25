// SPDX-License-Identifier: BSD-2-Clause
// Copyright (c) 2026 EmberBSD contributors.
// The words are in Words.qml: spark.c puts those of the language in place of the blanks.
// Spark, a companion for the board. spark.c moves between the pages. make-art.py writes this file from Spark.qml.in.
import QtQuick

Rectangle {
    id: app
    width: 480; height: 480; color: "#141b1d"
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
            Image { id: sayHello; x: 94; y: 296; source: "art/blank-hello.png" }
            Image { id: sayFree; visible: false; x: 85; y: 276; source: "art/blank-free.png" }
            Image { id: sayDeaf; visible: false; x: 63; y: 276; source: "art/blank-deaf.png" }
        }
        Item { x: 106; y: 390; width: 268; height: 70
            Image { id: doTalk; source: "art/blank-talk.png"; opacity: talkArea.containsPress ? 0.6 : 1.0 }
            MouseArea { id: talkArea; anchors.fill: parent; onClicked: app.talk() }
        }
    }

    Item { id: lookPage; x: 0; y: 0; width: 480; height: 480; visible: false
        Image { id: aim; x: 28; y: 26; source: "art/blank-aim.png" }
        Image { id: cameraWait; x: 154; y: 188; source: "art/blank-wait.png" }
        Image { id: cameraNone; visible: false; x: 150; y: 188; source: "art/blank-none.png" }
        Image { id: cameraPicture; visible: false; x: 96; y: 70; source: "art/camera-slot.png" }
        Item { id: aimButtons; x: 0; y: 0; width: 480; height: 480
            Item { x: 106; y: 386; width: 268; height: 66
                Image { id: doShot; source: "art/blank-shot.png"; opacity: shotArea.containsPress ? 0.6 : 1.0 }
                MouseArea { id: shotArea; anchors.fill: parent; onClicked: app.shot() }
            }
        }
        Item { id: useButtons; x: 0; y: 0; width: 480; height: 480; visible: false
            Item { x: 28; y: 386; width: 126; height: 66
                Image { id: doRetake; source: "art/blank-retake.png"; opacity: retakeArea.containsPress ? 0.6 : 1.0 }
                MouseArea { id: retakeArea; anchors.fill: parent; onClicked: app.retake() }
            }
            Item { x: 172; y: 386; width: 268; height: 66
                Image { id: doUse; source: "art/blank-use.png"; opacity: useArea.containsPress ? 0.6 : 1.0 }
                MouseArea { id: useArea; anchors.fill: parent; onClicked: app.use() }
            }
        }
        Item { x: 406; y: 12; width: 58; height: 58
            Image { source: "art/close.png"; opacity: closeArea.containsPress ? 0.6 : 1.0 }
            MouseArea { id: closeArea; anchors.fill: parent; onClicked: app.closePage() }
        }
    }

    // The settings: panel.c puts its own pixels into these strips.
    Item { id: panelPage; x: 0; y: 0; width: 480; height: 480; visible: false
        Image { id: strip0; x: 0; y: 0; source: "art/strip.png" }
        Image { id: strip1; x: 0; y: 40; source: "art/strip.png" }
        Image { id: strip2; x: 0; y: 80; source: "art/strip.png" }
        Image { id: strip3; x: 0; y: 120; source: "art/strip.png" }
        Image { id: strip4; x: 0; y: 160; source: "art/strip.png" }
        Image { id: strip5; x: 0; y: 200; source: "art/strip.png" }
        Image { id: strip6; x: 0; y: 240; source: "art/strip.png" }
        Image { id: strip7; x: 0; y: 280; source: "art/strip.png" }
        Image { id: strip8; x: 0; y: 320; source: "art/strip.png" }
        Image { id: strip9; x: 0; y: 360; source: "art/strip.png" }
        Image { id: strip10; x: 0; y: 400; source: "art/strip.png" }
        Image { id: strip11; x: 0; y: 440; source: "art/strip.png" }
    }
}
