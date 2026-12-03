// Two-tail peek-a-boo box, v0.9.1, for the printed skeleton v20.
// Two servos, one tail each. They take turns: one tail plays, then the other, so the cat goes round the ring.
// Three ways to play: on its own (the motion sensor runs it), with an E!nkster 154 (ek_link.h 1.1.2, second tab),
// and from TheCatToyControlCenter over Bluetooth (cat toy link v1), which also changes every setting.
// Needs the libraries ESP32Servo, Adafruit NeoPixel and NimBLE-Arduino.
// No 154 yet? Open the Serial Monitor at 115200 and type "test": you drive it with l, r, w, h and s.

#include <WiFi.h>
#include <esp_wifi.h>
#include <esp_now.h>
#include <Preferences.h>
#include <ESP32Servo.h>
#include <Adafruit_NeoPixel.h>
#include <NimBLEDevice.h>
#include "ek_link.h"

const char *FW_VERSION = "0.9.1";

// What the radio hands over, queued for the loop
struct RxItem { uint8_t mac[6]; uint8_t len; uint8_t data[EK_LINK_PAIR_LEN]; bool typed; };

// Pins, the same as in the Wiring tab
const int PIN_LEDS    = 1;
const int PIN_SWAT    = 2;
const int PIN_PIR     = 4;
const int PIN_SERVO_R = 5;   // right tail
const int PIN_SERVO_L = 6;   // left tail
const int PIN_BOOT    = 0;   // BOOT: a short press lets a new phone in for 2 minutes, 5 s pairs a 154, 10 s forgets them all

// From the Box tab, measured with the bench test. They are the defaults; the app can change them.
const int TRIM_R = -20;
const int TRIM_L = 20;
const int DIR_R  = 1;    // 1, or -1 if a bigger number turns this tail toward 6 o'clock
const int DIR_L  = 1;

// ---------------------------------------------------------------- the settings
// Every number the box plays by. Julien, 14.11: all of them can be changed from TheCatToyControlCenter.
// The box keeps each one inside its range, and refuses a set that cannot work (a burrow past the out zone, say).
// Arm angles, as on a clock seen from above: 0 is 12 o'clock (the head), 90 is 3 o'clock.
int cNear = 15, cNoCat = 60;                                   // s: motion this recent means a cat is near; none this long, sleep
int cPnMin = 1500, cPnMax = 5000, cPqMin = 8000, cPqMax = 20000; // ms: pause between turns, cat near / nothing moving
int cTwitch = 15, cMvMin = 3, cMvMax = 6, cExMin = 2, cExMax = 5; // twitch size; moves per turn; extra moves with a cat near
int cVPeek = 14, cVOut = 10, cVSlide = 8, cVHome = 3, cVHand = 6; // ms per degree: creep to the peek, come out, slide, go home, app drive
int cSess = 10, cRest = 25, cHand = 20, cSettle = 60, cHStep = 8; // min of play, min of rest, min of hand mode; s; deg per 154 press
int cBright = 25, cLStep = 55, cLights = 1;                     // light bar: brightness 0-255, ms per step, on or off
int cRHome = 30, cRPLo = 78, cRPHi = 88, cROLo = 90, cROHi = 175, cRTrim = TRIM_R, cRDir = DIR_R;     // right tail
int cLHome = 330, cLPLo = 272, cLPHi = 282, cLOLo = 185, cLOHi = 270, cLTrim = TRIM_L, cLDir = DIR_L; // left tail

struct Setting { const char *key; int *v; int lo, hi, def; };
Setting SETTINGS[] = {
  {"near", &cNear, 3, 120, 15},       {"nocat", &cNoCat, 10, 900, 60},
  {"pnmin", &cPnMin, 200, 60000, 1500}, {"pnmax", &cPnMax, 200, 60000, 5000},
  {"pqmin", &cPqMin, 500, 300000, 8000}, {"pqmax", &cPqMax, 500, 300000, 20000},
  {"twitch", &cTwitch, 0, 45, 15},    {"mvmin", &cMvMin, 0, 20, 3},     {"mvmax", &cMvMax, 0, 30, 6},
  {"exmin", &cExMin, 0, 20, 2},       {"exmax", &cExMax, 0, 20, 5},
  {"vpeek", &cVPeek, 1, 40, 14},      {"vout", &cVOut, 1, 40, 10},      {"vslide", &cVSlide, 1, 40, 8}, {"vhome", &cVHome, 1, 40, 3},
  {"vhand", &cVHand, 1, 40, 6},
  {"sess", &cSess, 1, 120, 10},       {"rest", &cRest, 0, 240, 25},     {"hand", &cHand, 1, 120, 20},
  {"settle", &cSettle, 0, 120, 60},   {"hstep", &cHStep, 1, 30, 8},
  {"bright", &cBright, 0, 255, 25},   {"lstep", &cLStep, 20, 300, 55},  {"lights", &cLights, 0, 1, 1},
  {"rhome", &cRHome, 0, 180, 30},     {"rplo", &cRPLo, 0, 180, 78},     {"rphi", &cRPHi, 0, 180, 88},
  {"rolo", &cROLo, 0, 180, 90},       {"rohi", &cROHi, 0, 180, 175},    {"rtrim", &cRTrim, -90, 90, TRIM_R}, {"rdir", &cRDir, -1, 1, DIR_R},
  {"lhome", &cLHome, 180, 360, 330},  {"lplo", &cLPLo, 180, 360, 272},  {"lphi", &cLPHi, 180, 360, 282},
  {"lolo", &cLOLo, 180, 360, 185},    {"lohi", &cLOHi, 180, 360, 270},  {"ltrim", &cLTrim, -90, 90, TRIM_L}, {"ldir", &cLDir, -1, 1, DIR_L},
};
const int N_SETTINGS = sizeof(SETTINGS) / sizeof(SETTINGS[0]);

// (Macros, not functions: the Arduino tool writes function prototypes above the first function it meets.)
#define NEAR_MS()    (cNear * 1000UL)
#define NOCAT_MS()   (cNoCat * 1000UL)
#define SESSION_MS() (cSess * 60000UL)
#define REST_MS()    (cRest * 60000UL)
#define HAND_MS()    (cHand * 60000UL)

