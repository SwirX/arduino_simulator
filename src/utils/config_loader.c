#include "config_loader.h"
#include "../core/config.h"
#include "json_utils.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void config_get_default_robot(RobotConfig *c) {
  if (!c)
    return;

  c->mass_grams = ROBOT_MASS_GRAMS;
  c->body_width_cm = ROBOT_BODY_WIDTH_CM;
  c->body_length_cm = ROBOT_BODY_LENGTH_CM;
  c->color_r = 200;
  c->color_g = 200;
  c->color_b = 210;

  c->left_motor.x_offset_cm = -WHEEL_BASE_CM / 2.0f;
  c->left_motor.y_offset_cm = 0.0f;
  c->left_motor.radius_cm = WHEEL_RADIUS_CM;
  c->left_motor.pwm_pin = DEFAULT_LEFT_MOTOR_PWM;
  c->left_motor.dir_pin = DEFAULT_LEFT_MOTOR_DIR;
  c->left_motor.driver_type = DRIVER_DEFAULT_2PIN;
  c->left_motor.efficiency = 1.0f;

  c->right_motor.x_offset_cm = WHEEL_BASE_CM / 2.0f;
  c->right_motor.y_offset_cm = 0.0f;
  c->right_motor.radius_cm = WHEEL_RADIUS_CM;
  c->right_motor.pwm_pin = DEFAULT_RIGHT_MOTOR_PWM;
  c->right_motor.dir_pin = DEFAULT_RIGHT_MOTOR_DIR;
  c->right_motor.driver_type = DRIVER_DEFAULT_2PIN;
  c->right_motor.efficiency = 1.0f;

  c->front_sensor.x_offset_cm = 0.0f;
  c->front_sensor.y_offset_cm = 5.5f;
  c->front_sensor.angle_deg = 0.0f;
  c->front_sensor.trig_pin = DEFAULT_FRONT_TRIG;
  c->front_sensor.echo_pin = DEFAULT_FRONT_ECHO;

  c->right_sensor.x_offset_cm = 4.5f;
  c->right_sensor.y_offset_cm = 3.0f;
  c->right_sensor.angle_deg = 90.0f;
  c->right_sensor.trig_pin = DEFAULT_RIGHT_TRIG;
  c->right_sensor.echo_pin = DEFAULT_RIGHT_ECHO;

  c->caster.x_offset_cm = 0.0f;
  c->caster.y_offset_cm = -5.0f;
  c->caster.x_offset_cm = -8.0f;
  c->caster.y_offset_cm = 0.0f;
  c->caster.radius_cm = 2.0f;
  c->caster.friction = CASTER_DRAG;
}

static void load_motor(JsonNode *node, MotorConfig *m,
                       MotorDriverType driver_type) {
  if (!node)
    return;
  m->x_offset_cm =
      json_get_number(json_get_member(node, "x_offset"), m->x_offset_cm);
  m->y_offset_cm =
      json_get_number(json_get_member(node, "y_offset"), m->y_offset_cm);

  m->max_rpm = json_get_number(json_get_member(node, "max_rpm"), 180.0f);
  m->efficiency =
      json_get_number(json_get_member(node, "efficiency"), m->efficiency);

  // Set driver type from parent motors node
  m->driver_type = driver_type;

  // Parse L298N pins if present
  m->pwm_pin =
      (int)json_get_number(json_get_member(node, "pwm_pin"), m->pwm_pin);
  m->in1_pin =
      (int)json_get_number(json_get_member(node, "in1_pin"), m->in1_pin);
  m->in2_pin =
      (int)json_get_number(json_get_member(node, "in2_pin"), m->in2_pin);

  // Legacy 2-pin mode
  m->dir_pin =
      (int)json_get_number(json_get_member(node, "dir_pin"), m->dir_pin);
}

static void load_sensor(JsonNode *node, SensorConfig *s) {
  if (!node)
    return;
  s->x_offset_cm =
      json_get_number(json_get_member(node, "x_offset"), s->x_offset_cm);
  s->y_offset_cm =
      json_get_number(json_get_member(node, "y_offset"), s->y_offset_cm);
  s->angle_deg = json_get_number(json_get_member(node, "angle"), s->angle_deg);
  s->max_range_cm =
      json_get_number(json_get_member(node, "max_range_cm"), 250.0f);
  // Pins
  s->trig_pin =
      (int)json_get_number(json_get_member(node, "trig_pin"), s->trig_pin);
  s->echo_pin =
      (int)json_get_number(json_get_member(node, "echo_pin"), s->echo_pin);
}

