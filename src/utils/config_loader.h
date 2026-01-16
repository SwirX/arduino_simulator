#ifndef CONFIG_LOADER_H
#define CONFIG_LOADER_H

#include <stdbool.h>

// =============================================================================
// CONFIG STRUCTS
// =============================================================================
typedef struct {
  float x_offset_cm;
  float y_offset_cm;
  float radius_cm;
  int pwm_pin;
  int dir_pin;
  float efficiency;
} MotorConfig;

typedef struct {
  float x_offset_cm;
  float y_offset_cm;
  float angle_deg;
  int trig_pin;
  int echo_pin;
} SensorConfig;

typedef struct {
  float x_offset_cm;
  float y_offset_cm;
  float friction;
} CasterConfig;

typedef struct {
  float mass_grams;
  float body_width_cm;
  float body_length_cm;
  int color_r, color_g, color_b;

  MotorConfig left_motor;
  MotorConfig right_motor;

  SensorConfig front_sensor;
  SensorConfig right_sensor;

  CasterConfig caster;
} RobotConfig;

// =============================================================================
// API
// =============================================================================

// Load robot config from JSON file (returns true on success)
bool config_load_robot(const char *path, RobotConfig *out_config);

// Save robot config to JSON file
bool config_save_robot(const char *path, const RobotConfig *config);

// Get default configuration
void config_get_default_robot(RobotConfig *out_config);

#endif // CONFIG_LOADER_H
