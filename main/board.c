#include "board.h"

#include "battery.h"
#include "key.h"
#include "power.h"
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "driver/usb_serial_jtag.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_check.h"
#include "sdkconfig.h"

static const char *const TAG = "fluid_board";
static spi_device_handle_t panel;
static spi_device_handle_t imu;
static adc_oneshot_unit_handle_t battery_adc;
static adc_cali_handle_t battery_cali;
static adc_channel_t battery_channel;
static bool usb_ready;
static bool led_on;
static bool power_ready;
static bool keys_ready;
static bool status_led_ready;

#ifdef CONFIG_FLUID_USE_KEYS
static const int key_gpio[KEY_NUM] = {
    CONFIG_FLUID_KEY1_GPIO, CONFIG_FLUID_KEY2_GPIO, CONFIG_FLUID_KEY3_GPIO,
};
#else
static const int key_gpio[KEY_NUM] = {-1, -1, -1};
#endif

static bool add_pin(uint32_t *used, int pin)
{
    if (pin == -1) {
        return true;
    }
    /* GPIO18/19 are for USB. GPIO11–17 are excluded from this module pinout. */
    if (!GPIO_IS_VALID_OUTPUT_GPIO(pin) || (pin >= 11 && pin <= 19) ||
        (*used & (1u << pin))) {
        return false;
    }
    *used |= 1u << pin;
    return true;
}

static bool pins_valid(void)
{
    uint32_t used = 0;
    for (unsigned i = 0; i < KEY_NUM; ++i) {
        if (!add_pin(&used, key_gpio[i])) {
            return false;
        }
    }
    if (!add_pin(&used, CONFIG_FLUID_POWER_HOLD_GPIO) ||
        !add_pin(&used, CONFIG_FLUID_STATUS_LED_GPIO)) {
        return false;
    }
#ifdef CONFIG_FLUID_USE_BAT_ADC
    if (!add_pin(&used, CONFIG_FLUID_BAT_ADC_GPIO)) {
        return false;
    }
#endif
#ifdef CONFIG_FLUID_USE_SPI
    if (CONFIG_FLUID_SPI_PANEL_CS >= 0 || CONFIG_FLUID_SPI_IMU_CS >= 0) {
        if (!add_pin(&used, CONFIG_FLUID_SPI_SCLK) ||
            !add_pin(&used, CONFIG_FLUID_SPI_MOSI) ||
            !add_pin(&used, CONFIG_FLUID_SPI_PANEL_CS) ||
            !add_pin(&used, CONFIG_FLUID_SPI_IMU_CS)) {
            return false;
        }
        if (CONFIG_FLUID_SPI_IMU_CS >= 0 &&
            (CONFIG_FLUID_SPI_MISO < 0 || !add_pin(&used, CONFIG_FLUID_SPI_MISO))) {
            return false;
        }
    }
#endif
    return true;
}

static esp_err_t configure_output(int pin, int level)
{
    if (pin < 0) {
        return ESP_OK;
    }
    ESP_RETURN_ON_ERROR(gpio_set_level(pin, level), TAG, "set initial output level");
    return gpio_set_direction(pin, GPIO_MODE_OUTPUT);
}

#ifdef CONFIG_FLUID_USE_BAT_ADC
static esp_err_t battery_adc_init(void)
{
    adc_unit_t unit;
    ESP_RETURN_ON_ERROR(adc_oneshot_io_to_channel(CONFIG_FLUID_BAT_ADC_GPIO, &unit, &battery_channel),
                        TAG, "ADC pin");
    if (unit != ADC_UNIT_1) {
        return ESP_ERR_INVALID_ARG;
    }

    const adc_oneshot_unit_init_cfg_t unit_config = {.unit_id = unit};
    const adc_oneshot_chan_cfg_t channel_config = {.atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_12};
    const adc_cali_curve_fitting_config_t cali_config = {
        .unit_id = unit, .chan = battery_channel, .atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_12,
    };
    ESP_RETURN_ON_ERROR(adc_oneshot_new_unit(&unit_config, &battery_adc), TAG, "ADC1 init");
    esp_err_t err = adc_oneshot_config_channel(battery_adc, battery_channel, &channel_config);
    if (err == ESP_OK) {
        err = adc_cali_create_scheme_curve_fitting(&cali_config, &battery_cali);
    }
    if (err != ESP_OK) {
        adc_oneshot_del_unit(battery_adc);
        battery_adc = NULL;
    }
    return err;
}
#endif

