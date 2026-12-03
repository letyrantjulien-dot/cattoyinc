// Bench test, v0.8.0. Checks every part one by one, and finds each servo's true number.
// Open the Serial Monitor at 115200, set it to send "New Line", then type ? and press Enter.
// Nothing here moves on its own: every move is one you typed.

#include <ESP32Servo.h>
#include <Adafruit_NeoPixel.h>

// Pins, the same as in the Wiring tab
const int PIN_LEDS    = 1;
const int PIN_SWAT    = 2;
const int PIN_PIR     = 4;
const int PIN_SERVO_R = 5;   // right tail
const int PIN_SERVO_L = 6;   // left tail

Servo servoR, servoL;
Adafruit_NeoPixel leds(8, PIN_LEDS, NEO_GRB + NEO_KHZ800);

int posR = -1, posL = -1;    // the last number sent to each servo, -1 = none yet
bool right = true;           // which servo the commands move
volatile bool swatted = false;
void IRAM_ATTR onSwat() { swatted = true; }
int lastPir = -1;
unsigned long quietUntil = 0, swatSaidAt = 0;

// Servo number to arm angle, before any trim (skeleton v20).
// Arm angles are clock angles seen from above: 0 is 12 o'clock (the head), 90 is 3 o'clock.
int armFor(bool r, int s) { return r ? 110 - (s - 90) : 250 - (s - 90); }

String clockOf(int deg) {
  int halfHours = ((((deg % 360) + 360) % 360) + 7) / 15;   // 15 degrees per half hour
  int h = (halfHours / 2) % 12; if (h == 0) h = 12;
  return String(h) + ((halfHours % 2) ? ":30" : " o'clock");
}

void report(bool r) {
  int p = r ? posR : posL;
  if (p < 0) { Serial.printf("%s servo: not moved yet\n", r ? "right" : "left"); return; }
  int a = armFor(r, p);
  Serial.printf("%s servo at %d  ->  arm about %d degrees, pointing near %s\n", r ? "right" : "left", p, a, clockOf(a).c_str());
  bool past = r ? (a < 42 || a > 175) : (a < 185 || a > 318);
  if (past) Serial.println("  careful: once the arms are on, this is past the soft limit. The tail may press on a pillar.");
}

// Move slowly, one degree at a time, then let go of the servo so it stays quiet
void go(bool r, int target) {
  target = constrain(target, 0, 180);
  Servo &s = r ? servoR : servoL;
  int &pos = r ? posR : posL;
  if (!s.attached()) s.attach(r ? PIN_SERVO_R : PIN_SERVO_L, 500, 2400);   // attached once, own channel for good
  if (pos < 0) { s.write(target); delay(600); }          // first move: its start is unknown
  else while (pos != target) { pos += (target > pos) ? 1 : -1; s.write(pos); delay(12); }
  pos = target;
  delay(200);
  s.release();   // no more pulses: quiet and soft
  quietUntil = millis() + 400;   // our own motor shakes the swat sensor: not a swat
  swatted = false;
  report(r);
}

// The light run: Julien's sweep. Left to right for the right tail, right to left for the left.
void sweep(bool leftToRight) {
  for (int pass = 0; pass < 2; pass++)
    for (int k = 0; k < 10; k++) {
      leds.clear();
      for (int j = 0; j < 3; j++) {
        int i = k - j; if (i < 0 || i > 7) continue;
        int px = leftToRight ? i : 7 - i;
        leds.setPixelColor(px, leds.Color(0, 40 >> j, 60 >> j));
      }
      leds.show();
      delay(55);
    }
  leds.clear(); leds.show();
}

void help() {
  Serial.println();
  Serial.println("Bench test commands, then Enter:");
  Serial.println("  r or l     choose the right or the left servo (now: " + String(right ? "right" : "left") + ")");
  Serial.println("  c          both servos to 90: the moment to press the horns on");
  Serial.println("  + or -     one step on the chosen servo     ++ or --  five steps");
  Serial.println("  a number   send the chosen servo there, for example 110");
  Serial.println("  ref        right to 110, or left to 70: the arm should point at 3, or 9, o'clock");
  Serial.println("  lights     light 0 alone, then the two light runs");
  Serial.println("  ?          this list, and where each servo is");
  Serial.println("Wave at the motion sensor or tap the swat sensor at any time: the monitor says so.");
  report(true); report(false);
}

void lightsTest() {
  Serial.println("light 0 alone for 2 seconds: it should be at the end where the wires go in, on the left tail's side");
  leds.clear(); leds.setPixelColor(0, leds.Color(60, 30, 0)); leds.show(); delay(2000);
  Serial.println("now the run for the right tail: left to right");
  sweep(true); delay(400);
  Serial.println("and the run for the left tail: right to left");
  sweep(false);
}

void readSerial() {
  if (!Serial.available()) return;
  String c = Serial.readStringUntil('\n'); c.trim(); c.toLowerCase();
  if (c.length() == 0) return;
  int &pos = right ? posR : posL;
  int from = pos < 0 ? 90 : pos;
  if (c == "?") help();
  else if (c == "r") { right = true;  Serial.println("now moving the right servo (GP5)"); report(true); }
  else if (c == "l") { right = false; Serial.println("now moving the left servo (GP6)"); report(false); }
  else if (c == "c") { go(true, 90); go(false, 90); Serial.println("both at 90: press each horn on now, right arm toward about 4 o'clock, left toward about 8"); }
  else if (c == "+")  go(right, from + 1);
  else if (c == "-")  go(right, from - 1);
  else if (c == "++") go(right, from + 5);
  else if (c == "--") go(right, from - 5);
  else if (c == "ref") {
    go(right, right ? 110 : 70);
    Serial.printf("if the arm does not point exactly at %s o'clock, nudge it with + and -. Then note the number for the Box tab.\n", right ? "3" : "9");
    Serial.println("check: + should turn the tip toward the head (12 o'clock). If it goes toward 6, tick 'reversed' in the Box tab.");
  }
  else if (c == "lights") lightsTest();
  else if (isDigit(c[0])) go(right, c.toInt());
  else Serial.println("not a command I know. Type ? for the list.");
}

void setup() {
  Serial.begin(115200);
  delay(1500);
  pinMode(PIN_PIR, INPUT);
  pinMode(PIN_SWAT, INPUT);
  attachInterrupt(digitalPinToInterrupt(PIN_SWAT), onSwat, CHANGE);
  servoR.setPeriodHertz(50);
  servoL.setPeriodHertz(50);
  leds.begin(); leds.setBrightness(25); leds.clear(); leds.show();
  Serial.println("bench test v0.8.0. The motion sensor needs about a minute after power-on before it makes sense.");
  help();
}

void loop() {
  readSerial();
  int pir = digitalRead(PIN_PIR);
  if (pir != lastPir) {
    if (lastPir >= 0) Serial.println(pir ? "motion: yes" : "motion: no");
    lastPir = pir;
  }
  if (swatted) {
    swatted = false;
    if ((long)(millis() - quietUntil) >= 0 && millis() - swatSaidAt > 300) { Serial.println("swat!"); swatSaidAt = millis(); }
  }
  delay(10);
}
