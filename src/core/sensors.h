#ifndef SENSORS_H
#define SENSORS_H

#include "config.h"
#include <stdbool.h>
#include <stdint.h>

// Forward declaration
struct Maze;
struct RobotState;

// =============================================================================
// ULTRASONIC SENSOR STATE (HC-SR04)
// =============================================================================
typedef struct {
  float x_offset_cm; // Position relative to robot center
  float y_offset_cm;
  float angle_deg; // Angle relative to robot heading
  int trig_pin;
  int echo_pin;
  float last_distance_cm; // Last measured distance
  float raw_distance_cm;  // Distance without noise (for visualization)
  bool measuring;         // Currently in measurement cycle
  uint32_t measure_start_us;
} UltrasonicSensor;

// =============================================================================
// RAY VISUALIZATION DATA
// =============================================================================
typedef struct {
  float start_x, start_y; // World coordinates
  float end_x, end_y;
  float hit_x, hit_y; // Where ray hit wall (if any)
  bool did_hit;
  float angle_of_incidence; // For cone effect simulation
} SensorRay;

#define MAX_RAYS SENSOR_CONE_RAYS

typedef struct {
  SensorRay rays[MAX_RAYS];
  int ray_count;
} SensorVisualization;

// =============================================================================
// API
// =============================================================================

// Initialize sensor with parameters from config
void sensor_init(UltrasonicSensor *sensor, float x_offset, float y_offset,
                 float angle_deg, int trig_pin, int echo_pin);

// Trigger a measurement (called when brain writes HIGH to trig pin)
void sensor_trigger(UltrasonicSensor *sensor);

// Perform raycasting and get distance
// Returns distance in cm, or 0 if no echo (max range exceeded)
float sensor_measure_distance(UltrasonicSensor *sensor,
                              struct RobotState *robot, struct Maze *maze,
                              SensorVisualization *viz);

// Convert distance to echo duration in microseconds
uint32_t sensor_distance_to_echo_us(float distance_cm);

// Convert echo duration to distance in cm
float sensor_echo_to_distance_cm(uint32_t echo_us);

// Add noise to a distance reading
float sensor_add_noise(float distance_cm);

// Check if angle of incidence causes unreliable reading
bool sensor_is_oblique_hit(float angle_of_incidence);

#endif // SENSORS_H