// Julien's ruling of 15.10, choice A: a box waiting for a cat does not answer the 154.
// A wave in front of the motion sensor wakes it, then the 154 can take over. (The app always gets an answer.)
const bool HEAR_WHILE_WAITING = false;

struct Tail {
  const char *name;
  int pin, middle;         // servo pin; the arm angle when the servo sits at 90
  int home, lo, hi;        // burrow, and the limits
  int peekLo, peekHi;      // just past the hidden zone: the tail shows at the edge of the slit
  int outLo, outHi;        // out where a paw can reach it
  int trim, dir;
  int arm;                 // where the arm is now
  bool leftToRight;        // which way the lights run while this tail plays
  Servo *servo;
};
Servo servoR, servoL;
Tail R = {"right", PIN_SERVO_R, 110,  30,  30, 175,  78,  88,  90, 175, TRIM_R, DIR_R,  30, true,  &servoR};
Tail L = {"left",  PIN_SERVO_L, 250, 330, 185, 330, 272, 282, 185, 270, TRIM_L, DIR_L, 330, false, &servoL};

Adafruit_NeoPixel leds(8, PIN_LEDS, NEO_GRB + NEO_KHZ800);
Preferences prefs, cfgPrefs;

enum Own { WAITING, PLAYING, RESTING };
Own own = WAITING, ownBeforeHand = WAITING;
unsigned long ownSince = 0, nextPeekAt = 0, settleUntil = 0;
unsigned long lastMotionAt = 0, playedMs = 0;   // playedMs: play since the last rest
bool nextRight = true;   // the tails take turns
bool abortTurn = false;  // a command from the app cuts the current turn short

volatile bool swatted = false;
void IRAM_ATTR onSwat() { swatted = true; }

// Hand mode and its budget: a person drives one tail, from a 154 or from the app
bool hand = false, handFromApp = false;
Tail *active = nullptr;   // the tail that is out in hand mode, or none
unsigned long handTick = 0, lastHandEnd = 0, lockUntil = 0, swatHoldUntil = 0, lastAppAt = 0;
unsigned long budgetMs = 20UL * 60000UL;
bool locked = false, everHand = false;
int appTarget = -1;       // where the app wants the tail, on the track from 1 o'clock round to 11
Tail *heldTail = nullptr;  // the tail the app is driving, held powered between steps
unsigned long driveNext = 0, driveStillSince = 0, driveQuietUntil = 0;

// Pairing with a 154
bool paired = false, windowOpen = false;
unsigned long windowUntil = 0;
uint8_t peerMac[6], peerKey[EK_LINK_KEY_LEN];

QueueHandle_t rxQueue;
EkLinkSeq radioSeq, typedSeq;
EkLinkWatch watch;

// The serial test: a pretend 154
bool testOn = false;
uint16_t typedSeqNo = 0;
unsigned long lastTypedBeat = 0;

// What the box last said, for the app's status line
String lastMsg = "";
unsigned long msgAt = 0;
void say(const String &s) { lastMsg = s; msgAt = millis(); Serial.println(s); }

bool pump();
bool waitOrStop(unsigned long ms);

// ---------------------------------------------------------------- small helpers
// The light run (Julien, 12.11): it keeps cycling while a tail plays, left to right for the right tail,
// right to left for the left one, and stops on a swat, at rest, or once the tail is home.
int lightDir = 0, lightK = 0;            // 1: left to right, -1: right to left, 0: off
unsigned long lightNext = 0;
void lightsOff() { lightDir = 0; leds.clear(); leds.show(); }
void lightTick() {
  if (!lightDir || (long)(millis() - lightNext) < 0) return;
  lightNext = millis() + cLStep;
  leds.clear();
  for (int j = 0; j < 3; j++) {
    int i = lightK - j; if (i < 0 || i > 7) continue;
    int px = lightDir > 0 ? i : 7 - i;   // light 0 is the west end, the left tail's side
    leds.setPixelColor(px, leds.Color(0, 40 >> j, 60 >> j));
  }
  leds.show();
  lightK = (lightK + 1) % 10;            // 8 lights plus 2 steps for the trail to leave the bar
}
void lightsRun(const Tail &t) { if (!cLights) return; lightDir = t.leftToRight ? 1 : -1; lightK = 0; lightNext = 0; }
bool after(unsigned long t) { return (long)(millis() - t) >= 0; }

int servoFor(const Tail &t, int armAngle) {
  return constrain(90 + t.dir * (t.middle - armAngle) + t.trim, 0, 180);
}
bool isHome(const Tail &t) { return t.arm == t.home; }

// Move one degree at a time. A bigger stepDelay is a slower, sneakier move.
// The servo is let go 150 ms after the move: a paw in the way only ever meets a weak, short push.
void moveTail(Tail &t, int target, int stepDelay) {
  target = constrain(target, t.lo, t.hi);
  t.servo->write(servoFor(t, t.arm));
  while (t.arm != target) {
    t.arm += (target > t.arm) ? 1 : -1;
    t.servo->write(servoFor(t, t.arm));
    delay(stepDelay);
    lightTick();
  }
  for (int k = 0; k < 15; k++) { delay(10); lightTick(); }
  t.servo->release();   // no more pulses: the servo goes quiet and soft. Each servo keeps its own channel.
  swatted = false;      // our own motor shook the saddle, that was not a cat
}

uint8_t mode() {
  if (windowOpen) return EK_LINK_MODE_PAIRING;
  if (hand) return EK_LINK_MODE_HAND;
  if (own == PLAYING) return EK_LINK_MODE_PLAYING;
  if (own == RESTING) return EK_LINK_MODE_RESTING;
  return EK_LINK_MODE_WAITING;
}
uint8_t minutesUp(unsigned long ms) { return (uint8_t)min(255UL, (ms + 59999UL) / 60000UL); }

void setOwn(Own s, const char *why) {
  if (own == PLAYING && s != PLAYING) playedMs += millis() - ownSince;   // count the play toward the session
  if (s == RESTING) playedMs = 0;                                        // a rest wipes the slate
  own = s; ownSince = millis();
  if (s == PLAYING) nextPeekAt = millis();
  lightsOff();
  say(why);
}

