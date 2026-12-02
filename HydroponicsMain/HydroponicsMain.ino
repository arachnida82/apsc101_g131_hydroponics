/*
  Team 131 Automated Hydroponic Nutrient Balance System

  Stage order:
    0. Ready     : waits for the START button (or g in the Serial Monitor). While waiting,
                   the Serial Monitor test menu can run each pump / sensor on its own.
    1. Nutrients : read TDS, dose with the drum dispenser, mix, re-read, repeat
    2. pH        : measure pH, dose NaHCO3 if too acidic, mix, re-measure
    3. Capsule   : fill growth tank through the resin capsule, soak, return, compare TDS
    Gearbox / mixer: gearbox.ino works out the motor settings once at start-up,
                     then nutrients and pH call mixerRun() for each mixing period.

  Stopping: the START/STOP button (START_PIN), typing s, or an emergency stop button on ESTOP_PIN
  ends the cycle in ANY stage.
    - the button sets a flag the instant it is pressed (interrupt)
    - every wait uses waitMs() instead of delay(), which stops the pumps, mixer and dispenser
      and returns false as soon as the button is pressed
    - each stage then returns, and loop() switches to STAGE_ESTOP
    - the system stays stopped until the Arduino is reset

  Every value to tune is in config.h; every pin is in pins.h.
  Libraries: Adafruit Motor Shield library (v1, AFMotor), Adafruit GFX, Adafruit SSD1306, Servo.
*/

#include <math.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <AFMotor.h>
#include "pins.h"
#include "config.h"

/* ---------- Pumps (on the motor shield ports) ---------- */
AF_DCMotor subPump(SUB_PUMP_PORT);   // M1 submersible (in the growth tank)
AF_DCMotor diaPump(DIA_PUMP_PORT);   // M2 diaphragm (on the growth tank lid)
AF_DCMotor phPump(PH_PUMP_PORT);     // M3 peristaltic (NaHCO3)

/* Which pump fills the growth tank and which returns the water (config.h) */
AF_DCMotor &fillPump   = FILL_WITH_DIAPHRAGM ? diaPump : subPump;
AF_DCMotor &returnPump = FILL_WITH_DIAPHRAGM ? subPump : diaPump;

/* Turn a pump on at full power / off.
   If a pump pushes water the wrong way, swap its two wires on the shield. */
void pumpOn(AF_DCMotor &pump)
{
  pump.setSpeed(255);
  pump.run(FORWARD);
}

void pumpOff(AF_DCMotor &pump)
{
  pump.run(RELEASE);
}

/* ---------- Shared OLED (128x64, I2C 0x3C) ---------- */
Adafruit_SSD1306 display(128, 64, &Wire, -1);

/* ---------- Stage sequencing ---------- */
enum Stage { STAGE_READY, STAGE_NUTRIENTS, STAGE_PH, STAGE_CAPSULE, STAGE_TESTRUN, STAGE_DONE, STAGE_FAULT, STAGE_ESTOP };
Stage stage = STAGE_READY;
const char *faultStage = "";   // name of the stage that failed (shown on the OLED)
bool readyShown = false;       // "Ready" screen drawn once, not every loop
bool endShown = false;         // Done / FAULT / E-STOP screen drawn once, not every loop
                               // (redrawing it every 2 s pushed the real error off the Serial Monitor)

/* ---------- Emergency stop ---------- */
volatile bool estopPressed = false;   // set by the button; stays true until the Arduino is reset

/* ---------- Show one or two lines on the OLED (and Serial) ---------- */
void showMessage(const char line1[], const char line2[])
{
  display.clearDisplay();
  display.setTextSize(2);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 0);
  display.println(line1);
  display.println(line2);
  display.display();

  Serial.print(line1);
  Serial.print(" ");
  Serial.println(line2);
}

/* ---------- Show a label and a number on the OLED (and Serial) ---------- */
void showNumber(const char label[], float value)
{
  display.clearDisplay();
  display.setTextSize(2);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 0);
  display.println(label);
  display.println(value, 1);
  display.display();

  Serial.print(label);
  Serial.print(" ");
  Serial.println(value, 1);
}

