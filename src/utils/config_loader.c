#include "config_loader.h"
#include "config.h" // For defines as fallback/defaults
#include "json_utils.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// =============================================================================
// DEFAULT CONFIGURATION
// =============================================================================
void config_get_default_robot(RobotConfig *c) {
  if (!c)
    return;

  // Physical dimensions
  c->mass_grams = ROBOT_MASS_GRAMS;
  c->body_width_cm = ROBOT_BODY_WIDTH_CM;
  c->body_length_cm = ROBOT_BODY_LENGTH_CM;
  c->color_r = 200;
  c->color_g = 200;
  c->color_b = 210;

  // Left Motor
  c->left_motor.x_offset_cm = -WHEEL_BASE_CM / 2.0f;
  c->left_motor.y_offset_cm = 0.0f;
  c->left_motor.radius_cm = WHEEL_RADIUS_CM;
  c->left_motor.pwm_pin = DEFAULT_LEFT_MOTOR_PWM;
  c->left_motor.dir_pin = DEFAULT_LEFT_MOTOR_DIR;
  c->left_motor.efficiency = 1.0f; // Ideal by default

  // Right Motor
  c->right_motor.x_offset_cm = WHEEL_BASE_CM / 2.0f;
  c->right_motor.y_offset_cm = 0.0f;
  c->right_motor.radius_cm = WHEEL_RADIUS_CM;
  c->right_motor.pwm_pin = DEFAULT_RIGHT_MOTOR_PWM;
  c->right_motor.dir_pin = DEFAULT_RIGHT_MOTOR_DIR;
  c->right_motor.efficiency = 1.0f;

  // Front Sensor (0 deg)
  c->front_sensor.x_offset_cm = 0.0f;
  c->front_sensor.y_offset_cm = 5.5f;
  c->front_sensor.angle_deg = 0.0f;
  c->front_sensor.trig_pin = DEFAULT_FRONT_TRIG;
  c->front_sensor.echo_pin = DEFAULT_FRONT_ECHO;

  // Right Sensor (90 deg)
  c->right_sensor.x_offset_cm = 4.5f;
  c->right_sensor.y_offset_cm = 3.0f;
  c->right_sensor.angle_deg = 90.0f;
  c->right_sensor.trig_pin = DEFAULT_RIGHT_TRIG;
  c->right_sensor.echo_pin = DEFAULT_RIGHT_ECHO;

  // Caster
  c->caster.x_offset_cm = 0.0f;
  c->caster.y_offset_cm = -5.0f;
  c->caster.friction = CASTER_DRAG;
}

// =============================================================================
// HELPER: READ FILE
// =============================================================================
static char *read_file(const char *path) {
  FILE *f = fopen(path, "rb");
  if (!f)
    return NULL;

  fseek(f, 0, SEEK_END);
  long size = ftell(f);
  fseek(f, 0, SEEK_SET);

  char *buf = malloc(size + 1);
  fread(buf, 1, size, f);
  buf[size] = 0;
  fclose(f);
  return buf;
}

// =============================================================================
// LOADING LOGIC
// =============================================================================
static void load_motor(JsonNode *node, MotorConfig *m) {
  if (!node)
    return;
  m->x_offset_cm = json_get_number(json_get_member(node, "x"), m->x_offset_cm);
  m->y_offset_cm = json_get_number(json_get_member(node, "y"), m->y_offset_cm);
  m->radius_cm = json_get_number(json_get_member(node, "radius"), m->radius_cm);
  m->pwm_pin =
      (int)json_get_number(json_get_member(node, "pwm_pin"), m->pwm_pin);
  m->dir_pin =
      (int)json_get_number(json_get_member(node, "dir_pin"), m->dir_pin);
  m->efficiency =
      json_get_number(json_get_member(node, "efficiency"), m->efficiency);
}

