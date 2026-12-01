/*
  Team 131 Resin Capsule Stage (integrated version)
  Follows the capsule software flowchart:
  read C_before -> fill through capsule -> soak -> return -> read C_after -> calculate drop

  Hardware (pins.h / config.h):
    fillPump   : mixing tank -> resin capsule (under the growth tank lid) -> growth tank
    returnPump : growth tank -> mixing tank
      With FILL_WITH_DIAPHRAGM = true (the build): fill = diaphragm pump (M2, on the growth
      tank lid), return = submersible pump (M1, sitting in the growth tank).
    TDS sensor on TDS_PIN (mixing tank), digital water level sensor on LEVEL_PIN (growth tank)
    128x64 OLED on I2C (set up in the main file)

  runCapsuleStage() returns true when the stage finished, false if a pump safety timer fired
  or the emergency stop was pressed. All numbers are in config.h.
*/

#include <math.h>

void capsuleInit()
{
  pinMode(LEVEL_PIN, INPUT);
  pumpOff(fillPump);
  pumpOff(returnPump);
}

/* True when the level sensor sees water at its height */
bool levelWet()
{
  return digitalRead(LEVEL_PIN) == LEVEL_WET;
}

/* ---------- Fill the growth tank through the capsule ---------- */
/* Pumps until the level sensor sees water. Returns false if the safety timer fires first. */
bool fillGrowthTank()
{
  unsigned long start = millis();

  if (estopPressed) return false;   // emergency stop: never start the pump
  pumpOn(fillPump);

  while (!levelWet()) {
    if (millis() - start >= MAX_PUMP_TIME) {
      pumpOff(fillPump);
      Serial.println("ERROR: fill stopped by safety timer (tank never read full)");
      return false;
    }
    if (!waitMs(100)) {             // emergency stop
      pumpOff(fillPump);
      return false;
    }
  }

  pumpOff(fillPump);
  return true;
}

/* ---------- Soak with a countdown on the OLED ---------- */
void soak()
{
  for (int secondsLeft = SOAK_TIME_S; secondsLeft > 0; secondsLeft--) {
    showNumber("Soaking", secondsLeft);
    if (!waitMs(1000)) return;      // emergency stop
  }
}

/* ---------- Return the water to the mixing tank ---------- */
/* Pumps until the level sensor no longer sees water, then RETURN_EXTRA_MS more.
   Returns false if the safety timer fires first. */
bool returnToMixingTank()
{
  unsigned long start = millis();

  if (estopPressed) return false;   // emergency stop: never start the pump
  pumpOn(returnPump);

  while (levelWet()) {
    if (millis() - start >= MAX_PUMP_TIME) {
      pumpOff(returnPump);
      Serial.println("ERROR: return stopped by safety timer (tank never read empty)");
      return false;
    }
    if (!waitMs(100)) {             // emergency stop
      pumpOff(returnPump);
      return false;
    }
  }

  /* water is now below the sensor: pump the rest out */
  if (!waitMs(RETURN_EXTRA_MS)) {   // emergency stop (pump already off)
    return false;
  }
  pumpOff(returnPump);
  return true;
}

/* ---------- The capsule stage ---------- */
bool runCapsuleStage()
{
  float cBefore, cAfter, percentDrop, k;

  /* START */
  showMessage("Capsule", "Starting");
  if (!waitMs(2000)) return false;

  /* read C_before */
  cBefore = readTDS();
  showNumber("Before:", cBefore);
  if (!waitMs(2000)) return false;

  /* fill through the capsule */
  showMessage("Filling", "");
  if (!fillGrowthTank()) return false;

  /* soak */
  soak();
  if (estopPressed) return false;

  /* return */
  showMessage("Returning", "");
  if (!returnToMixingTank()) return false;

  /* read C_after */
  if (!waitMs(2000)) return false;   // let the probe settle
  cAfter = readTDS();
  showNumber("After:", cAfter);
  if (!waitMs(2000)) return false;

  /* calculate the drop */
  if (cBefore > 0) {
    percentDrop = (cBefore - cAfter) / cBefore * 100.0;
  } else {
    percentDrop = 0;
  }

  /* first order model from Section 5.3: k = -ln(C_after / C_before) / t */
  if (cBefore > 0 && cAfter > 0) {
    k = -log(cAfter / cBefore) / SOAK_TIME_S;
  } else {
    k = 0;
  }

  Serial.print("Percent drop: ");
  Serial.println(percentDrop, 1);
  Serial.print("k (1/s): ");
  Serial.println(k, 5);

  showNumber("Drop %:", percentDrop);
  waitMs(2000);
  /* END */
  return true;
}
