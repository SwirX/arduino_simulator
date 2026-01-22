#ifndef BATTERY_H
#define BATTERY_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
  float capacity_mah;
  float remaining_mah;
  float voltage;
  float current_draw_ma;
  float soc_percent;
  bool is_brownout;
} BatteryState;

void battery_init(BatteryState *battery, float capacity_mah,
                  float initial_voltage);

void battery_step(BatteryState *battery, float dt, int left_pwm, int right_pwm,
                  bool is_stalled);

float battery_get_voltage(BatteryState *battery);

int battery_get_effective_pwm_max(BatteryState *battery);

bool battery_is_brownout(BatteryState *battery);

void battery_reset(BatteryState *battery);

#ifdef __cplusplus
}
#endif

#endif
