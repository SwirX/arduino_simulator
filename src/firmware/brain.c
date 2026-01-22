#include "../hal/arduino_hal.h"
typedef struct {
  int pwm_pin;
  int in1_pin;
  int in2_pin;
} DCMotor;

typedef struct {
  int trig_pin;
  int echo_pin;
} Sonar;

void dcmotor_init(DCMotor *m, int pwm_pin, int in1_pin, int in2_pin) {
  m->pwm_pin = pwm_pin;
  m->in1_pin = in1_pin;
  m->in2_pin = in2_pin;
  pinMode(m->pwm_pin, OUTPUT);
  pinMode(m->in1_pin, OUTPUT);
  pinMode(m->in2_pin, OUTPUT);
  
  // Ensure motors start stopped
  digitalWrite(m->in1_pin, LOW);
  digitalWrite(m->in2_pin, LOW);
  analogWrite(m->pwm_pin, 0);
}

void dcmotor_drive(DCMotor *m, int speed) {
  speed = constrain(speed, -255, 255);
  if (speed > 0) {
    digitalWrite(m->in1_pin, HIGH);
    digitalWrite(m->in2_pin, LOW);
    analogWrite(m->pwm_pin, speed);
  } else if (speed < 0) {
    digitalWrite(m->in1_pin, LOW);
    digitalWrite(m->in2_pin, HIGH);
    analogWrite(m->pwm_pin, -speed);
  } else {
    digitalWrite(m->in1_pin, LOW);
    digitalWrite(m->in2_pin, LOW);
    analogWrite(m->pwm_pin, 0);
  }
}

void sonar_init(Sonar *s, int trig_pin, int echo_pin) {
  s->trig_pin = trig_pin;
  s->echo_pin = echo_pin;
  pinMode(s->trig_pin, OUTPUT);
  pinMode(s->echo_pin, INPUT);
}

int32_t sonar_read(Sonar *s) {
  digitalWrite(s->trig_pin, LOW);
  delayMicroseconds(2);
  digitalWrite(s->trig_pin, HIGH);
  delayMicroseconds(10);
  digitalWrite(s->trig_pin, LOW);
  
  uint32_t duration = pulseIn(s->echo_pin, HIGH, 30000);
  return (int32_t)(duration / 58);
}

DCMotor left_motor, right_motor;
Sonar front_sensor, right_sensor;

// Increased speeds to overcome motor friction
#define BASE_SPD 150
#define TURN_SPD 180
#define WALL_THRESH 7

void stopMotors() {
  dcmotor_drive(&left_motor, 0);
  dcmotor_drive(&right_motor, 0);
  //Serial.println("Motors STOPPED");
}

void forward() {
  dcmotor_drive(&left_motor, BASE_SPD);
  dcmotor_drive(&right_motor, BASE_SPD);
  //Serial.println("Motors: FORWARD");
}

void backward() {
  dcmotor_drive(&left_motor, -BASE_SPD);
  dcmotor_drive(&right_motor, -BASE_SPD);
  //Serial.println("Motors: BACKWARD");
}

void turnLeft() {
  dcmotor_drive(&left_motor, -TURN_SPD);
  dcmotor_drive(&right_motor, TURN_SPD);
  //Serial.println("Motors: TURN LEFT");
}

void turnRight() {
  dcmotor_drive(&left_motor, TURN_SPD);
  dcmotor_drive(&right_motor, -TURN_SPD);
  //Serial.println("Motors: TURN RIGHT");
}

void setup() {
  //Serial.begin(115200);
  delay(100);
  //Serial.println("Robot starting...");
  
  dcmotor_init(&left_motor, 11, 12, 13);
  dcmotor_init(&right_motor, 10, 9, 8);
  
  sonar_init(&front_sensor, 7, 6); 
  sonar_init(&right_sensor, 5, 4);
  
  //Serial.println("Initialization complete!");
  //Serial.println("Testing motors in 2 seconds...");
  delay(2000);
  
  //Serial.println("Starting main loop...");
}

void loop() {
  int32_t front_dist = sonar_read(&front_sensor);
  int32_t right_dist = sonar_read(&right_sensor);
  
  //Serial.print("Front: ");
  //Serial.print(front_dist);
  //Serial.print(" cm | Right: ");
  //Serial.print(right_dist);
  //Serial.print(" cm | ");
  
  // Debug line that overrides logic - needs removal
  //Serial.println("Test mode active");
  dcmotor_drive(&left_motor, 200);
  dcmotor_drive(&right_motor, 200);
  delay(100);
  
  if (front_dist > WALL_THRESH) {
    //Serial.println("Path clear! Moving forward.");
    forward();
  } 
  else if (front_dist <= WALL_THRESH && right_dist > WALL_THRESH) {
    //Serial.println("Obstacle ahead! Turning right.");
    stopMotors();
    delay(100);
    
    while (front_dist <= WALL_THRESH) {
      turnRight();
      delay(200);
      stopMotors();
      delay(100);
      front_dist = sonar_read(&front_sensor);
    }
  } 
  else if (front_dist <= WALL_THRESH && right_dist <= WALL_THRESH) {
    //Serial.println("Both blocked. Turning LEFT.");
    stopMotors();
    delay(100);
    turnLeft();
    delay(650);
    stopMotors();
    delay(100);
  }
  
  delay(50);
}