#include "brain.h"
#include <math.h>
#include <stdint.h>
#include <stdlib.h>

// =============================================================================
// ARDUINO ROBOT LIBRARY SIMULATION
// High-level abstractions for Motors and Sensors
// =============================================================================

typedef struct {
  int pwm_pin;
  int dir_pin;
} DCMotor;

typedef struct {
  int trig_pin;
  int echo_pin;
} Sonar;

// Initialize a DC Motor
void dcmotor_init(DCMotor *m, int pwm_pin, int dir_pin) {
  m->pwm_pin = pwm_pin;
  m->dir_pin = dir_pin;
  pinMode(m->pwm_pin, OUTPUT);
  pinMode(m->dir_pin, OUTPUT);
}

// Drive a DC Motor
void dcmotor_drive(DCMotor *m, int speed) {
  // Clamp speed to -255 to 255
  if (speed > 255)
    speed = 255;
  if (speed < -255)
    speed = -255;

  // Direction logic
  if (speed >= 0) {
    digitalWrite(m->dir_pin, HIGH);
    analogWrite(m->pwm_pin, speed);
  } else {
    digitalWrite(m->dir_pin, LOW);
    analogWrite(m->pwm_pin, -speed); // PWM must be positive
  }
}

// Initialize Sonar
void sonar_init(Sonar *s, int trig_pin, int echo_pin) {
  s->trig_pin = trig_pin;
  s->echo_pin = echo_pin;
  pinMode(s->trig_pin, OUTPUT);
  pinMode(s->echo_pin, INPUT);
}

// Read distance in cm
int32_t sonar_read(Sonar *s) {
  // Trigger pulse
  digitalWrite(s->trig_pin, LOW);
  delayMicroseconds(2);
  digitalWrite(s->trig_pin, HIGH);
  delayMicroseconds(10);
  digitalWrite(s->trig_pin, LOW);

  // Read Echo
  // pulseIn returns microseconds. (us / 58) = cm
  // We use a timeout to avoid hanging (though simulation handles it)
  uint32_t duration = pulseIn(s->echo_pin, HIGH);

  if (duration == 0 || duration > 30000) {
    return 400; // Max range / No wall
  }
  return (int32_t)(duration / 58);
}

// =============================================================================
// USER CODE (ARDUINO SKETCH)
// =============================================================================

// Robot Component Objects
DCMotor left_motor;
DCMotor right_motor;
Sonar front_sensor;
Sonar right_sensor;

// Control Constants
#define TARGET_DIST 6   // 6cm from right wall
#define FRONT_THRESH 15 // Check front wall at 15cm
#define WALL_THRESH 40  // Wall existing if < 40cm
#define BASE_SPD 150
#define TURN_SPD 140
#define KP 9.0
#define KI 0.1

void setup(void) {
  // Initialize Hardware (Pins per robot_config.json)
  dcmotor_init(&left_motor, 5, 4);
  dcmotor_init(&right_motor, 6, 7);

  sonar_init(&front_sensor, 9, 10);
  sonar_init(&right_sensor, 11, 12);
}

void loop(void) {
  // 1. Read Sensors
  int32_t front_dist = sonar_read(&front_sensor);
  int32_t right_dist = sonar_read(&right_sensor);

  // Static state for PI controller
  static float integral = 0;

  // 2. Obstacle Logic
  if (front_dist < FRONT_THRESH) {
    // Wall encountered in front
    dcmotor_drive(&left_motor, 0);
    dcmotor_drive(&right_motor, 0);
    delay(50); // Stop briefly

    if (right_dist > WALL_THRESH) {
      // Right is empty -> Turn Right
      dcmotor_drive(&left_motor, TURN_SPD);
      dcmotor_drive(&right_motor, -TURN_SPD);
      delay(380); // ~90 degree turn
    } else {
      // Right has wall -> Turn Left
      dcmotor_drive(&left_motor, -TURN_SPD);
      dcmotor_drive(&right_motor, TURN_SPD);
      delay(380); // ~90 degree turn
    }

    integral = 0;
    return;
  }

  // 3. Wall Following / Straight
  int left_spd = BASE_SPD;
  int right_spd = BASE_SPD;

  if (right_dist <= WALL_THRESH) {
    // Wall Following
    int error = TARGET_DIST - right_dist;
    integral += error;

    // Anti-windup
    if (integral > 100)
      integral = 100;
    if (integral < -100)
      integral = -100;

    int correction = (int)(KP * error + KI * integral);

    // Steering
    left_spd = BASE_SPD - correction;
    right_spd = BASE_SPD + correction;
  } else {
    // Open space -> Straight
    integral = 0;
  }

  // 4. Drive
  dcmotor_drive(&left_motor, left_spd);
  dcmotor_drive(&right_motor, right_spd);

  // Loop pacing
  delay(10);
}
