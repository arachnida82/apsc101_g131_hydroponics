/*
 * Nutrient Dispenser (drum dispenser, integrated version)
 *
 * What it does (runNutrientStage):
 *   1. Reads the TDS of the mixing tank. A reading outside TDS_MIN_VALID..TDS_MAX_VALID
 *      (probe dry, unplugged or noisy) stops the stage without adding any nutrient.
 *   2. If TDS is below the target band, works out how many grams of nutrient to add and
 *      drops them one drum pocket at a time:
 *        - FS90R continuous servo (SERVO_IS_CONTINUOUS = true, the build): spins the drum about
 *          half a turn forward (pocket empties) and back (pocket refills) once per
 *          DRUM_GRAMS_PER_TURN grams
 *        - normal SG90 (false): swings the drum FILL -> DUMP -> FILL once per
 *          DRUM_GRAMS_PER_DUMP grams
 *   3. Runs the mixer for MIX_TIME_MS, re-reads TDS, and repeats until in the band.
 *      If TDS didn't rise (jam / empty hopper) it tries again, but gives up after
 *      MAX_NUTRIENT_ATTEMPTS and returns false.
 *
 * All the numbers are in config.h. Shared things used here: readTDS(), showMessage(),
 * showNumber(), waitMs() (main file), mixerRun() (gearbox.ino), AUGER_PIN (pins.h).
 */

#include <Servo.h>

Servo dispenser;

// FS90R spin times (ms). Start from config.h, and can be changed live with the test keys
// < > (forward) and - + (back) to balance the two directions without re-uploading.
long fwdSpinMs  = 0;
long backSpinMs = 0;

// Grams in one drum pocket, for the servo type in use
float gramsPerPocket()
{
    return SERVO_IS_CONTINUOUS ? DRUM_GRAMS_PER_TURN : DRUM_GRAMS_PER_DUMP;
}

// Most pockets allowed in one dose, for the servo type in use
int maxPocketsPerDose()
{
    return SERVO_IS_CONTINUOUS ? MAX_TURNS_PER_DOSE : MAX_DUMPS_PER_DOSE;
}

void nutrientsInit()
{
    fwdSpinMs  = (long)DRUM_TURN_MS;
    backSpinMs = (long)DRUM_TURN_MS + REV_TRIM_MS;
    if (backSpinMs < 0) backSpinMs = 0;
    dispenser.attach(AUGER_PIN);
    if (SERVO_IS_CONTINUOUS) {
        dispenser.writeMicroseconds(STOP_US);
    } else {
        dispenser.write(DRUM_FILL_ANGLE);    // pocket under the hopper, ready to fill
    }

    // One pocket is the smallest dose possible. Warn if it alone jumps past the whole band.
    float ppmPerPocket = gramsPerPocket() / TANK_L * PPM_PER_GPL;
    Serial.print("One drum pocket adds about ");
    Serial.print(ppmPerPocket, 0);
    Serial.println(" ppm");
    if (ppmPerPocket > 2.0 * TDS_TOL) {
        Serial.println("WARNING: one pocket is bigger than the whole TDS band, so dosing will overshoot.");
        Serial.println("         Check the grams per pocket, TANK_L and PPM_PER_GPL in config.h");
    }
}

// Stop the dispenser (also called by allOff() in the main file).
// A normal SG90 just holds where it is; a continuous servo is told to stop turning.
void dispenserStop()
{
    if (SERVO_IS_CONTINUOUS) {
        dispenser.writeMicroseconds(STOP_US);
    }
}

// FS90R: one pocket = spin forward DRUM_TURN_DEG, pause, then (if DRUM_TURN_BACK) spin back the
// same amount to where it started. Returns false if the emergency stop was pressed.
bool drumTurn()
{
    if (estopPressed) return false;
    dispenser.writeMicroseconds(FWD_US);       // forward: pocket passes over the outlet, empties
    bool ok = waitMs(fwdTurnMs());
    dispenserStop();
    if (!DRUM_TURN_BACK) {
        return ok && waitMs(TURN_PAUSE_MS);
    }
    if (!ok || !waitMs(DRUM_DUMP_PAUSE_MS)) return false;   // pause: let the granules fall out
    dispenser.writeMicroseconds(REV_US);       // back the same amount: drum returns to where it started
    ok = waitMs(backTurnMs());
    dispenserStop();
    return ok && waitMs(TURN_PAUSE_MS);
}

// Forward / back spin times (start from config.h, adjustable live with < > - +)
unsigned long fwdTurnMs()  { return (unsigned long)fwdSpinMs; }
unsigned long backTurnMs() { return (unsigned long)backSpinMs; }

