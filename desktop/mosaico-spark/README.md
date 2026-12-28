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
- Today the system uses the camera, I²C, UART, and the digital pins and the
  analog input at the right.
  The analog output and the touch channels have no driver yet, and the pages
  say so.

## The orange button

It is on the top edge (GPIO7, `gpio-keys`, `/dev/wskbd0`). The page *Оранжевая
кнопка* in the settings selects its job:

- **a question:** press and speak, press again to send;
- **a picture:** the first press opens the camera, the second takes the picture,
  and the third gives it to Spark;
- **the screen:** a press turns the panel off, also the clock, and the next one turns
  it on. Then only the button or a touch wakes the panel, because a press also moves
  the board. During a conversation or with the camera the button does the next step
  there.

During an answer a press starts the next question. The button also wakes a dark
panel. The host test is `test-button.py`.

## Motion

`device_motion()` reads the acceleration sensor `bmi270g0` from `/dev/sysmon`, ten
times each second on the main page and three times on others. `motion.c` finds the
gestures, and `spark.c` answers:

| Motion | Answer |
| --- | --- |
| lean | the eyes slide to the lower side and come back |
| pick up after 4 s at rest | the panel wakes, and Spark asks where you go |
| shake | crossed eyes, and the ring turns faster |
| put on its face | the panel is dark until you turn the board again |

The camera and a conversation do not stop. The host test is `test-motion.py`.

## Rest

After a time without a touch the panel shows `Rest.qml`: the clock and the sleeping
ring on black, with 20 % of the light. The picture moves each minute, so that it does
not burn in. On the battery the panel is dark in place of this. If the settings permit
the clock on the battery, it is dark at 20 % and below. `status_may_rest()` decides with the current of the gauge.

At rest the radio also sleeps between the beacons (`ifconfig espwifi0 powersave`), so
the board answers the network later, for example after 0.1 s. The first touch wakes the
radio, too. Spark sets this mode itself: a choice made by hand does not stay.

## Sleep

On the battery, a minute after the screen goes dark, the whole chip sleeps
(`sysctl machdep.sleep`): it needs 9 mA, or 14 mA with a camera, in place of about
60 mA. A touch or the orange button ends the sleep, and the network comes back some
seconds later. Copy [`sysctl.conf`](sysctl.conf) to `/etc`: without the search for another
user of the address the network is there after 3 to 5 seconds in place of 9 to 11. Every 15 minutes Spark looks at the battery. In the sleep it does not
notice motions or the charger, and nobody can log in. A conversation, the camera and a
sound prevent the sleep. The settings can turn it off.

## Sounds and movement

`sound.c` computes the short sounds of the touches, of the charger, of the connectors
and of the answers from a table with notes. There are no sound files. A rising sound
means on, open or good, and a falling sound means the opposite. A new sound replaces
the last one. The speaker stays open for 1.5 s after a sound, then the amplifier can
go off. The microphone gets the audio device alone: no sound plays while it records.
The page *Громкость и звуки* has their volume and a switch for each of the 12 kinds in
`sound.h`. A switch plays its sound when you turn it on. The sounds of the touches, the
keyboard and the switches are off until you turn them on. The host test is
`test-sound.py`.

`status_power()` reads the gauge each second, and every 3 s at rest. When you connect
or remove the charger, `PowerCard.qml` comes from the top with the charge, and the
panel wakes. It does not wake if you turned it off with the button or put the board on
its face. The same card gives one warning at 10 %. The host
test is `test-power.py`.

A deeper page of the settings comes from the right, and an earlier one from the left.
`spark.c` and `settings.c` start such movements with `eqml_ui_animate()`. The knob of a
switch and the mark of a choice have a QML `Behavior`. The light of the panel changes
in 8 steps.

## Settings

Touch the gear on the main page.

