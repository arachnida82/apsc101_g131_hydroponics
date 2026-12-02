#ifndef PINS_H
#define PINS_H

/* Wiring follows the APSC 101 Phase 1 Hardware Setup guide.
   Board: Arduino Mega 2560 with the Adafruit Motor Shield v1 (L293D) on top. */

/* Analog inputs */
const int TDS_PIN         = A2;   // TDS probe board
const int PH_SENSOR_PIN   = A3;   // pH sensor board

/* Digital input */
const int LEVEL_PIN       = 30;   // liquid level sensor in the growth tank (digital: water there / not there)

/* Servo */
const int AUGER_PIN       = 23;   // drum dispenser SG90 servo: orange signal wire on digital pin 23 (red 5V, brown GND)

/* Motor shield ports (the pumps are on the shield's M ports, driven with AF_DCMotor) */
const int SUB_PUMP_PORT    = 1;   // submersible pump on M1 (sits in the growth tank)
const int DIA_PUMP_PORT    = 2;   // diaphragm pump on M2 (on the growth tank lid)
const int PH_PUMP_PORT     = 3;   // peristaltic pump on M3: NaHCO3 (pH) dosing
const int MIXER_MOTOR_PORT = 4;   // mixer DC motor on M4
// Which of the two does the filling / returning is set by FILL_WITH_DIAPHRAGM in config.h.

/* Buttons: wire pin -> button -> GND (internal pull-ups are used). Use normally-OPEN buttons. */
const int ESTOP_PIN       = 2;    // optional separate emergency stop button (interrupt pin); not wired on the build
const int START_PIN       = 53;   // START / STOP button: one leg to pin 53, the other leg to the GND pin right next
                                  // to it (end of the long 22-53 header). Press on Ready =
                                  // start, press during a cycle = stop, press after a stop = back to Ready

/* Optional: power the TDS board from a digital pin so it can be switched OFF while pH is read
   (the TDS probe's signal disturbs the pH probe when both are in the same tank).
   Wire the TDS board's + to this pin instead of 5V. Leave at -1 if the TDS board is on 5V. */
const int TDS_POWER_PIN   = -1;

/* OLED (I2C) on the Mega's SDA/SCL pins, 5V and GND */
const int OLED_SDA = 20;
const int OLED_SCL = 21;

#endif