bool config_load_robot(const char *path, RobotConfig *out) {
  if (!out)
    return false;

  config_get_default_robot(out);

  char *text = read_file(path);
  if (!text) {
    printf("Config file not found: %s (using defaults)\n", path);
    return false;
  }

  JsonNode *root = json_parse(text);
  free(text);

  if (!root || root->type != JSON_OBJECT) {
    printf("Invalid config JSON format (using defaults)\n");
    json_delete(root);
    return false;
  }

  JsonNode *body = json_get_member(root, "body");
  if (body) {
    out->mass_grams =
        json_get_number(json_get_member(body, "mass"), out->mass_grams);
    out->body_width_cm =
        json_get_number(json_get_member(body, "width"), out->body_width_cm);
    out->body_length_cm =
        json_get_number(json_get_member(body, "length"), out->body_length_cm);

    JsonNode *col = json_get_member(body, "color");
    if (col && col->type == JSON_ARRAY && col->array.count >= 3) {
      out->color_r = (int)json_get_number(col->array.items[0], 200);
      out->color_g = (int)json_get_number(col->array.items[1], 200);
      out->color_b = (int)json_get_number(col->array.items[2], 200);
    }
  }

  JsonNode *wheels_node = json_get_member(root, "wheels");
  float global_wheel_radius = 3.25f;
  if (wheels_node) {
    global_wheel_radius = json_get_number(
        json_get_member(wheels_node, "radius"), global_wheel_radius);
  }

  JsonNode *motors = json_get_member(root, "motors");
  if (motors) {
    out->left_motor.radius_cm = global_wheel_radius;
    out->right_motor.radius_cm = global_wheel_radius;

    // Determine driver type from config
    MotorDriverType driver_type = DRIVER_DEFAULT_2PIN;
    const char *driver_type_str =
        json_get_string(json_get_member(motors, "driver_type"), "2pin");
    if (driver_type_str && strcmp(driver_type_str, "L298N") == 0) {
      driver_type = DRIVER_L298N;
    }

    load_motor(json_get_member(motors, "left"), &out->left_motor, driver_type);
    load_motor(json_get_member(motors, "right"), &out->right_motor,
               driver_type);
  }

  JsonNode *sensors = json_get_member(root, "sensors");
  if (sensors) {
    load_sensor(json_get_member(sensors, "front"), &out->front_sensor);
    load_sensor(json_get_member(sensors, "right"), &out->right_sensor);
  }

  JsonNode *caster = json_get_member(root, "caster");
  if (caster) {
    out->caster.x_offset_cm = json_get_number(
        json_get_member(caster, "x_offset"), out->caster.x_offset_cm);
    out->caster.y_offset_cm = json_get_number(
        json_get_member(caster, "y_offset"), out->caster.y_offset_cm);
    out->caster.radius_cm =
        json_get_number(json_get_member(caster, "radius"), 2.0f);
    out->caster.friction = json_get_number(json_get_member(caster, "friction"),
                                           out->caster.friction);
  }

  JsonNode *ard_node = json_get_member(root, "arduino");
  if (ard_node) {
    out->arduino.x_offset_cm =
        json_get_number(json_get_member(ard_node, "x_offset"), 0);
    out->arduino.y_offset_cm =
        json_get_number(json_get_member(ard_node, "y_offset"), 0);
    out->arduino.angle_deg =
        json_get_number(json_get_member(ard_node, "angle"), 0);
  }

  JsonNode *drv_node = json_get_member(root, "driver");
  if (drv_node) {
    out->driver.x_offset_cm =
        json_get_number(json_get_member(drv_node, "x_offset"), 0);
    out->driver.y_offset_cm =
        json_get_number(json_get_member(drv_node, "y_offset"), 0);
    out->driver.angle_deg =
        json_get_number(json_get_member(drv_node, "angle"), 0);
  }

  JsonNode *bats_node = json_get_member(root, "batteries");
  if (bats_node && bats_node->type == JSON_ARRAY &&
      bats_node->array.count > 0) {
    JsonNode *b = bats_node->array.items[0];
    const char *type = json_get_string(json_get_member(b, "type"), "li-ion");
    strncpy(out->battery.type, type, 31);
    out->battery.x_offset_cm =
        json_get_number(json_get_member(b, "x_offset"), 0);
    out->battery.y_offset_cm =
        json_get_number(json_get_member(b, "y_offset"), 0);
    out->battery.angle_deg = json_get_number(json_get_member(b, "angle"), 0);
    out->battery.voltage = json_get_number(json_get_member(b, "voltage"), 7.4);
    out->battery.capacity_mah =
        json_get_number(json_get_member(b, "capacity_mah"), 2200);
  }

  json_delete(root);
  return true;
}

static JsonNode *create_motor_node(const MotorConfig *m) {
  JsonNode *node = json_create_object();
  json_object_set_number(node, "x_offset", m->x_offset_cm);
  json_object_set_number(node, "y_offset", m->y_offset_cm);
  json_object_set_number(node, "max_rpm", m->max_rpm);
  json_object_set_number(node, "efficiency", m->efficiency);
  // Pins can be added if we tracked them fully in config struct for save/load
  // consistency
  return node;
}