// ---------------------------------------------------------------- settings: check, apply, save
const char *checkSettings() {
  if (!(cRHome < cRPLo && cRPLo <= cRPHi && cRPHi < cROLo && cROLo <= cROHi)) return "right tail: burrow, peek and out must follow each other";
  if (!(cLOLo <= cLOHi && cLOHi < cLPLo && cLPLo <= cLPHi && cLPHi < cLHome)) return "left tail: out, peek and burrow must follow each other";
  if (cPnMin > cPnMax || cPqMin > cPqMax) return "a pause's shortest is longer than its longest";
  if (cMvMin > cMvMax || cExMin > cExMax) return "a number of moves has its smallest above its largest";
  if (cRDir == 0 || cLDir == 0) return "a direction is 1 or -1";
  return nullptr;
}

void applySettings() {
  R.home = R.lo = cRHome; R.hi = cROHi; R.peekLo = cRPLo; R.peekHi = cRPHi; R.outLo = cROLo; R.outHi = cROHi;
  R.trim = cRTrim; R.dir = cRDir;
  L.home = L.hi = cLHome; L.lo = cLOLo; L.peekLo = cLPLo; L.peekHi = cLPHi; L.outLo = cLOLo; L.outHi = cLOHi;
  L.trim = cLTrim; L.dir = cLDir;
  R.arm = constrain(R.arm, R.lo, R.hi); L.arm = constrain(L.arm, L.lo, L.hi);
  leds.setBrightness(cBright);
  if (!cLights) lightsOff();
  if (!hand && budgetMs > HAND_MS()) budgetMs = HAND_MS();
}

void loadSettings() {
  cfgPrefs.begin("cattoycfg", false);
  for (int i = 0; i < N_SETTINGS; i++) *SETTINGS[i].v = cfgPrefs.getInt(SETTINGS[i].key, SETTINGS[i].def);
  if (checkSettings()) {   // a saved set that no longer fits: back to the defaults
    for (int i = 0; i < N_SETTINGS; i++) *SETTINGS[i].v = SETTINGS[i].def;
    cfgPrefs.clear();
  }
  applySettings();
}

String settingsText() {
  String s;
  for (int i = 0; i < N_SETTINGS; i++) { if (i) s += ';'; s += SETTINGS[i].key; s += '='; s += *SETTINGS[i].v; }
  return s;
}

// One "key=value". Returns nullptr, or why it was refused (nothing changed then).
const char *setSetting(const String &key, long val) {
  for (int i = 0; i < N_SETTINGS; i++) {
    if (key != SETTINGS[i].key) continue;
    if (val < SETTINGS[i].lo || val > SETTINGS[i].hi) return "outside its range";
    int old = *SETTINGS[i].v;
    *SETTINGS[i].v = (int)val;
    const char *why = checkSettings();
    if (why) { *SETTINGS[i].v = old; return why; }
    cfgPrefs.putInt(SETTINGS[i].key, (int)val);
    return nullptr;
  }
  return "unknown setting";
}

void settingsToDefaults() {
  for (int i = 0; i < N_SETTINGS; i++) *SETTINGS[i].v = SETTINGS[i].def;
  cfgPrefs.clear();
  applySettings();
}

// ---------------------------------------------------------------- radio
void queueItem(const uint8_t *mac, const uint8_t *data, int len, bool typed) {
  if (len <= 0 || len > EK_LINK_PAIR_LEN) return;
  RxItem it;
  memcpy(it.mac, mac, 6); it.len = len; memcpy(it.data, data, len); it.typed = typed;
  xQueueSend(rxQueue, &it, 0);
}
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
void onRecv(const esp_now_recv_info_t *info, const uint8_t *data, int len) { queueItem(info->src_addr, data, len, false); }
#else
void onRecv(const uint8_t *mac, const uint8_t *data, int len) { queueItem(mac, data, len, false); }
#endif

bool setPeer(const uint8_t *mac, bool encrypt, const uint8_t *key) {
  esp_now_peer_info_t p = {};
  memcpy(p.peer_addr, mac, 6);
  p.channel = EK_LINK_CHANNEL;
  p.ifidx = WIFI_IF_STA;
  p.encrypt = encrypt;
  if (encrypt) memcpy(p.lmk, key, EK_LINK_KEY_LEN);
  if (esp_now_is_peer_exist(mac)) return esp_now_mod_peer(&p) == ESP_OK;
  return esp_now_add_peer(&p) == ESP_OK;
}

void answer(const RxItem &it, uint16_t seq, uint8_t code, bool quiet) {
  EkLinkPacket p;
  p.type = EK_LINK_ANSWER; p.seq = seq; p.arg = code; p.mode = mode();
  if (code == EK_LINK_SESSION_OVER) p.minutes = minutesUp(lockUntil - millis());
  else p.minutes = minutesUp(budgetMs);
  if (it.typed) {
    if (!quiet || code != EK_LINK_OK) {
      Serial.printf("  box answers: %s, mode %s, %u min\n", ekLinkCodeText(code), ekLinkModeText(p.mode), p.minutes);
    }
    return;
  }
  uint8_t buf[EK_LINK_LEN];
  ekLinkEncode(p, buf, sizeof buf);
  bool known = esp_now_is_peer_exist(it.mac);
  if (!known) setPeer(it.mac, false, nullptr);   // a stranger hears "not paired" once
  esp_now_send(it.mac, buf, EK_LINK_LEN);
  if (!known) { delay(20); esp_now_del_peer(it.mac); }
}

void openWindow() {
  windowOpen = true; windowUntil = millis() + EK_LINK_PAIR_WINDOW_S * 1000UL;
  leds.fill(leds.Color(30, 0, 40)); leds.show();
  Serial.println("pairing window open for 30 seconds: start the cat toy mode on the 154");
}
void closeWindow(const char *say) { windowOpen = false; lightsOff(); Serial.println(say); }

void forgetPeer() {
  if (paired && esp_now_is_peer_exist(peerMac)) esp_now_del_peer(peerMac);
  paired = false;
  prefs.remove("peer"); prefs.remove("key");
  Serial.println("pairing cleared: the box forgot its 154");
}

