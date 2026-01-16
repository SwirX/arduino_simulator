#include "arduino_hal.h"
#include "config.h"
#include <string.h>

// =============================================================================
// INTERNAL STATE
// =============================================================================
static VirtualPin pins[PIN_COUNT];
static uint64_t sim_time_us = 0; // Simulation time in microseconds
static bool brain_blocked = false;
static uint32_t block_remaining_us = 0;

// Pending pulseIn results
static uint32_t pending_echo_duration[PIN_COUNT];
static bool echo_ready[PIN_COUNT];

// =============================================================================
// INITIALIZATION
// =============================================================================
void hal_init(void) {
  memset(pins, 0, sizeof(pins));
  memset(pending_echo_duration, 0, sizeof(pending_echo_duration));
  memset(echo_ready, 0, sizeof(echo_ready));

  sim_time_us = 0;
  brain_blocked = false;
  block_remaining_us = 0;

  // Set all pins to INPUT by default
  for (int i = 0; i < PIN_COUNT; i++) {
    pins[i].mode = INPUT;
    pins[i].digital_value = LOW;
    pins[i].analog_value = 0;
    pins[i].component_type = COMPONENT_NONE;
    pins[i].component_index = -1;
    pins[i].was_triggered = false;
  }
}

// =============================================================================
// PIN CONFIGURATION
// =============================================================================
void pinMode(int pin, int mode) {
  if (pin < 0 || pin >= PIN_COUNT)
    return;
  pins[pin].mode = mode;
}

// =============================================================================
// DIGITAL I/O
// =============================================================================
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

// =============================================================================
// ANALOG/PWM OUTPUT
// =============================================================================
void analogWrite(int pin, int value) {
  if (pin < 0 || pin >= PIN_COUNT)
    return;

  // Clamp to 0-255
  if (value < 0)
    value = 0;
  if (value > 255)
    value = 255;

  pins[pin].analog_value = value;
}

// =============================================================================
// TIMING FUNCTIONS
// =============================================================================
unsigned long millis(void) { return (unsigned long)(sim_time_us / 1000); }

unsigned long micros(void) { return (unsigned long)(sim_time_us); }

void delay(unsigned long ms) {
  // In simulation, we just block the brain loop
  brain_blocked = true;
  block_remaining_us = ms * 1000;
}

void delayMicroseconds(unsigned long us) {
  brain_blocked = true;
  block_remaining_us = us;
}

// =============================================================================
// PULSE INPUT (ULTRASONIC SENSOR)
// =============================================================================
unsigned long pulseIn(int pin, int state) {
  return pulseInLong(pin, state, 1000000); // 1 second timeout
}

unsigned long pulseInLong(int pin, int state, unsigned long timeout) {
  if (pin < 0 || pin >= PIN_COUNT)
    return 0;

  // For HC-SR04: We need to wait for the echo
  // The sensor simulation will have set the echo duration

  if (!echo_ready[pin]) {
    // No echo ready yet - this shouldn't happen if trigger was sent
    return 0;
  }

  uint32_t duration = pending_echo_duration[pin];

  // Check timeout
  if (duration > timeout) {
    duration = 0;
  }

  // Block the brain for the duration of the echo
  brain_blocked = true;
  block_remaining_us = duration;

  // Clear the echo
  echo_ready[pin] = false;
  pending_echo_duration[pin] = 0;

  return duration;
}

// =============================================================================
// SIMULATOR INTERNAL FUNCTIONS
// =============================================================================
void hal_update_time(float dt_seconds) {
  sim_time_us += (uint64_t)(dt_seconds * 1000000.0f);
}

VirtualPin *hal_get_pin(int pin) {
  if (pin < 0 || pin >= PIN_COUNT)
    return NULL;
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

  uint32_t dt_us = (uint32_t)(dt_seconds * 1000000.0f);

  if (dt_us >= block_remaining_us) {
    block_remaining_us = 0;
    brain_blocked = false;
  } else {
    block_remaining_us -= dt_us;
  }
}

void hal_set_sensor_echo(int echo_pin, uint32_t duration_us) {
  if (echo_pin < 0 || echo_pin >= PIN_COUNT)
    return;
  pending_echo_duration[echo_pin] = duration_us;
  echo_ready[echo_pin] = true;
  pins[echo_pin].digital_value = HIGH;
}
