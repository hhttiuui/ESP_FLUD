#include <inttypes.h>
#include <stdio.h>
#include <string.h>

#include "driver/usb_serial_jtag.h"
#include "esp_timer.h"
#include "fluid.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"

#define WARMUP_FRAMES 32U
#define GRAVITY_HOLD_FRAMES 64U

static const _iq gravity[][2] = {
    { 0, _IQ(9.8f) },
    { _IQ(9.8f), 0 },
    { 0, _IQ(-9.8f) },
    { _IQ(-9.8f), 0 },
};

static void send_line(const char *line)
{
    const size_t length = strlen(line);
    const TickType_t timeout = pdMS_TO_TICKS(200);
    while (usb_serial_jtag_write_bytes(line, length, timeout) == 0) {
        vTaskDelay(1);
    }
    while (usb_serial_jtag_wait_tx_done(timeout) == ESP_ERR_TIMEOUT) {
        vTaskDelay(1);
    }
}

void FluidBenchmark_Run(void)
{
    usb_serial_jtag_driver_config_t usb_config = USB_SERIAL_JTAG_DRIVER_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(usb_serial_jtag_driver_install(&usb_config));

    /* Match the production fluid scene's default simulation step and pressure iterations. */
    Fluid_Init();
    Fluid_SetDt(_IQ(0.032f));
    Fluid_SetGridIter(12U);
    for (unsigned i = 0; i < WARMUP_FRAMES; ++i) {
        Fluid_Step(gravity[0][0], gravity[0][1]);
        if ((i + 1U) % 8U == 0U) {
            vTaskDelay(1);
        }
    }

    /* Let the serial monitor reopen after a chip reset. */
    vTaskDelay(pdMS_TO_TICKS(2000));

    char line[128];
    snprintf(line, sizeof(line), "# ESP32-C3 %d MHz, %u particles, %ux%u grid, dt=32ms, pressure_iters=12\r\n",
             CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ, NumberOfParticles, CellNumX, CellNumY);
    send_line(line);
    send_line("frame,step_us,solver_fps,loop_fps\r\n");

    const int64_t first_start_us = esp_timer_get_time();
    uint64_t solver_total_us = 0;
    for (uint32_t frame = 1; ; ++frame) {
        const size_t direction = ((frame - 1U) / GRAVITY_HOLD_FRAMES) %
                                 (sizeof(gravity) / sizeof(gravity[0]));
        const _iq ax = gravity[direction][0];
        const _iq ay = gravity[direction][1];

        const int64_t step_start_us = esp_timer_get_time();
        Fluid_Step(ax, ay);
        const int64_t step_end_us = esp_timer_get_time();

        const uint32_t step_us = (uint32_t)(step_end_us - step_start_us);
        solver_total_us += step_us;
        const uint64_t scaled_frames = (uint64_t)frame * 100000000ULL;
        const uint64_t solver_fps = scaled_frames / solver_total_us;
        /* Measured through this step, including completed sends from earlier frames. */
        const uint64_t loop_fps = scaled_frames / (uint64_t)(step_end_us - first_start_us);

        snprintf(line, sizeof(line),
                 "%" PRIu32 ",%" PRIu32 ",%" PRIu64 ".%02" PRIu64 ",%" PRIu64 ".%02" PRIu64 "\r\n",
                 frame, step_us, solver_fps / 100U, solver_fps % 100U,
                 loop_fps / 100U, loop_fps % 100U);
        send_line(line);
        if (frame % 8U == 0U) {
            vTaskDelay(1);
        }
    }
}
