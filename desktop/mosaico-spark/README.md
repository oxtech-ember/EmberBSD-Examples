# Mosaico Spark

[Spark](https://github.com/oxtech-ember/EmberBSD-Spark) as a companion, for the
480 × 480 panel of ESP-Mosaico. The texts on the screen are in Russian.

## The idea

- **The ring is Spark.** It is one character in all states: it looks, listens,
  thinks and speaks.
- **The edges of the screen are the slots of the case.** The left tab is the
  connector H2, and the right one is H1. Each shows the module in its slot.
- **Speak or show.** The two inputs are the voice and the camera. The user does
  not type.
- **The work is visible.** The page names each reading and what the network does.
- **Spark reads by itself, but changes something only with permission.**

## The connectors

Each side has a tab for the thing that is in its slot, or a plus:

- **Touch the plus** to select an interface. Its page has a warning, a plan of
  the wires, notes, and what the system can do with it now. *Подключил*
  (connected) puts it in the tab.
- **Touch the tab** to use it. For the camera this opens the camera; other
  interfaces show their page.
- **Hold the tab** for 0.8 s to release the slot.

A green name in a tab means that the system can use the interface, and for a
module that it is there. The choice stays in the settings file.

`slots.c` has the contacts of ESP-Mosaico V1.2 from the
[user guide](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32s31/esp-mosaico/user_guide.html).
The plans show the side of the case as the user sees it. The odd contacts are
near the screen, and the connector at the left stands on its head: its power is
at the bottom.

- **Connect with the power off.** The
  [safety rules](https://mosaico.espressif.com/guide/safety/) require this for
  each module. The camera module permits an insertion with the power on, but
  [not a removal](https://mosaico.espressif.com/guide/faq). The case has a
  battery, so the user must press the power button: to remove the cable is not
  enough.
- **A module has a memory** at the I²C address 0x50 (left) or 0x51 (right) with
  its type and name. The program reads it through `/dev/iic0` and `/dev/iic1`.
  It cannot see wires.
- Today the system uses the camera, I²C and UART. The digital and analog
  contacts and the touch channels have no driver yet, and the pages say so.

## The orange button

It is on the top edge (GPIO7, `gpio-keys`, `/dev/wskbd0`). The page *Оранжевая
кнопка* in the settings selects its job:

- **a question:** press and speak, press again to send;
- **a picture:** the first press opens the camera, the second takes the picture,
  and the third gives it to Spark.

During an answer a press starts the next question. The button also wakes a dark
panel.

## Settings

Touch the gear on the main page.

| Page | Content |
| --- | --- |
| Wi-Fi | scan, password, connection, address |
| Глаза и уши (eyes and ears) | the switches of the camera and the microphone; the permission before a recording leaves the device |
| Голос и характер (voice and character) | spoken answers, volume, humor |
| Оранжевая кнопка (orange button) | a question or a picture |
| Чем думает (mind) | model, key, network, clock |
| Язык (language) | Russian, English or Chinese, see [Languages](#languages) |
| Экран (screen) | brightness, time until the panel is dark |
| Устройство (device) | version, time since start, battery, restart |

The choices are in `/var/db/spark-ui.conf`. The first touch on a dark panel only
turns it on. Brightness needs a kernel with `WSDISPLAYIO_PARAM_BRIGHTNESS` for
the panel; without it the page says so and the panel stays on.

**Wi-Fi.** `wifi.c` uses the control socket of `wpa_supplicant` on `espwifi0`.
A new network replaces the current one only for the time of the attempt. If
there is no connection after 25 seconds, the program removes the new network
and `wpa_supplicant` goes back to a known one. After a success it asks for
permission to add the network to `/etc/wpa_supplicant.conf`. The new file
replaces the old one in one step, with mode 0600. If the
program ends during an attempt, it does the same; only after `SIGKILL` you must
restart `wpa_supplicant`. The program writes the
password to no other file and to no log: the test runner does not log touches
on the settings pages. It adds a block at the end and does not change the blocks
of other networks, thus two saves of one network give two blocks. WPA2 and WPA3
with a password and open networks work. Enterprise networks do not.

The text of the settings changes at run time, but the QML compiler links only
fixed images. Thus `settings.c` and `panel.c` draw these pages into one picture
for `panelPage`. The letters and icons are masks in a second scene, `Kit.qml`.

The host test runs `wifi.c` with a model of `wpa_supplicant`:

```sh
python3 -B desktop/mosaico-spark/test-wifi.py
```

## The questions

*Говорить* (Speak) records a question, or the user touches one of two written
questions. `talk.c` then starts one process for the question: `agent-lua` with
[`companion.lua`](https://github.com/oxtech-ember/EmberBSD-Spark/blob/main/examples/companion.lua).
The model hears the recording, reads the device with the tools in
[`spark/agent.json`](spark/agent.json), and answers. It can also change the
brightness and the volume. The screen shows each reading. *Отправить* (Send) or
the orange button ends the recording and sends it. If the recording ends because
the user is silent, the page asks before it sends. The memory for Spark is
in use only during the question: about 1.8 MB.

The camera does the same for a picture. Its tab opens it, or the orange button: *Снять кадр* (take),
*Беру этот* (use), then a spoken or written question. `jpeg.c` writes the frame
that is on the screen as a 480 × 480 JPEG picture. The program closes the camera
before it writes the file and starts the recording, because the buffers of the
camera need 1.8 MB (`test-photo.py` checks this on the host). All questions until *Закрыть*
(close) are about this picture.

**Status.** Above the ring are the local time (`/etc/localtime`), the charge of the battery, with a bolt while it
charges, and the rates of the network: orange out, green in. During a question
the page also shows if the request goes out, if the server thinks or if the
answer comes in. `status.c` and `talk.c` take this from the byte counters of the
network interface, so it includes all other traffic of the board. The percent are
an estimate of the gauge.

**Spoken answers.** If the switch *Отвечать вслух* (answer aloud) is on and
`agent.json` has a `voice`, the text comes first, and then the speaker says it.
The sound comes in a stream and goes directly to the player, thus it needs little
memory. The player is this program with `--say` (`say.c`): it decodes base64,
because Lua needs 80 % of the processor for that, and it collects 0.9 s of sound
before the start. If the network is slower than the speech, the player stops
one time and collects 3.6 s, because one pause is better than many short ones.
During this time the wave on the screen stops, and a bar shows how much is there
(the player gives this in `/var/run/spark/speech`).
*Стоп* ends the speech and keeps the text. See
[Say the answer](https://github.com/oxtech-ember/EmberBSD-Spark/blob/main/docs/runtime.md#say-the-answer)
for the fields. `player` for this board:

```json
["/usr/bin/ui", "--say", "{rate}"]
```

This player also needs `"encoded": true`. `test-say.py` tests it on the host.

| File on the board | Source |
| --- | --- |
| `/usr/bin/agent-lua` | [static cross build](https://github.com/oxtech-ember/EmberBSD-Spark/blob/main/docs/cross-build.md) of Spark |
| `/usr/share/spark/companion.lua` | one file, see [Ask about the device](https://github.com/oxtech-ember/EmberBSD-Spark/blob/main/docs/runtime.md#ask-about-the-device) |
| `/etc/spark/agent.json`, `role.md` | the directory `spark` |
| `/etc/spark/roots.pem` | the CA certificates of the model server; for `api.x.ai` GTS Root R1 and R4 |
| `/etc/spark/key` | the token for the model server, one line, mode 0600 |

**What leaves the device:** the recording, the picture, the questions, the
readings and the last four questions with their answers go to the model server,
and only for a question of the user. For a spoken answer its text goes there one
more time. The configuration removes the messages of the radio from the kernel
log, because they have the names of near networks, and `companion.lua` removes
network addresses. The recording is in `/var/run/spark`, which only root can
read, and exists until the answer or a cancel. The picture is there, too, until
the user closes the page.

**The model server** is in `agent.json`: `baseUrl`, the name of the variable for
the token (`keyEnv`) and the model (`alias`). The example uses xAI directly. A
gateway that keeps the key of the provider is better, because each person with
root access can read a token on the device. Give the device a token of its own
with a spending limit. For a server with the OpenAI speech API, add
`"speech": {"api": "openai", "alias": "MODEL"}` after `model`.

**The clock.** TLS needs the date, and the board has no clock with a battery. The
system sets the time: use the `time` toolset of the network profile, which asks
the server `rdate_host` in `/etc/rc.conf` when the board gets its address.

## Languages

All texts are in `lang/ru.txt`, `lang/en.txt` and `lang/zh.txt`, one `NAME =
text` in each line, and the code has only the names: `T(MENU_TITLE)`. `\n` starts
a new line, and quotes keep a space at the end. `make-lang.py` makes C tables from
the files during the build. It stops if a language does not have a text, if the
values like `%d` are different, or if the fonts do not have a letter.

The language of the settings is also the language of the conversation:
`SPARK_LANGUAGE` gives it to the speech recognition, and `ROLE_NOTE` tells the
model to answer in it. A voice model must know the language, too. The titles of
the readings come from `lang/` by the `name` in `agent.json`; a reading with
another name shows its own `title`.

Run `make-art.py` after a change of a title, of a text with a new Chinese letter,
or of a text from the first part of the file, which is in pictures. To add a language, put its file
into `lang/`, its code at the end of `LANGUAGES` in `make-lang.py` and its row
into `words` in `spark.c`.

The small font has the 6763 Chinese letters of GB 2312, because the model can use
each of them. They are in the program with 2 bits for a pixel (600 KB of flash),
and only the pages with the necessary letters come into the memory.

## Build and run

Use the build environment of the
[Qt test runner](../qml-qt-tests/device/README.md#build):

```sh
sh desktop/mosaico-spark/build.sh
mosaico-spark /dev/ttyE0 /dev/wsmouse0
```

The result is `$OUT/mosaico-spark`. The camera conversion comes from the
[showcase](../mosaico-showcase/README.md).

## Design

`make-art.py` draws all images and the letters for the settings, and writes `Spark.qml` from `Spark.qml.in`: it
puts in the image names and centers the texts. `Words.qml` has the pictures with words in each language. Run it only to change the design:

```sh
python3 make-art.py --fonts /path/to/fonts
```

It needs Pillow, cairocffi, NumPy, and the variable fonts
[Inter](https://github.com/rsms/inter) (`Inter.ttf`) and
[Source Serif 4](https://github.com/adobe-fonts/source-serif) (`SourceSerif4.ttf`,
`SourceSerif4-Italic.ttf`), Noto Sans SC and Noto Serif SC from
[Google Fonts](https://github.com/google/fonts) (`NotoSansSC.ttf`, `NotoSerifSC.ttf`),
all with the SIL Open Font License. The serif font
is the voice of Spark; Inter is for facts and controls. The images have the
color of the background in place of an alpha plane, which halves the memory for
the pixel processor. Four images of the ring make an endless rotation: after 12
degrees the coil of 30 turns looks the same.
