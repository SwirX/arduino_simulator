#include <Arduino.h>
#include <SoftwareSerial.h>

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
SoftwareSerial btSerial(2, 3);
int last_conn = LOW;

#define BASE_SPD 150
#define TURN_SPD 180

#define WALL_THRESH 15
#define MOTOR_STEP_TIME 50

void stopMotors() {
  dcmotor_drive(&left_motor, 0);
  dcmotor_drive(&right_motor, 0);
  Serial.println("Motors STOPPED");
}

void forward() {
  dcmotor_drive(&left_motor, BASE_SPD);
  dcmotor_drive(&right_motor, BASE_SPD);
  Serial.println("Motors: FORWARD");
}

void backward() {
  dcmotor_drive(&left_motor, -BASE_SPD);
  dcmotor_drive(&right_motor, -BASE_SPD);
  Serial.println("Motors: BACKWARD");
}

void turnLeft() {
  dcmotor_drive(&left_motor, -TURN_SPD);
  dcmotor_drive(&right_motor, TURN_SPD);
  Serial.println("Motors: TURN LEFT");
}

void turnRight() {
  dcmotor_drive(&left_motor, TURN_SPD);
  dcmotor_drive(&right_motor, -TURN_SPD);
  Serial.println("Motors: TURN RIGHT");
}

void accuDrive(int rSpeed, int lSpeed) {
  rSpeed = constrain(rSpeed, -255, 255);
  lSpeed = constrain(lSpeed, -255, 255);

  dcmotor_drive(&right_motor, rSpeed);
  dcmotor_drive(&left_motor, lSpeed);
}

void setup() {
  Serial.begin(115200);
  delay(100);
  Serial.println("Robot starting...");
  btSerial.begin(9600);

  pinMode(A2, INPUT); // bt state
  
  dcmotor_init(&left_motor, 11, 13, 12); // ENA (PWM), IN1, IN2

  dcmotor_init(&right_motor, 10, 8, 9);  // ENB (PWM), IN3, IN4

  sonar_init(&front_sensor, 7, 6); 
  sonar_init(&right_sensor, 5, 4);
  
  Serial.println("Initialization complete!");
  
  Serial.println("Testing motors in 2 seconds...");
  delay(2000);
  
  
  Serial.println("Starting main loop...");
}

void maze_solver() {
  int32_t front_dist = sonar_read(&front_sensor);
  int32_t right_dist = sonar_read(&right_sensor);

  Serial.print("Front: ");
  Serial.print(front_dist);
  Serial.print(" cm | Right: ");
  Serial.print(right_dist);
  Serial.println(" cm");

  if (front_dist >= WALL_THRESH) {
    Serial.println("Path clear! Moving forward.");
    forward();
  } 
  else if (front_dist < WALL_THRESH && right_dist > WALL_THRESH) {
    Serial.println("Obstacle ahead! Turning right.");
    stopMotors();
    delay(MOTOR_STEP_TIME);

    while (front_dist < WALL_THRESH && right_dist > WALL_THRESH) {
      turnRight();
      delay(MOTOR_STEP_TIME);
      front_dist = sonar_read(&front_sensor);
      right_dist = sonar_read(&right_sensor);
    }
  }
  else if (front_dist < WALL_THRESH && right_dist <= WALL_THRESH) {
    Serial.println("Both blocked. Turning LEFT.");
    stopMotors();
    delay(MOTOR_STEP_TIME);
    while (front_dist < WALL_THRESH && right_dist < WALL_THRESH) {
      turnLeft();
      delay(MOTOR_STEP_TIME);
//      stopMotors();
//      delay(MOTOR_STEP_TIME);
      front_dist = sonar_read(&front_sensor);
      right_dist = sonar_read(&right_sensor);
    }
    delay(MOTOR_STEP_TIME);
    stopMotors();
    delay(MOTOR_STEP_TIME);
  }

  delay(50);
}

void bt_control() {
  btSerial.listen();
    if (btSerial.available()) {
      char c = btSerial.read();
      Serial.print("BT: ");
      Serial.println(c);
  
      btSerial.print("ECHO: ");
      btSerial.println(c);
    }
}

void loop() {
  int curr_conn = digitalRead(A2) == HIGH;
  
  if (curr_conn != last_conn) {
    if (curr_conn == HIGH) Serial.println("Switched to Bluetooth Mode");
    else Serial.println("Switched to Maze Solver (HC-SR04)");
    last_conn = curr_conn;
  }
  
  if (curr_conn) {
    bt_control();
   } else {
    maze_solver();
   }
}