#ifndef SENSORS_H
#define SENSORS_H

#include "config.h"
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct Maze;
struct RobotState;

typedef struct {
  float x_offset_cm;
  float y_offset_cm;
  float angle_deg;
  int trig_pin;
  int echo_pin;
  float last_distance_cm;
  float raw_distance_cm;
  bool measuring;
  uint32_t measure_start_us;
} UltrasonicSensor;

typedef struct {
  float start_x, start_y;
  float end_x, end_y;
  float hit_x, hit_y;
  bool did_hit;
  float angle_of_incidence;
} SensorRay;

#define MAX_RAYS SENSOR_CONE_RAYS

typedef struct {
  SensorRay rays[MAX_RAYS];
  int ray_count;
} SensorVisualization;

void sensor_init(UltrasonicSensor *sensor, float x_offset, float y_offset,
                 float angle_deg, int trig_pin, int echo_pin);

void sensor_trigger(UltrasonicSensor *sensor);

float sensor_measure_distance(UltrasonicSensor *sensor,
                              struct RobotState *robot, struct Maze *maze,
                              SensorVisualization *viz);

uint32_t sensor_distance_to_echo_us(float distance_cm);

float sensor_echo_to_distance_cm(uint32_t echo_us);

float sensor_add_noise(float distance_cm);

bool sensor_is_oblique_hit(float angle_of_incidence);

#ifdef __cplusplus
}
#endif

#endif