void pairWith(const RxItem &it, uint16_t seq) {
  uint8_t key[EK_LINK_KEY_LEN];
  for (int i = 0; i < EK_LINK_KEY_LEN; i += 4) { uint32_t r = esp_random(); memcpy(key + i, &r, 4); }
  if (paired && memcmp(peerMac, it.mac, 6) != 0 && esp_now_is_peer_exist(peerMac)) esp_now_del_peer(peerMac);
  // The key crosses the air once, in the clear, inside the window (Julien, 15.10).
  // So the answer goes out unencrypted, and only then does the pair switch to its key.
  setPeer(it.mac, false, nullptr);
  uint8_t buf[EK_LINK_PAIR_LEN];
  ekLinkEncodeHelloBack(seq, key, buf, sizeof buf);
  esp_now_send(it.mac, buf, EK_LINK_PAIR_LEN);
  delay(50);
  setPeer(it.mac, true, key);
  memcpy(peerMac, it.mac, 6); memcpy(peerKey, key, EK_LINK_KEY_LEN); paired = true;
  prefs.putBytes("peer", peerMac, 6); prefs.putBytes("key", peerKey, EK_LINK_KEY_LEN);
  radioSeq.reset();
  closeWindow("paired with a 154");
}

// ---------------------------------------------------------------- Bluetooth: cat toy link v1
// TheCatToyControlCenter talks to the box over Bluetooth Low Energy. The protocol page is cat-toy-link-v1.
// Every cat toy uses the same service; the "who am I" record tells the app which control panel to open.
#define CT_SERVICE  "6f0a0001-8c3d-4b6e-9a51-1c2d3e4f5a6b"
#define CT_INFO     "6f0a0002-8c3d-4b6e-9a51-1c2d3e4f5a6b"   // read: who am I
#define CT_STATUS   "6f0a0003-8c3d-4b6e-9a51-1c2d3e4f5a6b"   // read and notify: what the box is doing
#define CT_COMMAND  "6f0a0004-8c3d-4b6e-9a51-1c2d3e4f5a6b"   // write: what to do
#define CT_SETTINGS "6f0a0005-8c3d-4b6e-9a51-1c2d3e4f5a6b"   // read and write: key=value;key=value
const char *BLE_NAME = "CatToy-PeekABoo";
const char *INFO_JSON = "{\"link\":1,\"type\":\"twotail-peekaboo\",\"name\":\"Peek-a-boo box\",\"fw\":\"0.9.1\",\"parts\":2}";
const unsigned long PHONE_WINDOW_MS = 2UL * 60000UL;   // a new phone gets in for 2 minutes after power-on or a short BOOT press

NimBLECharacteristic *chInfo, *chStatus, *chCmd, *chSet;
struct BleLine { char s[240]; bool settings; };
QueueHandle_t bleQueue;
volatile bool bleConnected = false, bleTrusted = false;
unsigned long phoneWindowUntil = 0, lastStatusAt = 0;
String lastStatus = "";

bool phoneWindowOpen() { return !after(phoneWindowUntil); }

// The phones this box trusts: their Bluetooth identity addresses, kept on the box
String trustedPhones() { return prefs.getString("phones", ""); }
bool isTrusted(const String &id) { return ("," + trustedPhones() + ",").indexOf("," + id + ",") >= 0; }
void trustPhone(const String &id) {
  String t = trustedPhones();
  int n = 0; for (char ch : t) if (ch == ',') n++;
  if (t.length() && n >= 2) t = t.substring(t.indexOf(',') + 1);   // keep the last three
  prefs.putString("phones", t.length() ? t + "," + id : id);
}
void forgetPhones() {
  prefs.remove("phones");
  NimBLEDevice::deleteAllBonds();
  say("the box forgot every phone");
}

class ServerCb : public NimBLEServerCallbacks {
  void onConnect(NimBLEServer *s, NimBLEConnInfo &ci) override { bleConnected = true; bleTrusted = false; }
  void onDisconnect(NimBLEServer *s, NimBLEConnInfo &ci, int reason) override {
    bleConnected = false; bleTrusted = false;
    NimBLEDevice::startAdvertising();
  }
  void onAuthenticationComplete(NimBLEConnInfo &ci) override {
    if (!ci.isEncrypted()) { NimBLEDevice::getServer()->disconnect(ci.getConnHandle()); return; }
    String id = String(ci.getIdAddress().toString().c_str());
    if (isTrusted(id)) { bleTrusted = true; return; }
    if (phoneWindowOpen()) { trustPhone(id); bleTrusted = true; return; }
    // A phone the box does not know, outside the window: no entry.
    NimBLEDevice::deleteBond(ci.getIdAddress());
    NimBLEDevice::getServer()->disconnect(ci.getConnHandle());
  }
};
class WriteCb : public NimBLECharacteristicCallbacks {
  void onWrite(NimBLECharacteristic *c, NimBLEConnInfo &ci) override {
    BleLine l;
    NimBLEAttValue v = c->getValue();
    size_t n = v.length() < sizeof(l.s) - 1 ? v.length() : sizeof(l.s) - 1;
    memcpy(l.s, v.data(), n); l.s[n] = 0;
    l.settings = (c == chSet);
    xQueueSend(bleQueue, &l, 0);   // handled in the loop, never in the radio's own task
  }
};
ServerCb serverCb;
WriteCb writeCb;

void startBle() {
  bleQueue = xQueueCreate(12, sizeof(BleLine));
  NimBLEDevice::init(BLE_NAME);
  NimBLEDevice::setSecurityAuth(true, false, true);          // bond, no passkey, secure connections
  NimBLEDevice::setSecurityIOCap(BLE_HS_IO_NO_INPUT_OUTPUT);
  NimBLEServer *srv = NimBLEDevice::createServer();
  srv->setCallbacks(&serverCb);
  NimBLEService *svc = srv->createService(CT_SERVICE);
  chInfo = svc->createCharacteristic(CT_INFO, NIMBLE_PROPERTY::READ);
  chStatus = svc->createCharacteristic(CT_STATUS, NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::READ_ENC | NIMBLE_PROPERTY::NOTIFY);
  chCmd = svc->createCharacteristic(CT_COMMAND, NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_ENC);
  chSet = svc->createCharacteristic(CT_SETTINGS, NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::READ_ENC |
                                                 NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_ENC);
  chInfo->setValue(INFO_JSON);
  chStatus->setValue("{}");
  chSet->setValue(settingsText().c_str());
  chCmd->setCallbacks(&writeCb);
  chSet->setCallbacks(&writeCb);
  svc->start();
  NimBLEAdvertising *adv = NimBLEDevice::getAdvertising();
  adv->addServiceUUID(CT_SERVICE);
  NimBLEAdvertisementData scan;
  scan.setName(BLE_NAME);
  adv->setScanResponseData(scan);
  adv->enableScanResponse(true);
  adv->start();
  phoneWindowUntil = millis() + PHONE_WINDOW_MS;
}

