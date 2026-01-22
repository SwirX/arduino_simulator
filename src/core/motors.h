#ifndef MOTORS_H
#define MOTORS_H

#include "../utils/config_loader.h"
#include "config.h"
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
  int pwm_pin;
  int dir_pin;
  int in1_pin;
  int in2_pin;
  MotorDriverType driver_type;
  float efficiency;
  float wheel_radius_cm;
  float x_offset_cm;
  float y_offset_cm;
  float current_rpm;
  float target_rpm;
  float max_rpm;
  int direction;
} Motor;

void motor_init(Motor *motor, const MotorConfig *config);

void motor_update(Motor *motor, int pwm_value, int dir_value, float voltage,
                  float dt);

float motor_get_wheel_velocity(Motor *motor);

int motor_get_direction(Motor *motor);

bool motor_in_deadzone(int pwm_value);

float motor_generate_efficiency(void);

#ifdef __cplusplus
}
#endif

#endif