static void load_sensor(JsonNode *node, SensorConfig *s) {
  if (!node)
    return;
  s->x_offset_cm = json_get_number(json_get_member(node, "x"), s->x_offset_cm);
  s->y_offset_cm = json_get_number(json_get_member(node, "y"), s->y_offset_cm);
  s->angle_deg = json_get_number(json_get_member(node, "angle"), s->angle_deg);
  s->trig_pin =
      (int)json_get_number(json_get_member(node, "trig_pin"), s->trig_pin);
  s->echo_pin =
      (int)json_get_number(json_get_member(node, "echo_pin"), s->echo_pin);
}

bool config_load_robot(const char *path, RobotConfig *out) {
  if (!out)
    return false;

  // Start with defaults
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

  // Parse Root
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

  JsonNode *wheels = json_get_member(root, "wheels");
  if (wheels) {
    load_motor(json_get_member(wheels, "left"), &out->left_motor);
    load_motor(json_get_member(wheels, "right"), &out->right_motor);
  }

  JsonNode *sensors = json_get_member(root, "sensors");
  if (sensors) {
    load_sensor(json_get_member(sensors, "front"), &out->front_sensor);
    load_sensor(json_get_member(sensors, "right"), &out->right_sensor);
  }

  JsonNode *caster = json_get_member(root, "caster");
  if (caster) {
    out->caster.x_offset_cm =
        json_get_number(json_get_member(caster, "x"), out->caster.x_offset_cm);
    out->caster.y_offset_cm =
        json_get_number(json_get_member(caster, "y"), out->caster.y_offset_cm);
    out->caster.friction = json_get_number(json_get_member(caster, "friction"),
                                           out->caster.friction);
  }

  json_delete(root);
  return true;
}

// =============================================================================
// SAVING LOGIC
// =============================================================================
static JsonNode *create_motor_node(const MotorConfig *m) {
  JsonNode *node = json_create_object();
  json_object_set_number(node, "x", m->x_offset_cm);
  json_object_set_number(node, "y", m->y_offset_cm);
  json_object_set_number(node, "radius", m->radius_cm);
  json_object_set_number(node, "pwm_pin", m->pwm_pin);
  json_object_set_number(node, "dir_pin", m->dir_pin);
  json_object_set_number(node, "efficiency", m->efficiency);
  return node;
}

static JsonNode *create_sensor_node(const SensorConfig *s) {
  JsonNode *node = json_create_object();
  json_object_set_number(node, "x", s->x_offset_cm);
  json_object_set_number(node, "y", s->y_offset_cm);
  json_object_set_number(node, "angle", s->angle_deg);
  json_object_set_number(node, "trig_pin", s->trig_pin);
  json_object_set_number(node, "echo_pin", s->echo_pin);
  return node;
}

bool config_save_robot(const char *path, const RobotConfig *c) {
  if (!c)
    return false;

  JsonNode *root = json_create_object();

  // Body
  JsonNode *body = json_create_object();
  json_object_set_number(body, "mass", c->mass_grams);
  json_object_set_number(body, "width", c->body_width_cm);
  json_object_set_number(body, "length", c->body_length_cm);

  // Color (Array)
  JsonNode *color = json_create_array();
  json_array_append(color, json_create_number(c->color_r));
  json_array_append(color, json_create_number(c->color_g));
  json_array_append(color, json_create_number(c->color_b));
  json_object_set_value(body, "color", color);

  json_object_set_value(root, "body", body);

  // Wheels
  JsonNode *wheels = json_create_object();
  json_object_set_value(wheels, "left", create_motor_node(&c->left_motor));
  json_object_set_value(wheels, "right", create_motor_node(&c->right_motor));
  json_object_set_value(root, "wheels", wheels);

  // Sensors
  JsonNode *sensors = json_create_object();
  json_object_set_value(sensors, "front", create_sensor_node(&c->front_sensor));
  json_object_set_value(sensors, "right", create_sensor_node(&c->right_sensor));
  json_object_set_value(root, "sensors", sensors);

  // Caster
  JsonNode *caster = json_create_object();
  json_object_set_number(caster, "x", c->caster.x_offset_cm);
  json_object_set_number(caster, "y", c->caster.y_offset_cm);
  json_object_set_number(caster, "friction", c->caster.friction);
  json_object_set_value(root, "caster", caster);

  // Write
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