const char *modeWord() {
  if (windowOpen) return "pairing";
  if (hand) return "hand";
  if (own == PLAYING) return "playing";
  if (own == RESTING) return "resting";
  return "waiting";
}

String statusJson() {
  unsigned long now = millis();
  unsigned long played = playedMs + (own == PLAYING ? now - ownSince : 0);
  long restLeft = 0;
  if (own == RESTING) restLeft = locked ? (long)(lockUntil - now) : (long)(REST_MS() - (now - ownSince));
  if (restLeft < 0) restLeft = 0;
  bool catIsNear = lastMotionAt && now - lastMotionAt < NEAR_MS();
  String s = "{\"m\":\""; s += modeWord(); s += "\"";
  s += ",\"t\":\""; s += active == &R ? "R" : (active == &L ? "L" : ""); s += "\"";
  s += ",\"ar\":"; s += R.arm; s += ",\"al\":"; s += L.arm;
  s += ",\"cat\":"; s += catIsNear ? 1 : 0;
  s += ",\"pl\":"; s += played / 1000; s += ",\"se\":"; s += SESSION_MS() / 1000;
  s += ",\"hb\":"; s += budgetMs / 1000; s += ",\"lk\":"; s += locked ? 1 : 0;
  s += ",\"rs\":"; s += restLeft / 1000;
  s += ",\"sw\":"; s += after(swatHoldUntil) ? 0 : 1;
  s += ",\"st\":"; s += after(settleUntil) ? 0 : (settleUntil - now) / 1000;
  s += ",\"pw\":"; s += phoneWindowOpen() ? 1 : 0;
  if (now - msgAt < 4000 && lastMsg.length()) { String m = lastMsg; m.replace("\"", "'"); s += ",\"msg\":\""; s += m; s += "\""; }
  s += "}";
  return s;
}

void bleTick() {
  if (!bleConnected || !bleTrusted) return;
  unsigned long now = millis();
  if (now - lastStatusAt < 300) return;
  String s = statusJson();
  if (s == lastStatus && now - lastStatusAt < 1000) return;   // changes go out at once, the rest once a second
  lastStatus = s; lastStatusAt = now;
  chStatus->setValue(s.c_str());
  chStatus->notify();
}

void startHand(bool fromApp);
void endHand(bool budgetUsed, const char *why);
void hideActive(int stepDelay);
void handWiggle();

void handleSettingsLine(String line) {
  String refused = "";
  int changed = 0;
  while (line.length()) {
    int semi = line.indexOf(';');
    String part = semi < 0 ? line : line.substring(0, semi);
    line = semi < 0 ? "" : line.substring(semi + 1);
    int eq = part.indexOf('=');
    if (eq < 1) continue;
    String key = part.substring(0, eq); key.trim();
    const char *why = setSetting(key, part.substring(eq + 1).toInt());
    if (why) refused += (refused.length() ? ", " : "") + key + ": " + why; else changed++;
  }
  applySettings();
  chSet->setValue(settingsText().c_str());
  if (refused.length()) say("not saved, " + refused);
  else say(String(changed) + (changed == 1 ? " setting saved" : " settings saved"));
}

void handleCommand(String line) {
  line.trim();
  int sp = line.indexOf(' ');
  String word = sp < 0 ? line : line.substring(0, sp);
  long arg = sp < 0 ? 0 : line.substring(sp + 1).toInt();
  lastAppAt = millis();
  if (word == "beat") return;
  if (word == "go" || word == "wiggle") {
    if (locked || budgetMs == 0) { say("hand mode is resting"); return; }
    if (!after(swatHoldUntil)) { say("hidden: a swat"); return; }
    startHand(true);
    if (word == "go") appTarget = constrain((int)arg, R.lo, L.hi);
    else handWiggle();
    return;
  }
  if (word == "hide") { if (hand) hideActive(cVHome); else { moveTail(R, R.home, cVHome); moveTail(L, L.home, cVHome); } return; }
  if (word == "stop" || word == "play" || word == "sleep" || word == "rest" || word == "defaults") abortTurn = true;
  if (word == "stop") {
    if (hand) endHand(false, "stop from the app, the tails hide");
    moveTail(R, R.home, cVHome); moveTail(L, L.home, cVHome);
    if (own == PLAYING) setOwn(WAITING, "stopped from the app, sleeping");
    return;
  }
  if (word == "play")  { if (hand) endHand(false, "hand mode ends"); lastMotionAt = millis(); setOwn(PLAYING, "play started from the app"); return; }
  if (word == "sleep") { if (hand) endHand(false, "hand mode ends"); moveTail(R, R.home, cVHome); moveTail(L, L.home, cVHome); setOwn(WAITING, "sleeping, from the app"); return; }
  if (word == "rest")  { if (hand) endHand(false, "hand mode ends"); setOwn(RESTING, "resting, from the app"); return; }
  if (word == "defaults") { settingsToDefaults(); chSet->setValue(settingsText().c_str()); say("every setting back to its default"); return; }
  say("unknown command: " + word);
}

void bleServe() {
  BleLine l;
  while (xQueueReceive(bleQueue, &l, 0) == pdTRUE) {
    if (!bleTrusted) continue;   // only a trusted phone is heard
    if (l.settings) handleSettingsLine(String(l.s)); else handleCommand(String(l.s));
  }
  bleTick();
}


