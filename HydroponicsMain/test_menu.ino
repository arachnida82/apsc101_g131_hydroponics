/*
  Serial Monitor test menu (works while the OLED shows "Ready", before the cycle starts).

  Open Tools > Serial Monitor at 9600 baud, type one key and press Enter:
    1  fill pump for 3 s          (measure mL moved -> flow rate)
    2  return pump for 3 s
    3  pH (peristaltic) pump for 3 s  (19 mL/min means ~0.95 mL in 3 s)
    4  mixer for 5 s
    5  one nutrient dose (one drum pocket: one turn, or one swing)
    r  empty the growth tank: return pump for RETURN_TIME_MS
    v  sweep the dispenser servo slowly 0 -> 180 -> 0 (checks it responds)
    b  button check: for 10 s, shows which pin changes when you press the button
    [ ]  nudge the drum back / forward a little (line it up at home by hand)
    d  drift test: 10 out-and-backs, see where the drum ends
    < >  forward spin 10 ms shorter / longer     - +  back spin 10 ms shorter / longer
         (live, no re-upload; it prints the config.h numbers to keep them)
    t  read TDS (ppm)
    p  read pH (and the raw volts, for calibration)
    l  read the level sensor (only if USE_LEVEL_SENSOR = true)
    g  start the full cycle (same as the START button)
    s  STOP everything, any time (same as the emergency stop button)
    x  back to Ready after a STOP, a FAULT or a finished cycle (instead of pressing RST)
    h  show this menu again
  The emergency stop works during every test.
*/

void printTestMenu()
{
  Serial.println();
  Serial.println("=== Team 131 test menu (type a key, then Enter) ===");
  Serial.println(" 1 fill pump 3 s    2 return pump 3 s    3 pH pump 3 s");
  Serial.println(" 4 mixer 5 s        5 one nutrient dose  r empty growth tank");
  Serial.println(" t read TDS         p read pH + volts    v sweep the servo");
  Serial.println(" b button check (10 s: press the button, see which pin it is)");
  Serial.println(" [ ] nudge the drum back / forward   d drift test (10 out-and-backs)");
  Serial.println(" < > forward spin shorter / longer   - + back spin shorter / longer");
  Serial.println(" g START the cycle  h show this menu   s STOP (any time)");
  Serial.println(" x back to Ready after STOP / FAULT / finished (instead of RST)");
  Serial.println("==================================================");
}

/* Test key b: for 10 s, print every change on the free analog pins A0, A1, A4, A5 (pull-ups on).
   Press and let go of the button: the pin that shows PRESSED is the one it's wired to.
   (A2 and A3 are left alone - they're the TDS and pH probes.) */
void buttonCheck()
{
  const int pins[4] = { A0, A1, A4, A5 };
  const char *names[4] = { "A0", "A1", "A4", "A5" };
  int last[4];
  for (int i = 0; i < 4; i++) {
    pinMode(pins[i], INPUT_PULLUP);
    last[i] = digitalRead(pins[i]);
  }
  Serial.print("  button check for 10 s - the START button should be on ");
  Serial.println(START_PIN == A0 ? "A0" : (START_PIN == A1 ? "A1" : "the pin in pins.h"));
  for (int i = 0; i < 4; i++) {
    Serial.print("  "); Serial.print(names[i]);
    Serial.println(last[i] == LOW ? " is LOW now (pressed, or wired straight to GND)" : " is HIGH now (not pressed)");
  }
  Serial.println("  press and let go of the button a few times...");
  unsigned long start = millis();
  bool any = false;
  while (millis() - start < 10000UL) {
    for (int i = 0; i < 4; i++) {
      int v = digitalRead(pins[i]);
      if (v != last[i]) {
        last[i] = v;
        any = true;
        Serial.print("  "); Serial.print(names[i]);
        Serial.println(v == LOW ? " PRESSED" : " released");
      }
    }
    if (!waitMs(10)) return;
  }
  if (!any) {
    Serial.println("  no pin changed: the button isn't reaching A0, A1, A4 or A5 - check the wires and turn the button 90 degrees");
  }
  Serial.println("  button check done");
}

void testPump(AF_DCMotor &pump, const char name[])
{
  showMessage("Test", name);
  pumpOn(pump);
  waitMs(3000);
  pumpOff(pump);
  Serial.println("  done (3 s). mL moved / 3 = mL per second");
}

/* Handles one key from the Serial Monitor. Returns true when g was typed (start the cycle). */
bool testMenuPoll()
{
  if (Serial.available() == 0) return false;
  char c = Serial.read();

  switch (c) {
    case 'g': case 'G':
      return true;

    case '1': testPump(fillPump, "Fill pump"); break;
    case '2': testPump(returnPump, "Return pmp"); break;
    case '3': testPump(phPump, "pH pump"); break;

    case '4':
      Serial.println("  mixer 5 s");
      mixerRun(5000);
      break;

    case '5':
      showMessage("Test", "Dose");
      Serial.print("  dispenser servo on pin ");
      Serial.print(AUGER_PIN);
      if (SERVO_IS_CONTINUOUS) {
        Serial.print(" (FS90R): "); Serial.print(DRUM_TURN_DEG, 0); Serial.print(DRUM_TURN_BACK ? " deg forward, pause, back, " : " deg forward, ");
        Serial.print(fwdTurnMs());
        Serial.println(" ms each way");
      } else {
        Serial.print(": to ");
        Serial.print(DRUM_DUMP_ANGLE);
        Serial.print(" deg, then back to ");
        Serial.println(DRUM_FILL_ANGLE);
      }
      dispenseOnce();
      Serial.println("  one dose done");
      break;

    case '<': case ',': adjustSpin(true, -10);  break;   // forward spin shorter
    case '>': case '.': adjustSpin(true, 10);   break;   // forward spin longer
    case '-': case '_': adjustSpin(false, -10); break;   // back spin shorter
    case '+': case '=': adjustSpin(false, 10);  break;   // back spin longer

    case '[':
      drumJog(false);
      Serial.println("  drum nudged back");
      break;

    case ']':
      drumJog(true);
      Serial.println("  drum nudged forward");
      break;

    case 'd': case 'D':
      showMessage("Test", "Drift");
      drumDriftTest();
      break;

    case 'b': case 'B':
      showMessage("Test", "Button");
      buttonCheck();
      break;

    case 'v': case 'V':
      showMessage("Test", "Servo");
      servoSweepTest();
      break;

    case 't': case 'T':
      showNumber("TDS:", readTDS());
      break;

    case 'p': case 'P': {
      float v = readVoltage();
      float ph = PH_NEUTRAL + slope_m * (v - V_NEUTRAL);
      Serial.print("  pH volts: ");
      Serial.println(v, 3);
      showNumber("pH:", ph);
      break;
    }

    case 'r': case 'R':
      Serial.println("  emptying the growth tank (return pump)");
      runPumpFor(returnPump, "Emptying", RETURN_TIME_MS);
      Serial.println("  done");
      break;

    case 'l': case 'L':
      if (!USE_LEVEL_SENSOR) {
        Serial.println("  no level sensor in use (USE_LEVEL_SENSOR = false): fill and return are timed");
        break;
      }
      Serial.print("  level pin reads ");
      Serial.print(digitalRead(LEVEL_PIN) == HIGH ? "HIGH" : "LOW");
      Serial.println(levelWet() ? "  -> WET (water at sensor)" : "  -> DRY");
      break;

    case 'h': case 'H': case '?':
      printTestMenu();
      break;

    default:
      break;   // Enter / newline / anything else: ignore
  }

  /* back to the Ready screen after any test */
  readyShown = false;
  return false;
}
