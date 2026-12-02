// pH control for the mixing tank - NaHCO3 dosing with the peristaltic pump (integrated version)
// Based on notes dated Oct 26, 2026.
//
// Rules for anyone replacing this file: keep  void phInit();  and  bool runPhStage();
// (true = pH in range, false = failed). Use waitMs() instead of delay(), check estopPressed
// before turning the pump on, and return false as soon as estopPressed is true.
//
// All numbers (calibration volts, pH limits, pump flow, dose size) are in config.h.
//
// Dosing: a FIXED, measured dose of NaHCO3 solution each time (half a dose when close to the
// band), then mix, settle and re-measure. The old version calculated the dose from [H+] alone,
// which ignores buffering in real water and came out as pulses of a few milliseconds.

// ---------- derived ----------
float slope_m;   // pH units per volt

// Average 30 readings to reduce noise. Returns volts.
float readVoltage()
{
  tdsPower(false);                 // TDS probe off while pH is read (only if TDS_POWER_PIN is wired)
  long sum = 0;
  for (int i = 0; i < 30; i++) {
    sum += analogRead(PH_SENSOR_PIN);
    waitMs(10);
  }
  return (sum / 30.0) * VREF / 1023.0;
}

// pH_tank = 7.00 + m * (V_tank - V_neutral)
float readPHRaw()
{
  float v = readVoltage();
  return PH_NEUTRAL + slope_m * (v - V_NEUTRAL);
}

// Real pH plus the 2.0 start-point offset (0 unless ZERO_AT_START)
float readPH()
{
  float p = readPHRaw() + phOffset;
  if (p < 0) p = 0;                 // pH is always 0-14
  if (p > 14) p = 14;
  return p;
}

// Pump time (ms) for one dose: half a dose when pH is already close to the band.
unsigned long phPulseMs(float currentPH)
{
  float ml = PH_DOSE_ML;
  if (currentPH > PH_LOW_LIMIT - PH_NEAR_BAND) {
    ml = ml / 2.0;
  }
  return (unsigned long)(ml / PH_PUMP_ML_S * 1000.0);
}

void phInit()
{
  pumpOff(phPump);

  // m = (7.00 - 4.01) / (V_neutral - V_acidic)
  slope_m = (PH_NEUTRAL - PH_ACIDIC) / (V_NEUTRAL - V_ACIDIC);
  Serial.print("pH slope m = ");
  Serial.println(slope_m, 3);
}

// Returns true when pH is in range, false if it cannot be brought into range.
bool runPhStage()
{
  int pulses = 0;

  if (MIX_BEFORE_FIRST_READ) {
    mixerRun(MIX_TIME_MS);            // stir (and settle) so the nutrients are mixed in before pH is read
    if (estopPressed) return false;   // emergency stop
  }

  while (true) {
    if (estopPressed) return false;   // emergency stop

    // 1) Measure pH
    float ph = readPH();
    showNumber("pH:", ph);

    if (ph < PH_SENSOR_MIN || ph > PH_SENSOR_MAX) {
      Serial.println("ERROR: pH reading not believable - check the probe");
      return false;
    }

    if (ph >= PH_LOW_LIMIT) {
      // in range (or above) - stage finished. Dosing only ever happens below PH_LOW_LIMIT, and
      // near the band it uses half doses, so it stops short of the 6.5 safety limit.
      if (ph > PH_MAX_SAFE && pulses > 0) {
        Serial.println("WARNING: pH went past 6.5 - make PH_DOSE_ML smaller");
      }
      if (ph > PH_HIGH) {
        Serial.print("WARNING: pH above "); Serial.print(PH_HIGH, 1);
        Serial.println(" (top of the band) - NaHCO3 can only raise pH, so nothing to dose");
      }
      return waitMs(2000);
    }

    // too acidic -> dose
    if (pulses >= MAX_PH_PULSES) {
      Serial.println("ERROR: pH not reaching range after max doses.");
      return false;   // main sketch turns everything off; check the system by hand
    }

    // 2) Pump one dose of NaHCO3 solution
    unsigned long pulseMs = phPulseMs(ph);
    Serial.print("NaHCO3 pulse ms = ");
    Serial.println(pulseMs);
    if (estopPressed) return false;   // emergency stop: never start the pump
    showMessage("Dosing", "NaHCO3");
    pumpOn(phPump);
    waitMs(pulseMs);                  // returns early (pump already off) on emergency stop
    pumpOff(phPump);
    pulses++;

    // 3) Mix (20 s) and settle, then loop around and re-measure
    mixerRun(MIX_TIME_MS);
  }
}
