#include "battery.h"
#include "config.h"
#include <stdlib.h>





typedef struct {
  float soc_percent;
  float voltage;
} DischargeLUTEntry;

static const DischargeLUTEntry DISCHARGE_LUT[] = {
    {100.0f, 4.20f}, {95.0f, 4.10f}, {90.0f, 4.00f}, {85.0f, 3.95f},
    {80.0f, 3.90f},  {75.0f, 3.85f}, {70.0f, 3.80f}, {65.0f, 3.78f},
    {60.0f, 3.75f},  {55.0f, 3.73f}, {50.0f, 3.70f}, {45.0f, 3.68f},
    {40.0f, 3.65f},  {35.0f, 3.62f}, {30.0f, 3.58f}, {25.0f, 3.52f},
    {20.0f, 3.45f},  {15.0f, 3.38f}, {10.0f, 3.30f}, {5.0f, 3.20f},
    {0.0f, 3.00f}};

#define LUT_SIZE (sizeof(DISCHARGE_LUT) / sizeof(DISCHARGE_LUT[0]))




static float soc_to_voltage(float soc_percent) {
  if (soc_percent >= 100.0f)
    return DISCHARGE_LUT[0].voltage;
  if (soc_percent <= 0.0f)
    return DISCHARGE_LUT[LUT_SIZE - 1].voltage;

  
  for (int i = 0; i < (int)LUT_SIZE - 1; i++) {
    if (soc_percent <= DISCHARGE_LUT[i].soc_percent &&
        soc_percent >= DISCHARGE_LUT[i + 1].soc_percent) {

      float soc_range =
          DISCHARGE_LUT[i].soc_percent - DISCHARGE_LUT[i + 1].soc_percent;
      float voltage_range =
          DISCHARGE_LUT[i].voltage - DISCHARGE_LUT[i + 1].voltage;
      float soc_offset = DISCHARGE_LUT[i].soc_percent - soc_percent;

      float t = soc_offset / soc_range;
      return DISCHARGE_LUT[i].voltage - (t * voltage_range);
    }
  }

  return BATTERY_VOLTAGE_NOMINAL;
}




void battery_init(BatteryState *battery, float capacity_mah,
                  float initial_voltage) {
  battery->capacity_mah = capacity_mah;
  battery->remaining_mah = capacity_mah;
  battery->voltage = initial_voltage;
  battery->current_draw_ma = 0.0f;
  battery->soc_percent = 100.0f;
  battery->is_brownout = false;
}

void battery_step(BatteryState *battery, float dt, int left_pwm, int right_pwm,
                  bool is_stalled) {
  
  float total_ma = CURRENT_MCU_MA + CURRENT_DRIVER_MA;

  
  total_ma += 2.0f * CURRENT_SENSOR_MA;

  
  
  
  float load_factor =
      is_stalled ? 1.0f : 0.2f; 

  
  if (abs(left_pwm) > MOTOR_DEADZONE_PWM) {
    float duty = (float)abs(left_pwm) / 255.0f;
    float motor_ma = CURRENT_MOTOR_NO_LOAD_MA +
                     duty *
                         (CURRENT_MOTOR_STALL_MA - CURRENT_MOTOR_NO_LOAD_MA) *
                         load_factor;
    total_ma += motor_ma;
  }

  
  if (abs(right_pwm) > MOTOR_DEADZONE_PWM) {
    float duty = (float)abs(right_pwm) / 255.0f;
    float motor_ma = CURRENT_MOTOR_NO_LOAD_MA +
                     duty *
                         (CURRENT_MOTOR_STALL_MA - CURRENT_MOTOR_NO_LOAD_MA) *
                         load_factor;
    total_ma += motor_ma;
  }

  battery->current_draw_ma = total_ma;

  
  
  float hours = dt / 3600.0f;
  float mah_consumed = battery->current_draw_ma * hours;

  
  battery->remaining_mah -= mah_consumed;
  if (battery->remaining_mah < 0.0f) {
    battery->remaining_mah = 0.0f;
  }

  
  battery->soc_percent =
      (battery->remaining_mah / battery->capacity_mah) * 100.0f;

  
  battery->voltage = soc_to_voltage(battery->soc_percent);

  
  if (battery->voltage < BATTERY_VOLTAGE_CUTOFF) {
    battery->is_brownout = true;
  }
}

float battery_get_voltage(BatteryState *battery) { return battery->voltage; }

int battery_get_effective_pwm_max(BatteryState *battery) {
  
  
  float voltage_ratio = (battery->voltage - BATTERY_VOLTAGE_CUTOFF) /
                        (BATTERY_VOLTAGE_FULL - BATTERY_VOLTAGE_CUTOFF);
  if (voltage_ratio < 0.0f)
    voltage_ratio = 0.0f;
  if (voltage_ratio > 1.0f)
    voltage_ratio = 1.0f;

  
  float scale = 0.75f + (0.25f * voltage_ratio);
  return (int)(255.0f * scale);
}

bool battery_is_brownout(BatteryState *battery) { return battery->is_brownout; }

void battery_reset(BatteryState *battery) {
  battery->remaining_mah = battery->capacity_mah;
  battery->voltage = BATTERY_VOLTAGE_FULL;
  battery->soc_percent = 100.0f;
  battery->is_brownout = false;
}
