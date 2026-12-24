# Mosaico Spark

An interactive mock-up of [Spark](https://github.com/oxtech-ember/EmberBSD-Spark)
as a companion for repairs, for the 480 × 480 panel of ESP-Mosaico. The texts on
the screen are in Russian. A label on the main page says that it is a mock-up.

**Real:** the pages, the touches, the motion, the live picture of the camera and
the settings of the device: Wi-Fi, brightness, volume and the battery.
**From a script in `spark.c`:** the modules, the voice, the vehicle data, the
knowledge base and the answers. The program does not run Spark, record sound or
send data.

## The idea

- **The ring is Spark.** It is one character in all states: it looks, listens,
  works and is happy with a result. It looks at the thing that it uses.
- **The edges of the screen are the slots of the case.** The camera is on the
  left. A module in the right slot comes in from the right edge. A new module
  gives Spark a new sense and new tools, not a new program.
- **Speak or show.** The two inputs are the voice and the camera. The user does
  not type.
- **The work is visible.** Each step names its source: a module or the
  knowledge base (a Spark worktree).
- **A code is a symptom, not a cause.** Spark says what it suspects and why,
  asks for a test, and measures again.
- **Spark reads by itself, but changes something only with permission.** The
  user must hold the button to erase the codes.
- **A solved case goes into the knowledge base**, so that the next one is
  shorter.

## The scenario

1. Touch the empty slot on the right and select OBD-II.
2. Touch *Говорить* (Speak). Spark hears that the engine misfires.
3. It reads the codes, looks at the cylinders and finds similar cases. The
   button with the pulse shows the live data.
4. Show the ignition coil to the camera and keep the picture.
5. Exchange coils 2 and 3. Spark measures again: the fault moved with the coil.
6. Hold the button to erase the codes, or select *Не сейчас* (Not now).

Without the OBD-II module, Spark asks for it. The multimeter and the UART and
I²C module only show how a module arrives. The camera tab on the left opens the
camera at any time.

## Settings

Touch the gear on the main page.

| Page | Real | Part of the mock-up |
| --- | --- | --- |
| Wi-Fi | scan, password, connection, address | |
| Глаза и уши (eyes and ears) | the switches stop the camera and the *Speak* button | the question before data leaves the device |
| Голос и характер (voice and character) | volume | spoken answers, humor |
| Разрешения (permissions) | the rule to erase codes changes the last step of the scenario | the other two rules |
| Память (memory), Чем думает (mind) | | all values |
| Экран (screen) | brightness, time until the panel is dark | |
| Устройство (device) | version, time since start, battery voltage, restart | |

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
puts in the image names and centers the texts. Run it only to change the design:

```sh
python3 make-art.py --fonts /path/to/fonts
```

It needs Pillow, cairocffi, NumPy, and the variable fonts
[Inter](https://github.com/rsms/inter) (`Inter.ttf`) and
[Source Serif 4](https://github.com/adobe-fonts/source-serif) (`SourceSerif4.ttf`,
`SourceSerif4-Italic.ttf`), both with the SIL Open Font License. The serif font
is the voice of Spark; Inter is for facts and controls. The images have the
color of the background in place of an alpha plane, which halves the memory for
the pixel processor. Four images of the ring make an endless rotation: after 12
degrees the coil of 30 turns looks the same.