// ---------------------------------------------------------------- hand mode: one tail, one track
// The track runs from 1 o'clock round by 6 o'clock to 11 o'clock. With the 154, seen from 6 o'clock facing
// the head, r moves the tail to your right and l to your left. At 6 o'clock the tail that is out goes home and
// the other one comes out to take over. The app sends a place on the track instead, and the box goes there.
void letGoHeld() { if (heldTail) { heldTail->servo->release(); heldTail = nullptr; } }

void hideActive(int stepDelay) {
  letGoHeld();
  if (active) { lightsOff(); moveTail(*active, active->home, stepDelay); active = nullptr; }
  appTarget = -1;
}

void startHand(bool fromApp) {
  handFromApp = fromApp;
  if (fromApp) lastAppAt = millis();
  if (hand) return;
  hand = true; everHand = true; handTick = millis();
  ownBeforeHand = own;
  lightsOff();
  active = !isHome(R) ? &R : (!isHome(L) ? &L : nullptr);   // a tail already out stays the one you drive
  if (active) lightsRun(*active);
  say(String("hand mode: ") + minutesUp(budgetMs) + " minutes left");
}

void endHand(bool budgetUsed, const char *why) {
  if (!hand) return;
  hand = false; lastHandEnd = millis(); appTarget = -1;
  hideActive(cVHome);   // also lets go of a held servo
  say(why);
  if (budgetUsed) {
    locked = true; lockUntil = millis() + REST_MS();
    setOwn(RESTING, "hand budget used: the box rests before it plays again");
  } else if (ownBeforeHand == PLAYING) {
    setOwn(RESTING, "its own session was used, resting");   // no fresh session straight after hand mode
  } else {
    own = ownBeforeHand;   // a rest goes on where it was; a waiting box waits again
  }
}

void handTickBudget() {
  unsigned long now = millis();
  if (hand) {
    unsigned long used = now - handTick; handTick = now;
    budgetMs = used >= budgetMs ? 0 : budgetMs - used;
    if (budgetMs == 0) endHand(true, "hand mode time used, the tail hides");
    return;
  }
  if (locked && after(lockUntil)) { locked = false; budgetMs = HAND_MS(); say("hand mode open again"); }
  else if (!locked && budgetMs < HAND_MS() && everHand && now - lastHandEnd >= REST_MS()) budgetMs = HAND_MS();
}

// Both tails home: the first press picks the tail. l brings the right one out, r the left one.
void bringOut(Tail &t) {
  active = &t;
  lightsRun(t);
  moveTail(t, &t == &R ? R.outLo : L.outHi, 12);
}

void handMove(int arg) {
  int step = -arg * cHStep;   // r (+1) turns the tail anticlockwise, toward your right
  if (!active) { bringOut(step > 0 ? R : L); return; }
  int target = active->arm + step;
  if (active == &R && target > R.hi) {          // past 6 o'clock: the left tail takes over
    moveTail(R, R.home, cVHome);
    active = &L; lightsRun(L); moveTail(L, L.lo, 10);
    return;
  }
  if (active == &L && target < L.lo) {          // the other way round
    moveTail(L, L.home, cVHome);
    active = &R; lightsRun(R); moveTail(R, R.hi, 10);
    return;
  }
  // With the 154 a tail never goes back into its burrow by itself: h hides it.
  target = (active == &R) ? constrain(target, R.peekLo, R.hi) : constrain(target, L.lo, L.peekHi);
  moveTail(*active, target, 10);
}

// The app's drive (v0.9.1, Julien 15.11: smooth, not tuck-tuck): one degree every cVHand ms toward where
// the finger is, the servo kept powered between steps, so the move is one fluid glide and a new place
// takes over at once. The servo is let go once the tail has stood still for 300 ms.
void driveStep() {
  unsigned long now = millis();
  if (appTarget < 0) {
    if (heldTail && now - driveStillSince > 300) letGoHeld();
    return;
  }
  Tail *want = appTarget <= 180 ? &R : &L;
  if (active && active != want) { letGoHeld(); lightsOff(); moveTail(*active, active->home, cVHome); active = nullptr; }
  if (!active) { active = want; lightsRun(*want); }
  int goal = constrain(appTarget, want->lo, want->hi);
  if (want->arm == goal) {
    appTarget = -1; driveStillSince = now;
    if (isHome(*want)) { lightsOff(); active = nullptr; letGoHeld(); }
    return;
  }
  if ((long)(now - driveNext) < 0) return;
  driveNext = now + cVHand;
  want->arm += (goal > want->arm) ? 1 : -1;
  want->servo->write(servoFor(*want, want->arm));
  heldTail = want;
  driveQuietUntil = now + 300;   // our own motor shakes the saddle: not a swat
}

void handWiggle() {
  if (!active) bringOut(R);
  int at = active->arm;
  for (int i = 0; i < 2; i++) { moveTail(*active, at + 6, 4); moveTail(*active, at - 6, 4); }
  moveTail(*active, at, 4);
}

void handle(const RxItem &it) {
  EkLinkPacket p;
  if (!ekLinkDecode(it.data, it.len, p)) return;            // not ours: ignored, never answered
  unsigned long now = millis();

  bool fromPeer = it.typed || (paired && memcmp(it.mac, peerMac, 6) == 0);
  if (!fromPeer) {
    if (p.type == EK_LINK_HELLO && windowOpen) { pairWith(it, p.seq); return; }
    if (p.type == EK_LINK_HELLO) answer(it, p.seq, EK_LINK_NOT_PAIRED, false);
    return;
  }
  if (!it.typed && !hand && own == WAITING && !windowOpen && !HEAR_WHILE_WAITING) return;  // asleep

  EkLinkSeq &seq = it.typed ? typedSeq : radioSeq;
  if (p.type == EK_LINK_HELLO) seq.reset();
  if (!seq.accept(p.seq, now)) return;                       // a repeat acts once
  watch.heard(now);

  bool beat = p.type == EK_LINK_HEARTBEAT || p.type == EK_LINK_HELLO;
  if (!after(swatHoldUntil) && !beat && p.type != EK_LINK_STOP && p.type != EK_LINK_HIDE) {
    answer(it, p.seq, EK_LINK_SWAT, false); return;
  }
  switch (p.type) {
    case EK_LINK_HELLO:
    case EK_LINK_HEARTBEAT:
      answer(it, p.seq, after(swatHoldUntil) ? EK_LINK_OK : EK_LINK_SWAT, true);
      break;
    case EK_LINK_MOVE:
    case EK_LINK_WIGGLE:
      if (locked) { answer(it, p.seq, EK_LINK_SESSION_OVER, false); break; }
      if (budgetMs == 0) { answer(it, p.seq, EK_LINK_SESSION_OVER, false); break; }
      startHand(false);
      if (p.type == EK_LINK_MOVE) handMove(p.arg); else handWiggle();
      answer(it, p.seq, EK_LINK_OK, false);
      break;
    case EK_LINK_HIDE:
      if (hand) hideActive(cVHome);
      else { moveTail(R, R.home, cVHome); moveTail(L, L.home, cVHome); }
      answer(it, p.seq, EK_LINK_OK, false);
      break;
    case EK_LINK_STOP:
      if (hand) endHand(false, "stop from the 154, the tail hides");
      else { moveTail(R, R.home, cVHome); moveTail(L, L.home, cVHome); }
      answer(it, p.seq, EK_LINK_STOPPED, false);
      break;
    default:
      break;
  }
}

