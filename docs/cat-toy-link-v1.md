# Cat toy link v1 · 14.11.2026

How TheCatToyControlCenter talks to a cat toy, and how a new toy joins. Owner: the cat toy chat. The first toy is the two-tail peek-a-boo box (firmware v0.9.0). A change to this page is a shared change (v14): it is announced in one line at the next contract round.

## The link
Bluetooth Low Energy. The app uses Web Bluetooth: Chrome on Android, Chrome on a laptop, and Chromium on the PowerD3ck! once its kiosk allows it. iPhones have no Web Bluetooth. Nothing leaves the room, and no server is involved.

## Finding a toy
- Every cat toy advertises the same service, and a name that starts with `CatToy-` (the box: `CatToy-PeekABoo`).
- Service: `6f0a0001-8c3d-4b6e-9a51-1c2d3e4f5a6b`

## The four characteristics
| UUID ending | Name | How | What |
|---|---|---|---|
| `…0002…` | info | read, open | who am I, as JSON |
| `…0003…` | status | read, notify, paired | what the toy is doing, as JSON |
| `…0004…` | command | write, paired | one command as text |
| `…0005…` | settings | read, write, paired | `key=value;key=value` |

Full UUIDs: `6f0a000N-8c3d-4b6e-9a51-1c2d3e4f5a6b`, with N = 2, 3, 4, 5.

## 1. Info, "who am I"
`{"link":1,"type":"twotail-peekaboo","name":"Peek-a-boo box","fw":"0.9.0","parts":2}`
- `link`: the version of this page. An app that only knows v1 refuses a higher number politely.
- `type`: picks the control panel in the app. A new toy type gets a new word here.
- `name`: shown to people. `fw`: the toy's firmware. `parts`: how many moving parts (tails).

## 2. Status
Sent when something changes, and once a second otherwise. Short keys, so it fits one packet.
`{"m":"playing","t":"R","ar":120,"al":330,"cat":1,"pl":95,"se":600,"hb":1140,"lk":0,"rs":0,"sw":0,"st":0,"pw":1,"msg":"the right tail plays"}`

| Key | Meaning |
|---|---|
| `m` | mode: `waiting` (asleep), `playing`, `resting`, `hand` (a person drives), `pairing` (the 154 window) |
| `t` | the part a person drives: `R`, `L` or empty |
| `ar`, `al` | each tail's arm angle, clockwise from 12 o'clock (the head) |
| `cat` | 1 while a cat is near (recent motion) |
| `pl`, `se` | seconds played since the last rest, and the session length in seconds |
| `hb`, `lk` | hand mode seconds left; 1 while hand mode rests |
| `rs` | seconds of rest left |
| `sw` | 1 while a tail stays hidden after a swat |
| `st` | seconds before the motion sensor has settled |
| `pw` | 1 while a new phone may connect |
| `msg` | the toy's last sentence, for 4 seconds |

A toy type may add keys of its own. An app ignores keys it doesn't know.

## 3. Commands
Plain text, one per write.
- `go <angle>`: hand mode. Takes the part to that place, at quiet speed. For the box, the track runs from 30 (1 o'clock, right burrow) round by 180 to 330 (11 o'clock, left burrow). Up to 180 it is the right tail, beyond it the left. Crossing 6 o'clock sends one home and brings the other out.
- `beat`: "I'm still here", every second while a person drives. Without a word for 3 seconds, the toy ends hand mode and hides the part.
- `wiggle`, `hide`
- `stop`: everything home, hand mode ends, the toy sleeps.
- `play`: start playing now. `sleep`: go to sleep. `rest`: start a rest now.
- `defaults`: every setting back to its default.

Hand mode keeps its budget and rest, as set in the settings. A swat hides the part and holds it hidden for 4 seconds, from the app as from the 154.

## 4. Settings
Read: every setting, `key=value` joined by `;`. Write: one or more `key=value` joined by `;`. The toy checks each against its range and against the others (for example, a burrow must come before the peek, and the peek before the out zone). A refused value changes nothing, and the toy says why in `msg`. Saved settings survive a power-off.
The app holds each toy type's list of settings: label, unit, group, step. The toy holds the ranges, so the toy has the last word.

## 5. Who may connect
- Every characteristic except info needs a paired connection. The phone pairs the first time with no code, the usual "Pair?" question on Android.
- A toy only accepts a **new** phone for 2 minutes: after power-on, or after a short press on its button (the box: BOOT, under a second or so). It then remembers the phone, up to three.
- Holding the button 10 seconds makes the toy forget every phone (and, for the box, its 154).

## 6. A new toy type joins
1. It advertises the service and a `CatToy-` name.
2. It answers info with its own `type`, `name`, `fw` and `parts`.
3. It sends status with at least `m` and `msg`, plus its own keys.
4. It understands `stop`, `play`, `sleep`, `rest`, `defaults` and `beat`, plus its own commands.
5. It keeps its settings as `key=value`, with ranges checked on the toy.
6. The app gets a panel for the new `type`: the drive surface and the settings list. Everything else (finding, pairing, status bar, play clock, stop) is shared.

Written by Julien and Claude the AI
