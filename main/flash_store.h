#ifndef FLASH_STORE_H
#define FLASH_STORE_H

#include <stdint.h>

/* Offsets in the ESP-IDF fluid_assets partition. Every erase boundary is 4 KiB. */
#define FLASH_STORE_BASE       0x0000u
#define FLASH_STORE_SECTOR     0x1000u
#define FLASH_REG_GLYPH        0x0000u
#define FLASH_REG_SETTINGS     0x2000u
#define FLASH_REG_TEXT         0x3000u
#define FLASH_REG_ANIM0         0x5000u
#define FLASH_REG_ANIM1         0xA000u
#define FLASH_REG_TEST          0xD000u
#define FLASH_REG_LIMIT         0x10000u

#if (FLASH_REG_GLYPH + 2u * FLASH_STORE_SECTOR != FLASH_REG_SETTINGS) || \
    (FLASH_REG_SETTINGS + FLASH_STORE_SECTOR != FLASH_REG_TEXT) || \
    (FLASH_REG_TEXT + 2u * FLASH_STORE_SECTOR != FLASH_REG_ANIM0) || \
    (FLASH_REG_ANIM0 + 5u * FLASH_STORE_SECTOR != FLASH_REG_ANIM1) || \
    (FLASH_REG_ANIM1 + 3u * FLASH_STORE_SECTOR != FLASH_REG_TEST) || \
    (FLASH_REG_TEST + FLASH_STORE_SECTOR > FLASH_REG_LIMIT)
#error "Invalid fluid_assets erase boundaries"
#endif

uint8_t FlashStore_Init(void);
const uint8_t *FlashStore_View(uint32_t addr, uint32_t len);
uint8_t FlashStore_Erase(uint32_t addr, uint32_t nSectors);
uint8_t FlashStore_Write(uint32_t addr, const uint8_t *data, uint32_t len);
uint8_t FlashStore_Verify(uint32_t addr, const uint8_t *data, uint32_t len);
uint16_t FlashStore_Crc16(uint16_t crc, const uint8_t *p, uint32_t len);

#define FLASH_SETTINGS_MAGIC    (0x5EC7u)
#define FLASH_SETTINGS_VERSION  (1u)

typedef struct {
    uint8_t cat;            /* 上次大类（route_cat_t）*/
    uint8_t item[4];        /* 每个大类各自上次的小类 */
    uint8_t bc;             /* 亮度（当前只记录，不自动恢复）*/
} flash_settings_t;

/* 读设置记录。返回 1 = 有效（*out 已填），0 = 没存过 / 校验失败（*out 不动）。 */
uint8_t FlashStore_SettingsLoad(flash_settings_t *out);

/* 写设置记录（擦扇区 → 写 → 读回校验）。返回 1 = 成功。 */
uint8_t FlashStore_SettingsSave(const flash_settings_t *in);

#endif /* FLASH_STORE_H */