esp_err_t board_init(void)
{
    if (!pins_valid()) {
        return ESP_ERR_INVALID_ARG;
    }
    ESP_RETURN_ON_ERROR(configure_output(CONFIG_FLUID_POWER_HOLD_GPIO, 1), TAG, "power hold");
    power_ready = CONFIG_FLUID_POWER_HOLD_GPIO >= 0;

#ifdef CONFIG_FLUID_USE_SPI
    /* Keep both slaves deselected from app startup until SPI2 owns their CS pins. */
    ESP_RETURN_ON_ERROR(configure_output(CONFIG_FLUID_SPI_IMU_CS, 1), TAG, "IMU chip select");
    ESP_RETURN_ON_ERROR(configure_output(CONFIG_FLUID_SPI_PANEL_CS, 1), TAG, "panel chip select");
#endif

    usb_serial_jtag_driver_config_t usb = {.rx_buffer_size = 16384, .tx_buffer_size = 1024};
    usb_ready = usb_serial_jtag_driver_install(&usb) == ESP_OK;

    ESP_RETURN_ON_ERROR(configure_output(CONFIG_FLUID_STATUS_LED_GPIO, 0), TAG, "status LED");

    status_led_ready = CONFIG_FLUID_STATUS_LED_GPIO >= 0;

    uint64_t key_mask = 0;
    for (unsigned i = 0; i < KEY_NUM; ++i) {
        if (key_gpio[i] >= 0) {
            key_mask |= UINT64_C(1) << key_gpio[i];
        }
    }
    if (key_mask) {
        const gpio_config_t input = {.pin_bit_mask = key_mask, .mode = GPIO_MODE_INPUT,
                                    .pull_up_en = GPIO_PULLUP_ENABLE};
        ESP_RETURN_ON_ERROR(gpio_config(&input), TAG, "buttons");
        keys_ready = true;
    }
#ifdef CONFIG_FLUID_USE_BAT_ADC
    ESP_RETURN_ON_ERROR(battery_adc_init(), TAG, "battery ADC calibration");
#endif
#ifdef CONFIG_FLUID_USE_SPI
    if (CONFIG_FLUID_SPI_PANEL_CS < 0 && CONFIG_FLUID_SPI_IMU_CS < 0) {
        return ESP_OK;
    }
    const spi_bus_config_t bus = {
        .mosi_io_num = CONFIG_FLUID_SPI_MOSI,
        .miso_io_num = CONFIG_FLUID_SPI_IMU_CS >= 0 ? CONFIG_FLUID_SPI_MISO : -1,
        .sclk_io_num = CONFIG_FLUID_SPI_SCLK,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = 64,
    };
    ESP_RETURN_ON_ERROR(spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_DISABLED), TAG, "SPI2 init");

    if (CONFIG_FLUID_SPI_PANEL_CS >= 0) {
        const spi_device_interface_config_t config = {
            .mode = 0, .clock_speed_hz = 2000000, .spics_io_num = CONFIG_FLUID_SPI_PANEL_CS,
            .queue_size = 1, .flags = SPI_DEVICE_HALFDUPLEX,
            .cs_ena_pretrans = 1, .cs_ena_posttrans = 10, /* 5 us CSB hold. */
        };
        ESP_RETURN_ON_ERROR(spi_bus_add_device(SPI2_HOST, &config, &panel), TAG, "panel SPI device");
    }
    if (CONFIG_FLUID_SPI_IMU_CS >= 0) {
        const spi_device_interface_config_t config = {
            .mode = 0, .clock_speed_hz = 2000000, .spics_io_num = CONFIG_FLUID_SPI_IMU_CS,
            .queue_size = 1,
        };
        ESP_RETURN_ON_ERROR(spi_bus_add_device(SPI2_HOST, &config, &imu), TAG, "IMU SPI device");
    }