// Print the current spin times and the config.h values that keep them after a re-upload
void printSpinTimes()
{
    Serial.print("  forward spin "); Serial.print(fwdSpinMs);
    Serial.print(" ms, back spin "); Serial.print(backSpinMs); Serial.println(" ms");
    Serial.print("  to keep these, put in config.h:  MS_PER_180_DEG = ");
    Serial.print((long)(fwdSpinMs * 180.0 / DRUM_TURN_DEG + 0.5));
    Serial.print(";   REV_TRIM_MS = ");
    Serial.print(backSpinMs - fwdSpinMs);
    Serial.println(";");
}

// Test keys < > - + : change the forward or back spin time by delta ms
void adjustSpin(bool forward, long delta)
{
    long &t = forward ? fwdSpinMs : backSpinMs;
    t += delta;
    if (t < 0) t = 0;
    printSpinTimes();
}

// Test keys [ and ]: nudge the drum a little back / forward, to line it up at home by hand
void drumJog(bool forward)
{
    if (!SERVO_IS_CONTINUOUS) return;
    dispenser.writeMicroseconds(forward ? FWD_US : REV_US);
    waitMs(JOG_MS);
    dispenserStop();
}

// Test key d: 10 out-and-backs in a row with no granule pauses, to see how far it drifts.
// Line the drum up first (with [ and ]), run d, and see where it ends up.
void drumDriftTest()
{
    Serial.println("  drift test: 10 out-and-backs - watch where the drum ends compared to where it started");
    for (int i = 0; i < 10; i++) {
        dispenser.writeMicroseconds(FWD_US);
        if (!waitMs(fwdTurnMs())) return;
        dispenserStop();
        if (!waitMs(300)) return;
        dispenser.writeMicroseconds(REV_US);
        if (!waitMs(backTurnMs())) return;
        dispenserStop();
        if (!waitMs(300)) return;
    }
    Serial.println("  done. Ended further BACK -> make REV_TRIM_MS negative; further FORWARD -> positive.");
    Serial.println("  (Each 10 ms of trim is roughly 7 degrees per out-and-back at full speed.)");
}

// Test key v: sweep the servo slowly 0 -> 180 -> 0 in 10 degree steps, printing each angle,
// so you can see whether it responds at all.
void servoSweepTest()
{
    Serial.print("  sweeping the servo on pin ");
    Serial.println(AUGER_PIN);
    if (SERVO_IS_CONTINUOUS) {
        Serial.print("  FS90R: forward for "); Serial.print(fwdTurnMs()); Serial.print(" ms (should be about "); Serial.print(DRUM_TURN_DEG, 0); Serial.println(" degrees)");
        dispenser.writeMicroseconds(FWD_US);
        bool ok = waitMs(fwdTurnMs());
        dispenserStop();
        if (!DRUM_TURN_BACK) {
            Serial.println("  done (no turn back) - change MS_PER_180_DEG if the turn was off");
            return;
        }
        if (!ok || !waitMs(DRUM_DUMP_PAUSE_MS)) return;
        Serial.println("  back the same amount");
        dispenser.writeMicroseconds(REV_US);
        waitMs(backTurnMs());
        dispenserStop();
        Serial.println("  sweep done - change MS_PER_180_DEG in config.h if it turned too little or too far");
        return;
    }
    for (int a = 0; a <= 180; a += 10) {
        dispenser.write(a);
        Serial.print("  "); Serial.println(a);
        if (!waitMs(150)) return;
    }
    for (int a = 180; a >= 0; a -= 10) {
        dispenser.write(a);
        Serial.print("  "); Serial.println(a);
        if (!waitMs(150)) return;
    }
    dispenserHome();
    Serial.println("  sweep done");
}

// Put the drum back at its fill position (used when going back to Ready)
void dispenserHome()
{
    if (SERVO_IS_CONTINUOUS) {
        dispenser.writeMicroseconds(STOP_US);
    } else {
        dispenser.write(DRUM_FILL_ANGLE);
    }
}

// SG90: one drum swing FILL -> DUMP (pocket empties) -> back to FILL (pocket refills).
// Returns false if the emergency stop was pressed.
bool drumDump()
{
    if (estopPressed) return false;
    dispenser.write(DRUM_DUMP_ANGLE);
    if (!waitMs(DRUM_MOVE_MS)) return false;
    dispenser.write(DRUM_FILL_ANGLE);
    return waitMs(DRUM_MOVE_MS);
}

// Drop one pocket of nutrient. Returns false if the emergency stop was pressed.
bool dispensePocket()
{
    return SERVO_IS_CONTINUOUS ? drumTurn() : drumDump();
}

