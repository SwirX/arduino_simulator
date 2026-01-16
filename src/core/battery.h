#ifndef BATTERY_H
#define BATTERY_H

#include <stdbool.h>

// =============================================================================
// BATTERY STATE
// =============================================================================
typedef struct {
  float capacity_mah;    // Total capacity
  float remaining_mah;   // Remaining charge
  float voltage;         // Current voltage
  float current_draw_ma; // Instantaneous current draw
  float soc_percent;     // State of charge (0-100)
  bool is_brownout;      // Voltage below cutoff
} BatteryState;

// =============================================================================
// API
// =============================================================================

// Initialize battery with capacity and full voltage
void battery_init(BatteryState *battery, float capacity_mah,
                  float initial_voltage);

// Update battery state based on motor draw
// left_pwm, right_pwm: 0-255 PWM values
// is_stalled: true if robot is pushing against wall (doubles drain)
void battery_step(BatteryState *battery, float dt, int left_pwm, int right_pwm,
                  bool is_stalled);

// Get effective voltage (for motor power scaling)
float battery_get_voltage(BatteryState *battery);

// Get effective PWM max based on voltage (scales down as voltage drops)
int battery_get_effective_pwm_max(BatteryState *battery);

// Check if brownout occurred
bool battery_is_brownout(BatteryState *battery);

// Reset battery to full
void battery_reset(BatteryState *battery);

#endif // BATTERY_H
