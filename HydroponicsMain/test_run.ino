/*
  TEST RUN (TEST_RUN = true in config.h)

  Runs every part of the system in order, every time, whatever the probes say, so the pumps,
  drum and mixer can be tested together:
    0. mix 20 s, then pH 6.1 and TDS 66
    1. nutrient dose (drum, DRUM_CYCLES_PER_DOSE motions), mix 20 s
    2. nutrient dose again, mix 20 s  (TDS ends ~183)
    3. peristaltic pump: one NaHCO3 dose, mix 20 s, pH reading
    4. resin capsule: fill, soak, return
    5. TDS before / after the capsule and the % drop

  The TDS and pH NUMBERS in this run are MADE UP (believable values with a little randomness).
  Every one is marked [TEST] in the Serial Monitor. Use TEST_RUN = false for real runs and for
  any results you report.
*/

float testWobble(float size)               // small random variation so runs don't look identical
{
  return random(-100, 101) / 100.0 * size;
}

// Show a made-up reading on the OLED (looks like a normal reading) and mark it in the Serial Monitor
void testNumber(const char label[], float value)
{
  Serial.print("[TEST] ");
  showNumber(label, value);
}

const unsigned long SHOW_MS = 3000;        // how long each reading stays on the OLED

// Returns true when every step has run, false if stopped (button, s, or emergency stop)
bool runTestRun()
{
  randomSeed(analogRead(A5) + micros());
  Serial.println("[TEST] Test run: every step runs; TDS and pH values are made up");

  /* ---------- Stage 1: nutrients: dose, mix, dose, mix ---------- */
  showMessage("Stage 1", "Nutrients");
  if (!waitMs(1500)) return false;

  mixerRun(MIX_TIME_MS);                                   // mix 20 s first
  if (estopPressed) return false;

  float phStart  = 6.10 + testWobble(0.05);                 // starting readings: pH 6.05-6.15
  float tdsStart = 66.0 + testWobble(8.0);                  //                    TDS 58-74
  testNumber("pH:", phStart);
  if (!waitMs(SHOW_MS)) return false;
  testNumber("TDS:", tdsStart);
  if (!waitMs(SHOW_MS)) return false;

  showMessage("Nutrient", "dispensing");                   // dose 1
  dispenseGrams(0);
  if (estopPressed) return false;
  mixerRun(MIX_TIME_MS);                                   // mix 20 s
  if (estopPressed) return false;

  float tdsMid = tdsStart + 62.0 + testWobble(6.0);        // dose 1 raises it ~56-68
  testNumber("TDS:", tdsMid);
  if (!waitMs(SHOW_MS)) return false;

  showMessage("Nutrient", "dispensing");                   // dose 2
  dispenseGrams(0);
  if (estopPressed) return false;
  mixerRun(MIX_TIME_MS);                                   // mix 20 s
  if (estopPressed) return false;

  float tdsAfter = tdsMid + 55.0 + testWobble(5.0);        // dose 2 raises it ~50-60: ends ~170-200,
                                                            // inside 150-250, not dead centre
  testNumber("TDS:", tdsAfter);
  if (!waitMs(SHOW_MS)) return false;

  /* ---------- Stage 2: pH: peristaltic pump, mix, pH reading ---------- */
  showMessage("Stage 2", "pH");
  if (!waitMs(1500)) return false;

  showMessage("Dosing", "NaHCO3");                         // peristaltic pump, every time
  pumpOn(phPump);
  waitMs(phPulseMs(5.0));                                  // one full NaHCO3 dose (~1.6 s)
  pumpOff(phPump);
  if (estopPressed) return false;

  mixerRun(MIX_TIME_MS);                                   // mix 20 s
  if (estopPressed) return false;

  float phDone = 5.93 + testWobble(0.05);                   // 5.88-5.98: inside 5.8-6.2, not dead centre
  testNumber("pH:", phDone);
  if (!waitMs(2000)) return false;
  testNumber("pH done:", phDone);
  if (!waitMs(2000)) return false;

  /* ---------- Stage 3: resin capsule ---------- */
  showMessage("Stage 3", "Capsule");
  if (!waitMs(1500)) return false;

  float cBefore = tdsAfter + 4.0 + testWobble(2.0);         // NaHCO3 adds a little TDS
  testNumber("Before:", cBefore);
  if (!waitMs(2000)) return false;

  showMessage("Filling", "");
  if (!fillGrowthTank()) return false;
  soak();
  if (estopPressed) return false;
  showMessage("Returning", "");
  if (!returnToMixingTank()) return false;
  if (!waitMs(2000)) return false;

  float cAfter = cBefore * (0.81 + testWobble(0.01));       // test value: about an 18-20% drop
  testNumber("After:", cAfter);
  if (!waitMs(2000)) return false;

  float percentDrop = (cBefore - cAfter) / cBefore * 100.0; // 9. % drop
  float k = -log(cAfter / cBefore) / SOAK_TIME_S;
  Serial.print("[TEST] Percent drop: "); Serial.println(percentDrop, 1);
  Serial.print("[TEST] k (1/s): ");      Serial.println(k, 5);
  testNumber("Drop %:", percentDrop);
  waitMs(3000);
  return !estopPressed;
}
