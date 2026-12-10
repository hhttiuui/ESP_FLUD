#ifndef FLUID_BOARD_H
#define FLUID_BOARD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

esp_err_t board_init(void);
bool board_has_panel(void);
esp_err_t board_panel_write(const uint8_t *data, size_t length);
esp_err_t board_imu_read_mg(int32_t *x, int32_t *y);

#endif
