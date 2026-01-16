#include "physics.h"
#include "../hal/arduino_hal.h"
#include "config.h"
#include "maze.h"
#include <math.h>
#include <stdlib.h>

// =============================================================================
// API IMPLEMENTATION
// =============================================================================
void physics_init(RobotState *robot, float start_x, float start_y,
                  float start_angle) {
  robot->x = start_x;
  robot->y = start_y;
  robot->angle = start_angle;
  robot->vx = 0.0f;
  robot->vy = 0.0f;
  robot->angular_vel = 0.0f;
  robot->is_stalled = false;
  robot->is_colliding = false;

  // Set default physical properties
  robot->mass_grams = ROBOT_MASS_GRAMS;
  robot->body_width_cm = ROBOT_BODY_WIDTH_CM;
  robot->body_length_cm = ROBOT_BODY_LENGTH_CM;
}

void physics_step(RobotState *robot, Maze *maze, BatteryState *battery,
                  float dt) {
  // Get motor PWM values from virtual pins
  VirtualPin *left_pwm_pin = hal_get_pin(robot->left_motor.pwm_pin);
  VirtualPin *left_dir_pin = hal_get_pin(robot->left_motor.dir_pin);
  VirtualPin *right_pwm_pin = hal_get_pin(robot->right_motor.pwm_pin);
  VirtualPin *right_dir_pin = hal_get_pin(robot->right_motor.dir_pin);

  int left_pwm = left_pwm_pin ? left_pwm_pin->analog_value : 0;
  int left_dir = left_dir_pin ? left_dir_pin->digital_value : HIGH;
  int right_pwm = right_pwm_pin ? right_pwm_pin->analog_value : 0;
  int right_dir = right_dir_pin ? right_dir_pin->digital_value : HIGH;

  // Scale PWM by battery voltage
  int effective_max = battery_get_effective_pwm_max(battery);
  left_pwm = (left_pwm * effective_max) / 255;
  right_pwm = (right_pwm * effective_max) / 255;

  // Update motors
  float voltage = battery_get_voltage(battery);
  motor_update(&robot->left_motor, left_pwm, left_dir, voltage, dt);
  motor_update(&robot->right_motor, right_pwm, right_dir, voltage, dt);

  // Get wheel velocities
  float left_vel = motor_get_wheel_velocity(&robot->left_motor);
  float right_vel = motor_get_wheel_velocity(&robot->right_motor);

  // Differential drive kinematics
  float new_vx, new_vy, new_omega;
  physics_differential_drive(robot, left_vel, right_vel, dt, &new_vx, &new_vy,
                             &new_omega);

  // Apply caster wheel drag
  float speed = sqrtf(new_vx * new_vx + new_vy * new_vy);
  if (speed > 0.01f) {
    float drag_force = robot->caster_friction * speed;
    float drag_x = -new_vx / speed * drag_force;
    float drag_y = -new_vy / speed * drag_force;
    new_vx += drag_x * dt;
    new_vy += drag_y * dt;
  }

  // Apply caster rotation resistance
  if (fabsf(new_omega) > 0.01f) {
    float resist = robot->caster_rotation_resistance;
    if (new_omega > 0) {
      new_omega -= resist * dt;
      if (new_omega < 0)
        new_omega = 0;
    } else {
      new_omega += resist * dt;
      if (new_omega > 0)
        new_omega = 0;
    }
  }

  // Store old position for collision
  float old_x = robot->x;
  float old_y = robot->y;

  // Update velocity and position
  robot->vx = new_vx;
  robot->vy = new_vy;
  robot->angular_vel = new_omega;

  robot->x += robot->vx * dt;
  robot->y += robot->vy * dt;
  robot->angle += robot->angular_vel * dt;

  // Normalize angle to [0, 2*PI)
  while (robot->angle < 0)
    robot->angle += 2.0f * 3.14159265f;
  while (robot->angle >= 2.0f * 3.14159265f)
    robot->angle -= 2.0f * 3.14159265f;

  // Check collision
  float robot_radius =
      fmaxf(robot->body_width_cm, robot->body_length_cm) / 2.0f;
  if (maze_check_collision(maze, robot->x, robot->y, robot_radius)) {
    // Collision! Revert position
    robot->x = old_x;
    robot->y = old_y;
    robot->vx = 0;
    robot->vy = 0;
    robot->is_colliding = true;
  } else {
    robot->is_colliding = false;
  }

  // Check if stalled
  robot->is_stalled = physics_check_stalled(robot);

  // Update battery
  battery_step(battery, dt, left_pwm, right_pwm, robot->is_stalled);
}

float physics_get_speed(RobotState *robot) {
  return sqrtf(robot->vx * robot->vx + robot->vy * robot->vy);
}

bool physics_check_stalled(RobotState *robot) {
  // Stalled if motors are active but velocity is near zero
  VirtualPin *left_pwm_pin = hal_get_pin(robot->left_motor.pwm_pin);
  VirtualPin *right_pwm_pin = hal_get_pin(robot->right_motor.pwm_pin);

  int left_pwm = left_pwm_pin ? left_pwm_pin->analog_value : 0;
  int right_pwm = right_pwm_pin ? right_pwm_pin->analog_value : 0;

  bool motors_active =
      (left_pwm > MOTOR_DEADZONE_PWM) || (right_pwm > MOTOR_DEADZONE_PWM);
  float speed = physics_get_speed(robot);

  return motors_active && (speed < 0.5f) && robot->is_colliding;
}

void physics_resolve_collision(RobotState *robot, Maze *maze) {
  // Simple collision resolution: push robot out of wall
  // This is called if standard revert doesn't work

  float robot_radius =
      fmaxf(robot->body_width_cm, robot->body_length_cm) / 2.0f;

  // Try pushing in 8 directions
  float directions[8][2] = {{1, 0},
                            {-1, 0},
                            {0, 1},
                            {0, -1},
                            {0.707f, 0.707f},
                            {-0.707f, 0.707f},
                            {0.707f, -0.707f},
                            {-0.707f, -0.707f}};

  for (int i = 0; i < 8; i++) {
    float test_x = robot->x + directions[i][0] * 0.5f;
    float test_y = robot->y + directions[i][1] * 0.5f;

    if (!maze_check_collision(maze, test_x, test_y, robot_radius)) {
      robot->x = test_x;
      robot->y = test_y;
      return;
    }
  }
}

void physics_differential_drive(RobotState *robot, float left_vel,
                                float right_vel, float dt, float *out_vx,
                                float *out_vy, float *out_omega) {
  // Differential drive kinematics
  // v = (v_left + v_right) / 2
  // omega = (v_right - v_left) / wheel_base

  float wheel_base = robot->body_width_cm; // Distance between wheels

  float v = (left_vel + right_vel) / 2.0f;
  float omega = (right_vel - left_vel) / wheel_base;

  // Convert robot-frame velocity to world frame
  *out_vx = v * cosf(robot->angle);
  *out_vy = v * sinf(robot->angle);
  *out_omega = omega;
}
