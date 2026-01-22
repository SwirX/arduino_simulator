#ifndef CONFIG_LOADER_H
#define CONFIG_LOADER_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum { DRIVER_DEFAULT_2PIN = 0, DRIVER_L298N = 1 } MotorDriverType;

typedef struct {
  float x_offset_cm;
  float y_offset_cm;
  float radius_cm;
  int pwm_pin;
  int dir_pin;
  int in1_pin;
  int in2_pin;
  MotorDriverType driver_type;
  float efficiency;
  float max_rpm;
} MotorConfig;

typedef struct {
  float x_offset_cm;
  float y_offset_cm;
  float angle_deg;
  float max_range_cm;
  int trig_pin;
  int echo_pin;
} SensorConfig;

typedef struct {
  float x_offset_cm;
  float y_offset_cm;
  float radius_cm;
  float friction;
} CasterConfig;

typedef struct {
  float x_offset_cm;
  float y_offset_cm;
  float angle_deg;
} ComponentConfig;

typedef struct {
  char type[32];
  float x_offset_cm;
  float y_offset_cm;
  float angle_deg;
  double voltage;
  double capacity_mah;
} BatteryConfig;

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

  ComponentConfig arduino;
  ComponentConfig driver;

  // Basic support for one battery in config struct, though JSON can have array
  BatteryConfig battery;
} RobotConfig;

bool config_load_robot(const char *path, RobotConfig *out_config);

bool config_save_robot(const char *path, const RobotConfig *config);

void config_get_default_robot(RobotConfig *out_config);

#ifdef __cplusplus
}
#endif

#endif