| Page | Content |
| --- | --- |
| Wi-Fi | scan, password, connection, address |
| Глаза и уши (eyes and ears) | the switches of the camera, the microphone and the motion; the permission before a recording leaves the device |
| Голос и характер (voice and character) | spoken answers, humor |
| Громкость и звуки (volume and sounds) | the total volume, the volume of the sounds, a switch for each kind of sound |
| Оранжевая кнопка (orange button) | a question, a picture or the screen |
| Чем думает (mind) | model, key, network, clock |
| Язык (language) | Russian or English, see [Languages](#languages) |
| Экран (screen) | brightness, time until the panel rests, and what it shows then |
| Устройство (device) | version, time since start, battery, restart |

The choices are in `/var/db/spark-ui.conf`. The first touch on a resting panel only
wakes it. Brightness needs a kernel with `WSDISPLAYIO_PARAM_BRIGHTNESS` for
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

**The pages are QML.** `Settings.qml` has the pages, `Slots.qml` those of the
connectors, `Talk.qml` the conversation, `Status.qml` the line above the ring, and the
small files such as `MenuRow.qml` the parts that repeat. All of
them also run in Qt 6. The values are properties of `Spark.qml`: `settings.c`, `talk.c` and `status.c` give
them with `eqml_ui_set_int()` and `eqml_ui_set()`, and do what the signals of
the pages ask for. `slots.c` colors the contacts in `WirePlan.qml` and leads the
wires.

**The digital pins.** The page *Цифровые контакты* of the right slot turns an LED at
the pin 38 on and shows a button at the pin 5. `device.c` uses `/dev/gpio0`, see
[its README](https://github.com/oxtech-ember/EmberBSD/blob/main/sys/arch/riscv/espressif/README.gpio.md).
Copy [`gpio.conf`](gpio.conf) to `/etc` and set `gpio=YES` in `/etc/rc.conf`: the
system configures pins only during its startup. With the camera in
the kernel its driver has the pins of the left slot.

**The analog input.** The page *Аналоговый вход* of the right slot shows the voltage
at the pin 46 with a bar, twenty times each second. `device_voltage()` reads the
sensor `GPIO46` of `/dev/sysmon`, see the
[README of the driver](https://github.com/oxtech-ember/EmberBSD/blob/main/sys/arch/riscv/espressif/README.adc.md).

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
has USB power, and the rates of the network: orange out, green in. During a question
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

The translations use the tools of Qt. The texts in the code are English:
`translate("Settings", "Volume")` in C, as `QCoreApplication::translate()`, and
`qsTr()` in the QML files. `i18n/spark_ru.ts` has the Russian ones. Change
that file with Qt Linguist or an editor. After a change of a text in the code,
let `lupdate` find it:

```sh
cd desktop/mosaico-spark
lupdate *.qml *.c -locations none -no-obsolete \
    -source-language en -target-language ru -ts i18n/spark_ru.ts
```

The build makes C tables from the TS file with
[`qml-translate.py`](https://github.com/oxtech-ember/EmberBSD-SDK/blob/main/docs/qml.md#translations)
of the SDK. It stops if a translation has other values like `%d` than the English
text, or if the fonts do not have a letter.

The language of the settings is also the language of the conversation:
`SPARK_LANGUAGE` gives it to the speech recognition, and a text in `talk.c` tells
the model to answer in it. A voice model must know the language, too. The titles
of the readings are in `talk.c` by the `name` in `agent.json`; a reading with
another name shows its own `title`.

To add a language, make its TS file, give it to `qml-translate.py` and
`qml-compile.py` in `build.sh`, and add the language to `settings.h` and
`settings.c`. The fonts get the letters of the TS files during the build.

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

`make-art.py` draws all images, and writes `Spark.qml` from `Spark.qml.in`: it puts
in the image names. Run it only to change the design. It needs Pillow, cairocffi
and NumPy:

```sh
python3 make-art.py
```

The directory `fonts` has the unchanged variable fonts
[Inter](https://github.com/rsms/inter) 4.001 and
[Source Serif 4](https://github.com/adobe-fonts/source-serif) 4.004 from
[Google Fonts](https://github.com/google/fonts), both with the SIL Open Font
License. The QML compiler makes the glyphs in the sizes that the program uses, see
[Fonts](https://github.com/oxtech-ember/EmberBSD-SDK/blob/main/docs/qml.md#fonts). The serif font
is the voice of Spark; Inter is for facts and controls. The large images have
the color of the background in place of an alpha plane, which halves the memory
for the pixel processor. The icons of the settings have alpha, because a row
changes its color under the finger. Four images of the ring make an endless rotation: after 12
degrees the coil of 30 turns looks the same.
