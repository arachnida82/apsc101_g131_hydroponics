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
  Serial.println(" g START the cycle  h show this menu   s STOP (any time)");
  Serial.println(" x back to Ready after STOP / FAULT / finished (instead of RST)");
  Serial.println("==================================================");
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
        Serial.print(" (FS90R): "); Serial.print(DRUM_TURN_DEG, 0); Serial.print(DRUM_TURN_DEG >= 360.0 ? " deg forward, " : " deg forward and back, ");
        Serial.print(DRUM_TURN_MS);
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
