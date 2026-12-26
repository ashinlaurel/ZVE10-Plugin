#ifndef ZVP_PHOTO_EDIT_H
#define ZVP_PHOTO_EDIT_H

#include <pthread.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * Finishing a JPEG in the camera: light, warmth, sharpness, film grain. Opened
 * from playback; saving writes a new JPEG beside the original, which is only read.
 *
 * Integer code: the plugin is built without hardware floating point. A full-size
 * picture never sits in memory, it passes through in strips.
 * ========================================================================== */

typedef enum zvp_pe_item {
    ZVP_PE_BRIGHT = 0,
    ZVP_PE_HIGHLIGHTS,
    ZVP_PE_SHADOWS,
    ZVP_PE_CONTRAST,
    ZVP_PE_WARMTH,
    ZVP_PE_SHARPNESS,
    ZVP_PE_GRAIN,
    ZVP_PE_GRAIN_SIZE,
    ZVP_PE_ITEM_COUNT
} zvp_pe_item_t;

typedef struct zvp_pe_set {
    int8_t v[ZVP_PE_ITEM_COUNT];
} zvp_pe_set_t;

#define ZVP_PE_VIEW_W    640
#define ZVP_PE_VIEW_H    424
#define ZVP_PE_MAP       160   /* longer side of the brightness map */
#define ZVP_PE_TILE      512   /* grain repeats after this many pixels, without a seam */
#define ZVP_PE_PATH_MAX  128u
#define ZVP_PE_QUALITY   94

int  zvp_pe_min(uint32_t item);
int  zvp_pe_max(uint32_t item);
bool zvp_pe_changes(const zvp_pe_set_t *set);

/* ---- engine -------------------------------------------------------------------- */

/* Brightness of the area a pixel is in, following edges: a * luma + b. */
typedef struct zvp_pe_map {
    int      w;
    int      h;
    uint16_t a[ZVP_PE_MAP * ZVP_PE_MAP]; /* 1/4096 */
    uint16_t b[ZVP_PE_MAP * ZVP_PE_MAP]; /* 1/16 level */
} zvp_pe_map_t;

typedef struct zvp_pe_run {
    zvp_pe_set_t        set;
    const zvp_pe_map_t *map;
    int                 pic_w;  /* the whole picture, in pixels of the source given */
    int                 pic_h;
    int                 scale8; /* photo pixels per source pixel, 1/8 steps, 8 = 100% */
    bool                tone;
    int                 sharp;  /* 1/256 of the difference, 0 = off */
    int                 planes; /* 1 = all three colours use the same table */
    uint16_t           *table;  /* [plane][area brightness][value] -> level * 16 */
    int16_t            *edge;   /* difference * 16 -> change * 16 */
    uint16_t            amp[256]; /* grain by brightness */
    const int8_t       *tile;
    uint8_t            *scratch;
    int                 scratch_w;
} zvp_pe_run_t;

/* Small upright or raw RGB picture -> map. 0 or -errno. */
int  zvp_pe_map_build(const uint8_t *rgb, int w, int h, zvp_pe_map_t *out);
int8_t *zvp_pe_tile_create(int size);
/* tile is only needed when the set has grain. max_w: widest window. */
int  zvp_pe_run_begin(zvp_pe_run_t *run, const zvp_pe_set_t *set, const zvp_pe_map_t *map,
                      const int8_t *tile, int pic_w, int pic_h, int scale8, int max_w);
void zvp_pe_run_end(zvp_pe_run_t *run);
/* src holds columns [sx, sx+sw) and rows [sy, sy+sh) of the picture; the window
 * must lie inside. Two rows and columns around it are used when they are there. */
void zvp_pe_apply(zvp_pe_run_t *run, const uint8_t *src, int sx, int sy, int sw, int sh,
                  int x, int y, int w, int h, uint8_t *dst);

/* ---- editor -------------------------------------------------------------------- */

