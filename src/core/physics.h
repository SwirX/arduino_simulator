#ifndef PHYSICS_H
#define PHYSICS_H

#include "battery.h"
#include "motors.h"
#include "sensors.h"
#include <stdbool.h>

// Forward declaration
struct Maze;

// =============================================================================
// ROBOT STATE
// =============================================================================
typedef struct RobotState {
  // Position (in cm, world coordinates)
  float x, y;

  // Velocity (cm/s)
  float vx, vy;

  // Heading (radians, 0 = right, increases counter-clockwise)
  float angle;

  // Angular velocity (rad/s)
  float angular_vel;

  // Physical properties
  float mass_grams;
  float body_width_cm;
  float body_length_cm;
  uint8_t color_r, color_g, color_b;

  // Components
  Motor left_motor;
  Motor right_motor;
  UltrasonicSensor front_sensor;
  UltrasonicSensor right_sensor;

  // Caster wheel
  float caster_x_offset_cm;
  float caster_y_offset_cm;
  float caster_friction;
  float caster_rotation_resistance;

  // State flags
  bool is_stalled; // Pushing against wall
  bool is_colliding;
} RobotState;

// =============================================================================
// API
// =============================================================================

// Initialize physics with robot state
void physics_init(RobotState *robot, float start_x, float start_y,
                  float start_angle);

// Step the physics simulation
void physics_step(RobotState *robot, struct Maze *maze, BatteryState *battery,
                  float dt);

// Get linear velocity magnitude
float physics_get_speed(RobotState *robot);

// Check if robot is stalled (velocity ~0 but motors active)
bool physics_check_stalled(RobotState *robot);

// Apply collision response
void physics_resolve_collision(RobotState *robot, struct Maze *maze);

// Differential drive kinematics
void physics_differential_drive(RobotState *robot, float left_vel,
                                float right_vel, float dt, float *out_vx,
                                float *out_vy, float *out_omega);

#endif // PHYSICS_H
