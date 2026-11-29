#ifndef PINS_H

#define PINS_H

/* Analog inputs */
const int TDS_PIN         = A1;   // TDS probe (shared by nutrient and capsule stages)
const int PH_SENSOR_PIN   = A3;   // pH sensor board (matches the course sketch)
const int LEVEL_PIN       = A2;   // growth tank water level sensor

/* Digital outputs */
const int AUGER_PIN       = 9;    // SG90 auger servo, shield servo header
const int PH_PUMP_PIN     = 22;   // NaHCO3 dosing pump (relay / MOSFET)
const int SUB_PUMP_PIN    = 23;   // submersible pump: mixing tank -> capsule -> growth tank
const int DIA_PUMP_PIN    = 24;   // diaphragm pump: growth tank -> mixing tank

/* Emergency stop button: wire pin -> button -> GND (uses the internal pull-up).
   Pin 2 has an interrupt so the pumps cut out instantly; any other pin still works
   because the button is also checked constantly, just without the instant pump cut. */
const int ESTOP_PIN       = 2;

/* Motor shield */
const int MIXER_MOTOR_PORT = 1;   // mixer DC motor on shield port M1

/* OLED */
const int OLED_SDA = 20;
const int OLED_SCL = 21;
// const OLED_VCC =  5V
// const OLED_GND =  GND

#endif
