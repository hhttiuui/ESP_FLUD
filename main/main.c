#include "app.h"
#include "battery.h"
#include "board.h"
#include "clock.h"
#include "debug.h"
#include "flash_store.h"
#include "imu_selftest.h"
#include "key.h"
#include "led_show.h"
#include "power.h"
#include "sdkconfig.h"

#if CONFIG_FLUID_DIAGNOSTIC_BENCH
void FluidBenchmark_Run(void);

void app_main(void)
{
    FluidBenchmark_Run();
}
#else
static void key_worker(void *arg)
{
    (void)arg;
    TickType_t wake = xTaskGetTickCount();
    while (true) {
        Key_Task();
        PowerKey_Task();
        if (xTaskDelayUntil(&wake, pdMS_TO_TICKS(KEY_TICK_MS)) == pdFALSE) {
            Platform_Yield();
            wake = xTaskGetTickCount();
        }
    }
}

void app_main(void)
{
    const esp_err_t err = board_init();
    if (err == ESP_ERR_INVALID_ARG) {
        /* Keep the USB protocol available when a pin configuration was rejected. */
        dbg.spi.timeout++;
    }
    (void)FlashStore_Init();
    Battery_Init();
    (void)Battery_ReadMilliVolt();
    Key_Init();
    xTaskCreate(key_worker, "fluid_keys", 2048, NULL, tskIDLE_PRIORITY + 2, NULL);

#if CONFIG_FLUID_DIAGNOSTIC_PANEL
    LedShow_Run();
#elif CONFIG_FLUID_DIAGNOSTIC_IMU
    ImuSelfTest_Run();
#else
    App_Run();
#endif
}
#endif
