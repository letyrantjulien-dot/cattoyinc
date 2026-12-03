# Cat Toy Inc

A peek-a-boo box for cats, built on an ESP32-S3-Zero. A motion sensor wakes it up when a cat walks over. Two wool felt tails then take turns peeking out of slits in a printed ring, and a swat sends a tail back into its burrow. A phone can drive the tails by hand over Bluetooth, straight from the browser.

This repository holds the whole toy as it runs today: the build guide app, the Bluetooth remote, the firmware, the printable parts and the protocol between them.

Built with AI assistance (Claude). Every file is reviewed, credited and maintained by a person, and this repository is the maintained home of the toy, not a dump.

![The skeleton from above, wired, with both servos in the saddle](docs/photos/15-skeleton-from-above.jpg)

## What each folder holds

| Folder | What | Version |
|---|---|---|
| [`app/`](app/) | **Cat Toy Design**, the build guide: 25 steps, the wiring, the ring and your servo trims, the parts, the sketches and the shopping kit. A static PWA. | v0.10.0 |
| [`remote/`](remote/) | **TheCatToyControlCenter**, the Bluetooth remote: drive a tail with your finger, start, sleep or rest the box, and change every setting it plays by. A static PWA. | v0.1.1 |
| [`firmware/twotail/`](firmware/twotail/) | The box's sketch, with `ek_link.h` beside it. | 0.9.1 |
| [`firmware/bench/`](firmware/bench/) | The bench test: both servos, the lights and both sensors, one typed command at a time. | for skeleton v20 |
| [`print/`](print/) | 15 STL files of the skeleton v20, plus the riser for the motion sensor. | skeleton v20 |
| [`docs/`](docs/) | The protocol page (cat toy link v1), the breadboard layout and the build photos. | |

Both apps are running here:
- Cat Toy Design: https://cat-toy-design.netlify.app/
- TheCatToyControlCenter: https://thecattoycontrolcenter.netlify.app/

## Which browsers

- **Cat Toy Design** works in any current browser, on a phone or a computer, and offline once opened.
- **TheCatToyControlCenter** needs Web Bluetooth: **Chrome on Android** and **Chrome on a desktop or laptop** work. **Safari on iPhone does not**: iOS has no Web Bluetooth. Without a toy nearby, the remote's pretend toy lets you try every screen.

## Bill of materials

From the build guide's Kit tab.

