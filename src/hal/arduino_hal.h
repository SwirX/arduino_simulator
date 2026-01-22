/**
 * arduino_hal.h - Arduino Hardware Abstraction Layer for Simulation
 *
 * Provides Arduino-compatible function declarations for use in both
 * the simulation and real Arduino code.
 */

#ifndef ARDUINO_HAL_H
#define ARDUINO_HAL_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// ============================================================================
// Arduino Constants
// ============================================================================

#define INPUT 0
#define OUTPUT 1
#define INPUT_PULLUP 2

#define LOW 0
#define HIGH 1

// ============================================================================
// Component Types for Pin Mapping
// ============================================================================

typedef enum {
  COMPONENT_NONE = 0,
  COMPONENT_MOTOR_PWM,
  COMPONENT_MOTOR_DIR,
  COMPONENT_MOTOR_IN1,
  COMPONENT_MOTOR_IN2,
  COMPONENT_SENSOR_TRIG,
  COMPONENT_SENSOR_ECHO
} ComponentType;

typedef struct {
  int mode;
  int digital_value;
  int analog_value;
  ComponentType component_type;
  int component_index;
  bool was_triggered;
} VirtualPin;

// ============================================================================
// Arduino Core Functions
// ============================================================================

void pinMode(int pin, int mode);

void digitalWrite(int pin, int value);
int digitalRead(int pin);

void analogWrite(int pin, int value);

unsigned long millis(void);
unsigned long micros(void);
void delay(unsigned long ms);
void delayMicroseconds(unsigned long us);

unsigned long pulseIn(int pin, int state, unsigned long timeout);
unsigned long pulseInLong(int pin, int state, unsigned long timeout);

// ============================================================================
// Arduino Utility Macros
// ============================================================================

// Only define min/max for C code - in C++ use std::min/std::max
#ifndef __cplusplus
#define min(a, b) ((a) < (b) ? (a) : (b))
#define max(a, b) ((a) > (b) ? (a) : (b))
#endif

// constrain works in both C and C++
#define constrain(amt, low, high)                                              \
  ((amt) < (low) ? (low) : ((amt) > (high) ? (high) : (amt)))

// ============================================================================
// HAL Control Functions (for simulation)
// ============================================================================

void hal_init(void);

void hal_update_time(float dt_seconds);

VirtualPin *hal_get_pin(int pin);

void hal_map_pin(int pin, ComponentType type, int component_index);

bool hal_is_brain_blocked(void);

uint32_t hal_get_block_time_us(void);

void hal_advance_block_time(float dt_seconds);

void hal_set_sensor_echo(int echo_pin, uint32_t duration_us);

// Callback for on-the-fly sensor measurement during pulseIn()
// This shit is necessary because brain.c uses blocking while loops.
// When brain blocks, physics doesn't run, sensors don't update, sim freezes.
// With this callback, pulseIn() computes fresh readings = problem solved.
typedef uint32_t (*SensorMeasureCallback)(int echo_pin, void *context);
void hal_register_sensor_callback(SensorMeasureCallback cb, void *context);

// ============================================================================
// Serial Communication - C API (legacy support)
// ============================================================================
// These functions provide a C-compatible interface to the serial system.
// For C++ code, use the Serial object from Serial.hpp instead.

#define SERIAL_BUFFER_SIZE 4096
#define SERIAL_INPUT_BUFFER_SIZE 256

void Serial_begin(long baud);
void Serial_end(void);
void Serial_print(const char *str);
void Serial_println(const char *str);
void Serial_print_int(int val);
void Serial_println_int(int val);
void Serial_print_long(long val);
void Serial_println_long(long val);
void Serial_print_float(float val, int decimals);
void Serial_println_float(float val, int decimals);
int Serial_available(void);
int Serial_read(void);
int Serial_peek(void);
void Serial_write(uint8_t byte);
void Serial_flush(void);

// HAL functions for simulation access to serial output
const char *hal_get_serial_output(void);
void hal_clear_serial_output(void);
void hal_serial_inject_input(const char *str);
bool hal_serial_is_enabled(void);

#ifdef __cplusplus
}

// ============================================================================
// C++ Serial Class Integration
// ============================================================================
// When compiling as C++, include the proper Serial class header.
// The Serial object provides full Arduino-compatible interface.
#include "Serial.hpp"

#else

// ============================================================================
// C Serial Compatibility (struct-based pseudo-object)
// ============================================================================
// For pure C code, provide a struct-based interface that mimics Serial usage.

typedef struct {
  void (*begin)(long);
  void (*end)(void);
  void (*print)(const char *);
  void (*println)(const char *);
  int (*available)(void);
  int (*read)(void);
  int (*peek)(void);
  void (*write)(uint8_t);
  void (*flush)(void);
} SerialClass;

// Macro wrappers for type-generic printing in C11
#define Serial_print_val(val)                                                  \
  _Generic((val),                                                              \
      char *: Serial_print,                                                    \
      const char *: Serial_print,                                              \
      int: Serial_print_int,                                                   \
      long: Serial_print_long,                                                 \
      float: Serial_print_float_default,                                       \
      default: Serial_print)(val)

static inline void Serial_print_float_default(float val) {
  Serial_print_float(val, 2);
}

// Simple struct-like access for Arduino compatibility in C
// Usage: Serial.begin(9600); Serial.println("Hello");
#define Serial                                                                 \
  ((struct {                                                                   \
    void (*begin)(long);                                                       \
    void (*println)(const char *);                                             \
    void (*print)(const char *);                                               \
  }){Serial_begin, Serial_println, Serial_print})

#endif // __cplusplus

#endif // ARDUINO_HAL_H
