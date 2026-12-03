#pragma once

#ifndef CONFIG_H
#define CONFIG_H

/*
  Team 131 - EVERY value you might need to tune lives in this file.
  Values marked MEASURE or CALIBRATE are best guesses: use the Serial Monitor test menu
  (see README) to measure them on the real system and type the real numbers in here.
*/

/* =====================================================================================
   Start
   ===================================================================================== */
// true  = after power-up / reset the system waits on "Ready" until the START button is
//         pressed (or you type g in the Serial Monitor). Nothing moves before that, so
//         uploading code over USB never fires the pumps.
// false = the cycle starts straight away (old behaviour).
const bool WAIT_FOR_START = true;

/* =====================================================================================
   2.0: shift the starting point of the probes
   ===================================================================================== */
// The probes change by the right amount but start from odd values. With this on, each cycle
// takes the real TDS and pH after the first mix and shifts them so they read START_TDS and
// START_PH. Every later reading is the REAL reading plus that same shift, so the changes from
// Miracle-Gro and NaHCO3 are real - only the starting point is moved. The OLED says
// "System 2.0" at start-up and the Serial Monitor prints the real values and the shift.
// false = plain real readings (the normal system).
/* =====================================================================================
   TEST RUN: every step, every time
   ===================================================================================== */
// true  = START runs every part in order no matter what the probes say: mix, nutrients, mix,
//         peristaltic pump, mix, pH, resin capsule (fill, soak, return), TDS before/after, % drop.
//         The TDS and pH NUMBERS are MADE UP (marked [TEST] in the Serial Monitor). For testing the
//         hardware only - use false for real runs and for any results you report.
// false = the normal cycle with real readings.
const bool TEST_RUN = false;

const bool  ZERO_AT_START = false;
const float START_TDS = 50.0;      // TDS the cycle starts at (below the band, so nutrients are added)
const float START_PH  = 6.0;       // pH the cycle starts at (inside 5.8-6.2)

/* =====================================================================================
   Mixing tank
   ===================================================================================== */
const float TANK_L = 0.090;   // litres of WATER in the mixing tank (not the container size).
                              // 90 mL = the 60 mL that goes to the growth tank + 30 mL left behind.  MEASURE

/* ---------- Mixing ---------- */
const unsigned long MIX_TIME_MS = 20UL * 1000UL;  // 20 s of mixing after every dose (nutrients and pH)
const unsigned long SETTLE_MS   = 5000UL;         // let the water go still after the motor stops, before probes are read
// true = stage 1 and stage 2 each start with a mix (+ settle) BEFORE their first reading, so the
// probes always read stirred water, even when nothing has been added yet. Adds ~25 s per stage.
const bool MIX_BEFORE_FIRST_READ = true;

/* =====================================================================================
   TDS
   ===================================================================================== */
const int   NUM_READINGS = 30;     // TDS readings averaged together (more = steadier, 1.5 s per reading)
const float VREF         = 5.0;    // Arduino Mega voltage
const float WATER_TEMP   = 25.0;   // water temperature in degrees C

const float TDS_TARGET = 200.0;    // ppm wanted in the mixing tank (snake plant spec is 50-200 ppm)
const float TDS_TOL    = 50.0;     // finished when TDS is 150-250 ppm

// A reading outside this range means the probe is dry, unplugged or noisy: no nutrient is added.
// Plain distilled water can read below 5 ppm: lower TDS_MIN_VALID if you start from distilled water.
const float TDS_MIN_VALID = 5.0;
const float TDS_MAX_VALID = 2000.0;

/* =====================================================================================
   Nutrient dispenser (drum dispenser, servo signal on pin 23)
   ===================================================================================== */
// true  = FS90R continuous-rotation servo. The drum turns a whole number of times and
//         each turn drops one drum-pocket of nutrient.
// false = normal SG90 (turns 0-180 degrees and holds an angle). Each dose = swing the drum
//         from FILL to DUMP and back, which drops one drum-pocket of nutrient.
const bool SERVO_IS_CONTINUOUS = true;    // confirmed: the drum servo is an FS90R (continuous rotation)

