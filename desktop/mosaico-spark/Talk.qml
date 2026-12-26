// SPDX-License-Identifier: BSD-2-Clause
// Copyright (c) 2026 EmberBSD contributors.
// The lower part of a conversation. talk.c gives the values.
import QtQuick

Item {
    id: talk
    width: 480; height: 200

    Item {
        width: 480; height: 134; visible: app.talkState == app.talkAsks
        SmallText {
            y: app.listening ? 7 : 11; anchors.horizontalCenter: parent.horizontalCenter
            text: !app.listening ? (app.microphone ? qsTr("Touch a question:") : qsTr("The microphone is off. Touch a question:")) :
                app.photoLost ? qsTr("The photo is lost. Ask about the board:") :
                app.photo ? qsTr("Ask about the photo, or touch:") : qsTr("I am listening. Or touch a question:")
        }
        Rectangle { y: 32; width: app.loudness; height: 6; radius: 3; anchors.horizontalCenter: parent.horizontalCenter; color: app.orange; visible: app.listening }
        Repeater {
            id: questions; model: 2
            Rectangle {
                x: 28; y: 46 + index * 42; width: 424; height: 38; radius: 14
                color: area.containsPress ? app.cardOn : app.card
                SmallText { id: label; y: 10; anchors.horizontalCenter: parent.horizontalCenter; color: app.cream; text: "" }
                MouseArea { id: area; y: -2; width: 424; height: 42; onClicked: app.pickQuestion(index) }
            }
        }
    }

    Item {
        width: 480; height: 134; visible: app.talkState == app.talkConfirms
        BoldText {
            y: 17; anchors.horizontalCenter: parent.horizontalCenter
            text: app.written ? qsTr("Send the photo?") : app.photo ? qsTr("Send the photo and %1 s of voice?").arg(app.seconds) : qsTr("Send the recording, %1 s?").arg(app.seconds)
        }
        SmallText { y: 55; anchors.horizontalCenter: parent.horizontalCenter; text: qsTr("It goes to %1.").arg(app.server) }
        SmallText { y: 81; anchors.horizontalCenter: parent.horizontalCenter; text: qsTr("The model can read the board's sensors.") }
    }

    Column {
        x: 28; y: 3; spacing: 4; visible: app.talkState == app.talkWorks
        Item { width: 424; height: 26; visible: app.question != ""
            SmallText { width: 424; elide: Text.ElideRight; text: app.question }
        }
        Repeater {
            id: steps; model: Math.min(app.stepCount, 3)
            Item {
                width: 424; height: 22
                Image { x: -4; y: -5; source: "art/icon-check-mint.png" }
                SmallText { id: title; x: 30; width: 394; elide: Text.ElideRight; color: app.cream; text: "" }
            }
        }
        Item { width: 424; height: 22
            SmallText { color: app.orange; text: app.question == "" ? qsTr("Reading the words…") : app.photo ? qsTr("Looking at the photo…") : qsTr("Thinking…") }
            SmallText {
                width: 424; horizontalAlignment: Text.AlignRight
                text: app.network == 0 ? qsTr("Waiting · %1 s").arg(app.networkAmount) :
                    app.network == 1 ? qsTr("Sending · %1 KB").arg(app.networkAmount) : qsTr("Receiving · %1 KB").arg(app.networkAmount)
            }
        }
    }

    Item {
        width: 480; height: 134; visible: app.talkState == app.talkAnswers
        SmallText { x: 28; y: 5; width: 424; elide: Text.ElideRight; visible: !loading.visible; text: app.mute ? qsTr("There is no voice now, please read:") : app.question }
        Item { id: loading; y: 5; width: 480; height: 22; visible: app.speaking && app.reserve < 100
            SmallText { id: word; x: 28; color: app.orange; text: qsTr("Loading speech…") }
            Rectangle { x: 42 + word.width; y: 6; width: 410 - word.width; height: 8; radius: 4; color: app.cardOn }
            Rectangle { x: 42 + word.width; y: 6; width: 8 + Math.floor((402 - word.width) * app.reserve / 100); height: 8; radius: 4; color: app.orange }
        }
        Flickable {
            id: answer
            y: 35; width: 480; height: 92; clip: true
            boundsBehavior: Flickable.StopAtBounds; contentHeight: words.height
            Note { id: words; width: 424; color: app.cream; text: app.answerText }
        }
        Rectangle {
            x: 468; y: 35 + Math.round(answer.visibleArea.yPosition * 92); width: 4; height: Math.round(answer.visibleArea.heightRatio * 92); radius: 2
            color: app.cardOn; visible: answer.visibleArea.heightRatio < 1
        }
    }

    // One button for each work: a late touch of "Stop" does not ask again.
    PanelButton {
        x: 28; y: 134; width: 268; height: 56; strong: true; visible: app.talkState != app.talkWorks && !app.speaking
        label: app.talkState == app.talkAsks ? (app.listening ? qsTr("Send") : qsTr("Talk")) : app.talkState == app.talkConfirms ? qsTr("Send") :
            app.failed ? qsTr("Try again") : qsTr("Ask again")
        onClicked: app.talkNext()
    }
    PanelButton { x: 28; y: 134; width: 268; height: 56; strong: true; visible: app.speaking; label: qsTr("Stop"); onClicked: app.stopSpeech() }
    PanelButton {
        x: 306; y: 134; width: 146; height: 56; visible: app.talkState != app.talkWorks
        label: app.talkState == app.talkConfirms ? qsTr("No") : app.talkState == app.talkAsks && app.listening ? qsTr("Cancel") : qsTr("Close")
        onClicked: app.leaveTalk()
    }
    PanelButton { x: 106; y: 134; width: 268; height: 56; visible: app.talkState == app.talkWorks; label: qsTr("Cancel"); onClicked: app.leaveTalk() }
}
