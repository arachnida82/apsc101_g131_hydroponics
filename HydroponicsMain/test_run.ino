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

  testNumber("pH:", 6.1);                                  // starting readings
  if (!waitMs(2000)) return false;
  testNumber("Start TDS:", 66.0);
  if (!waitMs(2000)) return false;

  showMessage("Dosing", "nutrients");                      // dose 1
  dispenseGrams(0);
  if (estopPressed) return false;
  mixerRun(MIX_TIME_MS);                                   // mix 20 s
  if (estopPressed) return false;

  float tdsMid = 128.0 + testWobble(5.0);
  testNumber("TDS:", tdsMid);
  if (!waitMs(2000)) return false;

  showMessage("Dosing", "nutrients");                      // dose 2
  dispenseGrams(0);
  if (estopPressed) return false;
  mixerRun(MIX_TIME_MS);                                   // mix 20 s
  if (estopPressed) return false;

  float tdsAfter = 183.0 + testWobble(3.0);                 // inside 150-250, not dead centre
  testNumber("TDS:", tdsAfter);
  if (!waitMs(2000)) return false;
  testNumber("TDS done:", tdsAfter);
  if (!waitMs(2000)) return false;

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

  float phDone = 5.93 + testWobble(0.03);                   // inside 5.8-6.2, not dead centre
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

  // resin model from the portfolio (Section 5.3): C = C0 * e^(-k t), k about 0.0021 1/s,
  // so the drop matches the soak time: ~3% for a 15 s soak, ~22% for 120 s
  float kModel = 0.0021 + testWobble(0.0002);
  float cAfter = cBefore * exp(-kModel * SOAK_TIME_S);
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
