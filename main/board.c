#include "board.h"

#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_check.h"
#include "esp_rom_sys.h"
#include "sdkconfig.h"

#define IMU_WHO_AM_I 0x0Fu
#define IMU_ID 0x6Au
#define IMU_CTRL1_XL 0x10u
#define IMU_CTRL3_C 0x12u
#define IMU_OUTX_L_XL 0x28u
#define IMU_XL_416HZ_2G 0x60u
#define IMU_AUTO_INCREMENT_BDU 0x44u

static const char *const TAG = "fluid_board";
static spi_device_handle_t panel;
static spi_device_handle_t imu;

static esp_err_t imu_transfer(uint8_t reg, uint8_t *read_data, size_t length, uint8_t value)
{
    uint8_t tx[5] = {reg, value};
    uint8_t rx[sizeof(tx)] = {0};
    if (read_data) {
        tx[0] |= 0x80u;
    }

    spi_transaction_t transaction = {
        .length = (length + 1) * 8,
        .tx_buffer = tx,
        .rx_buffer = read_data ? rx : NULL,
    };
    esp_err_t err = spi_device_polling_transmit(imu, &transaction);
    if (err == ESP_OK && read_data) {
        for (size_t i = 0; i < length; ++i) {
            read_data[i] = rx[i + 1];
        }
    }
    return err;
}

#ifdef CONFIG_FLUID_USE_SPI
static esp_err_t imu_init(void)
{
    uint8_t id = 0;
    ESP_RETURN_ON_ERROR(imu_transfer(IMU_WHO_AM_I, &id, 1, 0), TAG, "WHO_AM_I read");
    ESP_LOGI(TAG, "LSM6DS3TR-C WHO_AM_I=0x%02x", id);
    if (id != IMU_ID) {
        return ESP_ERR_NOT_FOUND;
    }

    ESP_RETURN_ON_ERROR(imu_transfer(IMU_CTRL3_C, NULL, 1, 1), TAG, "IMU reset");
    for (unsigned i = 0; i < 30; ++i) {
        uint8_t state = 0;
        ESP_RETURN_ON_ERROR(imu_transfer(IMU_CTRL3_C, &state, 1, 0), TAG, "IMU reset state");
        if (!(state & 1u)) {
            ESP_RETURN_ON_ERROR(imu_transfer(IMU_CTRL3_C, NULL, 1, IMU_AUTO_INCREMENT_BDU), TAG, "IMU BDU and IF_INC");
            ESP_RETURN_ON_ERROR(imu_transfer(IMU_CTRL1_XL, NULL, 1, IMU_XL_416HZ_2G), TAG, "IMU accelerometer setup");
            ESP_RETURN_ON_ERROR(imu_transfer(IMU_CTRL1_XL, &state, 1, 0), TAG, "IMU setup readback");
            return state == IMU_XL_416HZ_2G ? ESP_OK : ESP_ERR_INVALID_RESPONSE;
        }
        esp_rom_delay_us(1000);
    }
    return ESP_ERR_TIMEOUT;
}

static bool spi_pins_valid(void)
{
    const int pins[] = {
        CONFIG_FLUID_SPI_SCLK,
        CONFIG_FLUID_SPI_MOSI,
        CONFIG_FLUID_SPI_IMU_CS >= 0 ? CONFIG_FLUID_SPI_MISO : -1,
        CONFIG_FLUID_SPI_PANEL_CS,
        CONFIG_FLUID_SPI_IMU_CS,
    };
    if (CONFIG_FLUID_SPI_IMU_CS >= 0 && CONFIG_FLUID_SPI_MISO < 0) {
        return false;
    }
    uint32_t used = 0;
    for (size_t i = 0; i < sizeof(pins) / sizeof(pins[0]); ++i) {
        int pin = pins[i];
        if (pin == -1) {
            continue;
        }
        /* Reserve the module Flash pins and the native USB pair. */
        if (!GPIO_IS_VALID_OUTPUT_GPIO(pin) || (pin >= 11 && pin <= 19) ||
            (used & (1u << pin))) {
            return false;
        }
        used |= 1u << pin;
    }
    return true;
}
#endif

esp_err_t board_init(void)
{
#ifdef CONFIG_FLUID_USE_SPI
    if (CONFIG_FLUID_SPI_PANEL_CS < 0 && CONFIG_FLUID_SPI_IMU_CS < 0) {
        return ESP_OK;
    }
    if (!spi_pins_valid()) {
        return ESP_ERR_INVALID_ARG;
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
        const spi_device_interface_config_t panel_config = {
            .mode = 0,
            .clock_speed_hz = 2000000,
            .spics_io_num = CONFIG_FLUID_SPI_PANEL_CS,
            .queue_size = 1,
            .flags = SPI_DEVICE_HALFDUPLEX,
            .cs_ena_pretrans = 1,
            .cs_ena_posttrans = 10, /* Hold CSB low for 5 us at 2 MHz. */
        };
        ESP_RETURN_ON_ERROR(spi_bus_add_device(SPI2_HOST, &panel_config, &panel), TAG, "panel SPI device");
    }

    if (CONFIG_FLUID_SPI_IMU_CS >= 0) {
        const spi_device_interface_config_t imu_config = {
            .mode = 0,
            .clock_speed_hz = 2000000,
            .spics_io_num = CONFIG_FLUID_SPI_IMU_CS,
            .queue_size = 1,
        };
        esp_err_t err = spi_bus_add_device(SPI2_HOST, &imu_config, &imu);
        if (err == ESP_OK) {
            esp_rom_delay_us(10000);
            err = imu_init();
        }
        if (err != ESP_OK) {
            if (imu) {
                spi_bus_remove_device(imu);
                imu = NULL;
            }
            ESP_LOGW(TAG, "IMU unavailable (%s), using demo gravity", esp_err_to_name(err));
        }
    }
#else
    ESP_LOGI(TAG, "External SPI disabled; enable it in SDK Configuration Editor after wiring");
#endif
    return ESP_OK;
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
    spi_transaction_t transaction = {
        .length = length * 8,
        .tx_buffer = data,
    };
    return spi_device_polling_transmit(panel, &transaction);
}

static int32_t accel_mg(const uint8_t data[2])
{
    const int16_t raw = (int16_t)((uint16_t)data[0] | ((uint16_t)data[1] << 8));
    return (raw * 61) / 1000;
}

esp_err_t board_imu_read_mg(int32_t *x, int32_t *y)
{
    if (!imu) {
        return ESP_ERR_INVALID_STATE;
    }
    uint8_t data[4];
    const esp_err_t err = imu_transfer(IMU_OUTX_L_XL, data, sizeof(data), 0);
    if (err == ESP_OK) {
        *x = accel_mg(&data[0]);
        *y = accel_mg(&data[2]);
    }
    return err;
}
