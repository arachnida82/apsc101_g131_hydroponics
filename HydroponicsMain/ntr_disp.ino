/*
 * Nutrient Dispenser (drum dispenser v5 + SG90, integrated version)
 *
 * What it does (runNutrientStage):
 *   1. Reads the TDS of the mixing tank.
 *   2. If TDS is below the target band, works out how many grams of nutrient to add and
 *      dispenses them:
 *        - normal SG90 (SERVO_IS_CONTINUOUS = false): swings the drum FILL -> DUMP -> FILL
 *          once per DRUM_GRAMS_PER_DUMP grams (each swing drops one drum pocket)
 *        - continuous servo (true): turns the auger for a set time, then reverses 1/4 turn
 *   3. Runs the mixer for MIX_TIME_MS, re-reads TDS, and repeats until in the band.
 *      If TDS didn't rise (jam / empty bottle) it tries again, but gives up after
 *      MAX_NUTRIENT_ATTEMPTS and returns false.
 *
 * All the numbers are in config.h. Shared things used here: readTDS(), showMessage(),
 * showNumber(), waitMs() (main file), mixerRun() (gearbox.ino), AUGER_PIN (pins.h).
 */

#include <Servo.h>

Servo dispenser;

void nutrientsInit()
{
    dispenser.attach(AUGER_PIN);
    if (SERVO_IS_CONTINUOUS) {
        dispenser.writeMicroseconds(STOP_US);
    } else {
        dispenser.write(DRUM_FILL_ANGLE);    // pocket under the hopper, ready to fill
    }
}

// Stop the dispenser (also called by allOff() in the main file).
// A normal SG90 just holds where it is; a continuous servo is told to stop turning.
void augerStop()
{
    if (SERVO_IS_CONTINUOUS) {
        dispenser.writeMicroseconds(STOP_US);
    }
}

// One drum swing: FILL -> DUMP (pocket empties) -> back to FILL (pocket refills).
// Returns false if the emergency stop was pressed.
bool drumDump()
{
    if (estopPressed) return false;
    dispenser.write(DRUM_DUMP_ANGLE);
    if (!waitMs(DRUM_MOVE_MS)) return false;
    dispenser.write(DRUM_FILL_ANGLE);
    return waitMs(DRUM_MOVE_MS);
}

// Continuous auger: turn forward for `ms`, then pull back 1/4 turn so grains don't dribble.
void augerTurn(unsigned long ms)
{
    if (estopPressed) return;
    dispenser.writeMicroseconds(FWD_US);
    if (waitMs(ms)) {
        dispenser.writeMicroseconds(REV_US);   // anti-leak
        waitMs(QUARTER_MS);
    }
    augerStop();
}

// Dispense roughly `grams` of nutrient.
void dispenseGrams(float grams)
{
    if (estopPressed) return;

    if (SERVO_IS_CONTINUOUS) {
        augerTurn((unsigned long)(grams * MS_PER_GRAM));
        return;
    }

    int dumps = (int)ceil(grams / DRUM_GRAMS_PER_DUMP);
    if (dumps < 1) dumps = 1;
    if (dumps > MAX_DUMPS_PER_DOSE) dumps = MAX_DUMPS_PER_DOSE;
    Serial.print("Drum swings: ");
    Serial.println(dumps);
    for (int i = 0; i < dumps; i++) {
        if (!drumDump()) return;              // emergency stop
    }
}

// One test dose (used by the Serial test menu): one drum swing, or 1 s of auger.
void dispenseOnce()
{
    if (SERVO_IS_CONTINUOUS) {
        augerTurn(1000);
    } else {
        drumDump();
    }
}

// Returns true when TDS is within the target band, false if it never gets there.
bool runNutrientStage()
{
    float tdsNow = readTDS();
    showNumber("Start TDS:", tdsNow);
    if (!waitMs(2000)) return false;          // emergency stop

    if (tdsNow > TDS_TARGET + TDS_TOL) {
        // Nutrients can't be taken out here - the resin capsule stage lowers TDS.
        Serial.println("TDS already above the band - skipping dosing (the resin capsule lowers it)");
    }

    int attempts = 0;

    while (tdsNow < TDS_TARGET - TDS_TOL) {
        if (estopPressed) return false;       // emergency stop

        if (attempts >= MAX_NUTRIENT_ATTEMPTS) {
            Serial.println("ERROR: TDS not reaching target after max doses (jam or empty bottle?)");
            return false;
        }
        attempts++;

        // grams needed = ppm short x litres / (ppm per g/L), times DOSE_FRACTION to avoid overshoot
        float grams = (TDS_TARGET - tdsNow) * TANK_L / PPM_PER_GPL * DOSE_FRACTION;
        if (grams < MIN_DOSE_G) grams = MIN_DOSE_G;

        Serial.print("Dosing "); Serial.print(grams, 3); Serial.println(" g");
        showMessage("Dosing", "nutrients");
        dispenseGrams(grams);

        mixerRun(MIX_TIME_MS);                // mix and dissolve (20 s), then let the water settle
        float tdsNew = readTDS();
        showNumber("TDS:", tdsNew);

        if (tdsNew - tdsNow < MIN_RISE_PPM && !estopPressed) {
            Serial.println("No rise - nothing came out? Retrying");
            if (SERVO_IS_CONTINUOUS) {
                // back the auger off half a turn to clear a jam
                dispenser.writeMicroseconds(REV_US);
                waitMs(2 * QUARTER_MS);
                augerStop();
            }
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
