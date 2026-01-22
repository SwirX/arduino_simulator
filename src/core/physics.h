#ifndef PHYSICS_H
#define PHYSICS_H

#include "battery.h"
#include "motors.h"
#include "sensors.h"
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

struct Maze;

typedef struct {
  float x_offset;
  float y_offset;
  float angle;
} ComponentState;

typedef struct RobotState {
  float x, y;

  float vx, vy;

  float angle;

  float angular_vel;

  float mass_grams;
  float body_width_cm;
  float body_length_cm;
  uint8_t color_r, color_g, color_b;

  Motor left_motor;
  Motor right_motor;
  UltrasonicSensor front_sensor;
  UltrasonicSensor right_sensor;

  float caster_x_offset_cm;
  float caster_y_offset_cm;
  float caster_friction;
  float caster_rotation_resistance;

  ComponentState arduino;
  ComponentState driver;
  ComponentState battery;

  bool is_stalled;
  bool is_colliding;
} RobotState;

void physics_init(RobotState *robot, float start_x, float start_y,
                  float start_angle);

void physics_step(RobotState *robot, struct Maze *maze, BatteryState *battery,
                  float dt);

float physics_get_speed(RobotState *robot);

bool physics_check_stalled(RobotState *robot);

void physics_resolve_collision(RobotState *robot, struct Maze *maze);

void physics_differential_drive(RobotState *robot, float left_vel,
                                float right_vel, float dt, float *out_vx,
                                float *out_vy, float *out_omega);

#ifdef __cplusplus
}
#endif

#endif
