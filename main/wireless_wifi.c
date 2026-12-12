#include "sdkconfig.h"

#ifdef CONFIG_FLUID_WIFI_IMAGES
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "esp_check.h"
#include "esp_event.h"
#include "esp_http_server.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "wireless_link.h"

extern const unsigned char page_start[] asm("_binary_studio_gzip_start");
extern const unsigned char page_end[] asm("_binary_studio_gzip_end");

static esp_err_t page_get(httpd_req_t *req)
{
    httpd_resp_set_type(req, "text/html; charset=utf-8");
    httpd_resp_set_hdr(req, "Content-Encoding", "gzip");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    return httpd_resp_send(req, (const char *)page_start, page_end - page_start);
}

static esp_err_t link_get(httpd_req_t *req)
{
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    return httpd_resp_sendstr(req, "ESP-FLUID");
}

static esp_err_t packet_post(httpd_req_t *req)
{
    uint8_t body[VCMD_PACKET_MAX];
    if (req->content_len == 0 || req->content_len > sizeof(body)) {
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid packet length");
    }
    char type[40];
    if (httpd_req_get_hdr_value_str(req, "Content-Type", type, sizeof(type)) != ESP_OK ||
        strcmp(type, "application/octet-stream") != 0) {
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Expected binary request");
    }
    for (size_t pos = 0; pos < req->content_len;) {
        int count = httpd_req_recv(req, (char *)&body[pos], req->content_len - pos);
        if (count <= 0) {
            return ESP_FAIL;
        }
        pos += (size_t)count;
    }

    uint32_t id;
    if (!WirelessLink_Submit(VCMD_WIFI, body, req->content_len, &id)) {
        httpd_resp_set_status(req, "409 Conflict");
        return httpd_resp_sendstr(req, "A packet is already pending");
    }
    char response[36];
    snprintf(response, sizeof(response), "{\"id\":%" PRIu32 "}", id);
    httpd_resp_set_type(req, "application/json");
    return httpd_resp_sendstr(req, response);
}

static esp_err_t status_get(httpd_req_t *req)
{
    char query[24], value[12];
    if (httpd_req_get_url_query_str(req, query, sizeof(query)) != ESP_OK ||
        httpd_query_key_value(query, "id", value, sizeof(value)) != ESP_OK ||
        value[0] < '0' || value[0] > '9' || strspn(value, "0123456789") != strlen(value)) {
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Missing valid id");
    }
    unsigned long long id = strtoull(value, NULL, 10);
    if (id == 0 || id > UINT32_MAX) {
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid id");
    }
    wireless_status_t status = WirelessLink_Status((uint32_t)id);
    char response[22];
    snprintf(response, sizeof(response), "{\"status\":%d}", (int)status);
    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    return httpd_resp_sendstr(req, response);
}

esp_err_t WirelessLink_StartWifi(void)
{
    const char *tag = "image_wifi";
    const char *ssid = CONFIG_FLUID_WIFI_SSID;
    const char *password = CONFIG_FLUID_WIFI_PASSWORD;
    size_t ssid_len = strlen(ssid), password_len = strlen(password);
    wifi_config_t ap = {0};
    if (!ssid_len || ssid_len > sizeof(ap.ap.ssid) ||
        password_len < 8 || password_len >= sizeof(ap.ap.password)) {
        return ESP_ERR_INVALID_ARG;
    }
    memcpy(ap.ap.ssid, ssid, ssid_len);
    memcpy(ap.ap.password, password, password_len);
    ap.ap.ssid_len = ssid_len;
    ap.ap.channel = 1;
    ap.ap.authmode = WIFI_AUTH_WPA2_PSK;
    ap.ap.max_connection = 1;

    ESP_RETURN_ON_ERROR(esp_netif_init(), tag, "netif");
    ESP_RETURN_ON_ERROR(esp_event_loop_create_default(), tag, "event loop");
    if (!esp_netif_create_default_wifi_ap()) {
        return ESP_ERR_NO_MEM;
    }
    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    ESP_RETURN_ON_ERROR(esp_wifi_init(&init), tag, "Wi-Fi init");
    ESP_RETURN_ON_ERROR(esp_wifi_set_storage(WIFI_STORAGE_RAM), tag, "Wi-Fi storage");
    ESP_RETURN_ON_ERROR(esp_wifi_set_mode(WIFI_MODE_AP), tag, "AP mode");
    ESP_RETURN_ON_ERROR(esp_wifi_set_config(WIFI_IF_AP, &ap), tag, "AP config");
    ESP_RETURN_ON_ERROR(esp_wifi_start(), tag, "AP start");

    static const httpd_uri_t routes[] = {
        {.uri = "/", .method = HTTP_GET, .handler = page_get},
        {.uri = "/api/link", .method = HTTP_GET, .handler = link_get},
        {.uri = "/api/packet", .method = HTTP_POST, .handler = packet_post},
        {.uri = "/api/packet", .method = HTTP_GET, .handler = status_get},
    };
    httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
    cfg.lru_purge_enable = true;
    httpd_handle_t server = NULL;
    esp_err_t err = httpd_start(&server, &cfg);
    for (unsigned i = 0; err == ESP_OK && i < sizeof(routes) / sizeof(routes[0]); ++i) {
        err = httpd_register_uri_handler(server, &routes[i]);
    }
    if (err != ESP_OK) {
        if (server) {
            httpd_stop(server);
        }
        esp_wifi_stop();
    }
    return err;
}
#endif