#endif
    return usb_ready ? ESP_OK : ESP_ERR_INVALID_STATE;
}

bool board_has_panel(void)
{
    return panel != NULL;
}

esp_err_t board_panel_write(const uint8_t *data, size_t length)
{
    if (!panel) {
        return ESP_ERR_INVALID_STATE;
    }
    spi_transaction_t transaction = {.length = length * 8, .tx_buffer = data};
    return spi_device_polling_transmit(panel, &transaction);
}

esp_err_t board_imu_transfer(uint8_t reg, uint8_t *data, size_t length, uint8_t value)
{
    if (!imu) {
        return ESP_ERR_INVALID_STATE;
    }
    uint8_t tx[15] = {reg, value};
    uint8_t rx[sizeof(tx)];
    if (length >= sizeof(tx) || (!data && length != 1)) {
        return ESP_ERR_INVALID_SIZE;
    }
    if (data) {
        tx[0] |= 0x80u;
    }
    spi_transaction_t transaction = {
        .length = (length + 1) * 8, .tx_buffer = tx, .rx_buffer = data ? rx : NULL,
    };
    const esp_err_t err = spi_device_polling_transmit(imu, &transaction);
    if (err == ESP_OK && data) {
        for (size_t i = 0; i < length; ++i) {
            data[i] = rx[i + 1];
        }
    }
    return err;
}

bool board_key_pressed(unsigned key)
{
    return keys_ready && key < KEY_NUM && key_gpio[key] >= 0 && gpio_get_level(key_gpio[key]) == 0;
}

bool board_has_power_hold(void)
{
    return power_ready;
}

void Power_Hold(void)
{
    if (power_ready) {
        gpio_set_level(CONFIG_FLUID_POWER_HOLD_GPIO, 1);
    }
}

void Power_Release(void)
{
    if (power_ready) {
        gpio_set_level(CONFIG_FLUID_POWER_HOLD_GPIO, 0);
    }
}

void board_status_led_toggle(void)
{
    if (status_led_ready) {
        led_on = !led_on;
        gpio_set_level(CONFIG_FLUID_STATUS_LED_GPIO, led_on);
    }
}

bool board_has_battery(void)
{
    return battery_adc != NULL;
}

uint16_t board_battery_raw(void)
{
    int raw;
    if (!battery_adc || adc_oneshot_read(battery_adc, battery_channel, &raw) != ESP_OK) {
        return BAT_ADC_RAW_ERROR;
    }
    return (uint16_t)raw;
}

uint32_t board_battery_mv(uint16_t raw)
{
    int mv;
    if (!battery_cali || raw == BAT_ADC_RAW_ERROR ||
        adc_cali_raw_to_voltage(battery_cali, raw, &mv) != ESP_OK || mv <= 0) {
        return 0;
    }
#ifdef CONFIG_FLUID_USE_BAT_ADC
    return (uint32_t)mv * CONFIG_FLUID_BAT_DIV_NUM / CONFIG_FLUID_BAT_DIV_DEN;
#else
    return 0;
#endif
}

bool board_serial_read_byte(uint8_t *byte)
{
    static uint8_t buffer[128];
    static int next, count;
    if (!usb_ready) {
        return false;
    }
    if (next >= count) {
        next = 0;
        count = usb_serial_jtag_read_bytes(buffer, sizeof(buffer), 0);
        if (count <= 0) {
            return false;
        }
    }
    *byte = buffer[next++];
    return true;
}

bool board_serial_write(const uint8_t *data, size_t length)
{
    return usb_ready && usb_serial_jtag_write_bytes(data, length, 0) == (int)length;
}