/* ---------- TDS probe power (only if TDS_POWER_PIN is wired, see pins.h) ---------- */
void tdsPower(bool on)
{
  if (TDS_POWER_PIN >= 0) {
    digitalWrite(TDS_POWER_PIN, on ? HIGH : LOW);
  }
}

float readTDSRaw()
{
  if (TDS_POWER_PIN >= 0) {
    tdsPower(true);
    waitMs(500);                // let the TDS board start up
  }

  long total = 0;
  for (int i = 0; i < NUM_READINGS; i++) {   // average the readings
    total = total + analogRead(TDS_PIN);
    waitMs(50);
  }
  tdsPower(false);              // off again so it can't disturb the pH probe

  float average = (float)total / NUM_READINGS;
  float voltage = average * VREF / 1023.0;

  /* temperature compensation (2% per degree from 25 C) */
  float coefficient = 1.0 + 0.02 * (WATER_TEMP - 25.0);
  float v = voltage / coefficient;

  /* convert voltage to ppm (DFRobot TDS formula) */
  float tds = (133.42 * pow(v, 3) - 255.86 * pow(v, 2) + 857.39 * v) * 0.5;

  return tds; // in ppm
}

/* ---------- 2.0: shift the starting point (ZERO_AT_START in config.h) ----------
   The probes change by the right amount but start from odd values. At the start of each
   cycle (after the first mix) zeroSensors() takes the real TDS and pH and works out an offset
   so they read START_TDS and START_PH. Every reading after that is the REAL reading plus that
   same offset, so the changes from Miracle-Gro and NaHCO3 are real; only the start is moved. */
float tdsOffset = 0;
float phOffset = 0;

float readTDS()
{
  float t = readTDSRaw() + tdsOffset;
  return t < 0 ? 0 : t;             // TDS can never be below 0
}

void clearOffsets()
{
  tdsOffset = 0;
  phOffset = 0;
}

void zeroSensors()
{
  if (!ZERO_AT_START) return;
  // average 3 readings of each so one jumpy reading doesn't set a bad shift
  float t = 0, p = 0;
  for (int i = 0; i < 3; i++) {
    t += readTDSRaw();
    p += readPHRaw();
  }
  t /= 3.0;
  p /= 3.0;
  tdsOffset = START_TDS - t;
  phOffset  = START_PH - p;
  Serial.print("2.0 offsets: real TDS ");
  Serial.print(t, 1);
  Serial.print(" ppm -> shifted by ");
  Serial.print(tdsOffset, 1);
  Serial.print(", real pH ");
  Serial.print(p, 2);
  Serial.print(" -> shifted by ");
  Serial.println(phOffset, 2);
  if (t < TDS_MIN_VALID || t > TDS_MAX_VALID) {
    Serial.println("WARNING: the real TDS reading looks wrong (probe dry or unplugged?)");
  }
}

/* ---------- Turn everything off (used on a fault and when finished) ---------- */
void allOff()
{
  pumpOff(phPump);
  pumpOff(subPump);
  pumpOff(diaPump);
  dispenserStop();   // ntr_disp.ino
  mixerStop();   // gearbox.ino
}

/* ---------- Stop everything and remember which stage failed ---------- */
void enterFault(const char *where)
{
  allOff();
  faultStage = where;
  stage = STAGE_FAULT;
  endShown = false;
  Serial.print("FAULT in stage: ");
  Serial.println(where);
}

/* ---------- Emergency stop button ---------- */

/* Runs the instant the button is pressed (interrupt on ESTOP_PIN).
   It only sets the flag. The pumps, mixer and dispenser are on the motor shield / servo
   library, which is not safe to use inside an interrupt, so waitMs() switches them all
   off within a few milliseconds instead. */
void estopISR()
{
  estopPressed = true;
}

/* True once the button has been pressed. Also reads the pin directly,
   so the button still works if it is wired to a pin without an interrupt. */
