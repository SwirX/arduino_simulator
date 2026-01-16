#ifndef MOTORS_H
#define MOTORS_H

#include <stdbool.h>

// =============================================================================
// MOTOR STATE
// =============================================================================
typedef struct {
  int pwm_pin;
  int dir_pin;
  float efficiency; // 0.95-1.05 for imbalance simulation
  float wheel_radius_cm;
  float x_offset_cm; // Position from robot center
  float y_offset_cm;
  float current_rpm; // Actual RPM (affected by load, voltage)
  float target_rpm;  // Desired RPM from PWM
  int direction;     // 1 = forward, -1 = backward
} Motor;

// =============================================================================
// API
// =============================================================================

// Initialize motor with parameters from config
void motor_init(Motor *motor, int pwm_pin, int dir_pin, float wheel_radius,
                float x_offset, float y_offset, float efficiency);

// Update motor state based on PWM value and battery voltage
// Returns the wheel's linear velocity in cm/s
void motor_update(Motor *motor, int pwm_value, int dir_value, float voltage,
                  float dt);

// Get current wheel velocity (considering deadzone and efficiency)
float motor_get_wheel_velocity(Motor *motor);

// Get current direction (1 = forward, -1 = backward)
int motor_get_direction(Motor *motor);

// Check if motor is in deadzone
bool motor_in_deadzone(int pwm_value);

// Generate random efficiency for motor imbalance
float motor_generate_efficiency(void);

#endif // MOTORS_H