static JsonNode *create_sensor_node(const SensorConfig *s) {
  JsonNode *node = json_create_object();
  json_object_set_string(node, "type",
                         "ultrasonic"); // hardcoded for now or add to struct
  json_object_set_number(node, "x_offset", s->x_offset_cm);
  json_object_set_number(node, "y_offset", s->y_offset_cm);
  json_object_set_number(node, "angle", s->angle_deg);
  json_object_set_number(node, "max_range_cm", s->max_range_cm);
  json_object_set_number(node, "trig_pin", s->trig_pin);
  json_object_set_number(node, "echo_pin", s->echo_pin);
  return node;
}

bool config_save_robot(const char *path, const RobotConfig *c) {
  if (!c)
    return false;

  JsonNode *root = json_create_object();

  // Units
  JsonNode *units = json_create_object();
  json_object_set_string(units, "length", "cm");
  json_object_set_string(units, "mass", "g");
  json_object_set_string(units, "angle", "deg");
  json_object_set_value(root, "units", units);

  // Body
  JsonNode *body = json_create_object();
  json_object_set_number(body, "width", c->body_width_cm);
  json_object_set_number(body, "length", c->body_length_cm);
  json_object_set_number(body, "mass", c->mass_grams);
  // Moment of inertia isn't in struct yet? load reads mass/width/len/color.
  // Wait struct needs moment of inertia if we want to preserve it. For now
  // hardcode or add to struct later.
  json_object_set_number(body, "moment_of_inertia", 420); // Placeholder

  JsonNode *color = json_create_array();
  json_array_append(color, json_create_number(c->color_r));
  json_array_append(color, json_create_number(c->color_g));
  json_array_append(color, json_create_number(c->color_b));
  json_object_set_value(body, "color", color);
  json_object_set_value(root, "body", body);

  // Wheels
  JsonNode *wheels = json_create_object();
  json_object_set_number(wheels, "radius",
                         c->left_motor.radius_cm); // Assuming symmetric
  json_object_set_number(wheels, "width", 1.5);    // Struct doesn't have width
  json_object_set_value(root, "wheels", wheels);

  // Motors
  JsonNode *motors = json_create_object();
  json_object_set_value(motors, "left", create_motor_node(&c->left_motor));
  json_object_set_value(motors, "right", create_motor_node(&c->right_motor));
  json_object_set_value(root, "motors", motors);

  // Sensors
  JsonNode *sensors = json_create_object();
  json_object_set_value(sensors, "front", create_sensor_node(&c->front_sensor));
  json_object_set_value(sensors, "right", create_sensor_node(&c->right_sensor));
  json_object_set_value(root, "sensors", sensors);

  // Caster
  JsonNode *caster = json_create_object();
  json_object_set_number(caster, "x_offset", c->caster.x_offset_cm);
  json_object_set_number(caster, "y_offset", c->caster.y_offset_cm);
  json_object_set_number(caster, "radius", c->caster.radius_cm);
  json_object_set_number(caster, "friction", c->caster.friction);
  json_object_set_value(root, "caster", caster);

  // Components
  JsonNode *ard = json_create_object();
  json_object_set_number(ard, "x_offset", c->arduino.x_offset_cm);
  json_object_set_number(ard, "y_offset", c->arduino.y_offset_cm);
  json_object_set_number(ard, "angle", c->arduino.angle_deg);
  json_object_set_value(root, "arduino", ard);

  JsonNode *drv = json_create_object();
  json_object_set_number(drv, "x_offset", c->driver.x_offset_cm);
  json_object_set_number(drv, "y_offset", c->driver.y_offset_cm);
  json_object_set_number(drv, "angle", c->driver.angle_deg);
  json_object_set_value(root, "driver", drv);

  JsonNode *bats = json_create_array();
  JsonNode *bat = json_create_object();
  // Safe string copy
  json_object_set_string(bat, "type",
                         c->battery.type[0] ? c->battery.type : "li-ion");
  json_object_set_number(bat, "x_offset", c->battery.x_offset_cm);
  json_object_set_number(bat, "y_offset", c->battery.y_offset_cm);
  json_object_set_number(bat, "angle", c->battery.angle_deg);
  json_object_set_number(bat, "voltage", c->battery.voltage);
  json_object_set_number(bat, "capacity_mah", c->battery.capacity_mah);
  json_array_append(bats, bat);
  json_object_set_value(root, "batteries", bats);

  char *text = json_stringify(root, true);
  json_delete(root);

  if (!text)
    return false;

  FILE *f = fopen(path, "wb");
  if (!f) {
    free(text);
    return false;
  }
  fwrite(text, 1, strlen(text), f);
  fclose(f);
  free(text);
  return true;
}