const float PPM_PER_GPL   = 1000.0; // ppm rise per 1 g of nutrient per litre. 9 mg in 90 mL ~ +100 ppm.  CALIBRATE
const float DOSE_FRACTION = 0.8;    // add 80% of the estimate each time to avoid overshoot
const float MIN_DOSE_G    = 0.005;  // smallest dose (5 mg is ~ +55 ppm in 90 mL)
const float MIN_RISE_PPM  = 10.0;   // a smaller rise than this = nothing came out
const int   MAX_NUTRIENT_ATTEMPTS = 8;   // give up after this many doses (jam / empty bottle)

// --- turning drum (FS90R, SERVO_IS_CONTINUOUS = true) ---
// An FS90R can't go to an angle, it only spins (speed and direction set by the pulse).
// One pocket = spin forward about half a turn (0 -> 180, pocket empties), stop, then spin back
// the same amount (pocket refills under the hopper) - the same motion as the old 0-180 swing.
// Red = 5V, brown = GND, orange = signal on pin 23.
const float DRUM_GRAMS_PER_TURN = 0.5;       // grams per pocket (one out-and-back): run test 5 ten times onto a scale, divide by 10   CALIBRATE
const float DRUM_TURN_DEG = 340.0;          // how far each dose spins the drum (degrees), forward then the same back.
                                             // Was 360: it went past the hole, so the pause missed it. If the pause
                                             // still misses: past the hole -> lower this; short of it -> raise it
const bool  DRUM_TURN_BACK = true;          // true = after the pause, spin back the same amount to where it started
                                             // (360 forward, pause, 360 back). false = forward only
const unsigned long DRUM_DUMP_PAUSE_MS = 500; // pause between the forward spin and the spin back
const int   DRUM_CYCLES_PER_DOSE = 5;       // every dose repeats the whole motion (forward, pause, back) this many
                                             // times (0 = work it out from the grams needed instead)
const unsigned long MS_PER_180_DEG = 250;    // FS90R spin time for 180 degrees at FULL speed (FWD_US / REV_US). Use test v:
                                             // if it turns less than it should, raise it; more, lower it   CALIBRATE
const unsigned long DRUM_TURN_MS = (unsigned long)(MS_PER_180_DEG * DRUM_TURN_DEG / 180.0 + 0.5);  // = spin time per move
const unsigned long TURN_PAUSE_MS = 400;     // pause between turns so the pocket refills
const int   MAX_TURNS_PER_DOSE  = 10;        // cap on turns in one dose
const int   STOP_US             = 1500;      // stopped (turn the screw under the servo if it creeps)
const int   FWD_US              = 2300;      // forward at FULL speed
const int   REV_US              = 700;       // backward at FULL speed
                                             // (full speed both ways = the same speed both ways, even if the
                                             //  servo's real stop point isn't exactly 1500 - that mismatch is
                                             //  what made it drift a little further every out-and-back)
const long  REV_TRIM_MS = -25;               // BACK spin is this much shorter than forward: it was going too far back
                                             // each cycle (about 20 degrees per cycle in the photos)
                                             // Still creeping the same way -> more negative (-30, -35);
                                             // creeping the other way -> less negative (-20, -15)
const unsigned long JOG_MS = 25;             // one nudge with test keys [ and ] (to put the drum back home by hand)

// --- exact home with a physical stop (optional, same FS90R) ---
// Glue, tape or screw a small bump on the housing exactly where the servo arm sits at home.
// With DRUM_HOME_STOP = true, every back spin runs HOME_OVERDRIVE times as long as the forward
// spin, so the arm always ends pressed against the bump = exactly home, every cycle, no drift.
// The forward turn must stay under 360 so it never hits the bump on the way out
// (e.g. DRUM_TURN_DEG = 180 to 200).
const bool  DRUM_HOME_STOP = false;          // true once the bump is in place
const float HOME_OVERDRIVE = 1.25;           // back spin = 1.25 x forward (keeps pushing a moment at the bump)

// --- swinging drum (normal SG90, SERVO_IS_CONTINUOUS = false) ---
const int   DRUM_FILL_ANGLE     = 0;     // pocket under the hopper (fills with granules)
const int   DRUM_DUMP_ANGLE     = 180;   // pocket over the outlet (empties into the tank)
                                         // (the drum swings the full 0-180; if the servo buzzes at
                                         //  either end, move that angle in by 5)
