#ifndef ZVP_LOOK_REMOTE_H
#define ZVP_LOOK_REMOTE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "zvp_lut.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * Filters from the File Share web page.
 *
 * Web requests run on their own threads; filters belong to the UI thread. A web
 * thread therefore leaves one request here (zvp_lr_call) and waits, and the UI
 * thread answers it between frames (zvp_lr_serve). Nothing in this file touches
 * the filter state from a web thread.
 * ========================================================================== */

#define ZVP_LR_PICS_PER_CALL 8u
#define ZVP_LR_PIC_BYTES     768u /* 256 colours of the sample scene, RGB */
#define ZVP_LR_WAIT_MS       3000u
#define ZVP_LR_PARAMS        9u   /* ZVP_LUT_PARAM_STRENGTH..SOFT, as in the drawer */

#define ZVP_LR_NAME_MAX      32u

typedef enum {
    ZVP_LR_STATE = 0,  /* what is on now, its settings */
    ZVP_LR_LIST,       /* every filter of the loaded set */
    ZVP_LR_SETS,       /* built-in sets and sets on the card */
    ZVP_LR_PACKETS,    /* colour data for sample pictures (binary) */
    ZVP_LR_READ_SET,   /* the file of a set on the card (binary) */
    ZVP_LR_CAMERA,     /* status line: battery, recording, filter name */
    ZVP_LR_CHANGES,    /* ---- the ones below change something ---- */
    ZVP_LR_SELECT = ZVP_LR_CHANGES,
    ZVP_LR_FAVORITE,
    ZVP_LR_PARAM,
    ZVP_LR_RESET,
    ZVP_LR_LOAD_SET,
    ZVP_LR_SAVE_SET,   /* new set called name, or in place of the one at path */
    ZVP_LR_DELETE_SET
} zvp_lr_op_t;

typedef struct zvp_lr_req {
    zvp_lr_op_t op;
    char     id[ZVP_LUT_ID_BYTES + 1u];  /* filter, "" = no filter */
    char     path[ZVP_LUT_SD_PATH_LEN];  /* set to load, as listed by ZVP_LR_SETS */
    char     name[ZVP_LR_NAME_MAX + 1u]; /* for a new set: letters, digits, space, - and _ */
    const uint8_t *in;                   /* ZVP_LR_SAVE_SET: the file */
    size_t   in_len;
    uint32_t param;
    int      value;                      /* setting, or 1/0 for a favourite */
    uint32_t first, count;               /* slots, for ZVP_LR_PACKETS */
    /* answer */
    char    *out;
    size_t   cap;
    size_t   len;
} zvp_lr_req_t;

/* Called on the UI thread. */
typedef struct zvp_lr_ops {
    void *user;
    const char *(*blocked)(void *user);              /* NULL = changes allowed, else a short reason */
    int  (*select)(void *user, uint32_t slot);
    void (*before)(void *user, zvp_lr_op_t op);
    void (*after)(void *user, zvp_lr_op_t op);
    /* Files on the card. 0 = done. */
    char (*card)(void *user);                        /* drive letter, 0 = no card */
    int  (*write_file)(void *user, const char *dir, const char *path, const void *buf, size_t len);
    int  (*remove_file)(void *user, const char *path);
    /* Status line; NULL = not known. pct stays -1 when the camera does not say. */
    void (*power)(void *user, int *pct, bool *usb_power);
    bool (*recording)(void *user);
} zvp_lr_ops_t;

/* UI thread */
bool zvp_lr_pending(void);
void zvp_lr_serve(zvp_lut_ctx_t *lut, const zvp_lr_ops_t *ops);
void zvp_lr_run(zvp_lut_ctx_t *lut, const zvp_lr_ops_t *ops, zvp_lr_req_t *req);

/* Web threads. False: the camera did not get to it in time, or sharing stops. */
bool zvp_lr_call(zvp_lr_req_t *req, const volatile bool *stop);
/* The sample scene, one byte per pixel. */
const uint8_t *zvp_lr_scene(size_t *out_len);
/* buf becomes: u32 list revision, u32 count, count * ZVP_LR_PIC_BYTES. 0 = failed. */
size_t zvp_lr_pics(uint32_t first, uint32_t count, uint8_t *buf, size_t cap,
                   const volatile bool *stop);

#ifdef __cplusplus
}
#endif

#endif /* ZVP_LOOK_REMOTE_H */
