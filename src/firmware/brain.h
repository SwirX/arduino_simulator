/**
 * brain.h - Arduino Sketch Interface for Robot Brain
 *
 * This header declares the setup() and loop() functions that make up
 * the robot's firmware. The actual Arduino HAL functions are provided
 * by including arduino_hal.h.
 */

#ifndef BRAIN_H
#define BRAIN_H

// Include the HAL for Arduino-compatible functions
#include "../hal/arduino_hal.h"

#ifdef __cplusplus
extern "C" {
#endif

// Arduino sketch entry points
void setup(void);
void loop(void);

#ifdef __cplusplus
}
#endif

#endif // BRAIN_H