bool estopActive()
{
  if (digitalRead(ESTOP_PIN) == LOW) {
    estopPressed = true;
  }
  serialStopCheck();
  if ((stage == STAGE_NUTRIENTS || stage == STAGE_PH || stage == STAGE_CAPSULE || stage == STAGE_TESTRUN) && buttonPressed()) {
    if (!estopPressed) Serial.println("STOP button pressed");
    estopPressed = true;         // the START/STOP button stops a running cycle
  }
  return estopPressed;
}

/* Typing s in the Serial Monitor works like the emergency stop button.
   During a cycle every other key is thrown away so it can't block the s.
   On the Ready screen only an s is taken, so the test menu keys still work. */
bool resetRequested = false;   // x typed after a STOP, FAULT or finished cycle

void serialStopCheck()
{
  while (Serial.available() > 0) {
    char c = Serial.peek();
    if ((c == 'x' || c == 'X') && (stage == STAGE_DONE || stage == STAGE_FAULT || stage == STAGE_ESTOP)) {
      Serial.read();
      resetRequested = true;          // loop() goes back to Ready (like pressing RST)
      return;
    }
    if (c == 's' || c == 'S') {
      Serial.read();
      if (!estopPressed) Serial.println("STOP typed in the Serial Monitor");
      estopPressed = true;
      return;
    }
    if (stage == STAGE_READY) return;   // leave the key for the test menu
    Serial.read();                     // mid-cycle: ignore other keys
  }
}

/* Use this instead of delay(). Waits ms milliseconds and returns true,
   or turns everything off and returns false as soon as the button is pressed. */
bool waitMs(unsigned long ms)
{
  unsigned long start = millis();

  while (millis() - start < ms) {
    if (estopActive()) {
      allOff();
      return false;
    }
  }
  return !estopActive();
}

/* ---------- START / STOP button ---------- */
/* One button on START_PIN does everything. buttonPressed() is true ONCE per press (after it was
   let go), debounced, so holding it while the cycle starts doesn't stop it straight away. */
bool btnRaw = false;            // last raw reading (true = down)
bool btnDown = false;           // debounced state
bool btnArmed = false;          // becomes true once the button has been seen let go
unsigned long btnChanged = 0;

bool buttonPressed()
{
  bool raw = digitalRead(START_PIN) == LOW;
  if (raw != btnRaw) {
    btnRaw = raw;
    btnChanged = millis();
  }
  if (millis() - btnChanged >= 30 && btnDown != btnRaw) {
    btnDown = btnRaw;
    if (!btnDown) {
      btnArmed = true;            // seen released: presses count from now on
      return false;
    }
    return btnArmed;              // true only on a new press, and never before it was let go once
  }
  return false;
}

/* x in the Serial Monitor: back to Ready without pressing RST */
void backToReady()
{
  resetRequested = false;
  if (digitalRead(ESTOP_PIN) == LOW) {
    Serial.println("Release the emergency stop button first, then type x again");
    return;
  }
  estopPressed = false;
  allOff();
  dispenserHome();
  clearOffsets();
  stage = STAGE_READY;
  readyShown = false;
  endShown = false;
  Serial.println("Reset - back to Ready");
  printTestMenu();
}

void setup()
{
  Serial.begin(9600);

  pinMode(ESTOP_PIN, INPUT_PULLUP); // emergency stop initialized before everything
  if (digitalPinToInterrupt(ESTOP_PIN) != NOT_AN_INTERRUPT) {
    attachInterrupt(digitalPinToInterrupt(ESTOP_PIN), estopISR, FALLING);
  }
  pinMode(START_PIN, INPUT_PULLUP);
  delay(5);
  if (digitalRead(START_PIN) == LOW) {
    Serial.println("WARNING: the START/STOP button reads PRESSED at start-up. It will be ignored until it reads");
    Serial.println("         released - if it never does, turn the button a quarter turn on the breadboard.");
  } else {
    btnArmed = true;
  }
  if (TDS_POWER_PIN >= 0) {
    pinMode(TDS_POWER_PIN, OUTPUT);
    tdsPower(false);
  }

  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println("OLED not found");
  }

  /* each init sets its own pins to a safe (off) state */
  nutrientsInit();
  phInit();
  capsuleInit();
  bool gearboxOk = gearboxInit();

  allOff();
  if (ZERO_AT_START) {
    showMessage("System 2.0", "Starting");
  } else {
    showMessage("System", "Starting");
  }
  waitMs(2000);

  /* gearbox model says the motor cannot drive the mixer: do not start the cycle */
  if (!gearboxOk) {
    enterFault("Gearbox");
    return;
  }

  if (WAIT_FOR_START) {
    stage = STAGE_READY;
    printTestMenu();                 // test_menu.ino
  } else {
    stage = TEST_RUN ? STAGE_TESTRUN : STAGE_NUTRIENTS;
  }
}