typedef struct zvp_pe_ops {
    int  (*read_range)(const char *path, size_t offset, void *buf, size_t len, size_t *out_len);
    int  (*append)(const char *dir, const char *path, const void *hdr, size_t hdr_len,
                   const void *data, size_t data_len);
    int  (*exists)(const char *path);
    int  (*remove)(const char *path);
    int  (*rename)(const char *from, const char *to);
    int  (*free_mb)(int drive, uint32_t *out_mb);
    void (*log_line)(const char *msg);
} zvp_pe_ops_t;

typedef enum zvp_pe_job {
    ZVP_PE_JOB_NONE = 0,
    ZVP_PE_JOB_OPEN,
    ZVP_PE_JOB_ZOOM,
    ZVP_PE_JOB_SAVE
} zvp_pe_job_t;

typedef struct zvp_pe_photo {
    char     path[ZVP_PE_PATH_MAX];
    int      w;             /* as stored */
    int      h;
    int      orientation;
    size_t   app1_offset;
    size_t   app1_len;
    zvp_pe_map_t raw_map;
    zvp_pe_map_t map;       /* upright */
    int      fit_x, fit_y, fit_w, fit_h;
    uint8_t  fit[ZVP_PE_VIEW_W * ZVP_PE_VIEW_H * 3];  /* upright, tight rows of fit_w */
    uint8_t  crop[ZVP_PE_VIEW_W * ZVP_PE_VIEW_H * 3]; /* 100% part, tight rows of crop_w */
    int      crop_x, crop_y, crop_w, crop_h;          /* upright photo pixels */
    bool     crop_ok;
} zvp_pe_photo_t;

typedef struct zvp_pe_ctx {
    bool initialized;
    zvp_pe_ops_t ops;

    pthread_t       thread;
    pthread_mutex_t lock;
    pthread_cond_t  cond;
    bool            thread_on;
    bool            stop;
    volatile int    cancel;
    zvp_pe_job_t    job;       /* waiting or running */
    zvp_pe_job_t    done;      /* finished, not yet seen by the screen */
    int             rc;
    volatile int    progress;  /* percent */
    int             zoom_x, zoom_y;
    zvp_pe_set_t    save_set;
    char            saved[24]; /* name of the last copy */

    bool            open;      /* the screen uses photo */
    zvp_pe_photo_t *photo;
    int8_t         *tile;      /* grain of tile_size, made when first needed */
    int             tile_size;
} zvp_pe_ctx_t;

int  zvp_pe_init(zvp_pe_ctx_t *ctx, const zvp_pe_ops_t *ops);
void zvp_pe_shutdown(zvp_pe_ctx_t *ctx);
/* The camera is switching off: stop soon, never wait. */
void zvp_pe_cancel(zvp_pe_ctx_t *ctx);
bool zvp_pe_busy(zvp_pe_ctx_t *ctx);
/* Path the camera opened (JPG or RAW) -> the JPEG to edit. False: not a photo. */
bool zvp_pe_jpeg_path(const char *opened, char *out, size_t cap);
/* These start in the background. -EBUSY: something is still running. */
int  zvp_pe_open(zvp_pe_ctx_t *ctx, const char *jpeg_path);
int  zvp_pe_zoom(zvp_pe_ctx_t *ctx, int x, int y); /* centre, upright photo pixels */
int  zvp_pe_save(zvp_pe_ctx_t *ctx, const zvp_pe_set_t *set);
/* Makes the grain the set needs, if any. Screen thread, never during a save. */
int  zvp_pe_need_tile(zvp_pe_ctx_t *ctx, const zvp_pe_set_t *set);
/* Once per finished job: which one and its result. */
zvp_pe_job_t zvp_pe_take_done(zvp_pe_ctx_t *ctx, int *rc);
/* A running save goes on; memory is freed as soon as nothing uses it. */
void zvp_pe_close(zvp_pe_ctx_t *ctx);
void zvp_pe_tick(zvp_pe_ctx_t *ctx);

#ifdef __cplusplus
}
#endif

#endif /* ZVP_PHOTO_EDIT_H */
