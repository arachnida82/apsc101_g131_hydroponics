# Team 131 – Automated Hydroponic Nutrient Balance System

Arduino code for the APSC 101 Group 131 hydroponics project. It runs one full cycle:

1. **Nutrients** – read TDS in the mixing tank, drop nutrient granules with the drum dispenser, mix, re-read, repeat until TDS is 150–250 ppm (target 200 ppm; snake plant: 50–200 ppm).
2. **pH** – read pH, pump NaHCO₃ solution with the peristaltic pump if below 5.8, mix, re-read, until it is in the 5.8–6.2 band (never doses past 6.5).
3. **Resin capsule** – pump the water through the DI resin capsule into the growth tank, soak 120 s, pump it back, and report the TDS drop.

An **emergency stop** button ends the cycle in any stage. The OLED shows what is happening.

## Opening it

1. Install **Arduino IDE 2**.
2. Open **`HydroponicsMain/HydroponicsMain.ino`**. Keep all the files together in the `HydroponicsMain` folder; Arduino needs the folder name to match the main file, and the other `.ino` files open as tabs.
3. **Tools → Board → Arduino Mega or Mega 2560**, and pick the COM port.
4. Install these libraries (**Sketch → Include Library → Manage Libraries**):
   - **Adafruit Motor Shield library** (the **v1** one, provides `AFMotor.h`, not "V2")
   - **Adafruit SSD1306**
   - **Adafruit GFX Library**
   - *Servo* is built in.
5. Upload.

## Using it

After power-up or reset the OLED shows **Ready – Press START**. Nothing moves until you press the **START/STOP button** (pin 53) or type **`g`** in the Serial Monitor. The same button **stops** a running cycle, and pressed again after a stop it goes back to Ready. That way, uploading code never fires the pumps on the bench.

While it shows Ready, open **Tools → Serial Monitor at 9600 baud** for the **test menu**:

| Key | Does | Use it to |
|---|---|---|
| `1` | fill pump 3 s | measure its flow (mL ÷ 3) |
| `2` | return pump 3 s | check it empties the growth tank |
| `3` | pH pump 3 s | check flow (19 mL/min ≈ 0.95 mL in 3 s) |
| `4` | mixer 5 s | check the stirrer spins |
| `5` | one nutrient dose (the drum motion repeated `DRUM_CYCLES_PER_DOSE` = 5 times) | weigh 10 doses → `DRUM_GRAMS_PER_DUMP` (or `DRUM_GRAMS_PER_TURN` for an FS90R) |
| `b` | button check: for 10 s, prints which pin changes when you press the button | find where the START/STOP button is wired |
| `v` | sweep the dispenser servo slowly 0° → 180° → 0° | check the servo responds |
| `t` | read TDS | check the probe |
| `p` | read pH + volts | check the probe (should read ~7 in the pH 7 buffer; slope volts are already measured) |
| `r` | empty the growth tank | runs the return pump for `RETURN_TIME_MS` |
| `g` | start the cycle | |
| `s` | **STOP** everything, any time, even mid-cycle | same as the emergency stop button |
| `x` | back to **Ready** after a STOP, a FAULT or a finished cycle | instead of pressing RST |

## 2.0: shifted starting point

The probes change by the right amount but can start from odd values. With `ZERO_AT_START = true` in `config.h`, each cycle takes the real TDS and pH after the first mix and shifts them to `START_TDS` (50 ppm) and `START_PH` (6.0). Every later reading is the real reading plus that same shift, so the changes from Miracle-Gro and NaHCO₃ are real; only the starting point is moved. The OLED says **System 2.0** at start-up, and the Serial Monitor prints the real values and the shift. Set it to `false` for plain real readings.

## Tuning

**Every number lives in `HydroponicsMain/config.h`** and every pin in `pins.h`. The values marked `MEASURE` / `CALIBRATE` are best guesses. Do these before the demo:

