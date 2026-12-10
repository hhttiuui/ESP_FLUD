#include "flash_store.h"

#include <string.h>
#include "esp_partition.h"

static const esp_partition_t *assets;
static const uint8_t *asset_view;
static esp_partition_mmap_handle_t mapping;

uint8_t FlashStore_Init(void)
{
    const void *view;
    assets = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, "fluid_assets");
    if (!assets || assets->size < FLASH_REG_LIMIT ||
        esp_partition_mmap(assets, 0, FLASH_REG_LIMIT, ESP_PARTITION_MMAP_DATA, &view, &mapping) != ESP_OK) {
        assets = NULL;
        return 0u;
    }
    asset_view = view;
    return 1u;
}

const uint8_t *FlashStore_View(uint32_t addr, uint32_t len)
{
    if (!asset_view || addr >= FLASH_REG_LIMIT || len > FLASH_REG_LIMIT - addr) {
        return NULL;
    }
    return asset_view + addr;
}

uint8_t FlashStore_Erase(uint32_t addr, uint32_t nSectors)
{
    if (!nSectors || addr % FLASH_STORE_SECTOR != 0u || addr >= FLASH_REG_LIMIT ||
        nSectors > (FLASH_REG_LIMIT - addr) / FLASH_STORE_SECTOR || !assets) {
        return 0u;
    }
    return esp_partition_erase_range(assets, addr, nSectors * FLASH_STORE_SECTOR) == ESP_OK;
}

uint8_t FlashStore_Write(uint32_t addr, const uint8_t *p, uint32_t len)
{
    if (!p || !len || !FlashStore_View(addr, len)) {
        return 0u;
    }
    return esp_partition_write(assets, addr, p, len) == ESP_OK;
}

uint8_t FlashStore_Verify(uint32_t addr, const uint8_t *p, uint32_t len)
{
    const uint8_t *view = FlashStore_View(addr, len);
    return p && view && memcmp(view, p, len) == 0;
}
