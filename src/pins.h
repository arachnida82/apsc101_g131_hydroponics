#ifndef PINS_H

#define PINS_H

/* Wiring follows the APSC 101 Phase 1 Hardware Setup guide. */

/* Analog inputs */
const int TDS_PIN         = A2;   // TDS probe (FIX: was A1; hardware guide and test code use A2)
const int PH_SENSOR_PIN   = A3;   // pH sensor board (matches the course sketch)

/* Digital input */
const int LEVEL_PIN       = 30;   // FIX: liquid level sensor is DIGITAL pin 30 (IO2, green wire), not analog A2.
                                  // It only says "water at the sensor height" or "no water there".

/* Servo */
const int AUGER_PIN       = 9;    // SG90 auger servo on the shield's SERVO_2 header (= pin 9)

/* Motor shield ports (FIX: the pumps are wired to the shield's M ports, not to pins 22/23/24,
   so they must be driven with AF_DCMotor like the mixer motor) */
const int SUB_PUMP_PORT    = 1;   // submersible pump on M1: mixing tank -> capsule -> growth tank
const int DIA_PUMP_PORT    = 2;   // diaphragm pump on M2: growth tank -> mixing tank
const int PH_PUMP_PORT     = 3;   // peristaltic pump on M3: NaHCO3 (pH) dosing
const int MIXER_MOTOR_PORT = 4;   // mixer DC motor on M4

/* Emergency stop button: wire pin -> button -> GND (uses the internal pull-up).
   Use a normally-OPEN button: a normally-closed one reads as "pressed" all the time. */
const int ESTOP_PIN       = 2;

/* OLED */
const int OLED_SDA = 20;
const int OLED_SCL = 21;
// const OLED_VCC =  5V
// const OLED_GND =  GND

#endif
