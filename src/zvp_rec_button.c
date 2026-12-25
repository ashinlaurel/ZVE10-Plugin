#include "zvp_rec_button.h"
#include "zvp_core.h"

#include <errno.h>
#include <string.h>

typedef struct zvp_recbtn_cfg_disk {
    uint32_t magic;
    uint16_t version;
    uint8_t  enabled;
    uint8_t  reserved;
    uint8_t  action[ZVP_RECBTN_SLOT_COUNT];
    uint32_t checksum;
} zvp_recbtn_cfg_disk_t;

_Static_assert(sizeof(zvp_recbtn_cfg_disk_t) == 16u, "REC button cfg layout must stay 16 bytes");

static uint32_t cfg_checksum(const zvp_recbtn_cfg_disk_t *c)
{
    uint32_t h = c->magic ^ ((uint32_t)c->version << 16u) ^ c->enabled;
    for (uint32_t i = 0u; i < (uint32_t)ZVP_RECBTN_SLOT_COUNT; ++i) {
        h = (h ^ c->action[i]) * 0x01000193u;
    }
    return h;
}

bool zvp_recbtn_action_available(zvp_recbtn_action_t action)
{
    switch (action) {
    case ZVP_RECBTN_NONE:
        return true;
    case ZVP_RECBTN_NEXT_FAVORITE:
    case ZVP_RECBTN_PREV_FAVORITE:
    case ZVP_RECBTN_FILTER_DRAWER:
    case ZVP_RECBTN_QUICK_PANEL:
    case ZVP_RECBTN_FILTER_TOGGLE:
        return ZVP_FEAT_LUT != 0;
    case ZVP_RECBTN_AWB_LOCK:
        return ZVP_FEAT_REC_LOCK != 0;
    case ZVP_RECBTN_SAFETY_SHUTTER:
        return ZVP_FEAT_SAFETY_SHUTTER != 0;
    case ZVP_RECBTN_POSE_GUIDE:
        return ZVP_FEAT_POSE_GUIDE != 0;
    default:
        return false;
    }
}

static void set_defaults(zvp_recbtn_ctx_t *ctx)
{
    ctx->enabled = false;
    const uint8_t press = zvp_recbtn_action_available(ZVP_RECBTN_NEXT_FAVORITE)
                              ? (uint8_t)ZVP_RECBTN_NEXT_FAVORITE : (uint8_t)ZVP_RECBTN_NONE;
    const uint8_t hold = zvp_recbtn_action_available(ZVP_RECBTN_FILTER_DRAWER)
                             ? (uint8_t)ZVP_RECBTN_FILTER_DRAWER : (uint8_t)ZVP_RECBTN_NONE;
    ctx->action[ZVP_RECBTN_SLOT_PHOTO_PRESS] = press;
    ctx->action[ZVP_RECBTN_SLOT_PHOTO_HOLD]  = hold;
    ctx->action[ZVP_RECBTN_SLOT_MOVIE_PRESS] = press;
    ctx->action[ZVP_RECBTN_SLOT_MOVIE_HOLD]  = hold;
}

static void cfg_load(zvp_recbtn_ctx_t *ctx)
{
    if (!ctx->ops.read_file) {
        return;
    }
    zvp_recbtn_cfg_disk_t disk;
    size_t got = 0u;
    if (ctx->ops.read_file(ZVP_RECBTN_CFG_PATH, &disk, sizeof(disk), &got) != 0 ||
        got != sizeof(disk) ||
        disk.magic != ZVP_RECBTN_CFG_MAGIC ||
        disk.version != ZVP_RECBTN_CFG_VERSION ||
        disk.checksum != cfg_checksum(&disk)) {
        return; /* missing or damaged: stock record button */
    }
    ctx->enabled = disk.enabled == 1u;
    for (uint32_t i = 0u; i < (uint32_t)ZVP_RECBTN_SLOT_COUNT; ++i) {
        ctx->action[i] = zvp_recbtn_action_available((zvp_recbtn_action_t)disk.action[i])
                             ? disk.action[i] : (uint8_t)ZVP_RECBTN_NONE;
    }
}

static int cfg_save(const zvp_recbtn_ctx_t *ctx)
{
    if (!ctx->ops.atomic_write_file) {
        return -ENOSYS;
    }
    zvp_recbtn_cfg_disk_t disk;
    memset(&disk, 0, sizeof(disk));
    disk.magic   = ZVP_RECBTN_CFG_MAGIC;
    disk.version = ZVP_RECBTN_CFG_VERSION;
    disk.enabled = ctx->enabled ? 1u : 0u;
    memcpy(disk.action, ctx->action, sizeof(disk.action));
    disk.checksum = cfg_checksum(&disk);
    return ctx->ops.atomic_write_file("/setting/zvp", ZVP_RECBTN_CFG_PATH, &disk, sizeof(disk));
}

void zvp_recbtn_init(zvp_recbtn_ctx_t *ctx, const zvp_recbtn_ops_t *ops)
{
    if (!ctx) {
        return;
    }
    memset(ctx, 0, sizeof(*ctx));
    if (ops) {
        ctx->ops = *ops;
    }
    set_defaults(ctx);
    cfg_load(ctx);
}

int zvp_recbtn_set_enabled(zvp_recbtn_ctx_t *ctx, bool enabled)
{
    if (!ctx) {
        return -EINVAL;
    }
    ctx->enabled = enabled;
    return cfg_save(ctx);
}

int zvp_recbtn_cycle_action(zvp_recbtn_ctx_t *ctx, zvp_recbtn_slot_t slot, int delta)
{
    if (!ctx || (uint32_t)slot >= (uint32_t)ZVP_RECBTN_SLOT_COUNT || delta == 0) {
        return -EINVAL;
    }
    const int n = (int)ZVP_RECBTN_ACTION_COUNT;
    const int step = delta > 0 ? 1 : n - 1;
    int a = (int)ctx->action[slot];
    do {
        a = (a + step) % n;
    } while (!zvp_recbtn_action_available((zvp_recbtn_action_t)a)); /* NONE always ends it */
    ctx->action[slot] = (uint8_t)a;
    return cfg_save(ctx);
}

zvp_recbtn_action_t zvp_recbtn_resolve(const zvp_recbtn_ctx_t *ctx, bool hold,
                                       bool movie_mode, bool recording)
{
    if (!ctx || !ctx->enabled || recording) {
        return ZVP_RECBTN_NONE;
    }
    zvp_recbtn_slot_t slot = movie_mode
        ? (hold ? ZVP_RECBTN_SLOT_MOVIE_HOLD : ZVP_RECBTN_SLOT_MOVIE_PRESS)
        : (hold ? ZVP_RECBTN_SLOT_PHOTO_HOLD : ZVP_RECBTN_SLOT_PHOTO_PRESS);
    return (zvp_recbtn_action_t)ctx->action[slot];
}

int zvp_recbtn_reset_factory(zvp_recbtn_ctx_t *ctx)
{
    if (!ctx) {
        return -EINVAL;
    }
    set_defaults(ctx);
    if (ctx->ops.remove_file) {
        (void)ctx->ops.remove_file(ZVP_RECBTN_CFG_PATH);
    }
    return 0;
}