// ---------------------------------------------------------------- the serial test and BOOT
void typed(uint8_t type, int16_t arg) {
  uint8_t buf[EK_LINK_LEN];
  EkLinkPacket p; p.type = type; p.seq = ++typedSeqNo; p.arg = arg;
  ekLinkEncode(p, buf, sizeof buf);
  uint8_t none[6] = {0};
  queueItem(none, buf, EK_LINK_LEN, true);
}

void readSerial() {
  if (!Serial.available()) return;
  String c = Serial.readStringUntil('\n'); c.trim(); c.toLowerCase();
  if (c == "test") {
    testOn = !testOn;
    Serial.println(testOn ? "test on: you are the 154. l and r move the tail along the slit, w wiggles, h hides, s stops, test again ends"
                          : "test off: the pretend 154 is gone");
    if (testOn) typed(EK_LINK_HELLO, 0);
    return;
  }
  if (c == "pair") { openWindow(); return; }
  if (c == "clear") { forgetPeer(); return; }
  if (c == "?") {
    Serial.printf("mode %s, budget %u min, %s, %s, right tail at %d, left tail at %d\n", ekLinkModeText(mode()), minutesUp(budgetMs),
                  locked ? "hand mode closed" : "hand mode open", paired ? "paired" : "not paired", R.arm, L.arm);
    return;
  }
  if (!testOn) { if (c.length()) Serial.println("type test first, or ? for the state"); return; }
  if (c == "l") typed(EK_LINK_MOVE, -1);
  else if (c == "r") typed(EK_LINK_MOVE, 1);
  else if (c == "w") typed(EK_LINK_WIGGLE, 0);
  else if (c == "h") typed(EK_LINK_HIDE, 0);
  else if (c == "s") { for (int i = 0; i < EK_LINK_STOP_REPEAT; i++) { uint8_t b[EK_LINK_LEN]; EkLinkPacket p; p.type = EK_LINK_STOP; p.seq = typedSeqNo + 1; ekLinkEncode(p, b, sizeof b); uint8_t none[6] = {0}; queueItem(none, b, EK_LINK_LEN, true); } typedSeqNo++; }
}

unsigned long bootDownAt = 0;
bool bootSaid = false;
void readBoot() {
  bool down = digitalRead(PIN_BOOT) == LOW;
  unsigned long now = millis();
  if (down && bootDownAt == 0) { bootDownAt = now; bootSaid = false; }
  if (down && !bootSaid && now - bootDownAt >= EK_LINK_BOX_CLEAR_HOLD_S * 1000UL) { bootSaid = true; forgetPeer(); forgetPhones(); }
  if (!down && bootDownAt) {
    unsigned long held = now - bootDownAt; bootDownAt = 0;
    if (held >= EK_LINK_BOX_PAIR_HOLD_S * 1000UL && held < EK_LINK_BOX_CLEAR_HOLD_S * 1000UL) openWindow();
    else if (held >= 50 && held < EK_LINK_BOX_PAIR_HOLD_S * 1000UL) {
      phoneWindowUntil = now + PHONE_WINDOW_MS;
      leds.fill(leds.Color(0, 0, 60)); leds.show(); delay(300); lightsOff();   // a blue blink
      say("a new phone can connect for 2 minutes");
    }
  }
}

// Everything that must keep running while a tail is busy or the box waits
bool pump() {
  readSerial();
  readBoot();
  if (testOn && after(lastTypedBeat + EK_LINK_HEARTBEAT_MS)) { lastTypedBeat = millis(); typed(EK_LINK_HEARTBEAT, 0); }
  RxItem it;
  while (xQueueReceive(rxQueue, &it, 0) == pdTRUE) handle(it);
  bleServe();
  if (windowOpen && after(windowUntil)) closeWindow("pairing window closed");
  if (hand && handFromApp && (!bleConnected || millis() - lastAppAt > 3000)) endHand(false, "no word from the app for 3 seconds, the tail hides");
  if (hand && !handFromApp && watch.lost(millis())) endHand(false, "no word from the 154 for 3 seconds, the tail hides");
  if (hand && swatted && !after(driveQuietUntil)) swatted = false;   // the app drive's own motor, not a cat
  if (hand && swatted) {
    say("swat in hand mode, the tail hides");
    hideActive(2);
    swatHoldUntil = millis() + 4000;
  }
  handTickBudget();
  return hand;
}

// Wait, but stop early on a swat or when hand mode takes over. True means: stop the turn.
void lookForCats() {
  if (after(settleUntil) && digitalRead(PIN_PIR) == HIGH) lastMotionAt = millis();
}
bool catNear() { return lastMotionAt && millis() - lastMotionAt < NEAR_MS(); }

bool waitOrStop(unsigned long ms) {
  unsigned long start = millis();
  while (millis() - start < ms) {
    lookForCats();
    lightTick();
    if (pump()) return true;
    if (swatted || abortTurn) return true;
    delay(10);
  }
  return false;
}

