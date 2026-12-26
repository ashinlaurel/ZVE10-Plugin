#ifndef ZVP_PB_TAG_H
#define ZVP_PB_TAG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * Playback filter name: which film was on when the photo or video now on
 * screen was taken.
 *
 * The answer comes from the filter record on the card (zvp_filter_log.c). It is
 * read in small slices into a compact index, so nothing here blocks for long.
 * What is on screen is known from the file the camera opened last for reading.
 * No match, or no filter: no name.
 * ========================================================================== */

#define ZVP_PB_TAG_PATH_MAX   256u
#define ZVP_PB_TAG_NAME_MAX   48u
#define ZVP_PB_TAG_NAMES      128u    /* different film names */
#define ZVP_PB_TAG_ROWS       16384u  /* newest rows kept */
#define ZVP_PB_TAG_SLICE      16384u  /* bytes read from the card per tick */
#define ZVP_PB_TAG_SOURCES    4u
#define ZVP_PB_TAG_TAIL       32u
#define ZVP_PB_TAG_POLL_MS    100u    /* how often the camera is asked what it shows */
#define ZVP_PB_TAG_EARLY_MS   3000u   /* the camera may open the file before playback shows */

typedef struct zvp_pb_tag_ops {
    /* Same contract as zvp_hal_read_sd_range: short read at the end of file. */
    int  (*read_range)(const char *path, size_t offset, void *buf, size_t len, size_t *out_len);
    bool (*playback_open)(void);
    bool (*single_view)(void); /* one photo or video fills the screen */
    void (*log_line)(const char *msg);
} zvp_pb_tag_ops_t;

typedef struct zvp_pb_tag_row {
    uint32_t key_lo;
    uint32_t key_hi;
} zvp_pb_tag_row_t;

typedef struct zvp_pb_tag_source {
    size_t  done;                   /* bytes already indexed, whole lines only */
    uint8_t tail[ZVP_PB_TAG_TAIL];  /* last bytes before `done`, to notice another card */
    uint8_t tail_len;
} zvp_pb_tag_source_t;

typedef struct zvp_pb_tag_ctx {
    bool initialized;
    zvp_pb_tag_ops_t ops;

    zvp_pb_tag_row_t *rows;  /* ring, grown on demand */
    uint8_t  *row_name;      /* index into names, 0 = shot without a filter */
    uint32_t  row_cap;
    uint32_t  row_count;
    uint32_t  row_next;
    char      names[ZVP_PB_TAG_NAMES][ZVP_PB_TAG_NAME_MAX];
    uint32_t  name_count;
    uint8_t  *slice;

    zvp_pb_tag_source_t src[ZVP_PB_TAG_SOURCES];
    uint8_t  src_now;        /* ZVP_PB_TAG_SOURCES = up to date */
    bool     src_checked;

    bool     in_playback;    /* the camera shows playback, record on or off */
    bool     playback;       /* same, with the record on */
    uint64_t poll_ms;
    bool     view;
    bool     view_seen;
    uint32_t seen_seq;
    uint64_t enter_ms;
    uint64_t key;            /* what is on screen, 0 = unknown */
    char     name[ZVP_PB_TAG_NAME_MAX];
    uint32_t log_count;
} zvp_pb_tag_ctx_t;

/* File-open hook, any thread: only copies the path. */
void zvp_pb_tag_note_open(const char *path, int mode, uint64_t now_ms);

/* The file last noted, "" if none. */
void zvp_pb_tag_last_open(char *out, size_t cap);

/* 0 = not a photo or video. Same key for JPG and RAW of one shot, for a clip and
 * its thumbnail, and for either card drive letter. */
uint64_t zvp_pb_tag_key(const char *path);

int  zvp_pb_tag_init(zvp_pb_tag_ctx_t *ctx, const zvp_pb_tag_ops_t *ops);
void zvp_pb_tag_shutdown(zvp_pb_tag_ctx_t *ctx);
/* The record has grown: read the new part. */
void zvp_pb_tag_refresh(zvp_pb_tag_ctx_t *ctx);
/* True when what should be on screen changed. */
bool zvp_pb_tag_tick(zvp_pb_tag_ctx_t *ctx, bool enabled, uint64_t now_ms);
bool zvp_pb_tag_busy(const zvp_pb_tag_ctx_t *ctx);
/* Film name to show now, or NULL. */
const char *zvp_pb_tag_visible_name(const zvp_pb_tag_ctx_t *ctx);

#ifdef __cplusplus
}
#endif

#endif /* ZVP_PB_TAG_H */