- `TANK_L`: litres of **water** in the mixing tank (about 0.090), not the container size.
- `DRUM_GRAMS_PER_TURN`: run `5` ten times onto a scale and divide by 10. At boot the Serial Monitor prints how many ppm one pocket adds, and warns if one pocket is bigger than the whole TDS band.
- `DRUM_TURN_DEG` (360°): how far each dose spins the drum forward. Each dose repeats the whole motion `DRUM_CYCLES_PER_DOSE` (5) times. With `DRUM_TURN_BACK = true` it then pauses (`DRUM_DUMP_PAUSE_MS`) and spins back the same amount to where it started (360° forward, pause, 360° back). `MS_PER_180_DEG`: how long the FS90R takes for 180°; tune it with `v` until the turn matches `DRUM_TURN_DEG`.
- `DRUM_FILL_ANGLE` / `DRUM_DUMP_ANGLE`: set to the drum's full 0° / 180° swing. If the servo buzzes at either end, move that angle in by 5.
- `PPM_PER_GPL`: ppm rise per g/L of your nutrient (dissolve a known amount and read TDS).
- `V_NEUTRAL` / `V_ACIDIC`: pH volts in the pH 7.00 and 4.01 buffers.
- `PH_DOSE_ML`: how much NaHCO₃ solution moves the pH by about 0.3.
- `FILL_TIME_MS`: how long the fill pump runs. Run `1` (3 s) into a measuring cup: mL ÷ 3 = mL per second, then water to move ÷ that = seconds.
- `RETURN_TIME_MS`: how long the return pump runs. Set it a little longer than the fill so the growth tank ends up empty (measure with `2`).

Two switches cover the two set-up choices:

- `FILL_WITH_DIAPHRAGM = true`: the diaphragm pump (on the growth tank lid) fills the growth tank through the capsule, and the submersible pump (in the growth tank) returns the water. Set it to `false` if your tubing is the other way round.
- `SERVO_IS_CONTINUOUS = true`: FS90R continuous-rotation servo (what the build uses): each dose spins the drum about half a turn forward, then back. Set it to `false` for a normal SG90 swinging 0–180°.

## Wiring (Arduino Mega + Adafruit Motor Shield v1)

| Part | Connection |
|---|---|
| Submersible pump (in growth tank) | shield **M1** |
| Diaphragm pump (on growth tank lid) | shield **M2** |
| Peristaltic pump (NaHCO₃) | shield **M3** |
| Mixer DC motor (gearbox → magnetic stirrer) | shield **M4** |
| FS90R drum dispenser servo | signal on **pin 23** (red 5V, brown GND) |
| TDS board | **A2** |
| pH board | **A3** |
| Liquid level sensor | not used (fill and return are timed; `USE_LEVEL_SENSOR = false`) |
| START/STOP button (normally-open) | one leg **pin 53**, other leg the **GND** pin next to it |
| Optional separate emergency stop (normally-open, to GND) | **pin 2** (not wired on the build) |
| OLED 128×64 I²C | **SDA 20, SCL 21**, 5V, GND |

## Hardware notes

- **Pump power:** the L293D shield is rated about **0.6 A per motor**. Power the motors from a separate supply on the shield's **EXT_PWR** terminal (remove the PWR jumper), not from USB. If a pump gets the chip hot, check its current.
- **TDS and pH probes interfere** when both are in the tank: the TDS probe's signal throws off the pH reading. Keep them apart. For a clean fix, power the TDS board from a digital pin and set `TDS_POWER_PIN` in `pins.h`; the code then switches the TDS probe off whenever pH is read.
- **Cycle time:** a normal run is about 5 minutes. The worst case (every retry used) is about 10 minutes, so shorten `MIX_TIME_MS` or `SOAK_TIME_S` if you get close to the 600 s limit.

## Files

| File | What it does |
|---|---|
| `HydroponicsMain.ino` | stages, emergency stop, start button, OLED, TDS reading |
| `ntr_disp.ino` | nutrient stage + drum dispenser |
| `ph.ino` | pH stage + NaHCO₃ dosing |
| `resin_capsule.ino` | capsule stage: fill, soak, return, TDS drop |
| `gearbox.ino` | gearbox model (worm → 40T, 10T → 50T = 200:1) + mixer control |
| `test_menu.ino` | Serial Monitor test menu |
| `config.h` | every value to tune |
| `pins.h` | every pin |