// ---------------------------------------------------------------- playing on its own
void retreat(Tail &t) {
  say(String("swat, the ") + t.name + " tail dashes home");
  lightsOff();
  moveTail(t, t.home, 2);
  waitOrStop(random(3000, 6000));   // stay hidden, as if scared
}

// One playful move while the tail is out. True means: stop (a swat, or hand mode took over).
bool playMove(Tail &t) {
  switch (random(5)) {
    case 0:                                        // a twitch, two quick flicks
    case 1: {
      int at = t.arm;
      moveTail(t, at + random(-cTwitch, cTwitch + 1), 3);
      if (waitOrStop(random(150, 400))) return true;
      moveTail(t, at + random(-cTwitch, cTwitch + 1), 3);
      break;
    }
    case 2:                                        // slide to another spot along the slit
      moveTail(t, random(t.outLo, t.outHi + 1), cVSlide);
      break;
    case 3:                                        // freeze, like prey that thinks it is unseen
      if (waitOrStop(random(800, 2500))) return true;
      break;
    case 4: {                                      // tease: duck back to the edge, then out again
      int at = t.arm;
      moveTail(t, (&t == &R) ? R.peekHi : L.peekLo, 5);
      if (waitOrStop(random(400, 1200))) return true;
      moveTail(t, at, 6);
      break;
    }
  }
  return waitOrStop(random(300, 1200));
}

void peek() {
  Tail &t = nextRight ? R : L;
  nextRight = !nextRight;                        // next time, the other tail: the cat goes round the ring
  say(String("the ") + t.name + " tail plays" + (catNear() ? ", a cat is near" : ""));
  lightsRun(t);                                  // the lights run toward the side that plays, the whole turn
  if (waitOrStop(1100)) { if (!hand) lightsOff(); return; }

  moveTail(t, random(t.peekLo, t.peekHi + 1), cVPeek);   // a quick look from the edge of the slit
  if (waitOrStop(random(300, 900))) { if (!hand) retreat(t); return; }

  moveTail(t, random(t.outLo, t.outHi + 1), cVOut);      // then out, well within reach of a paw
  int moves = random(cMvMin, cMvMax + 1) + (catNear() ? random(cExMin, cExMax + 1) : 0);   // a cat near: a longer turn
  for (int i = 0; i < moves; i++) {
    if (playMove(t)) { if (!hand) retreat(t); return; }
  }
  moveTail(t, t.home, cVHome);                   // slip back into the burrow
  lightsOff();
}

// ---------------------------------------------------------------- setup and loop
void setup() {
  Serial.begin(115200);
  pinMode(PIN_PIR, INPUT);
  pinMode(PIN_SWAT, INPUT);
  pinMode(PIN_BOOT, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(PIN_SWAT), onSwat, CHANGE);
  leds.begin(); lightsOff();
  prefs.begin("cattoy", false);
  loadSettings();                                // every setting, as last saved from the app
  budgetMs = HAND_MS();
  servoR.setPeriodHertz(50);
  servoL.setPeriodHertz(50);
  // Each servo is attached once and keeps its own channel. (Attaching and detaching by turns let the
  // right servo hear the left one's pulses: found on the bench, 12.11.)
  for (Tail *t : {&R, &L}) {                     // one at a time: both tails into their burrows
    t->servo->attach(t->pin, 500, 2400);
    t->servo->write(servoFor(*t, t->home));
    delay(600);
    t->servo->release();
    t->arm = t->home;
  }
  randomSeed(esp_random());
  rxQueue = xQueueCreate(16, sizeof(RxItem));

  // The radio for the 154: ESP-NOW on channel 1, no Wi-Fi network ever
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  esp_wifi_set_channel(EK_LINK_CHANNEL, WIFI_SECOND_CHAN_NONE);
  if (esp_now_init() != ESP_OK) Serial.println("radio failed to start: the 154 cannot drive, the box still plays");
  esp_now_set_pmk(EK_LINK_PMK);
  esp_now_register_recv_cb(onRecv);

  if (prefs.getBytesLength("peer") == 6 && prefs.getBytesLength("key") == EK_LINK_KEY_LEN) {
    prefs.getBytes("peer", peerMac, 6); prefs.getBytes("key", peerKey, EK_LINK_KEY_LEN);
    paired = setPeer(peerMac, true, peerKey);
  }

  // Bluetooth for TheCatToyControlCenter
  startBle();

  Serial.printf("two-tail peek-a-boo box v%s, radio link %s, %s, Bluetooth name %s\n", FW_VERSION, EK_LINK_VERSION,
                paired ? "paired with a 154" : "not paired with a 154", BLE_NAME);
  Serial.printf("trims: right %d, left %d. A new phone can connect for the next 2 minutes.\n", cRTrim, cLTrim);
  if (!paired) openWindow();   // a box with no 154 opens its window by itself

  settleUntil = millis() + cSettle * 1000UL;
  swatted = false;
  Serial.println("motion sensor settling");
}

void loop() {
  pump();
  abortTurn = false;   // a command handled here, between turns, has nothing to cut short
  lightTick();
  if (hand) { if (handFromApp) driveStep(); delay(1); return; }
  unsigned long now = millis();
  switch (own) {
    case WAITING:
      if (playedMs && now - ownSince >= REST_MS()) playedMs = 0;     // a long sleep counts as a rest
      lookForCats();
      if (catNear()) setOwn(PLAYING, "a cat is near, play starts");   // a tail comes out at once
      break;
    case PLAYING:
      lookForCats();
      if (playedMs + (now - ownSince) >= SESSION_MS()) { setOwn(RESTING, "session over, resting"); break; }
      if (now - lastMotionAt > NOCAT_MS()) { setOwn(WAITING, "no cat for a while, back to sleep"); break; }
      if (after(nextPeekAt)) {
        peek();
        if (hand) break;
        nextPeekAt = millis() + (catNear() ? random(cPnMin, cPnMax + 1) : random(cPqMin, cPqMax + 1));
        swatted = false;
      }
      break;
    case RESTING:
      if (!locked && now - ownSince > REST_MS()) setOwn(WAITING, "sleeping, waiting for a cat");
      if (locked && after(lockUntil)) setOwn(WAITING, "sleeping, waiting for a cat");
      break;
  }
  delay(10);
}
