#ifndef BRAIN_H
#define BRAIN_H

// =============================================================================
// ARDUINO HAL EXTERN DECLARATIONS
// These will be provided by the simulator. When porting to real Arduino,
// remove this header and the externs become the actual Arduino functions.
// =============================================================================
extern void pinMode(int pin, int mode);
extern void digitalWrite(int pin, int value);
extern int digitalRead(int pin);
extern void analogWrite(int pin, int value);
extern unsigned long pulseIn(int pin, int value);
extern unsigned long millis(void);
extern unsigned long micros(void);
extern void delay(unsigned long ms);
extern void delayMicroseconds(unsigned long us);

// =============================================================================
// PIN DEFINITIONS
// Modify these to match your hardware configuration
// =============================================================================
#define INPUT 0
#define OUTPUT 1
#define HIGH 1
#define LOW 0

// Motor pins
#define LEFT_MOTOR_PWM 5
#define LEFT_MOTOR_DIR 4
#define RIGHT_MOTOR_PWM 6
#define RIGHT_MOTOR_DIR 7

// Ultrasonic sensor pins
#define FRONT_TRIG 9
#define FRONT_ECHO 10
#define RIGHT_TRIG 11
#define RIGHT_ECHO 12

// =============================================================================
// ARDUINO SKETCH INTERFACE
// =============================================================================
void setup(void);
void loop(void);

#endif // BRAIN_H
