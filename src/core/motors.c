#include "motors.h"
#include "../hal/arduino_hal.h"
#include "config.h"
#include <math.h>
#include <stdlib.h>

// =============================================================================
// INTERNAL STATE
// =============================================================================
// =============================================================================
// API IMPLEMENTATION
// =============================================================================
void motor_init(Motor *motor, int pwm_pin, int dir_pin, float wheel_radius,
                float x_offset, float y_offset, float efficiency) {
  motor->pwm_pin = pwm_pin;
  motor->dir_pin = dir_pin;
  motor->wheel_radius_cm = wheel_radius;
  motor->x_offset_cm = x_offset;
  motor->y_offset_cm = y_offset;
  motor->efficiency = efficiency;
  motor->current_rpm = 0.0f;
  motor->target_rpm = 0.0f;
  motor->direction = 1;
}

void motor_update(Motor *motor, int pwm_value, int dir_value, float voltage,
                  float dt) {
  // Store direction
  motor->direction = (dir_value == HIGH) ? 1 : -1;

  // Check deadzone
  if (motor_in_deadzone(pwm_value)) {
    // Apply friction to slow down
    motor->target_rpm = 0.0f;
    motor->current_rpm *= 0.9f; // Friction decay
    if (fabsf(motor->current_rpm) < 1.0f) {
      motor->current_rpm = 0.0f;
    }
    return;
  }

  // Calculate target RPM from PWM
  // Scale by voltage ratio
  float voltage_ratio = voltage / MOTOR_VOLTAGE_NOMINAL;
  if (voltage_ratio > 1.2f)
    voltage_ratio = 1.2f;
  if (voltage_ratio < 0.5f)
    voltage_ratio = 0.5f;

  // PWM maps to RPM: 0-255 -> 0-MAX_RPM
  float pwm_ratio = (float)(pwm_value - MOTOR_DEADZONE_PWM) /
                    (float)(MOTOR_MAX_PWM - MOTOR_DEADZONE_PWM);
  if (pwm_ratio < 0.0f)
    pwm_ratio = 0.0f;

  motor->target_rpm =
      MOTOR_MAX_RPM * pwm_ratio * voltage_ratio * motor->efficiency;

  // Smooth acceleration towards target (motor inertia)
  float rpm_diff = motor->target_rpm - motor->current_rpm;
  float accel_rate = 500.0f; // RPM/s acceleration
  float max_change = accel_rate * dt;

  if (fabsf(rpm_diff) < max_change) {
    motor->current_rpm = motor->target_rpm;
  } else if (rpm_diff > 0) {
    motor->current_rpm += max_change;
  } else {
    motor->current_rpm -= max_change;
  }
}

float motor_get_wheel_velocity(Motor *motor) {
  // Convert RPM to linear velocity (cm/s)
  // v = omega * r = (rpm * 2 * pi / 60) * radius
  float omega_rad_s = motor->current_rpm * 2.0f * 3.14159265f / 60.0f;
  float velocity = omega_rad_s * motor->wheel_radius_cm;

  // Apply direction
  return velocity * motor->direction;
}

int motor_get_direction(Motor *motor) { return motor->direction; }

bool motor_in_deadzone(int pwm_value) { return pwm_value < MOTOR_DEADZONE_PWM; }

float motor_generate_efficiency(void) {
  // Generate random efficiency between MOTOR_IMBALANCE_MIN and
  // MOTOR_IMBALANCE_MAX
  float range = MOTOR_IMBALANCE_MAX - MOTOR_IMBALANCE_MIN;
  float random_val = (float)rand() / (float)RAND_MAX;
  return MOTOR_IMBALANCE_MIN + (random_val * range);
}
