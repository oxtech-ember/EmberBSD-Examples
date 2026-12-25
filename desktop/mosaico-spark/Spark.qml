// SPDX-License-Identifier: BSD-2-Clause
// Copyright (c) 2026 EmberBSD contributors.
// The interactive mock-up of Spark, a companion for repairs. spark.c moves
// between the pages. make-art.py writes this file from Spark.qml.in.
import QtQuick

Rectangle {
    id: app
    width: 480; height: 480; color: "#141b1d"
    signal talk()
    signal stopTalk()
    signal cancel()
    signal look()
    signal slot()
    signal pickObd()
    signal pickMeter()
    signal pickUart()
    signal unplug()
    signal closePage()
    signal showLive()
    signal showCoil()
    signal shot()
    signal retake()
    signal use()
    signal swapped()
    signal eraseDown()
    signal eraseUp()
    signal later()
    signal poke()
    signal settings()

    // The ring is Spark: it listens, looks and works, always at one place.
    Item { id: stage; x: 0; y: 0; width: 480; height: 480
        Image { x: 28; y: 22; source: "art/mark.png" }
        Image { id: wifiOff; x: 388; y: 24; source: "art/wifi-off.png" }
        Image { id: wifiOn; x: 388; y: 24; source: "art/wifi.png"; visible: false }
        Image { x: 430; y: 23; source: "art/gear.png" }
        Image { id: demoMark; x: 134; y: 21; source: "art/demo.png" }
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

    // The two slots of the case. A module comes in from its real side.
    Item { id: slots; x: 0; y: 0; width: 480; height: 480
        Item { id: leftSlot; x: -12; y: 96; width: 72; height: 112
            Image { source: "art/tab-camera.png" }
            MouseArea { anchors.fill: parent; onClicked: app.look() }
        }
        Item { id: rightSlot; x: 420; y: 96; width: 72; height: 112
            Image { id: tabNone; x: 0; y: 0; source: "art/tab-none.png" }
            Image { id: tabObd; visible: false; x: 0; y: 0; source: "art/tab-obd.png" }
            Image { id: tabMeter; visible: false; x: 0; y: 0; source: "art/tab-meter.png" }
            Image { id: tabUart; visible: false; x: 0; y: 0; source: "art/tab-uart.png" }
            MouseArea { anchors.fill: parent; onClicked: app.slot() }
        }
    }

    Item { id: homePage; x: 0; y: 0; width: 480; height: 480
        Item { id: speech; x: 0; y: 0; width: 480; height: 480
            Image { id: sayHello; x: 144; y: 296; source: "art/say-hello.png" }
            Image { id: sayObd; visible: false; x: 114; y: 276; source: "art/say-obd.png" }
            Image { id: sayMeter; visible: false; x: 146; y: 276; source: "art/say-meter.png" }
            Image { id: sayUart; visible: false; x: 79; y: 276; source: "art/say-uart.png" }
            Image { id: sayNeed; visible: false; x: 44; y: 276; source: "art/say-need.png" }
            Image { id: sayDone; visible: false; x: 61; y: 276; source: "art/say-done.png" }
            Image { id: sayOff; visible: false; x: 120; y: 276; source: "art/say-off.png" }
            Image { id: sayPhoto; visible: false; x: 108; y: 276; source: "art/say-photo.png" }
            Image { id: sayDeaf; visible: false; x: 63; y: 276; source: "art/say-deaf.png" }
        }
        Image { id: savedNote; visible: false; x: 114; y: 346; source: "art/saved.png" }
        Item { x: 106; y: 390; width: 268; height: 70
            Image { source: "art/talk.png"; opacity: talkArea.containsPress ? 0.6 : 1.0 }
            MouseArea { id: talkArea; anchors.fill: parent; onClicked: app.talk() }
        }
    }

    Item { id: listenPage; x: 0; y: 0; width: 480; height: 480; visible: false
        Image { x: 176; y: 262; source: "art/mic-on.png" }
        Image { id: word0; visible: false; x: 160; y: 302; source: "art/word0.png" }
        Image { id: word1; visible: false; x: 166; y: 338; source: "art/word1.png" }
        Image { id: word2; visible: false; x: 143; y: 362; source: "art/word2.png" }
        Image { id: listenHint; x: 185; y: 312; source: "art/listen.png" }
        Item { x: 106; y: 396; width: 268; height: 70
            Image { source: "art/stop.png"; opacity: stopArea.containsPress ? 0.6 : 1.0 }
            MouseArea { id: stopArea; anchors.fill: parent; onClicked: app.stopTalk() }
        }
    }

    Item { id: thinkPage; x: 0; y: 0; width: 480; height: 480; visible: false
        Image { id: thinkTitle; x: 131; y: 262; source: "art/think.png" }
        Image { id: thinkAgain; visible: false; x: 124; y: 262; source: "art/think-again.png" }
        Image { id: step0; visible: false; x: 92; y: 304; source: "art/step0.png" }
        Image { id: step1; visible: false; x: 92; y: 340; source: "art/step1.png" }
        Image { id: step2; visible: false; x: 92; y: 376; source: "art/step2.png" }
        Image { id: again0; visible: false; x: 92; y: 304; source: "art/again0.png" }
        Image { id: again1; visible: false; x: 92; y: 340; source: "art/again1.png" }
        Image { id: now0; visible: false; x: 56; y: 308; source: "art/step-now.png" }
        Image { id: ok0; visible: false; x: 56; y: 308; source: "art/step-done.png" }
        Image { id: now1; visible: false; x: 56; y: 344; source: "art/step-now.png" }
        Image { id: ok1; visible: false; x: 56; y: 344; source: "art/step-done.png" }
        Image { id: now2; visible: false; x: 56; y: 380; source: "art/step-now.png" }
        Image { id: ok2; visible: false; x: 56; y: 380; source: "art/step-done.png" }
        Item { x: 106; y: 418; width: 268; height: 50
            Image { source: "art/cancel.png"; opacity: cancelArea.containsPress ? 0.6 : 1.0 }
            MouseArea { id: cancelArea; anchors.fill: parent; onClicked: app.cancel() }
        }
    }

    Item { id: findingPage; x: 0; y: 0; width: 480; height: 480; visible: false
        Image { x: 28; y: 26; source: "art/avatar.png" }
        Image { x: 106; y: 26; source: "art/code303.png" }
        Image { x: 106; y: 80; source: "art/code303-note.png" }
        Image { x: 28; y: 140; source: "art/finding.png" }
        Rectangle { x: 28; y: 268; width: 424; height: 1; color: "#34423f" }
        Image { x: 28; y: 286; source: "art/book.png" }
        Image { x: 64; y: 289; source: "art/source.png" }
        Item { x: 28; y: 382; width: 344; height: 70
            Image { source: "art/show-coil.png"; opacity: showcoilArea.containsPress ? 0.6 : 1.0 }
            MouseArea { id: showcoilArea; anchors.fill: parent; onClicked: app.showCoil() }
        }
        Item { x: 382; y: 382; width: 70; height: 70
            Image { source: "art/live.png"; opacity: liveArea.containsPress ? 0.6 : 1.0 }
            MouseArea { id: liveArea; anchors.fill: parent; onClicked: app.showLive() }
        }
    }

    Item { id: livePage; x: 0; y: 0; width: 480; height: 480; visible: false
        Image { x: 28; y: 32; source: "art/live-title.png" }
        Item { id: place0; x: 28; y: 82; width: 44; height: 54
            Image { id: digit0v0; visible: false; x: 0; y: 0; source: "art/digit0.png" }
            Image { id: digit0v1; visible: false; x: 0; y: 0; source: "art/digit1.png" }
            Image { id: digit0v2; visible: false; x: 0; y: 0; source: "art/digit2.png" }
            Image { id: digit0v3; visible: false; x: 0; y: 0; source: "art/digit3.png" }
            Image { id: digit0v4; visible: false; x: 0; y: 0; source: "art/digit4.png" }
            Image { id: digit0v5; visible: false; x: 0; y: 0; source: "art/digit5.png" }
            Image { id: digit0v6; visible: false; x: 0; y: 0; source: "art/digit6.png" }
            Image { id: digit0v7; visible: false; x: 0; y: 0; source: "art/digit7.png" }
            Image { id: digit0v8; visible: false; x: 0; y: 0; source: "art/digit8.png" }
            Image { id: digit0v9; visible: false; x: 0; y: 0; source: "art/digit9.png" }
        }
        Item { id: place1; x: 72; y: 82; width: 44; height: 54
            Image { id: digit1v0; visible: false; x: 0; y: 0; source: "art/digit0.png" }
            Image { id: digit1v1; visible: false; x: 0; y: 0; source: "art/digit1.png" }
            Image { id: digit1v2; visible: false; x: 0; y: 0; source: "art/digit2.png" }
            Image { id: digit1v3; visible: false; x: 0; y: 0; source: "art/digit3.png" }
            Image { id: digit1v4; visible: false; x: 0; y: 0; source: "art/digit4.png" }
            Image { id: digit1v5; visible: false; x: 0; y: 0; source: "art/digit5.png" }
            Image { id: digit1v6; visible: false; x: 0; y: 0; source: "art/digit6.png" }
            Image { id: digit1v7; visible: false; x: 0; y: 0; source: "art/digit7.png" }
            Image { id: digit1v8; visible: false; x: 0; y: 0; source: "art/digit8.png" }
            Image { id: digit1v9; visible: false; x: 0; y: 0; source: "art/digit9.png" }
        }
        Item { id: place2; x: 116; y: 82; width: 44; height: 54
            Image { id: digit2v0; visible: false; x: 0; y: 0; source: "art/digit0.png" }
            Image { id: digit2v1; visible: false; x: 0; y: 0; source: "art/digit1.png" }
            Image { id: digit2v2; visible: false; x: 0; y: 0; source: "art/digit2.png" }
            Image { id: digit2v3; visible: false; x: 0; y: 0; source: "art/digit3.png" }
            Image { id: digit2v4; visible: false; x: 0; y: 0; source: "art/digit4.png" }
            Image { id: digit2v5; visible: false; x: 0; y: 0; source: "art/digit5.png" }
            Image { id: digit2v6; visible: false; x: 0; y: 0; source: "art/digit6.png" }
            Image { id: digit2v7; visible: false; x: 0; y: 0; source: "art/digit7.png" }
            Image { id: digit2v8; visible: false; x: 0; y: 0; source: "art/digit8.png" }
            Image { id: digit2v9; visible: false; x: 0; y: 0; source: "art/digit9.png" }
        }
        Image { x: 172; y: 112; source: "art/rpm-unit.png" }
        Image { x: 28; y: 156; source: "art/live-temp.png" }
        Image { x: 228; y: 156; source: "art/live-volt.png" }
        Image { x: 28; y: 204; source: "art/live-miss.png" }
        Rectangle { id: bar0; x: 52; y: 250; width: 76; height: 100; color: "#4d5f5c" }
        Rectangle { id: bar1; x: 152; y: 250; width: 76; height: 100; color: "#4d5f5c" }
        Rectangle { id: bar2; x: 252; y: 250; width: 76; height: 100; color: "#ff9560" }
        Rectangle { id: bar3; x: 352; y: 250; width: 76; height: 100; color: "#4d5f5c" }
        Rectangle { x: 0; y: 340; width: 480; height: 140; color: "#141b1d" }
        Image { x: 86; y: 350; source: "art/cyl1.png" }
        Image { x: 184; y: 350; source: "art/cyl2.png" }
        Image { x: 284; y: 350; source: "art/cyl3.png" }
        Image { x: 384; y: 350; source: "art/cyl4.png" }
        Item { x: 106; y: 396; width: 268; height: 60
            Image { source: "art/back.png"; opacity: backArea.containsPress ? 0.6 : 1.0 }
            MouseArea { id: backArea; anchors.fill: parent; onClicked: app.closePage() }
        }
    }

    Item { id: lookPage; x: 0; y: 0; width: 480; height: 480; visible: false
        Image { id: aimCoil; x: 28; y: 26; source: "art/aim-coil.png" }
        Image { id: aimAny; visible: false; x: 28; y: 26; source: "art/aim-any.png" }
        Image { id: cameraWait; x: 156; y: 188; source: "art/camera-wait.png" }
        Image { id: cameraNone; visible: false; x: 150; y: 188; source: "art/camera-none.png" }
        Image { id: cameraPicture; visible: false; x: 96; y: 70; source: "art/camera-slot.png" }
        Item { id: aimButtons; x: 0; y: 0; width: 480; height: 480
            Item { x: 106; y: 386; width: 268; height: 66
                Image { source: "art/shot.png"; opacity: shotArea.containsPress ? 0.6 : 1.0 }
                MouseArea { id: shotArea; anchors.fill: parent; onClicked: app.shot() }
            }
        }
        Item { id: useButtons; x: 0; y: 0; width: 480; height: 480; visible: false
            Item { x: 28; y: 386; width: 126; height: 66
                Image { source: "art/retake.png"; opacity: retakeArea.containsPress ? 0.6 : 1.0 }
                MouseArea { id: retakeArea; anchors.fill: parent; onClicked: app.retake() }
            }
            Item { x: 172; y: 386; width: 268; height: 66
                Image { source: "art/use.png"; opacity: useArea.containsPress ? 0.6 : 1.0 }
                MouseArea { id: useArea; anchors.fill: parent; onClicked: app.use() }
            }
        }
        Item { x: 406; y: 12; width: 58; height: 58
            Image { source: "art/close.png"; opacity: closeArea.containsPress ? 0.6 : 1.0 }
            MouseArea { id: closeArea; anchors.fill: parent; onClicked: app.closePage() }
        }
    }

    Item { id: swapPage; x: 0; y: 0; width: 480; height: 480; visible: false
        Image { x: 28; y: 30; source: "art/avatar.png" }
        Image { x: 106; y: 28; source: "art/swap-title.png" }
        Image { x: 58; y: 136; source: "art/coil.png" }
        Image { x: 358; y: 136; source: "art/coil.png" }
        Item { x: 158; y: 136; width: 64; height: 84
            SequentialAnimation on x {
                loops: Animation.Infinite
                PauseAnimation { duration: 900 }
                NumberAnimation { to: 258; duration: 900; easing.type: Easing.InOutCubic }
                PauseAnimation { duration: 1600 }
                NumberAnimation { to: 158; duration: 0 }
            }
            SequentialAnimation on y {
                loops: Animation.Infinite
                PauseAnimation { duration: 900 }
                NumberAnimation { to: 136; duration: 450; easing.type: Easing.OutSine }
                NumberAnimation { to: 136; duration: 450; easing.type: Easing.InSine }
                PauseAnimation { duration: 1600 }
            }
            Image { source: "art/coil.png" }
        }
        Item { x: 258; y: 136; width: 64; height: 84
            SequentialAnimation on x {
                loops: Animation.Infinite
                PauseAnimation { duration: 900 }
                NumberAnimation { to: 158; duration: 900; easing.type: Easing.InOutCubic }
                PauseAnimation { duration: 1600 }
                NumberAnimation { to: 258; duration: 0 }
            }
            SequentialAnimation on y {
                loops: Animation.Infinite
                PauseAnimation { duration: 900 }
                NumberAnimation { to: 118; duration: 450; easing.type: Easing.OutSine }
                NumberAnimation { to: 136; duration: 450; easing.type: Easing.InSine }
                PauseAnimation { duration: 1600 }
            }
            Image { source: "art/coil-bad.png" }
        }
        Rectangle { x: 28; y: 222; width: 424; height: 6; color: "#34423f" }
        Image { x: 86; y: 240; source: "art/cyl1.png" }
        Image { x: 184; y: 240; source: "art/cyl2.png" }
        Image { x: 284; y: 240; source: "art/cyl3.png" }
        Image { x: 384; y: 240; source: "art/cyl4.png" }
        Image { x: 28; y: 284; source: "art/swap-note.png" }
        Item { x: 90; y: 384; width: 300; height: 70
            Image { source: "art/swapped.png"; opacity: swappedArea.containsPress ? 0.6 : 1.0 }
            MouseArea { id: swappedArea; anchors.fill: parent; onClicked: app.swapped() }
        }
    }

    Item { id: proofPage; x: 0; y: 0; width: 480; height: 480; visible: false
        Image { x: 28; y: 26; source: "art/avatar-happy.png" }
        Image { x: 106; y: 26; source: "art/code302.png" }
        Image { x: 106; y: 80; source: "art/code302-note.png" }
        Image { x: 28; y: 138; source: "art/proof.png" }
        Rectangle { x: 28; y: 232; width: 424; height: 1; color: "#34423f" }
        Image { x: 28; y: 252; source: "art/rule.png" }
        Item { id: eraseItem; x: 75; y: 332; width: 330; height: 66
            Image { source: "art/erase.png" }
            MouseArea { anchors.fill: parent; onPressed: app.eraseDown(); onReleased: app.eraseUp() }
        }
        Rectangle { id: eraseLine; x: -480; y: 408; width: 480; height: 4; color: "#ff9560" }
        Item { x: 140; y: 416; width: 200; height: 56
            MouseArea { anchors.fill: parent; onClicked: app.later() }
        }
        Image { x: 195; y: 434; source: "art/later.png" }
    }

    Item { id: pickPage; x: 0; y: 0; width: 480; height: 480; visible: false
        Image { x: 28; y: 26; source: "art/pick-title.png" }
        Image { x: 28; y: 70; source: "art/pick-note.png" }
        Item { x: 28; y: 128; width: 424; height: 88; opacity: pickObdArea.containsPress ? 0.6 : 1.0
            Image { source: "art/row-left.png" }
            Rectangle { x: 20; y: 0; width: 384; height: 88; color: "#222c2f" }
            Image { x: 404; y: 0; source: "art/row-right.png" }
            Image { x: 24; y: 15; source: "art/row-obd.png" }
            MouseArea { id: pickObdArea; anchors.fill: parent; onClicked: app.pickObd() }
        }
        Item { x: 28; y: 224; width: 424; height: 88; opacity: pickMeterArea.containsPress ? 0.6 : 1.0
            Image { source: "art/row-left.png" }
            Rectangle { x: 20; y: 0; width: 384; height: 88; color: "#222c2f" }
            Image { x: 404; y: 0; source: "art/row-right.png" }
            Image { x: 24; y: 15; source: "art/row-meter.png" }
            MouseArea { id: pickMeterArea; anchors.fill: parent; onClicked: app.pickMeter() }
        }
        Item { x: 28; y: 320; width: 424; height: 88; opacity: pickUartArea.containsPress ? 0.6 : 1.0
            Image { source: "art/row-left.png" }
            Rectangle { x: 20; y: 0; width: 384; height: 88; color: "#222c2f" }
            Image { x: 404; y: 0; source: "art/row-right.png" }
            Image { x: 24; y: 15; source: "art/row-uart.png" }
            MouseArea { id: pickUartArea; anchors.fill: parent; onClicked: app.pickUart() }
        }
        Item { id: unplugRow; x: 0; y: 0; width: 480; height: 480; visible: false
            Item { x: 106; y: 418; width: 268; height: 54
                Image { source: "art/unplug.png"; opacity: unplugArea.containsPress ? 0.6 : 1.0 }
                MouseArea { id: unplugArea; anchors.fill: parent; onClicked: app.unplug() }
            }
        }
        Item { x: 406; y: 8; width: 58; height: 58
            Image { source: "art/close.png" }
            MouseArea { anchors.fill: parent; onClicked: app.closePage() }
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
