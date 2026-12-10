#include <inttypes.h>

#include "board.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "fluid.h"
#include "fluid_render.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "ht16d33a.h"
#include "led_matrix.h"
#include "sdkconfig.h"

#define FRAME_PERIOD_MS 32
#define REPORT_FRAMES 32

static const char *const TAG = "fluid";
static const _iq demo_gravity[4][2] = {
    {0, _IQ(9.8f)}, {_IQ(-9.8f), 0}, {0, _IQ(-9.8f)}, {_IQ(9.8f), 0},
};

typedef struct {
    _iq slow;
    _iq fast;
} gravity_axis_t;

/* Keep the original G3507 gravity/shake filters and axis assignment. */
static _iq gravity_update(gravity_axis_t *axis, int32_t mg, bool seeded)
{
    const _iq raw = (_iq)(((int64_t)mg * _IQ(9.8f)) / 1000);
    const _iq tilt = mg > -40 && mg < 40 ? 0 : raw;
    if (!seeded) {
        axis->slow = tilt;
        axis->fast = 0;
    } else {
        axis->slow += _IQmpy(_IQ(0.10f), tilt - axis->slow);
        axis->fast += _IQmpy(_IQ(0.60f), raw - axis->slow - axis->fast);
        if (axis->fast > -_IQ(0.882f) && axis->fast < _IQ(0.882f)) {
            axis->fast = 0;
        }
    }
    const _iq total = axis->slow + _IQmpy(_IQ(1.5f), axis->fast);
    if (total > _IQ(24.5f)) {
        return _IQ(24.5f);
    }
    if (total < -_IQ(24.5f)) {
        return -_IQ(24.5f);
    }
    return total;
}

void app_main(void)
{
    const esp_err_t board_status = board_init();
    if (board_status != ESP_OK) {
        ESP_LOGW(TAG, "Board init: %s; simulation will continue", esp_err_to_name(board_status));
    }

    bool display = board_has_panel();
    if (display) {
        display = HT16D33A_Init() == 0;
#ifdef CONFIG_FLUID_USE_SPI
        if (display) {
            HT16D33A_SetBrightness(CONFIG_FLUID_PANEL_BRIGHTNESS);
        }
#endif
    }
    ESP_LOGI(TAG, "G3507 FLIP/PIC: %u particles, %ux%u panel, SPI panel %s",
             (unsigned)NumberOfParticles, (unsigned)LED_APP_COLS, (unsigned)LED_APP_ROWS,
             display ? "enabled" : "disabled");

    Fluid_Init();
    Fluid_SetDt(_IQ(0.032f));
    Fluid_SetGridIter(12);
    Fluid_Step(0, _IQ(9.8f));

    gravity_axis_t x = {0}, y = {0};
    bool imu_seeded = false;
    uint32_t frames = 0;
    int64_t sim_us = 0;
    int64_t report_start = esp_timer_get_time();
    const int64_t demo_start = report_start;
    TickType_t wake = xTaskGetTickCount();

    while (true) {
        int32_t sensor_x, sensor_y;
        _iq gx, gy;
        if (board_imu_read_mg(&sensor_x, &sensor_y) == ESP_OK) {
            gx = gravity_update(&x, sensor_y, imu_seeded);
            gy = gravity_update(&y, -sensor_x, imu_seeded);
            imu_seeded = true;
        } else {
            const unsigned direction = (unsigned)((esp_timer_get_time() - demo_start) / 2000000) % 4u;
            gx = demo_gravity[direction][0];
            gy = demo_gravity[direction][1];
            imu_seeded = false;
        }
        const int64_t start = esp_timer_get_time();
        Fluid_Step(gx, gy);
        sim_us += esp_timer_get_time() - start;
        const unsigned lit = fluid_render_frame();
        if (display) {
            LedMatrix_Flush();
        }
        if (++frames == REPORT_FRAMES) {
            const int64_t now = esp_timer_get_time();
            ESP_LOGI(TAG, "frames=%" PRIu32 " fps=%" PRId64 " sim_us=%" PRId64 " lit=%u gravity=%s",
                     Fluid_GetFrameCount(), frames * 1000000LL / (now - report_start),
                     sim_us / frames, lit, imu_seeded ? "imu" : "demo");
            frames = 0;
            sim_us = 0;
            report_start = now;
        }
        if (xTaskDelayUntil(&wake, pdMS_TO_TICKS(FRAME_PERIOD_MS)) == pdFALSE) {
            /* Yield even if software fixed-point math misses the frame budget. */
            vTaskDelay(1);
            wake = xTaskGetTickCount();
        }
    }
}
