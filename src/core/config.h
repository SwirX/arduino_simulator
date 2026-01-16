#ifndef CONFIG_H
#define CONFIG_H

#include <stdbool.h>
#include <stdint.h>

// =============================================================================
// SCALE AND UNITS
// =============================================================================
// 100 pixels = 18cm (standard Micromouse cell)
#define PIXELS_PER_CM 5.55f
#define CM_PER_PIXEL (1.0f / PIXELS_PER_CM)

// =============================================================================
// PHYSICS CONSTANTS
// =============================================================================
#define PHYSICS_FREQUENCY_HZ 1000
#define PHYSICS_DT (1.0f / PHYSICS_FREQUENCY_HZ)

#define BRAIN_FREQUENCY_HZ 50
#define BRAIN_DT (1.0f / BRAIN_FREQUENCY_HZ)

#define SPEED_OF_SOUND_CM_S 34300.0f // 343 m/s in cm/s
#define GRAVITY_CM_S2 980.0f

// Friction coefficients
#define FLOOR_FRICTION 0.6f
#define CASTER_DRAG 0.15f
#define CASTER_ROTATION_RESIST 0.08f

// =============================================================================
// MOTOR PARAMETERS
// =============================================================================
#define MOTOR_DEADZONE_PWM 40 // PWM below this = no movement
#define MOTOR_MAX_PWM 255
#define MOTOR_MAX_RPM 200.0f
#define MOTOR_VOLTAGE_NOMINAL 3.7f

// Imbalance range: motors can be 95% to 105% efficient
#define MOTOR_IMBALANCE_MIN 0.95f
#define MOTOR_IMBALANCE_MAX 1.05f

// =============================================================================
// SENSOR PARAMETERS (HC-SR04)
// =============================================================================
#define SENSOR_MAX_RANGE_CM 400.0f
#define SENSOR_MIN_RANGE_CM 2.0f
#define SENSOR_NOISE_CM 2.0f        // ±2cm noise
#define SENSOR_CONE_ANGLE_DEG 15.0f // Half-angle of cone
#define SENSOR_CONE_RAYS 5          // Number of rays in cone

// Angle of incidence threshold for reliable readings
#define SENSOR_OBLIQUE_THRESHOLD_DEG 60.0f

// =============================================================================
// BATTERY PARAMETERS (JBF 18650 Li-ion)
// =============================================================================
#define BATTERY_CAPACITY_MAH 2200.0f
#define BATTERY_VOLTAGE_FULL 4.2f
#define BATTERY_VOLTAGE_NOMINAL 3.7f
#define BATTERY_VOLTAGE_CUTOFF 3.2f // Brownout threshold

// Component Current Draw (Realistic)
#define CURRENT_MCU_MA 50.0f            // Arduino Uno/Nano active
#define CURRENT_SENSOR_MA 15.0f         // HC-SR04 Active
#define CURRENT_DRIVER_MA 20.0f         // L298N Logic
#define CURRENT_MOTOR_NO_LOAD_MA 150.0f // TT Gear Motor No Load
#define CURRENT_MOTOR_STALL_MA 800.0f   // TT Gear Motor Stall

// =============================================================================
// ROBOT PHYSICAL PARAMETERS
// =============================================================================
#define ROBOT_MASS_GRAMS 350.0f
#define ROBOT_BODY_WIDTH_CM 10.0f
#define ROBOT_BODY_LENGTH_CM 12.0f
#define WHEEL_RADIUS_CM 4.0f
#define WHEEL_BASE_CM 9.0f // Distance between wheels

// =============================================================================
// ARDUINO PIN DEFINITIONS
// =============================================================================
#define PIN_COUNT 20

// Default pin assignments (can be overridden by config)
#define DEFAULT_LEFT_MOTOR_PWM 5
#define DEFAULT_LEFT_MOTOR_DIR 4
#define DEFAULT_RIGHT_MOTOR_PWM 6
#define DEFAULT_RIGHT_MOTOR_DIR 7
#define DEFAULT_FRONT_TRIG 9
#define DEFAULT_FRONT_ECHO 10
#define DEFAULT_RIGHT_TRIG 11
#define DEFAULT_RIGHT_ECHO 12

// =============================================================================
// RENDERING
// =============================================================================
#define SCREEN_WIDTH 1280
#define SCREEN_HEIGHT 720
#define MINIMAP_SIZE 200
#define MINIMAP_MARGIN 10

// Note: Color definitions are in render.c (require raylib.h)

#endif // CONFIG_H
