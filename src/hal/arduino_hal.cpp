/**
 * arduino_hal.cpp - The Fake Arduino Layer
 *
 * C++ implementation providing:
 * - Virtual pins: Because actual electricity is hard to simulate
 * - Time travel: Blocking support without actually blocking the thread
 * - Serial: Talking to the void
 * - C wrappers: Because brain.c is written in C and hates objects
 *
 * CRITICAL FIX: Added sensor callback so pulseIn() computes fresh readings.
 * Without this, brain.c's blocking while loops freeze the sim because
 * the physics loop never runs to update sensors. Now we update sensors
 * on-the-fly during pulseIn() calls - just like real fucking hardware.
 */

#include "arduino_hal.h"
#include "../core/config.h"
#include "Serial.hpp"
#include <cstring>

// ============================================================================
// Virtual Pin State Management (The Matrix)
// ============================================================================

static VirtualPin pins[PIN_COUNT];
static uint64_t sim_time_us = 0;
static bool brain_blocked = false;
static uint32_t block_remaining_us = 0;

static uint32_t pending_echo_duration[PIN_COUNT];
static bool echo_ready[PIN_COUNT];

// Callback to get fresh sensor readings during pulseIn
// This is the magic that makes brain.c's blocking while loops work
static SensorMeasureCallback sensor_measure_cb = nullptr;
static void *sensor_cb_context = nullptr;

