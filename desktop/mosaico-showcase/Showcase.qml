// SPDX-License-Identifier: BSD-2-Clause
// Copyright (c) 2026 EmberBSD contributors.
// Four pages that show images with alpha, declared animations, touch and a camera.
import QtQuick

Rectangle {
    id: screen
    width: 480; height: 480; color: "#0c0a1c"
    signal cameraShown()
    signal cameraHidden()
    signal cameraTouched()

    Image { id: background; source: "art/background.png" }

    // The far stars move less than the pages.
    Item { id: far; x: 0
        Behavior on x { NumberAnimation { duration: 620; easing.type: Easing.OutCubic } }
        Image { x: 60; y: 150; source: "art/twinkle.png"
            SequentialAnimation on opacity {
                loops: Animation.Infinite
                NumberAnimation { to: 0.15; duration: 1900; easing.type: Easing.InOutSine }
                NumberAnimation { to: 1; duration: 1900; easing.type: Easing.InOutSine }
            }
        }
        Image { x: 420; y: 120; source: "art/twinkle.png"
            SequentialAnimation on opacity {
                loops: Animation.Infinite
                NumberAnimation { to: 0.15; duration: 2600; easing.type: Easing.InOutSine }
                NumberAnimation { to: 1; duration: 2600; easing.type: Easing.InOutSine }
            }
        }
        Image { x: 96; y: 40; source: "art/twinkle.png"
            SequentialAnimation on opacity {
                loops: Animation.Infinite
                NumberAnimation { to: 0.15; duration: 3100; easing.type: Easing.InOutSine }
                NumberAnimation { to: 1; duration: 3100; easing.type: Easing.InOutSine }
            }
        }
        Image { x: 388; y: 36; source: "art/twinkle.png"
            SequentialAnimation on opacity {
                loops: Animation.Infinite
                NumberAnimation { to: 0.15; duration: 2200; easing.type: Easing.InOutSine }
                NumberAnimation { to: 1; duration: 2200; easing.type: Easing.InOutSine }
            }
        }
        Image { x: 446; y: 250; source: "art/twinkle.png"
            SequentialAnimation on opacity {
                loops: Animation.Infinite
                NumberAnimation { to: 0.15; duration: 2800; easing.type: Easing.InOutSine }
                NumberAnimation { to: 1; duration: 2800; easing.type: Easing.InOutSine }
            }
        }
        Image { x: 28; y: 260; source: "art/twinkle.png"
            SequentialAnimation on opacity {
                loops: Animation.Infinite
                NumberAnimation { to: 0.15; duration: 3400; easing.type: Easing.InOutSine }
                NumberAnimation { to: 1; duration: 3400; easing.type: Easing.InOutSine }
            }
        }
        Image { x: 530; y: 170; source: "art/twinkle.png"
            SequentialAnimation on opacity {
                loops: Animation.Infinite
                NumberAnimation { to: 0.15; duration: 2500; easing.type: Easing.InOutSine }
                NumberAnimation { to: 1; duration: 2500; easing.type: Easing.InOutSine }
            }
        }
        Image { x: 500; y: 70; source: "art/twinkle.png"
            SequentialAnimation on opacity {
                loops: Animation.Infinite
                NumberAnimation { to: 0.15; duration: 2100; easing.type: Easing.InOutSine }
                NumberAnimation { to: 1; duration: 2100; easing.type: Easing.InOutSine }
            }
        }
    }

    Item { id: pages; x: 0; width: 1920; height: 480
        Behavior on x { NumberAnimation { duration: 460; easing.type: Easing.OutCubic } }

        // Page 1: Ember. A touch lifts it, and it falls back.
        Image { x: 40; y: 26; source: "art/title-ember.png" }
        Image { x: 112; y: 116; source: "art/halo.png"
            SequentialAnimation on opacity {
                loops: Animation.Infinite
                NumberAnimation { to: 0.55; duration: 1700; easing.type: Easing.InOutSine }
                NumberAnimation { to: 1; duration: 1700; easing.type: Easing.InOutSine }
            }
        }
        Image { x: 111; y: 330; opacity: 0; source: "art/spark0.png"
            SequentialAnimation on y {
                loops: Animation.Infinite
                NumberAnimation { to: 330; duration: 0 }
                PauseAnimation { duration: 0 }
                NumberAnimation { to: 140; duration: 2600; easing.type: Easing.OutQuad }
            }
            SequentialAnimation on x {
                loops: Animation.Infinite
                NumberAnimation { to: 125; duration: 650; easing.type: Easing.InOutSine }
                NumberAnimation { to: 97; duration: 1300; easing.type: Easing.InOutSine }
                NumberAnimation { to: 111; duration: 650; easing.type: Easing.InOutSine }
            }
            SequentialAnimation on opacity {
                loops: Animation.Infinite
                PauseAnimation { duration: 0 }
                NumberAnimation { to: 1; duration: 520 }
                NumberAnimation { to: 0; duration: 2080; easing.type: Easing.InQuad }
            }
        }
        Image { x: 355; y: 320; opacity: 0; source: "art/spark1.png"
            SequentialAnimation on y {
                loops: Animation.Infinite
                NumberAnimation { to: 320; duration: 0 }
                PauseAnimation { duration: 500 }
                NumberAnimation { to: 130; duration: 3100; easing.type: Easing.OutQuad }
            }
            SequentialAnimation on x {
                loops: Animation.Infinite
                NumberAnimation { to: 339; duration: 900; easing.type: Easing.InOutSine }
                NumberAnimation { to: 371; duration: 1800; easing.type: Easing.InOutSine }
                NumberAnimation { to: 355; duration: 900; easing.type: Easing.InOutSine }
            }
            SequentialAnimation on opacity {
                loops: Animation.Infinite
                PauseAnimation { duration: 500 }
                NumberAnimation { to: 1; duration: 620 }
                NumberAnimation { to: 0; duration: 2480; easing.type: Easing.InQuad }
            }
        }
        Image { x: 153; y: 350; opacity: 0; source: "art/spark2.png"
            SequentialAnimation on y {
                loops: Animation.Infinite
                NumberAnimation { to: 350; duration: 0 }
                PauseAnimation { duration: 1100 }
                NumberAnimation { to: 160; duration: 2300; easing.type: Easing.OutQuad }
            }
            SequentialAnimation on x {
                loops: Animation.Infinite
                NumberAnimation { to: 141; duration: 850; easing.type: Easing.InOutSine }
                NumberAnimation { to: 165; duration: 1700; easing.type: Easing.InOutSine }
                NumberAnimation { to: 153; duration: 850; easing.type: Easing.InOutSine }
            }
            SequentialAnimation on opacity {
                loops: Animation.Infinite
                PauseAnimation { duration: 1100 }
                NumberAnimation { to: 1; duration: 460 }
                NumberAnimation { to: 0; duration: 1840; easing.type: Easing.InQuad }
            }
        }
        Image { x: 309; y: 350; opacity: 0; source: "art/spark0.png"
            SequentialAnimation on y {
                loops: Animation.Infinite
                NumberAnimation { to: 350; duration: 0 }
                PauseAnimation { duration: 1500 }
                NumberAnimation { to: 160; duration: 2700; easing.type: Easing.OutQuad }
            }
            SequentialAnimation on x {
                loops: Animation.Infinite
                NumberAnimation { to: 321; duration: 1050; easing.type: Easing.InOutSine }
                NumberAnimation { to: 297; duration: 2100; easing.type: Easing.InOutSine }
                NumberAnimation { to: 309; duration: 1050; easing.type: Easing.InOutSine }
            }
            SequentialAnimation on opacity {
                loops: Animation.Infinite
                PauseAnimation { duration: 1500 }
                NumberAnimation { to: 1; duration: 540 }
                NumberAnimation { to: 0; duration: 2160; easing.type: Easing.InQuad }
            }
        }
        Image { x: 85; y: 290; opacity: 0; source: "art/spark2.png"
            SequentialAnimation on y {
                loops: Animation.Infinite
                NumberAnimation { to: 290; duration: 0 }
                PauseAnimation { duration: 900 }
                NumberAnimation { to: 100; duration: 3300; easing.type: Easing.OutQuad }
            }
            SequentialAnimation on x {
                loops: Animation.Infinite
                NumberAnimation { to: 103; duration: 1050; easing.type: Easing.InOutSine }
                NumberAnimation { to: 67; duration: 2100; easing.type: Easing.InOutSine }
                NumberAnimation { to: 85; duration: 1050; easing.type: Easing.InOutSine }
            }
            SequentialAnimation on opacity {
                loops: Animation.Infinite
                PauseAnimation { duration: 900 }
                NumberAnimation { to: 1; duration: 660 }
                NumberAnimation { to: 0; duration: 2640; easing.type: Easing.InQuad }
            }
        }
        Image { x: 387; y: 280; opacity: 0; source: "art/spark2.png"
            SequentialAnimation on y {
                loops: Animation.Infinite
                NumberAnimation { to: 280; duration: 0 }
                PauseAnimation { duration: 1800 }
                NumberAnimation { to: 90; duration: 2900; easing.type: Easing.OutQuad }
            }
            SequentialAnimation on x {
                loops: Animation.Infinite
                NumberAnimation { to: 373; duration: 1175; easing.type: Easing.InOutSine }
                NumberAnimation { to: 401; duration: 2350; easing.type: Easing.InOutSine }
                NumberAnimation { to: 387; duration: 1175; easing.type: Easing.InOutSine }
            }
            SequentialAnimation on opacity {
                loops: Animation.Infinite
                PauseAnimation { duration: 1800 }
                NumberAnimation { to: 1; duration: 580 }
                NumberAnimation { to: 0; duration: 2320; easing.type: Easing.InQuad }
            }
        }
        Image { x: 233; y: 356; opacity: 0; source: "art/spark1.png"
            SequentialAnimation on y {
                loops: Animation.Infinite
                NumberAnimation { to: 356; duration: 0 }
                PauseAnimation { duration: 700 }
                NumberAnimation { to: 166; duration: 2500; easing.type: Easing.OutQuad }
            }
            SequentialAnimation on x {
                loops: Animation.Infinite
                NumberAnimation { to: 253; duration: 800; easing.type: Easing.InOutSine }
                NumberAnimation { to: 213; duration: 1600; easing.type: Easing.InOutSine }
                NumberAnimation { to: 233; duration: 800; easing.type: Easing.InOutSine }
            }
            SequentialAnimation on opacity {
                loops: Animation.Infinite
                PauseAnimation { duration: 700 }
                NumberAnimation { to: 1; duration: 500 }
                NumberAnimation { to: 0; duration: 2000; easing.type: Easing.InQuad }
            }
        }
        Image { x: 198; y: 352; opacity: 0; source: "art/spark1.png"
            SequentialAnimation on y {
                loops: Animation.Infinite
                NumberAnimation { to: 352; duration: 0 }
                PauseAnimation { duration: 2100 }
                NumberAnimation { to: 162; duration: 3000; easing.type: Easing.OutQuad }
            }
            SequentialAnimation on x {
                loops: Animation.Infinite
                NumberAnimation { to: 180; duration: 1275; easing.type: Easing.InOutSine }
                NumberAnimation { to: 216; duration: 2550; easing.type: Easing.InOutSine }
                NumberAnimation { to: 198; duration: 1275; easing.type: Easing.InOutSine }
            }
            SequentialAnimation on opacity {
                loops: Animation.Infinite
                PauseAnimation { duration: 2100 }
                NumberAnimation { to: 1; duration: 600 }
                NumberAnimation { to: 0; duration: 2400; easing.type: Easing.InQuad }
            }
        }
        Image { x: 165; y: 364; source: "art/shadow.png"
            SequentialAnimation on opacity {
                loops: Animation.Infinite
                NumberAnimation { to: 0.55; duration: 1500; easing.type: Easing.InOutSine }
                NumberAnimation { to: 1; duration: 1500; easing.type: Easing.InOutSine }
            }
        }
        Item { id: jump; x: 140; y: 0; width: 201; height: 224
            Behavior on y { NumberAnimation { duration: 520; easing.type: Easing.OutBounce } }
            Item { y: 144; width: 201; height: 224
                SequentialAnimation on y {
                    loops: Animation.Infinite
                    NumberAnimation { to: 130; duration: 1500; easing.type: Easing.InOutSine }
                    NumberAnimation { to: 144; duration: 1500; easing.type: Easing.InOutSine }
                }
                Image { source: "art/ember.png" }
                Image { x: 66; y: 125; opacity: 0; source: "art/blink.png"
                    SequentialAnimation on opacity {
                        loops: Animation.Infinite
                        PauseAnimation { duration: 2600 }
                        NumberAnimation { to: 1; duration: 50 }
                        PauseAnimation { duration: 90 }
                        NumberAnimation { to: 0; duration: 60 }
                        PauseAnimation { duration: 1700 }
                        NumberAnimation { to: 1; duration: 50 }
                        PauseAnimation { duration: 60 }
                        NumberAnimation { to: 0; duration: 50 }
                        PauseAnimation { duration: 130 }
                        NumberAnimation { to: 1; duration: 50 }
                        PauseAnimation { duration: 60 }
                        NumberAnimation { to: 0; duration: 60 }
                    }
                }
                MouseArea {
                    anchors.fill: parent
                    onPressed: jump.y = -34
                    onReleased: jump.y = 0
                }
            }
        }

        // Page 2: orbits. Two sine curves with a quarter of a period between
        // them make an ellipse. A planet has one copy behind the sun and one
        // before it, and each copy shows for one half of the period.
        Item { x: 480; width: 480; height: 480
            Image { x: 40; y: 26; source: "art/title-orbits.png" }
            Image { x: 54; y: 158; source: "art/rings.png" }
            Item { x: 388; y: 220; opacity: 1
                SequentialAnimation on x {
                    loops: Animation.Infinite
                    NumberAnimation { to: 24; duration: 6800; easing.type: Easing.InOutSine }
                    NumberAnimation { to: 388; duration: 6800; easing.type: Easing.InOutSine }
                }
                SequentialAnimation on y {
                    loops: Animation.Infinite
                    NumberAnimation { to: 142; duration: 3400; easing.type: Easing.OutSine }
                    NumberAnimation { to: 298; duration: 6800; easing.type: Easing.InOutSine }
                    NumberAnimation { to: 220; duration: 3400; easing.type: Easing.InSine }
                }
                SequentialAnimation on opacity {
                    loops: Animation.Infinite
                    NumberAnimation { to: 1; duration: 0 }
                    PauseAnimation { duration: 6800 }
                    NumberAnimation { to: 0; duration: 0 }
                    PauseAnimation { duration: 6800 }
                }
                Image { source: "art/planet2.png" }
            }
            Item { x: 86; y: 224; opacity: 0
                SequentialAnimation on x {
                    loops: Animation.Infinite
                    NumberAnimation { to: 362; duration: 4200; easing.type: Easing.InOutSine }
                    NumberAnimation { to: 86; duration: 4200; easing.type: Easing.InOutSine }
                }
                SequentialAnimation on y {
                    loops: Animation.Infinite
                    NumberAnimation { to: 282; duration: 2100; easing.type: Easing.OutSine }
                    NumberAnimation { to: 166; duration: 4200; easing.type: Easing.InOutSine }
                    NumberAnimation { to: 224; duration: 2100; easing.type: Easing.InSine }
                }
                SequentialAnimation on opacity {
                    loops: Animation.Infinite
                    NumberAnimation { to: 0; duration: 0 }
                    PauseAnimation { duration: 4200 }
                    NumberAnimation { to: 1; duration: 0 }
                    PauseAnimation { duration: 4200 }
                }
                Image { source: "art/planet1.png" }
                Image { x: 37; y: 11; source: "art/moon.png"
                    SequentialAnimation on x {
                        loops: Animation.Infinite
                        NumberAnimation { to: -15; duration: 900; easing.type: Easing.InOutSine }
                        NumberAnimation { to: 37; duration: 900; easing.type: Easing.InOutSine }
                    }
                    SequentialAnimation on y {
                        loops: Animation.Infinite
                        NumberAnimation { to: 21; duration: 450; easing.type: Easing.OutSine }
                        NumberAnimation { to: 1; duration: 900; easing.type: Easing.InOutSine }
                        NumberAnimation { to: 11; duration: 450; easing.type: Easing.InSine }
                    }
                }
            }
            Item { x: 325; y: 229; opacity: 0
                SequentialAnimation on x {
                    loops: Animation.Infinite
                    NumberAnimation { to: 133; duration: 2600; easing.type: Easing.InOutSine }
                    NumberAnimation { to: 325; duration: 2600; easing.type: Easing.InOutSine }
                }
                SequentialAnimation on y {
                    loops: Animation.Infinite
                    NumberAnimation { to: 269; duration: 1300; easing.type: Easing.OutSine }
                    NumberAnimation { to: 189; duration: 2600; easing.type: Easing.InOutSine }
                    NumberAnimation { to: 229; duration: 1300; easing.type: Easing.InSine }
                }
                SequentialAnimation on opacity {
                    loops: Animation.Infinite
                    NumberAnimation { to: 0; duration: 0 }
                    PauseAnimation { duration: 2600 }
                    NumberAnimation { to: 1; duration: 0 }
                    PauseAnimation { duration: 2600 }
                }
                Image { source: "art/planet0.png" }
            }
            Image { x: 145; y: 145; source: "art/sun-halo.png"
                SequentialAnimation on opacity {
                    loops: Animation.Infinite
                    NumberAnimation { to: 0.6; duration: 1300; easing.type: Easing.InOutSine }
                    NumberAnimation { to: 1; duration: 1300; easing.type: Easing.InOutSine }
                }
            }
            Image { x: 209; y: 209; source: "art/sun.png" }
            Item { x: 325; y: 229; opacity: 1
                SequentialAnimation on x {
                    loops: Animation.Infinite
                    NumberAnimation { to: 133; duration: 2600; easing.type: Easing.InOutSine }
                    NumberAnimation { to: 325; duration: 2600; easing.type: Easing.InOutSine }
                }
                SequentialAnimation on y {
                    loops: Animation.Infinite
                    NumberAnimation { to: 269; duration: 1300; easing.type: Easing.OutSine }
                    NumberAnimation { to: 189; duration: 2600; easing.type: Easing.InOutSine }
                    NumberAnimation { to: 229; duration: 1300; easing.type: Easing.InSine }
                }
                SequentialAnimation on opacity {
                    loops: Animation.Infinite
                    NumberAnimation { to: 1; duration: 0 }
                    PauseAnimation { duration: 2600 }
                    NumberAnimation { to: 0; duration: 0 }
                    PauseAnimation { duration: 2600 }
                }
                Image { source: "art/planet0.png" }
            }
            Item { x: 86; y: 224; opacity: 1
                SequentialAnimation on x {
                    loops: Animation.Infinite
                    NumberAnimation { to: 362; duration: 4200; easing.type: Easing.InOutSine }
                    NumberAnimation { to: 86; duration: 4200; easing.type: Easing.InOutSine }
                }
                SequentialAnimation on y {
                    loops: Animation.Infinite
                    NumberAnimation { to: 282; duration: 2100; easing.type: Easing.OutSine }
                    NumberAnimation { to: 166; duration: 4200; easing.type: Easing.InOutSine }
                    NumberAnimation { to: 224; duration: 2100; easing.type: Easing.InSine }
                }
                SequentialAnimation on opacity {
                    loops: Animation.Infinite
                    NumberAnimation { to: 1; duration: 0 }
                    PauseAnimation { duration: 4200 }
                    NumberAnimation { to: 0; duration: 0 }
                    PauseAnimation { duration: 4200 }
                }
                Image { source: "art/planet1.png" }
                Image { x: 37; y: 11; source: "art/moon.png"
                    SequentialAnimation on x {
                        loops: Animation.Infinite
                        NumberAnimation { to: -15; duration: 900; easing.type: Easing.InOutSine }
                        NumberAnimation { to: 37; duration: 900; easing.type: Easing.InOutSine }
                    }
                    SequentialAnimation on y {
                        loops: Animation.Infinite
                        NumberAnimation { to: 21; duration: 450; easing.type: Easing.OutSine }
                        NumberAnimation { to: 1; duration: 900; easing.type: Easing.InOutSine }
                        NumberAnimation { to: 11; duration: 450; easing.type: Easing.InSine }
                    }
                }
            }
            Item { x: 388; y: 220; opacity: 0
                SequentialAnimation on x {
                    loops: Animation.Infinite
                    NumberAnimation { to: 24; duration: 6800; easing.type: Easing.InOutSine }
                    NumberAnimation { to: 388; duration: 6800; easing.type: Easing.InOutSine }
                }
                SequentialAnimation on y {
                    loops: Animation.Infinite
                    NumberAnimation { to: 142; duration: 3400; easing.type: Easing.OutSine }
                    NumberAnimation { to: 298; duration: 6800; easing.type: Easing.InOutSine }
                    NumberAnimation { to: 220; duration: 3400; easing.type: Easing.InSine }
                }
                SequentialAnimation on opacity {
                    loops: Animation.Infinite
                    NumberAnimation { to: 0; duration: 0 }
                    PauseAnimation { duration: 6800 }
                    NumberAnimation { to: 1; duration: 0 }
                    PauseAnimation { duration: 6800 }
                }
                Image { source: "art/planet2.png" }
            }
        }

        // Page 3: the same path with different curves.
        Item { x: 960; width: 480; height: 480
            Image { x: 40; y: 26; source: "art/title-motion.png" }
            Image { x: 32; y: 141; source: "art/label0.png" }
            Image { x: 158; y: 149; source: "art/lane.png" }
            Image { x: 146; y: 132; source: "art/ball0.png"
                SequentialAnimation on x {
                    loops: Animation.Infinite
                    PauseAnimation { duration: 350 }
                    NumberAnimation { to: 390; duration: 1500; easing.type: Easing.Linear }
                    PauseAnimation { duration: 350 }
                    NumberAnimation { to: 146; duration: 1500; easing.type: Easing.Linear }
                }
            }
            Image { x: 32; y: 195; source: "art/label1.png" }
            Image { x: 158; y: 203; source: "art/lane.png" }
            Image { x: 146; y: 186; source: "art/ball1.png"
                SequentialAnimation on x {
                    loops: Animation.Infinite
                    PauseAnimation { duration: 350 }
                    NumberAnimation { to: 390; duration: 1500; easing.type: Easing.InOutSine }
                    PauseAnimation { duration: 350 }
                    NumberAnimation { to: 146; duration: 1500; easing.type: Easing.InOutSine }
                }
            }
            Image { x: 32; y: 249; source: "art/label2.png" }
            Image { x: 158; y: 257; source: "art/lane.png" }
            Image { x: 146; y: 240; source: "art/ball2.png"
                SequentialAnimation on x {
                    loops: Animation.Infinite
                    PauseAnimation { duration: 350 }
                    NumberAnimation { to: 390; duration: 1500; easing.type: Easing.OutCubic }
                    PauseAnimation { duration: 350 }
                    NumberAnimation { to: 146; duration: 1500; easing.type: Easing.OutCubic }
                }
            }
            Image { x: 32; y: 303; source: "art/label3.png" }
            Image { x: 158; y: 311; source: "art/lane.png" }
            Image { x: 146; y: 294; source: "art/ball3.png"
                SequentialAnimation on x {
                    loops: Animation.Infinite
                    PauseAnimation { duration: 350 }
                    NumberAnimation { to: 390; duration: 1500; easing.type: Easing.OutBack }
                    PauseAnimation { duration: 350 }
                    NumberAnimation { to: 146; duration: 1500; easing.type: Easing.OutBack }
                }
            }
            Image { x: 32; y: 357; source: "art/label4.png" }
            Image { x: 158; y: 365; source: "art/lane.png" }
            Image { x: 146; y: 348; source: "art/ball4.png"
                SequentialAnimation on x {
                    loops: Animation.Infinite
                    PauseAnimation { duration: 350 }
                    NumberAnimation { to: 390; duration: 1500; easing.type: Easing.OutBounce }
                    PauseAnimation { duration: 350 }
                    NumberAnimation { to: 146; duration: 1500; easing.type: Easing.OutBounce }
                }
            }
        }

        // Page 4: the program puts the camera picture on this page.
        Item { x: 1440; width: 480; height: 480
            Image { x: 40; y: 26; source: "art/title-camera.png" }
            Image { id: cameraWait; x: 140; y: 247; source: "art/camera-wait.png" }
            Image { id: cameraNone; x: 140; y: 247; source: "art/camera-none.png"; visible: false }
            Item { x: 96; y: 116; width: 288; height: 288
                MouseArea { anchors.fill: parent; onPressed: screen.cameraTouched() }
            }
        }
    }

    Item { x: 77; y: 408; width: 326; height: 58
        Image { source: "art/bar.png" }
        Image { id: marker; x: 6; y: 6; source: "art/marker.png"
            Behavior on x { NumberAnimation { duration: 420; easing.type: Easing.OutBack } }
        }
        Image { x: 29; y: 15; source: "art/icon-flame.png" }
        Image { x: 109; y: 15; source: "art/icon-orbit.png" }
        Image { x: 189; y: 15; source: "art/icon-curve.png" }
        Image { x: 269; y: 15; source: "art/icon-camera.png" }
        Item { x: 0; y: 0; width: 83; height: 58
            MouseArea { anchors.fill: parent; onPressed: { pages.x = 0; far.x = 0; marker.x = 6; screen.cameraHidden() } }
        }
        Item { x: 83; y: 0; width: 80; height: 58
            MouseArea { anchors.fill: parent; onPressed: { pages.x = -480; far.x = -40; marker.x = 86; screen.cameraHidden() } }
        }
        Item { x: 163; y: 0; width: 80; height: 58
            MouseArea { anchors.fill: parent; onPressed: { pages.x = -960; far.x = -80; marker.x = 166; screen.cameraHidden() } }
        }
        Item { x: 243; y: 0; width: 83; height: 58
            MouseArea { anchors.fill: parent; onPressed: { pages.x = -1440; far.x = -120; marker.x = 246; screen.cameraShown() } }
        }
    }

    // Only the size of this image is important: camera.c replaces its pixels.
    Image { id: cameraPicture; x: 96; y: 116; source: "art/camera-slot.png"; visible: false }
}
