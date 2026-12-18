// Stand-in for the ESP-IDF legacy PCNT driver (PC test). Counter behaves like the hardware:
// when it reaches h_lim / l_lim the counter jumps to 0.
#pragma once
#include <cstdint>

typedef int esp_err_t;
typedef enum { PCNT_UNIT_0, PCNT_UNIT_1, PCNT_UNIT_2, PCNT_UNIT_3, PCNT_UNIT_MAX } pcnt_unit_t;
typedef enum { PCNT_CHANNEL_0, PCNT_CHANNEL_1 } pcnt_channel_t;
typedef enum { PCNT_COUNT_DIS, PCNT_COUNT_INC, PCNT_COUNT_DEC } pcnt_count_mode_t;
typedef enum { PCNT_MODE_KEEP, PCNT_MODE_REVERSE, PCNT_MODE_DISABLE } pcnt_ctrl_mode_t;
#define PCNT_PIN_NOT_USED (-1)

typedef struct {
  int pulse_gpio_num;
  int ctrl_gpio_num;
  pcnt_ctrl_mode_t lctrl_mode;
  pcnt_ctrl_mode_t hctrl_mode;
  pcnt_count_mode_t pos_mode;
  pcnt_count_mode_t neg_mode;
  int16_t counter_h_lim;
  int16_t counter_l_lim;
  pcnt_unit_t unit;
  pcnt_channel_t channel;
} pcnt_config_t;

esp_err_t pcnt_unit_config(const pcnt_config_t* cfg);
esp_err_t pcnt_set_filter_value(pcnt_unit_t u, uint16_t v);
esp_err_t pcnt_filter_enable(pcnt_unit_t u);
esp_err_t pcnt_counter_pause(pcnt_unit_t u);
esp_err_t pcnt_counter_clear(pcnt_unit_t u);
esp_err_t pcnt_counter_resume(pcnt_unit_t u);
esp_err_t pcnt_get_counter_value(pcnt_unit_t u, int16_t* v);
