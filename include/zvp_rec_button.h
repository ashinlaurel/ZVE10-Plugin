#ifndef ZVP_REC_BUTTON_H
#define ZVP_REC_BUTTON_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * 机顶 REC (MOVIE) 键自定义 / Programmable top REC button
 *
 * Runtime interception only. The physical key 0x150104C0 is swallowed before
 * Sony code sees it and a plugin action runs instead. The key's Backup slots
 * (0x010709A7 / 0x01071CE7) are never read or written (issue #88), so removing
 * or bypassing the plugin always gives the stock record button back.
 *
 * Settings live in their own small file, so zvp_prefs.bin keeps its layout.
 * ========================================================================== */

#define ZVP_RECBTN_CFG_PATH    "/setting/zvp/zvp_rec_button.cfg"
#define ZVP_RECBTN_CFG_MAGIC   0x4E544252u /* "RBTN" */
#define ZVP_RECBTN_CFG_VERSION 1u

/* Stored on disk: append only. */
typedef enum zvp_recbtn_action {
    ZVP_RECBTN_NONE           = 0,
    ZVP_RECBTN_NEXT_FAVORITE  = 1,
    ZVP_RECBTN_PREV_FAVORITE  = 2,
    ZVP_RECBTN_FILTER_DRAWER  = 3,
    ZVP_RECBTN_FILTER_TOGGLE  = 4,
    ZVP_RECBTN_AWB_LOCK       = 5,
    ZVP_RECBTN_SAFETY_SHUTTER = 6,
    ZVP_RECBTN_POSE_GUIDE     = 7,
    ZVP_RECBTN_QUICK_PANEL    = 8, /* was the full-screen filter picker */
    ZVP_RECBTN_ACTION_COUNT   = 9
} zvp_recbtn_action_t;

typedef enum zvp_recbtn_slot {
    ZVP_RECBTN_SLOT_PHOTO_PRESS = 0,
    ZVP_RECBTN_SLOT_PHOTO_HOLD  = 1,
    ZVP_RECBTN_SLOT_MOVIE_PRESS = 2,
    ZVP_RECBTN_SLOT_MOVIE_HOLD  = 3,
    ZVP_RECBTN_SLOT_COUNT       = 4
} zvp_recbtn_slot_t;

typedef struct zvp_recbtn_ops {
    int  (*read_file)(const char *path, void *buf, size_t cap, size_t *out_len);
    int  (*atomic_write_file)(const char *dir, const char *path, const void *buf, size_t len);
    int  (*remove_file)(const char *path);
} zvp_recbtn_ops_t;

typedef struct zvp_recbtn_ctx {
    zvp_recbtn_ops_t ops;
    bool             enabled; /* false (default) = stock record button */
    uint8_t          action[ZVP_RECBTN_SLOT_COUNT];
} zvp_recbtn_ctx_t;

void zvp_recbtn_init(zvp_recbtn_ctx_t *ctx, const zvp_recbtn_ops_t *ops);
int  zvp_recbtn_set_enabled(zvp_recbtn_ctx_t *ctx, bool enabled);
/* Steps one slot to the next/previous action this build supports, and saves. */
int  zvp_recbtn_cycle_action(zvp_recbtn_ctx_t *ctx, zvp_recbtn_slot_t slot, int delta);
bool zvp_recbtn_action_available(zvp_recbtn_action_t action);
/* The action to run for a finished press or hold. Always NONE while recording. */
zvp_recbtn_action_t zvp_recbtn_resolve(const zvp_recbtn_ctx_t *ctx, bool hold,
                                       bool movie_mode, bool recording);
int  zvp_recbtn_reset_factory(zvp_recbtn_ctx_t *ctx);

#ifdef __cplusplus
}
#endif

#endif /* ZVP_REC_BUTTON_H */
