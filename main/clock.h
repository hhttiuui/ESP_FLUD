#ifndef FLUID_CLOCK_H
#define FLUID_CLOCK_H

#include <stdint.h>
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define tick_ms ((uint32_t)(esp_timer_get_time() / 1000))

static inline void Platform_Yield(void)
{
    vTaskDelay(1);
}

static inline int mspm0_delay_ms(unsigned long ms)
{
    vTaskDelay(pdMS_TO_TICKS(ms) + 1);
    return 0;
}

#endif
