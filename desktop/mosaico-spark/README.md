# Mosaico Spark

An interactive mock-up of [Spark](https://github.com/oxtech-ember/EmberBSD-Spark)
as a companion for repairs, for the 480 × 480 panel of ESP-Mosaico. The texts on
the screen are in Russian. A label on the main page says that it is a mock-up.

**Real:** the pages, the touches, the motion and the live picture of the camera.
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

`make-art.py` draws all images and writes `Spark.qml` from `Spark.qml.in`: it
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
