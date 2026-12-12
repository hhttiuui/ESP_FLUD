#include "sdkconfig.h"

#ifdef CONFIG_FLUID_BLE_IMAGES
#include <string.h>
#include "esp_err.h"
#include "host/ble_att.h"
#include "host/ble_gap.h"
#include "host/ble_gatt.h"
#include "host/ble_hs.h"
#include "nimble/nimble_port.h"
#include "os/os_mbuf.h"
#include "nimble/nimble_port_freertos.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"
#include "wireless_link.h"

#define SERVICE_UUID BLE_UUID128_DECLARE(0x01,0,0xa3,0x27,0x20,0x0d,0xbe,0x92,0x71,0x49,0x14,0x5b,0x20,0x78,0x57,0xfa)
#define PACKET_UUID BLE_UUID128_DECLARE(0x02,0,0xa3,0x27,0x20,0x0d,0xbe,0x92,0x71,0x49,0x14,0x5b,0x20,0x78,0x57,0xfa)

static uint8_t address_type;
static uint16_t active_connection = BLE_HS_CONN_HANDLE_NONE;
static uint8_t packet[VCMD_PACKET_MAX];
static uint16_t received;
static bool receiving;
static uint32_t request;

static int packet_access(uint16_t conn, uint16_t attr, struct ble_gatt_access_ctxt *ctx, void *arg)
{
    (void)attr;
    (void)arg;
    if (conn != active_connection) {
        return BLE_ATT_ERR_UNLIKELY;
    }
    if (ctx->op == BLE_GATT_ACCESS_OP_READ_CHR) {
        uint8_t status = (uint8_t)WirelessLink_Status(request);
        return os_mbuf_append(ctx->om, &status, 1) == 0 ? 0 : BLE_ATT_ERR_INSUFFICIENT_RES;
    }

    uint8_t buf[20];
    uint16_t len = OS_MBUF_PKTLEN(ctx->om);
    if (!len || len > sizeof(buf) || os_mbuf_copydata(ctx->om, 0, len, buf) != 0) {
        return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
    }
    switch (buf[0]) {
    case 1:
        if (len != 1) {
            return BLE_ATT_ERR_VALUE_NOT_ALLOWED;
        }
        received = 0;
        receiving = true;
        return 0;
    case 2:
        if (!receiving || len < 2 || len - 1u > sizeof(packet) - received) {
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        }
        memcpy(packet + received, buf + 1, len - 1);
        received += len - 1;
        return 0;
    case 3:
        if (len != 1 || !receiving || received == 0) {
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        }
        if (!WirelessLink_Submit(VCMD_BLE, packet, received, &request)) {
            return BLE_ATT_ERR_INSUFFICIENT_RES;
        }
        receiving = false;
        return 0;
    default:
        return BLE_ATT_ERR_VALUE_NOT_ALLOWED;
    }
}

static const struct ble_gatt_svc_def services[] = {
    {
        .type = BLE_GATT_SVC_TYPE_PRIMARY,
        .uuid = SERVICE_UUID,
        .characteristics = (struct ble_gatt_chr_def[]) {
            {
                .uuid = PACKET_UUID,
                .access_cb = packet_access,
                .flags = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_WRITE |
                         BLE_GATT_CHR_F_READ_ENC | BLE_GATT_CHR_F_WRITE_ENC,
            },
            {0}
        },
    },
    {0}
};

static void advertise(void);

static int gap_event(struct ble_gap_event *event, void *arg)
{
    (void)arg;
    switch (event->type) {
    case BLE_GAP_EVENT_CONNECT:
        if (event->connect.status == 0) {
            active_connection = event->connect.conn_handle;
            receiving = false;
            request = 0;
            ble_gap_security_initiate(active_connection);
        } else {
            advertise();
        }
        break;
    case BLE_GAP_EVENT_DISCONNECT:
        active_connection = BLE_HS_CONN_HANDLE_NONE;
        receiving = false;
        request = 0;
        advertise();
        break;
    case BLE_GAP_EVENT_ADV_COMPLETE:
        if (active_connection == BLE_HS_CONN_HANDLE_NONE) {
            advertise();
        }
        break;
    default:
        break;
    }
    return 0;
}

static void advertise(void)
{
    struct ble_hs_adv_fields fields = {
        .flags = BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP,
        .uuids128 = (ble_uuid128_t *)SERVICE_UUID,
        .num_uuids128 = 1,
        .uuids128_is_complete = 1,
    };
    struct ble_gap_adv_params params = {
        .conn_mode = BLE_GAP_CONN_MODE_UND, .disc_mode = BLE_GAP_DISC_MODE_GEN,
    };
    const char *name = ble_svc_gap_device_name();
    const struct ble_hs_adv_fields scan = {
        .name = (const uint8_t *)name,
        .name_len = strlen(name),
        .name_is_complete = 1,
    };
    if (ble_gap_adv_set_fields(&fields) == 0 && ble_gap_adv_rsp_set_fields(&scan) == 0) {
        ble_gap_adv_start(address_type, NULL, BLE_HS_FOREVER, &params, gap_event, NULL);
    }
}

static void synced(void)
{
    if (ble_hs_id_infer_auto(0, &address_type) == 0) {
        advertise();
    }
}

static void host_task(void *arg)
{
    (void)arg;
    nimble_port_run();
    nimble_port_freertos_deinit();
}

esp_err_t WirelessLink_StartBle(void)
{
    esp_err_t err = nimble_port_init();
    if (err != ESP_OK) {
        return err;
    }
    ble_svc_gap_init();
    ble_svc_gatt_init();
    if (ble_svc_gap_device_name_set("ESP-FLUID") != 0 ||
        ble_gatts_count_cfg(services) != 0 || ble_gatts_add_svcs(services) != 0) {
        nimble_port_deinit();
        return ESP_FAIL;
    }
    ble_hs_cfg.sm_io_cap = BLE_HS_IO_NO_INPUT_OUTPUT;
    ble_hs_cfg.sm_sc = 1;
    ble_hs_cfg.sync_cb = synced;
    nimble_port_freertos_init(host_task);
    return ESP_OK;
}
#endif
