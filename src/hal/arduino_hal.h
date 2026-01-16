#ifndef ARDUINO_HAL_H
#define ARDUINO_HAL_H

#include <stdbool.h>
#include <stdint.h>

// =============================================================================
// ARDUINO CONSTANTS
// =============================================================================
#define INPUT 0
#define OUTPUT 1
#define INPUT_PULLUP 2

#define LOW 0
#define HIGH 1

// =============================================================================
// VIRTUAL PIN SYSTEM
// =============================================================================
typedef enum {
  COMPONENT_NONE = 0,
  COMPONENT_MOTOR_PWM,
  COMPONENT_MOTOR_DIR,
  COMPONENT_SENSOR_TRIG,
  COMPONENT_SENSOR_ECHO
} ComponentType;

typedef struct {
  int mode;          // INPUT, OUTPUT, INPUT_PULLUP
  int digital_value; // HIGH or LOW
  int analog_value;  // 0-255 for PWM
  ComponentType component_type;
  int component_index; // Which motor/sensor (0 = left, 1 = right)
  bool was_triggered;  // Latch for transient pulses (e.g. sensor trigger)
} VirtualPin;

// =============================================================================
// ARDUINO HAL FUNCTIONS
// These match the standard Arduino API
// =============================================================================

// Pin configuration
void pinMode(int pin, int mode);

// Digital I/O
void digitalWrite(int pin, int value);
int digitalRead(int pin);

// Analog/PWM output
void analogWrite(int pin, int value);

// Timing
unsigned long millis(void);
unsigned long micros(void);
void delay(unsigned long ms);
void delayMicroseconds(unsigned long us);

// Special functions
unsigned long pulseIn(int pin, int state);
unsigned long pulseInLong(int pin, int state, unsigned long timeout);

// =============================================================================
// SIMULATOR INTERNAL FUNCTIONS
// =============================================================================

// Initialize the HAL system
void hal_init(void);

// Update simulation time (called by physics loop)
void hal_update_time(float dt_seconds);

// Get pin state (for motor/sensor reading)
VirtualPin *hal_get_pin(int pin);

// Map a pin to a component
void hal_map_pin(int pin, ComponentType type, int component_index);

// Check if brain is blocked (waiting for sensor)
bool hal_is_brain_blocked(void);

// Get remaining block time in microseconds
uint32_t hal_get_block_time_us(void);

// Advance block time (called by physics loop)
void hal_advance_block_time(float dt_seconds);

// Set sensor echo value (called by sensor simulation)
void hal_set_sensor_echo(int echo_pin, uint32_t duration_us);

#endif // ARDUINO_HAL_H
