/**
 * sensors.c - Ultrasonic sensor simulation
 *
 * Simulates HC-SR04 because buying real ones means waiting 3 weeks from
 * AliExpress. Does raycast voodoo to pretend we're bouncing sound waves off
 * walls.
 *
 * IMPORTANT: y_offset follows standard math coords:
 *   - Positive Y = LEFT of robot (counter-clockwise)
 *   - Negative Y = RIGHT of robot (clockwise)
 * If you fuck this up, your "right" sensor will be on the left and you'll
 * spend 3 hours debugging like I did. You're welcome.
 */

#include "sensors.h"
#include "config.h"
#include "maze.h"
#include "physics.h"
#include <math.h>
#include <stdlib.h>

// Noise makes it realistic. Disable if you want perfect sim (boring)
#define noise_enable 1

void sensor_init(UltrasonicSensor *sensor, float x_offset, float y_offset,
                 float angle_deg, int trig_pin, int echo_pin) {
  sensor->x_offset_cm = x_offset;
  sensor->y_offset_cm = y_offset;
  sensor->angle_deg = angle_deg;
  sensor->trig_pin = trig_pin;
  sensor->echo_pin = echo_pin;
  sensor->last_distance_cm = 0.0f;
  sensor->raw_distance_cm = 0.0f;
  sensor->measuring = false;
  sensor->measure_start_us = 0;
}

void sensor_trigger(UltrasonicSensor *sensor) { sensor->measuring = true; }

float sensor_measure_distance(UltrasonicSensor *sensor, RobotState *robot,
                              Maze *maze, SensorVisualization *viz) {

  float cos_angle = cosf(robot->angle);
  float sin_angle = sinf(robot->angle);

  float sensor_world_x = robot->x + (sensor->x_offset_cm * cos_angle -
                                     sensor->y_offset_cm * sin_angle);
  float sensor_world_y = robot->y + (sensor->x_offset_cm * sin_angle +
                                     sensor->y_offset_cm * cos_angle);

  float sensor_angle =
      robot->angle + (sensor->angle_deg * 3.14159265f / 180.0f);

  float min_distance = SENSOR_MAX_RANGE_CM;
  float total_distance = 0.0f;
  int valid_rays = 0;

  if (viz) {
    viz->ray_count = 0;
  }

  float cone_half_angle = SENSOR_CONE_ANGLE_DEG * 3.14159265f / 180.0f;
  float angle_step = (2.0f * cone_half_angle) / (float)(SENSOR_CONE_RAYS - 1);

  for (int i = 0; i < SENSOR_CONE_RAYS; i++) {
    float ray_angle = sensor_angle - cone_half_angle + (angle_step * i);

    float hit_x, hit_y;
    float normal_x, normal_y;
    float distance =
        maze_raycast(maze, sensor_world_x, sensor_world_y, ray_angle,
                     SENSOR_MAX_RANGE_CM, &hit_x, &hit_y, &normal_x, &normal_y);

    float ray_dx = cosf(ray_angle);
    float ray_dy = sinf(ray_angle);
    float dot = fabsf(ray_dx * normal_x + ray_dy * normal_y);
    float angle_of_incidence = acosf(dot) * 180.0f / 3.14159265f;

    if (viz && viz->ray_count < MAX_RAYS) {
      SensorRay *ray = &viz->rays[viz->ray_count];
      ray->start_x = sensor_world_x;
      ray->start_y = sensor_world_y;

      if (distance < SENSOR_MAX_RANGE_CM) {
        ray->end_x = hit_x;
        ray->end_y = hit_y;
        ray->hit_x = hit_x;
        ray->hit_y = hit_y;
        ray->did_hit = true;
      } else {
        ray->end_x = sensor_world_x + cosf(ray_angle) * SENSOR_MAX_RANGE_CM;
        ray->end_y = sensor_world_y + sinf(ray_angle) * SENSOR_MAX_RANGE_CM;
        ray->did_hit = false;
      }
      ray->angle_of_incidence = angle_of_incidence;
      viz->ray_count++;
    }

    if (!sensor_is_oblique_hit(angle_of_incidence)) {
      if (distance < min_distance) {
        min_distance = distance;
      }
      total_distance += distance;
      valid_rays++;
    }
  }

  if (valid_rays == 0) {
    sensor->raw_distance_cm = SENSOR_MAX_RANGE_CM;
    sensor->last_distance_cm = 0.0f;
    sensor->measuring = false;
    return 0.0f;
  }

  sensor->raw_distance_cm = min_distance;

  float noisy_distance =
      noise_enable == 1 ? sensor_add_noise(min_distance) : min_distance;

  if (noisy_distance < SENSOR_MIN_RANGE_CM) {
    noisy_distance = SENSOR_MIN_RANGE_CM;
  }
  if (noisy_distance > SENSOR_MAX_RANGE_CM) {
    noisy_distance = 0.0f;
  }

  sensor->last_distance_cm = noisy_distance;
  sensor->measuring = false;

  return noisy_distance;
}

uint32_t sensor_distance_to_echo_us(float distance_cm) {

  return (uint32_t)(distance_cm * 2.0f / 0.0343f);
}

float sensor_echo_to_distance_cm(uint32_t echo_us) {

  return (float)echo_us * 0.0343f / 2.0f;
}

float sensor_add_noise(float distance_cm) {

  float noise = ((float)rand() / (float)RAND_MAX) * 2.0f - 1.0f;
  return distance_cm + noise;
}

bool sensor_is_oblique_hit(float angle_of_incidence) {
  return angle_of_incidence > SENSOR_OBLIQUE_THRESHOLD_DEG;
}
