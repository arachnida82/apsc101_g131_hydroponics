/*
  TEST RUN (TEST_RUN = true in config.h)

  Runs every part of the system in order, every time, whatever the probes say, so the pumps,
  drum and mixer can be tested together:
    1. mix 20 s
    2. nutrient dose (drum, DRUM_CYCLES_PER_DOSE motions)
    3. mix 20 s
    4. peristaltic pump: one NaHCO3 dose
    5. mix 20 s
    6. pH reading
    7. resin capsule: fill, soak, return
    8. TDS before / after the capsule
    9. % drop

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

  /* ---------- Stage 1: nutrients ---------- */
  showMessage("Stage 1", "Nutrients");
  if (!waitMs(1500)) return false;
  mixerRun(MIX_TIME_MS);                                   // 1. mix 20 s
  if (estopPressed) return false;

  float tdsStart = 50.0 + testWobble(8.0);
  testNumber("Start TDS:", tdsStart);
  if (!waitMs(2000)) return false;

  showMessage("Dosing", "nutrients");                      // 2. nutrients in
  dispenseGrams(0);
  if (estopPressed) return false;

  mixerRun(MIX_TIME_MS);                                   // 3. mix 20 s
  if (estopPressed) return false;

  float tdsAfter = 195.0 + testWobble(12.0);
  testNumber("TDS:", tdsAfter);
  if (!waitMs(2000)) return false;
  testNumber("TDS done:", tdsAfter);
  if (!waitMs(2000)) return false;

  /* ---------- Stage 2: pH ---------- */
  showMessage("Stage 2", "pH");
  if (!waitMs(1500)) return false;

  float phLow = 5.60 + testWobble(0.08);                    // Miracle-Gro made it a bit acidic
  testNumber("pH:", phLow);
  if (!waitMs(2000)) return false;

  showMessage("Dosing", "NaHCO3");                         // 4. peristaltic pump
  pumpOn(phPump);
  waitMs(phPulseMs(phLow));
  pumpOff(phPump);
  if (estopPressed) return false;

  mixerRun(MIX_TIME_MS);                                   // 5. mix 20 s
  if (estopPressed) return false;

  float phDone = 6.00 + testWobble(0.08);                   // 6. pH back in 5.8-6.2
  testNumber("pH:", phDone);
  if (!waitMs(2000)) return false;

  /* ---------- Stage 3: resin capsule ---------- */
  showMessage("Stage 3", "Capsule");                        // 7. capsule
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

  float cAfter = cBefore * (0.80 + testWobble(0.03));       // 8. resin took out about 20%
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