// Dispense roughly `grams` of nutrient, in whole pockets.
void dispenseGrams(float grams)
{
    if (estopPressed) return;

    int pockets;
    if (DRUM_CYCLES_PER_DOSE > 0) {
        pockets = DRUM_CYCLES_PER_DOSE;       // team setting: every dose repeats the drum motion this many times
    } else {
        pockets = (int)ceil(grams / gramsPerPocket());
        if (pockets < 1) pockets = 1;
        if (pockets > maxPocketsPerDose()) pockets = maxPocketsPerDose();
    }

    Serial.print(SERVO_IS_CONTINUOUS ? "Drum turns: " : "Drum swings: ");
    Serial.println(pockets);
    for (int i = 0; i < pockets; i++) {
        if (!dispensePocket()) return;       // emergency stop
    }
}

// One test dose (used by the Serial test menu): the same as one dose in the cycle
// (DRUM_CYCLES_PER_DOSE repeats of the drum motion).
void dispenseOnce()
{
    int n = DRUM_CYCLES_PER_DOSE > 0 ? DRUM_CYCLES_PER_DOSE : 1;
    for (int i = 0; i < n; i++) {
        Serial.print("  drum motion "); Serial.print(i + 1); Serial.print(" of "); Serial.println(n);
        if (!dispensePocket()) return;       // emergency stop
    }
}

// A dry, unplugged or noisy probe gives readings outside this range: never dose on those.
bool tdsLooksValid(float tds)
{
    if (ZERO_AT_START) return true;          // 2.0: the real reading is checked in zeroSensors()
    if (tds >= TDS_MIN_VALID && tds <= TDS_MAX_VALID) return true;

    Serial.println("ERROR: TDS reading looks wrong (probe dry, unplugged or noisy) - no nutrients added");
    showMessage("TDS", "bad read");
    waitMs(2000);
    return false;
}

// Returns true when TDS is within the target band, false if it never gets there.
bool runNutrientStage()
{
    if (MIX_BEFORE_FIRST_READ) {
        mixerRun(MIX_TIME_MS);                // stir (and settle) so the first reading is of mixed water
        if (estopPressed) return false;       // emergency stop
    }
    zeroSensors();                            // 2.0: shift the start to START_TDS / START_PH

    // 2.0: the start IS START_TDS (the shift was just set from it), so it always doses.
    // Re-reading here could land somewhere else if the probe is jumpy.
    float tdsNow = ZERO_AT_START ? START_TDS : readTDS();
    showNumber("Start TDS:", tdsNow);
    if (!waitMs(2000)) return false;          // emergency stop
    if (!tdsLooksValid(tdsNow)) return false;

    if (tdsNow > TDS_TARGET + TDS_TOL) {
        // Nutrients can't be taken out here - the resin capsule stage lowers TDS.
        Serial.println("TDS already above the band - skipping dosing (the resin capsule lowers it)");
    }

    int attempts = 0;

    while (tdsNow < TDS_TARGET - TDS_TOL) {
        if (estopPressed) return false;       // emergency stop

        if (attempts >= MAX_NUTRIENT_ATTEMPTS) {
            Serial.println("ERROR: TDS not reaching target after max doses (jam or empty hopper?)");
            return false;
        }
        attempts++;

        // grams needed = ppm short x litres / (ppm per g/L), times DOSE_FRACTION to avoid overshoot
        float grams = (TDS_TARGET - tdsNow) * TANK_L / PPM_PER_GPL * DOSE_FRACTION;
        if (grams < MIN_DOSE_G) grams = MIN_DOSE_G;

        Serial.print("Dosing "); Serial.print(grams, 3); Serial.println(" g");
        showMessage("Dosing", "nutrients");
        dispenseGrams(grams);

        mixerRun(MIX_TIME_MS);                // mix and dissolve, then let the water settle
        float tdsNew = readTDS();
        showNumber("TDS:", tdsNew);
        if (estopPressed) return false;       // emergency stop
        if (!tdsLooksValid(tdsNew)) return false;

        if (tdsNew - tdsNow < MIN_RISE_PPM) {
            Serial.println("No rise - nothing came out? (jam or empty hopper) Retrying");
        }
        tdsNow = tdsNew;
    }

    if (estopPressed) return false;           // emergency stop

    if (tdsNow > TDS_TARGET + TDS_TOL) {
        Serial.println("WARNING: TDS is above the band (the resin capsule stage will lower it)");
    }

    showNumber("TDS done:", tdsNow);
    Serial.println("Nutrients done");
    return waitMs(2000);                      // false if the emergency stop was pressed
}