extern "C" {

void hal_init(void) {
  std::memset(pins, 0, sizeof(pins));
  std::memset(pending_echo_duration, 0, sizeof(pending_echo_duration));
  std::memset(echo_ready, 0, sizeof(echo_ready));

  sim_time_us = 0;
  brain_blocked = false;
  block_remaining_us = 0;

  for (int i = 0; i < PIN_COUNT; i++) {
    pins[i].mode = INPUT;
    pins[i].digital_value = LOW;
    pins[i].analog_value = 0;
    pins[i].component_type = COMPONENT_NONE;
    pins[i].component_index = -1;
    pins[i].was_triggered = false;
  }

  // Reset Serial state
  Serial.end();
}

// ============================================================================
// Digital I/O (Clicky things)
// ============================================================================

void pinMode(int pin, int mode) {
  if (pin < 0 || pin >= PIN_COUNT)
    return;
  pins[pin].mode = mode;
}

void digitalWrite(int pin, int value) {
  if (pin < 0 || pin >= PIN_COUNT)
    return;

  int new_val = (value != 0) ? HIGH : LOW;
  if (new_val == HIGH && pins[pin].digital_value == LOW) {
    pins[pin].was_triggered = true;
  }
  pins[pin].digital_value = new_val;
}

int digitalRead(int pin) {
  if (pin < 0 || pin >= PIN_COUNT)
    return LOW;
  return pins[pin].digital_value;
}

void analogWrite(int pin, int value) {
  if (pin < 0 || pin >= PIN_COUNT)
    return;

  if (value < 0)
    value = 0;
  if (value > 255)
    value = 255;

  pins[pin].analog_value = value;
}

// ============================================================================
// Time Functions (Tick tock)
// ============================================================================

unsigned long millis(void) {
  return static_cast<unsigned long>(sim_time_us / 1000);
}

unsigned long micros(void) { return static_cast<unsigned long>(sim_time_us); }

void delay(unsigned long ms) {
  brain_blocked = true;
  block_remaining_us = ms * 1000;
}

void delayMicroseconds(unsigned long us) {
  brain_blocked = true;
  block_remaining_us = us;
}

// ============================================================================
// Pulse Input (Wait for the ping)
// ============================================================================

unsigned long pulseIn(int pin, int state, unsigned long timeout) {
  return pulseInLong(pin, state, timeout);
}

unsigned long pulseInLong(int pin, int state, unsigned long timeout) {
  (void)state; // Unused in simulation

  if (pin < 0 || pin >= PIN_COUNT)
    return 0;

  // CRITICAL: If we have a sensor callback, get FRESH readings
  // This is what makes brain.c's blocking while loops work.
  // Without this, sensors only update in physics loop, which never runs
  // during brain execution = infinite loop = frozen sim = rage quit
  if (sensor_measure_cb != nullptr) {
    uint32_t fresh_duration = sensor_measure_cb(pin, sensor_cb_context);
    if (fresh_duration > 0) {
      pending_echo_duration[pin] = fresh_duration;
      echo_ready[pin] = true;
    }
  }

  uint32_t duration = pending_echo_duration[pin];

  if (duration > timeout) {
    duration = 0;
  }

  // Block for the duration of the pulse (simulate waiting for echo)
  // Advances sim time so motors actually move during sensor wait
  brain_blocked = true;
  block_remaining_us = duration > 0 ? duration : 1;

  return duration;
}

// ============================================================================
// HAL Control (Behind the curtain)
// ============================================================================

void hal_update_time(float dt_seconds) {
  sim_time_us += static_cast<uint64_t>(dt_seconds * 1000000.0f);
}

VirtualPin *hal_get_pin(int pin) {
  if (pin < 0 || pin >= PIN_COUNT)
    return nullptr;
  return &pins[pin];
}

void hal_map_pin(int pin, ComponentType type, int component_index) {
  if (pin < 0 || pin >= PIN_COUNT)
    return;
  pins[pin].component_type = type;
  pins[pin].component_index = component_index;
}

bool hal_is_brain_blocked(void) { return brain_blocked; }

uint32_t hal_get_block_time_us(void) { return block_remaining_us; }

void hal_advance_block_time(float dt_seconds) {
  if (!brain_blocked)
    return;

  uint32_t dt_us = static_cast<uint32_t>(dt_seconds * 1000000.0f);

  if (dt_us >= block_remaining_us) {
    block_remaining_us = 0;
    brain_blocked = false;
  } else {
    block_remaining_us -= dt_us;
  }
}

void hal_register_sensor_callback(SensorMeasureCallback cb, void *context) {
  sensor_measure_cb = cb;
  sensor_cb_context = context;
}

void hal_set_sensor_echo(int echo_pin, uint32_t duration_us) {
  if (echo_pin < 0 || echo_pin >= PIN_COUNT)
    return;
  pending_echo_duration[echo_pin] = duration_us;
  echo_ready[echo_pin] = true;
  pins[echo_pin].digital_value = HIGH;
}

// ============================================================================
// Serial Comms (Screaming into the void)
// ============================================================================
// These wrappers let C code use the fancy C++ Serial object. Don't ask.

void Serial_begin(long baud) { Serial.begin(baud); }

void Serial_end(void) { Serial.end(); }

void Serial_print(const char *str) { Serial.print(str); }

void Serial_println(const char *str) { Serial.println(str); }

void Serial_print_int(int val) { Serial.print(val); }

void Serial_println_int(int val) { Serial.println(val); }

void Serial_print_long(long val) { Serial.print(val); }

void Serial_println_long(long val) { Serial.println(val); }

void Serial_print_float(float val, int decimals) {
  Serial.print(static_cast<double>(val), decimals);
}

void Serial_println_float(float val, int decimals) {
  Serial.println(static_cast<double>(val), decimals);
}

int Serial_available(void) { return Serial.available(); }

int Serial_read(void) { return Serial.read(); }

int Serial_peek(void) { return Serial.peek(); }

void Serial_write(uint8_t byte) { Serial.write(byte); }

void Serial_flush(void) { Serial.flush(); }

// ============================================================================
// HAL Serial Access Functions
// ============================================================================

const char *hal_get_serial_output(void) { return Serial.getOutput(); }

void hal_clear_serial_output(void) { Serial.clearOutput(); }

void hal_serial_inject_input(const char *str) { Serial.injectInput(str); }

bool hal_serial_is_enabled(void) { return Serial.isEnabled(); }

} // extern "C"
