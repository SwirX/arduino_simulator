/**
 * motors.cpp - Spinny things go brrr
 *
 * C++ implementation providing:
 * - Inertia: Because physics says you can't go 0-100 instantly
 * - Heat: If you run them too hard, they get sad
 * - C interface: For compatibility with the old C code
 */

#include "motors.h"
#include "../hal/arduino_hal.h"
#include "config.h"

#include <cmath>
#include <cstdlib>

// ============================================================================
// Internal state for things we don't want to expose to C
// ============================================================================
struct MotorInertiaState {
  float angular_momentum; // Fancy word for "it wants to keep spinning"
  float thermal_factor;   // 1.0 = happy, 0.9 = toasty
  float load_torque;      // Stuff resisting the spin

  void reset() {
    angular_momentum = 0;
    thermal_factor = 1.0f;
    load_torque = 0;
  }
};

static MotorInertiaState g_left_motor_state;
static MotorInertiaState g_right_motor_state;

// ============================================================================
// C Interface Implementation
// ============================================================================

extern "C" {

void motor_init(Motor *motor, const MotorConfig *config) {
  motor->pwm_pin = config->pwm_pin;
  motor->dir_pin = config->dir_pin;
  motor->in1_pin = config->in1_pin;
  motor->in2_pin = config->in2_pin;
  motor->driver_type = config->driver_type;
  motor->wheel_radius_cm = config->radius_cm;
  motor->x_offset_cm = config->x_offset_cm;
  motor->y_offset_cm = config->y_offset_cm;
  motor->efficiency = config->efficiency;
  motor->max_rpm = config->max_rpm;
  motor->current_rpm = 0.0f;
  motor->target_rpm = 0.0f;
  motor->direction = 1;

  // Reset enhanced state
  g_left_motor_state.reset();
  g_right_motor_state.reset();
}

void motor_update(Motor *motor, int pwm_value, int dir_value, float voltage,
                  float dt) {
  // HIGH from L298N (IN1=HIGH, IN2=LOW) = forward = +1
  // LOW from L298N (IN1=LOW, IN2=HIGH) = backward = -1
  // Don't overthink this shit, it's just +1 or -1
  motor->direction = (dir_value == HIGH) ? 1 : -1;

  // Get the appropriate inertia state
  // This is a simplified approach - in practice you'd identify by pointer
  MotorInertiaState *inertia = &g_left_motor_state;

  if (motor_in_deadzone(pwm_value)) {
    motor->target_rpm = 0.0f;

    // Coast down with inertia - exponential decay
    // Inertia makes motor spin down gradually
    float decay_rate = 0.85f; // Higher = more inertia, slower coast-down
    motor->current_rpm *= decay_rate;

    // Momentum-based spin-down
    inertia->angular_momentum *= decay_rate;

    if (std::abs(motor->current_rpm) < 1.0f) {
      motor->current_rpm = 0.0f;
      inertia->angular_momentum = 0;
    }
    return;
  }

  // Voltage affects maximum achievable RPM
  float voltage_ratio = voltage / MOTOR_VOLTAGE_NOMINAL;
  if (voltage_ratio > 1.2f)
    voltage_ratio = 1.2f;
  if (voltage_ratio < 0.5f)
    voltage_ratio = 0.5f;

  // PWM ratio determines target speed
  float pwm_ratio = (float)(pwm_value - MOTOR_DEADZONE_PWM) /
                    (float)(MOTOR_MAX_PWM - MOTOR_DEADZONE_PWM);
  if (pwm_ratio < 0.0f)
    pwm_ratio = 0.0f;
  if (pwm_ratio > 1.0f)
    pwm_ratio = 1.0f;

  // Target RPM based on PWM, voltage, and efficiency
  motor->target_rpm = motor->max_rpm * pwm_ratio * voltage_ratio *
                      motor->efficiency * inertia->thermal_factor;

  // ========================================================================
  // Inertia-based acceleration model (Science rules)
  // ========================================================================
  // Torque = Inertia * angular_acceleration
  // Basically heavy things are hard to move

  float rpm_diff = motor->target_rpm - motor->current_rpm;

  // How fast can we physically change speed?
  float base_accel_rate = 800.0f; // Magic number, feels right

  // More voltage = more torque = more zoom
  float torque_available = voltage_ratio * pwm_ratio;

  // Acceleration is limited by torque
  float accel_rate = base_accel_rate * torque_available;

  // Decelerating is harder than accelerating because science (back-EMF and
  // mechanical friction)
  if (rpm_diff < 0) {
    accel_rate *= 0.7f; // Brake fade or something
  }

  // Cap the change so we don't teleport
  float max_change = accel_rate * dt;

  if (std::abs(rpm_diff) < max_change) {
    motor->current_rpm = motor->target_rpm;
  } else if (rpm_diff > 0) {
    motor->current_rpm += max_change;
  } else {
    motor->current_rpm -= max_change;
  }

  // Update momentum tracking
  // Angular momentum proportional to RPM (simplified)
  inertia->angular_momentum = motor->current_rpm * 0.001f;

  // Simulate thermal effects (motor heats up at high load)
  float load = std::abs(pwm_ratio);
  if (load > 0.8f) {
    // High load causes slight efficiency loss
    inertia->thermal_factor -= 0.001f * dt;
    if (inertia->thermal_factor < 0.92f) {
      inertia->thermal_factor = 0.92f;
    }
  } else {
    // Motor cools down at lower loads
    inertia->thermal_factor += 0.005f * dt;
    if (inertia->thermal_factor > 1.0f) {
      inertia->thermal_factor = 1.0f;
    }
  }
}

float motor_get_wheel_velocity(Motor *motor) {
  float omega_rad_s = motor->current_rpm * 2.0f * 3.14159265f / 60.0f;
  float velocity = omega_rad_s * motor->wheel_radius_cm;

  return velocity * motor->direction;
}

int motor_get_direction(Motor *motor) { return motor->direction; }

bool motor_in_deadzone(int pwm_value) { return pwm_value < MOTOR_DEADZONE_PWM; }

float motor_generate_efficiency(void) {
  float range = MOTOR_IMBALANCE_MAX - MOTOR_IMBALANCE_MIN;
  float random_val = (float)rand() / (float)RAND_MAX;
  return MOTOR_IMBALANCE_MIN + (random_val * range);
}

} // extern "C"
