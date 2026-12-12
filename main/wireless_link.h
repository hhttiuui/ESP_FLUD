#ifndef WIRELESS_LINK_H
#define WIRELESS_LINK_H

#include <stdbool.h>
#include <stdint.h>
#include "vcmd.h"

typedef enum {
    LINK_UNKNOWN,
    LINK_PENDING,
    LINK_DONE,
    LINK_FAILED,
} wireless_status_t;

void WirelessLink_Start(void);
void WirelessLink_Tick(void);
bool WirelessLink_Submit(vcmd_source_t source, const uint8_t *bytes, uint16_t length, uint32_t *id);
wireless_status_t WirelessLink_Status(uint32_t id);

#endif