const unsigned long DRUM_MOVE_MS = 700;  // time for the servo to swing between the two
const float DRUM_GRAMS_PER_DUMP = 0.010; // grams per swing: do 10 swings onto a scale, divide by 10   CALIBRATE
const int   MAX_DUMPS_PER_DOSE  = 10;    // cap on swings in one dose

/* =====================================================================================
   pH (NaHCO3 solution, peristaltic pump on M3)
   ===================================================================================== */
// Two-point slope calibration, measured by the team in the pH 7.00 and 4.01 buffer sachets.
// This sensor's voltage goes DOWN as pH goes UP, so V_ACIDIC > V_NEUTRAL (negative slope, expected).
const float V_NEUTRAL  = 1.540;    // volts in pH 7.00 buffer (measured)
const float V_ACIDIC   = 2.093;    // volts in pH 4.01 buffer (measured)
const float PH_NEUTRAL = 7.00;
const float PH_ACIDIC  = 4.01;

const float PH_LOW_LIMIT = 5.8;    // team target band is pH 5.8-6.2: below 5.8 -> dose
const float PH_MAX_SAFE  = 6.5;    // safety guide: never dose above 6.5
const float PH_HIGH      = 6.2;    // top of the band: above this, warn (NaHCO3 can only RAISE pH)

const float PH_PUMP_ML_S = 19.0 / 60.0;  // peristaltic pump measured at 19 mL/min at full speed
const float PH_DOSE_ML   = 0.5;    // NaHCO3 per dose (~1.6 s of pumping)   CALIBRATE: how much moves pH by ~0.3?
const float PH_NEAR_BAND = 0.3;    // within 0.3 of 5.8 -> use half a dose (so it doesnt jump past 6.2)
const int   MAX_PH_PULSES = 6;     // give up if pH still isn't in range after this many doses
const float PH_SENSOR_MIN = 2.0;   // readings outside this range mean the probe is faulty
const float PH_SENSOR_MAX = 12.0;

/* =====================================================================================
   Resin capsule stage
   ===================================================================================== */
// Which pump FILLS the growth tank (mixing tank -> resin capsule -> growth tank)?
// true  = diaphragm pump fills, submersible pump (sitting IN the growth tank) returns the water.
//         This matches the build: the submersible is in the growth tank, so it can only pump out of it.
// false = submersible fills, diaphragm returns (the old code).
const bool FILL_WITH_DIAPHRAGM = true;

// The build has NO level sensor, so the fill and the return each run for a set time.
// (true = stop the fill / return using a level sensor on LEVEL_PIN, settings below.)
const bool USE_LEVEL_SENSOR = false;
const unsigned long FILL_TIME_MS   = 6500UL;   // fill (diaphragm) runs 6.5 s (team setting)
                                               // Test 1 runs 3 s: mL moved / 3 = mL/s; 65 mL / that = seconds
const unsigned long RETURN_TIME_MS = 9000UL;   // return (submersible) runs 9 s: a bit longer than the fill so the growth
                                               // tank ends up empty. Test 2 runs 3 s: mL moved / 3 = mL/s  MEASURE once it runs

// --- only used with a level sensor (USE_LEVEL_SENSOR = true) ---
const int LEVEL_WET = HIGH;       // what LEVEL_PIN reads when the sensor's red LED is ON (water there).
                                   // Check with the test menu (l) and change to LOW if needed.
const unsigned long RETURN_EXTRA_MS = 10000UL;  // keep returning this long after the water drops below the sensor  MEASURE
const unsigned long MAX_PUMP_TIME = 40000UL;    // safety stop for fill / return (60 mL at ~2.5 mL/s is ~25 s)

const int SOAK_TIME_S = 15;        // soak time in seconds (team setting; was 120 from Section 5.3)

/* =====================================================================================
   Cycle time (limit is 600 s)
   ===================================================================================== */
// Rough worst case with these values:
//   nutrients: up to 8 x (dose ~1.5 s + mix 20 s + settle 5 s + TDS 0.5 s)  ~ 216 s
//   pH:        up to 6 x (dose ~1.6 s + mix 20 s + settle 5 s + read 0.3 s) ~ 162 s
//   capsule:   fill <=40 s + soak 120 s + return <=50 s + reads ~10 s      ~ 220 s
// A normal run (2-3 nutrient doses, 1-2 pH doses) is about 5 minutes. If you start running
// over 600 s, shorten MIX_TIME_MS or SOAK_TIME_S first.

#endif
