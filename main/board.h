#ifndef FLUID_BOARD_H
#define FLUID_BOARD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"

esp_err_t board_init(void);
bool board_has_panel(void);
esp_err_t board_panel_write(const uint8_t *data, size_t length);
esp_err_t board_imu_transfer(uint8_t reg, uint8_t *data, size_t length, uint8_t value);
bool board_key_pressed(unsigned key);
bool board_has_power_hold(void);
bool board_has_battery(void);
uint16_t board_battery_raw(void);
uint32_t board_battery_mv(uint16_t raw);
void board_status_led_toggle(void);
bool board_serial_read_byte(uint8_t *byte);
bool board_serial_write(const uint8_t *data, size_t length);

#endif