**Electronics**
- Waveshare ESP32-S3-Zero (the -M version comes with its pins soldered), here from the Waveshare ESP32-S3-Zero basic kit, which also holds the breadboard, jumper wires and the 8-light bar
- 2 × SG92R micro servo, 180°
- Mini PIR motion sensor, about 10 mm dome (bought separately; the kit's larger PIR with two adjustment screws is not used)
- SW-420 vibration sensor module
- WS2812 bar, 8 lights
- Electrolytic capacitor, 470 µF, 25 V
- Full-size breadboard
- Jumper wires, 20 cm, female to male and female to female
- USB power bank with a cable to USB-C, up to 170 × 75 × 20 mm
- Only if the power bank switches itself off: a holder for 4 AA with a switch, and 4 NiMH AA cells

**Skeleton**
- PLA filament, about 350 g
- 20 × M4 heat-set inserts, 6 mm long, for 5.6 mm holes
- 18 × M3 heat-set inserts, 4 mm long
- M4 socket screws: 8 × 20 mm, 3 × 12 mm, 9 × 10 mm
- 6 × M3 × 6 countersunk screws, hex socket
- M3 socket screws: 11 × 8 mm, 1 × 6 mm
- 6 × M3 wide washers
- Cardboard for the skin (a clean delivery box)

**The cat side**
- Thick zip ties, about 7.6 mm wide and at least 20 cm long, plus a few thin ones
- Pure wool felt sheets
- Self-adhesive velcro dots, 20 mm
- A small cotton bag for catnip

**Tools**
Soldering iron with a heat insert tip, lead-free solder, hex keys (2, 2.5 and 3 mm), side cutters, needle files, a small flat screwdriver, hot glue gun, cutting mat, cutter and steel ruler. A ceramic tile to work on.

**Optional:** an E!nkster 154 (Waveshare ESP32-S3 ePaper 1.54) as a hand remote over ESP-NOW. Its cat toy mode is not out yet.

## The cats' rules

From the build guide, as they stand:

- Never chase. The tail peeks and hides, it never follows a cat, and a cat can always walk away.
- Quiet speed. The arm creeps out and slips back, it never whips.
- The motion sensor runs the play: a cat near brings the tails out more often and for longer, and after a minute with no cat the box goes back to sleep. It never tracks a cat, and the tails never follow one.
- Timed sessions: 10 minutes of play, then 25 minutes of rest. The box stops itself.
- Tails are natural fibre: wool felt, cotton, wool yarn. No plastic fleece, no glitter, no plastic eyes.
- Feathers only for play you are watching, such as hand mode with the E!nkster 154 in your hand. For nights alone, wool felt tails only.
- Hand mode ends by itself: after 20 minutes of driving, the box rests 25 minutes.
- The laser stays a pen in your hand. It never goes inside the box and never runs when nobody is there.
- Catnip goes in a small cotton bag you can take out, never loose in the box.
- Every wire, the board and the power bank stay under the cover. A cat only ever meets cardboard and the tails.
- A tail that frays or loses threads goes in the bin. Cut a new one.

The felt tail sits on a velcro dot on purpose: it is the weak link, so a hard pull takes the felt off and the cat wins.

**For the maker:** the build uses a soldering iron (about 350 °C), hot glue (about 190 °C) and a lithium battery. Young makers build with an adult, cats stay out of the room until the tools are cold, and the power bank is never crushed, pierced or bent, and charged where you can see it.

## Build your own

The build guide walks through every step with a check at the end of each. In short:

### 1. Flash the firmware
- **Arduino IDE** 2.3.10.
- **Board package:** esp32 by Espressif Systems, 3.3.12. Board: *Waveshare ESP32-S3-Zero* (or *ESP32S3 Dev Module*), with **USB CDC On Boot: Enabled**.
- **Libraries:** ESP32Servo 3.2.1, Adafruit NeoPixel 1.15.5, NimBLE-Arduino 2.3.6 (by h2zero).
- Upload `firmware/bench/bench.ino` first and measure each servo's true number (steps 7 to 17 of the guide). Type both numbers into the guide's Box tab: its Code tab then gives you the box sketch with your trims already in. In this folder, `twotail.ino` carries the trims of the original box (−20 on the right, +20 on the left): change `TRIM_R` and `TRIM_L` to yours.
- Then open `firmware/twotail/twotail.ino`. `ek_link.h` sits in the same folder, so the IDE opens it as a second tab.

**Pins:** GP1 light bar (DI), GP2 swat sensor, GP4 motion sensor, GP5 right servo, GP6 left servo. 5 V feeds the servos, the light bar and the motion sensor, with the capacitor across it. 3.3 V feeds the swat sensor.

![Breadboard layout](docs/breadboard-layout.png)

### 2. Print the parts
PLA, supports **off**, each part laid as the guide's print list says. They all fit the A1 mini. The ring halves and frames print with thin break-off ribs: snip them flush after printing and file the slit lips smooth. The motion sensor's riser prints flat side down.

### 3. Deploy the two apps
Each folder is a plain static site with no build step. Drop `app/` or `remote/` on any static host (Netlify, GitHub Pages, your own server), or serve it locally. The remote needs HTTPS (or `localhost`) for Web Bluetooth. Both ship with `noindex` headers and a `robots.txt` that keeps search engines out: remove them if you want your copy found.

### 4. Pair your phone
Power the box. For 2 minutes after power-on it lets a new phone in; later, a short press on BOOT opens those 2 minutes again, with a blue blink. In the remote, tap **Find a toy nearby**, choose **CatToy-PeekABoo** and say yes when Android asks to pair. The box keeps up to three phones. Holding BOOT for 10 seconds makes it forget them all.

## A new toy for the remote

TheCatToyControlCenter is made for more than one toy. A new toy joins in three moves:
1. Its firmware advertises the cat toy service `6f0a0001-8c3d-4b6e-9a51-1c2d3e4f5a6b` and a name starting with `CatToy-`.
2. Its **info** characteristic answers with a new `type` word, and its status, command and settings characteristics follow [cat toy link v1](docs/cat-toy-link-v1.md).
3. In `remote/index.html`, a new entry in `TOY_TYPES` under that word lists its settings in groups (key, label, unit, min, max, step, default). The remote then opens that toy's panel.

## Credits

This toy stands on the work of others:

| What | By | Licence |
|---|---|---|
| [Arduino IDE](https://github.com/arduino/arduino-ide) | Arduino | AGPL-3.0 |
| [ESP32 Arduino core](https://github.com/espressif/arduino-esp32) | Espressif | LGPL-2.1 |
| [ESP-NOW](https://github.com/espressif/arduino-esp32), the direct radio for hand mode, in the core above | Espressif | LGPL-2.1 |
| [ESP32Servo](https://github.com/madhephaestus/ESP32Servo) | Kevin Harrington, John K. Bennett | LGPL-2.1 |
| [Adafruit NeoPixel](https://github.com/adafruit/Adafruit_NeoPixel) | Adafruit | LGPL-3.0 |
| [NimBLE-Arduino](https://github.com/h2zero/NimBLE-Arduino), on Apache Mynewt NimBLE | h2zero | Apache-2.0 |
| [Web Bluetooth](https://webbluetoothcg.github.io/web-bluetooth/), as built into Chromium | W3C Web Bluetooth Community Group | W3C community specification |
| `ek_link.h` 1.1.2, the radio link of the E!nkster firmware, copied in as it is | InvisibleChaos | MIT |
| TheBumperM@ker, the InvisibleChaos print editor that designed the skeleton v20 and the riser | InvisibleChaos | MIT |
| [Manifold](https://github.com/elalish/manifold), the geometry library behind the printable parts | Manifold contributors | Apache-2.0 |
| Type in both apps: your device's own system fonts | | |

No library is bundled here: the Arduino IDE installs each one from its own source, under its own licence.

## Licence

MIT, see [LICENSE](LICENSE). Copyright © 2026 Julien Le Tyrant / InvisibleChaos.

## Legal

[InvisibleChaos](https://invisiblechaos.netlify.app/) · [Ethos](https://invisiblechaos.netlify.app/ethos.html) · [Impressum](https://invisiblechaos.netlify.app/impressum.html) · [Datenschutz](https://invisiblechaos.netlify.app/datenschutz.html)

## Build photos

| | | |
|---|---|---|
| ![](docs/photos/01-board-kit-contents.jpg) The board kit | ![](docs/photos/02-esp32-s3-zero-m.jpg) ESP32-S3-Zero-M | ![](docs/photos/03-sg92r-servo-and-tester.jpg) SG92R servo |
| ![](docs/photos/04-light-bar-front.jpg) The 8-light bar | ![](docs/photos/05-light-bar-pins.jpg) Its pins | ![](docs/photos/06-capacitor-470uf.jpg) The 470 µF capacitor |
| ![](docs/photos/07-skeleton-frame.jpg) The skeleton frame | ![](docs/photos/08-servo-saddle-dry-fit.jpg) Saddle dry fit | ![](docs/photos/09-servos-in-saddle.jpg) Servos in the saddle |
| ![](docs/photos/10-motion-sensors-kit-and-mini.jpg) Kit PIR and the mini PIR | ![](docs/photos/11-breadboard-in-the-head.jpg) The breadboard in the head | ![](docs/photos/12-skeleton-wired.jpg) Wired up |
| ![](docs/photos/13-board-on-breadboard.jpg) The board on the breadboard | ![](docs/photos/14-board-close-up.jpg) Close up | ![](docs/photos/15-skeleton-from-above.jpg) From above |

Tested by two cats, several rounds, hardcore. Everything held.

Written by Julien and Claude the AI
