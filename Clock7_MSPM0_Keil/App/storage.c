#include "storage.h"
#include "ti_msp_dl_config.h"
#include <string.h>
#define SLOT0 0x0007F800u
#define SLOT1 0x0007FC00u
#define MAGIC 0x43374D30u
#define COMMIT 0x51AFC037u
typedef struct
{
    uint32_t w[16];
} Record;
static uint32_t crc(const uint32_t *p, unsigned words)
{
    uint32_t c = 0xFFFFFFFFu;
    unsigned i, b;
    for (i = 0; i < words * 4; i++)
    {
        c ^= ((const uint8_t *)p)[i];
        for (b = 0; b < 8; b++)
            c = (c >> 1) ^ ((c & 1) ? 0xEDB88320u : 0);
    }
    return ~c;
}
static bool valid(const Record *r)
{
    C7Config cfg;
    if (r->w[0] != MAGIC || r->w[1] != 1 || r->w[15] != COMMIT || r->w[14] != crc(r->w, 14))
        return false;
    memcpy(&cfg, &r->w[3], sizeof(cfg));
    return c7_config_valid(&cfg);
}
static const Record *latest(void)
{
    const Record *a = (const Record *)SLOT0, *b = (const Record *)SLOT1;
    bool va = valid(a), vb = valid(b);
    if (!va)
        return vb ? b : 0;
    if (!vb)
        return a;
    return (int32_t)(b->w[2] - a->w[2]) > 0 ? b : a;
}
bool storage_load(C7Config *cfg)
{
    const Record *r = latest();
    if (!r)
    {
        c7_defaults(cfg);
        return false;
    }
    memcpy(cfg, &r->w[3], sizeof(*cfg));
    return true;
}
bool storage_save(const C7Config *cfg)
{
    Record r;
    const Record *old;
    uint32_t address, irq;
    DL_FLASHCTL_COMMAND_STATUS st;
    if (!c7_config_valid(cfg))
        return false;
    old = latest();
    if (old && !memcmp(&old->w[3], cfg, sizeof(*cfg)))
        return true;
    memset(&r, 0, sizeof(r));
    r.w[0] = MAGIC;
    r.w[1] = 1;
    r.w[2] = old ? old->w[2] + 1 : 1;
    memcpy(&r.w[3], cfg, sizeof(*cfg));
    r.w[14] = crc(r.w, 14);
    r.w[15] = COMMIT;
    address = old == (const Record *)SLOT0 ? SLOT1 : SLOT0;
    irq = __get_PRIMASK();
    __disable_irq();
    DL_FlashCTL_executeClearStatus(FLASHCTL);
    DL_FlashCTL_unprotectSector(FLASHCTL, address, DL_FLASHCTL_REGION_SELECT_MAIN);
    st = DL_FlashCTL_eraseMemoryFromRAM(FLASHCTL, address, DL_FLASHCTL_COMMAND_SIZE_SECTOR);
    if (st == DL_FLASHCTL_COMMAND_STATUS_PASSED)
    {
        DL_FlashCTL_executeClearStatus(FLASHCTL);
        DL_FlashCTL_unprotectSector(FLASHCTL, address, DL_FLASHCTL_REGION_SELECT_MAIN);
        st = DL_FlashCTL_programMemoryBlockingFromRAM64WithECCGenerated(
            FLASHCTL, address, r.w, 16, DL_FLASHCTL_REGION_SELECT_MAIN);
    }
    __set_PRIMASK(irq);
    return st == DL_FLASHCTL_COMMAND_STATUS_PASSED && valid((const Record *)address) &&
           !memcmp((const void *)address, &r, sizeof(r));
}
