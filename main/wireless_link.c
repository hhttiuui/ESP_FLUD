#include "wireless_link.h"

#include "sdkconfig.h"
#if defined(CONFIG_FLUID_WIFI_IMAGES) || defined(CONFIG_FLUID_BLE_IMAGES)
#include <string.h>
#include "esp_err.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "nvs_flash.h"

esp_err_t WirelessLink_StartWifi(void);
esp_err_t WirelessLink_StartBle(void);

#define LINK_RESULT_COUNT 4u

static portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;
static wireless_status_t results[LINK_RESULT_COUNT];
static uint32_t sequence;
static vcmd_source_t origin;
static uint16_t packet_length;
static uint8_t packet[VCMD_PACKET_MAX];

bool WirelessLink_Submit(vcmd_source_t source, const uint8_t *bytes, uint16_t length, uint32_t *id)
{
    if (!bytes || !id || length == 0 || length > sizeof(packet)) {
        return false;
    }
    portENTER_CRITICAL(&lock);
    if (results[sequence % LINK_RESULT_COUNT] == LINK_PENDING) {
        portEXIT_CRITICAL(&lock);
        return false;
    }
    if (++sequence == 0) {
        memset(results, 0, sizeof(results));
        sequence = 1;
    }
    memcpy(packet, bytes, length);
    packet_length = length;
    origin = source;
    results[sequence % LINK_RESULT_COUNT] = LINK_PENDING;
    *id = sequence;
    portEXIT_CRITICAL(&lock);
    return true;
}

wireless_status_t WirelessLink_Status(uint32_t id)
{
    wireless_status_t result = LINK_UNKNOWN;
    portENTER_CRITICAL(&lock);
    if (id != 0 && id <= sequence && sequence - id < LINK_RESULT_COUNT) {
        result = results[id % LINK_RESULT_COUNT];
    }
    portEXIT_CRITICAL(&lock);
    return result;
}

void WirelessLink_Tick(void)
{
    portENTER_CRITICAL(&lock);
    const bool pending = results[sequence % LINK_RESULT_COUNT] == LINK_PENDING;
    portEXIT_CRITICAL(&lock);
    if (!pending) {
        return;
    }

    /* While pending, producers cannot mutate the record. Execute in the app task. */
    const bool ok = VCMD_ReceivePacket(origin, packet, packet_length);

    portENTER_CRITICAL(&lock);
    results[sequence % LINK_RESULT_COUNT] = ok ? LINK_DONE : LINK_FAILED;
    portEXIT_CRITICAL(&lock);
}

void WirelessLink_Start(void)
{
    const char *tag = "wireless_link";
    esp_err_t err = nvs_flash_init();
    if (err != ESP_OK) {
        ESP_LOGE(tag, "NVS init: %s", esp_err_to_name(err));
        return;
    }
#ifdef CONFIG_FLUID_WIFI_IMAGES
    err = WirelessLink_StartWifi();
    if (err != ESP_OK) {
        ESP_LOGE(tag, "Wi-Fi command link: %s", esp_err_to_name(err));
    }
#endif
#ifdef CONFIG_FLUID_BLE_IMAGES
    err = WirelessLink_StartBle();
    if (err != ESP_OK) {
        ESP_LOGE(tag, "BLE command link: %s", esp_err_to_name(err));
    }
#endif
}
#else
void WirelessLink_Start(void) {}
void WirelessLink_Tick(void) {}
#endif