void loop()
{
  /* emergency stop overrides every stage */
  if (estopActive() && stage != STAGE_ESTOP) {
    allOff();
    stage = STAGE_ESTOP;
    endShown = false;
    Serial.println("EMERGENCY STOP (button or s) - cycle terminated.");
  }

  bool ok;

  switch (stage) {

    case STAGE_READY:
      if (!readyShown) {
        showMessage("Ready", "Press START");
        readyShown = true;
      }
      /* the test menu runs one command per key; g (or the START button) starts the cycle */
      if (buttonPressed() || testMenuPoll()) {
        Serial.println("Starting the cycle");
        clearOffsets();                  // 2.0: fresh offsets are taken after the first mix
        stage = TEST_RUN ? STAGE_TESTRUN : STAGE_NUTRIENTS;
      }
      break;

    case STAGE_NUTRIENTS:
      showMessage("Stage 1", "Nutrients");
      ok = runNutrientStage();
      if (estopPressed) break;   // stopped by the button: handled at the top of loop()
      if (ok) {
        Serial.println("Nutrients done -> pH stage");
        stage = STAGE_PH;
      } else {
        enterFault("Nutrients");
      }
      break;

    case STAGE_PH:
      showMessage("Stage 2", "pH");
      ok = runPhStage();
      if (estopPressed) break;
      if (ok) {
        Serial.println("pH done -> capsule stage");
        stage = STAGE_CAPSULE;
      } else {
        enterFault("pH");
      }
      break;

    case STAGE_CAPSULE:
      showMessage("Stage 3", "Capsule");
      ok = runCapsuleStage();
      if (estopPressed) break;
      if (ok) {
        Serial.println("Capsule done -> cycle complete");
        stage = STAGE_DONE;
        endShown = false;
      } else {
        enterFault("Capsule");
      }
      break;

    case STAGE_TESTRUN:
      ok = runTestRun();                 // test_run.ino: every step, made-up readings
      if (estopPressed) break;
      if (ok) {
        Serial.println("[TEST] Test run done");
        stage = STAGE_DONE;
        endShown = false;
      } else {
        enterFault("Test run");
      }
      break;

    case STAGE_DONE:
      allOff();
      if (!endShown) {
        showMessage("Cycle", "complete");
        Serial.println("Press the button or type x to go back to Ready.");
        endShown = true;
      }
      serialStopCheck();
      if (buttonPressed()) resetRequested = true;   // the button also goes back to Ready
      if (resetRequested) backToReady();
      break;

    case STAGE_FAULT:
      allOff();
      if (!endShown) {
        showMessage("FAULT", faultStage);
        Serial.println("The line(s) above FAULT say why. Press the button or type x to start again.");
        endShown = true;
      }
      serialStopCheck();
      if (buttonPressed()) resetRequested = true;   // the button also goes back to Ready
      if (resetRequested) backToReady();
      break;

    case STAGE_ESTOP:
      allOff();
      if (!endShown) {
        showMessage("STOPPED", "Press btn");
        Serial.println("Stopped. Press the button or type x to go back to Ready.");
        endShown = true;
      }
      serialStopCheck();
      if (buttonPressed()) resetRequested = true;   // the button also goes back to Ready
      if (resetRequested) backToReady();
      break;
  }
}
