#include "zvp_pb_tag.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *const k_sources[ZVP_PB_TAG_SOURCES] = {
    "A:/ZVP/filter_log.csv", "A:/ZVP/FLOG.CSV", "B:/ZVP/filter_log.csv", "B:/ZVP/FLOG.CSV"};

/* ---- file-open hook -------------------------------------------------------- */

static struct {
    volatile int lock;
    uint32_t seq;
    uint64_t ms;
    int      mode;
    char     path[ZVP_PB_TAG_PATH_MAX];
} s_note;

void zvp_pb_tag_note_open(const char *path, int mode, uint64_t now_ms)
{
    if (!path || (mode >= 0 && (mode & 2) != 0) || zvp_pb_tag_key(path) == 0u) return;
    while (__sync_lock_test_and_set(&s_note.lock, 1)) {
    }
    snprintf(s_note.path, sizeof(s_note.path), "%s", path);
    s_note.ms = now_ms;
    s_note.mode = mode;
    s_note.seq++;
    __sync_lock_release(&s_note.lock);
}

void zvp_pb_tag_last_open(char *out, size_t cap)
{
    if (!out || cap == 0u) return;
    while (__sync_lock_test_and_set(&s_note.lock, 1)) {
    }
    snprintf(out, cap, "%s", s_note.path);
    __sync_lock_release(&s_note.lock);
}

/* ---- names of files --------------------------------------------------------- */

static char tag_low(char c)
{
    if (c == '\\') return '/';
    return (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c;
}

static bool tag_ieq(const char *s, const char *lit, size_t n)
{
    for (size_t i = 0u; i < n; ++i) {
        if (tag_low(s[i]) != lit[i]) return false;
    }
    return true;
}

uint64_t zvp_pb_tag_key(const char *path)
{
    if (!path) return 0u;
    size_t len = strlen(path);
    if (len < 10u || len >= ZVP_PB_TAG_PATH_MAX) return 0u;
    size_t base = len, dot = len;
    while (base > 0u && tag_low(path[base - 1u]) != '/') {
        base--;
        if (path[base] == '.' && dot == len) dot = base;
    }
    if (base < 2u || dot <= base || dot == len) return 0u;
    const char *ext = path + dot + 1u;
    size_t en = len - dot - 1u;
    size_t dir_end = base - 1u;
    size_t dir = dir_end;
    while (dir > 0u && tag_low(path[dir - 1u]) != '/') dir--;

    /* Hash the folder's own name plus the file name without its extension:
     * folder numbers are unique in DCIM, and clips share one folder. */
    const char *folder = path + dir;
    size_t folder_n = dir_end - dir;
    size_t stem_n = dot - base;
    bool in_dcim = dir >= 5u && tag_ieq(path + dir - 5u, "dcim/", 5u);
    bool clip = folder_n == 4u && tag_ieq(folder, "clip", 4u);
    bool thumb = folder_n == 6u && tag_ieq(folder, "thmbnl", 6u);
    if (clip) {
        if (en != 3u || !tag_ieq(ext, "mp4", 3u)) return 0u;
    } else if (thumb) {
        /* C0043T01.JPG is the thumbnail of C0043.MP4 */
        if (en != 3u || !tag_ieq(ext, "jpg", 3u) || stem_n < 5u ||
            tag_low(path[dot - 3u]) != 't') {
            return 0u;
        }
        stem_n -= 3u;
        folder = "clip";
        folder_n = 4u;
    } else if (in_dcim) {
        bool ok = (en == 3u && (tag_ieq(ext, "jpg", 3u) || tag_ieq(ext, "arw", 3u) ||
                                tag_ieq(ext, "hif", 3u))) ||
                  (en == 4u && tag_ieq(ext, "jpeg", 4u));
        if (!ok) return 0u;
    } else {
        return 0u;
    }
    uint64_t h = 1469598103934665603ULL;
    for (size_t i = 0u; i < folder_n; ++i) h = (h ^ (uint8_t)tag_low(folder[i])) * 1099511628211ULL;
    h = (h ^ (uint8_t)'/') * 1099511628211ULL;
    for (size_t i = 0u; i < stem_n; ++i) h = (h ^ (uint8_t)tag_low(path[base + i])) * 1099511628211ULL;
    return h ? h : 1u;
}

/* ---- index ------------------------------------------------------------------ */

static void tag_index_clear(zvp_pb_tag_ctx_t *ctx)
{
    ctx->row_count = 0u;
    ctx->row_next = 0u;
    ctx->name_count = 1u; /* 0 = no filter */
    ctx->names[0][0] = '\0';
    memset(ctx->src, 0, sizeof(ctx->src));
}

static uint8_t tag_name_id(zvp_pb_tag_ctx_t *ctx, const char *name)
{
    for (uint32_t i = 1u; i < ctx->name_count; ++i) {
        if (strcmp(ctx->names[i], name) == 0) return (uint8_t)i;
    }
    if (ctx->name_count >= ZVP_PB_TAG_NAMES) return 0u;
    snprintf(ctx->names[ctx->name_count], ZVP_PB_TAG_NAME_MAX, "%s", name);
    return (uint8_t)ctx->name_count++;
}

static void tag_index_add(zvp_pb_tag_ctx_t *ctx, uint64_t key, uint8_t name)
{
    if (ctx->row_count == ctx->row_cap && ctx->row_cap < ZVP_PB_TAG_ROWS) {
        uint32_t cap = ctx->row_cap ? ctx->row_cap * 2u : 512u;
        zvp_pb_tag_row_t *r = (zvp_pb_tag_row_t *)realloc(ctx->rows, cap * sizeof(*r));
        if (r) ctx->rows = r;
        uint8_t *n = (uint8_t *)realloc(ctx->row_name, cap);
        if (n) ctx->row_name = n;
        if (r && n) {
            ctx->row_cap = cap;
            ctx->row_next = ctx->row_count;
        }
    }
    if (ctx->row_cap == 0u) return;
    if (ctx->row_next >= ctx->row_cap) ctx->row_next = 0u; /* full: drop the oldest */
    ctx->rows[ctx->row_next].key_lo = (uint32_t)key;
    ctx->rows[ctx->row_next].key_hi = (uint32_t)(key >> 32);
    ctx->row_name[ctx->row_next] = name;
    ctx->row_next++;
    if (ctx->row_count < ctx->row_cap) ctx->row_count++;
}

/* Newest row wins: a number can be used again after the card is formatted. */
static const char *tag_index_find(const zvp_pb_tag_ctx_t *ctx, uint64_t key)
{
    for (uint32_t i = 0u; i < ctx->row_count; ++i) {
        uint32_t at = (ctx->row_next + ctx->row_cap - 1u - i) % ctx->row_cap;
        if (ctx->rows[at].key_lo == (uint32_t)key && ctx->rows[at].key_hi == (uint32_t)(key >> 32)) {
            return ctx->names[ctx->row_name[at]];
        }
    }
    return "";
}

/* Next CSV field into out; returns the position after its comma. */
static size_t tag_field(const char *s, size_t pos, size_t len, char *out, size_t cap)
{
    size_t n = 0u;
    bool quoted = pos < len && s[pos] == '"';
    if (quoted) pos++;
    while (pos < len) {
        char c = s[pos];
        if (quoted) {
            if (c == '"') {
                if (pos + 1u < len && s[pos + 1u] == '"') pos++;
                else { quoted = false; pos++; continue; }
            }
        } else if (c == ',') {
            pos++;
            break;
        }
        if (n + 1u < cap) out[n++] = c;
        pos++;
    }
    out[n] = '\0';
    return pos;
}

static void tag_index_line(zvp_pb_tag_ctx_t *ctx, const char *s, size_t len)
{
    /* file,path,slot,short_name,look_name,... */
    char path[ZVP_PB_TAG_PATH_MAX], slot[12], brief[24], name[ZVP_PB_TAG_NAME_MAX];
    if (len > 0u && s[len - 1u] == '\r') len--;
    size_t p = tag_field(s, 0u, len, path, sizeof(path));
    p = tag_field(s, p, len, path, sizeof(path));
    p = tag_field(s, p, len, slot, sizeof(slot));
    p = tag_field(s, p, len, brief, sizeof(brief));
    (void)tag_field(s, p, len, name, sizeof(name));
    uint64_t key = zvp_pb_tag_key(path);
    if (key == 0u || slot[0] < '0' || slot[0] > '9') return; /* header or damaged */
    if (strcmp(slot, "0") == 0) {
        tag_index_add(ctx, key, 0u);
        return;
    }
    for (char *c = name; *c; ++c) {
        if (*c == '_') *c = ' ';
    }
    tag_index_add(ctx, key, tag_name_id(ctx, name[0] ? name : brief));
}

/* One slice of work. Returns false when everything is up to date. */
static bool tag_load_step(zvp_pb_tag_ctx_t *ctx)
{
    if (ctx->src_now >= ZVP_PB_TAG_SOURCES || !ctx->ops.read_range || !ctx->slice) return false;
    zvp_pb_tag_source_t *s = &ctx->src[ctx->src_now];
    const char *path = k_sources[ctx->src_now];
    size_t got = 0u;

    if (!ctx->src_checked) {
        ctx->src_checked = true;
        if (s->tail_len > 0u) {
            uint8_t now[ZVP_PB_TAG_TAIL];
            int rc = ctx->ops.read_range(path, s->done - s->tail_len, now, s->tail_len, &got);
            if (rc != 0 || got != s->tail_len || memcmp(now, s->tail, got) != 0) {
                /* Another card, or it was formatted: start again. */
                tag_index_clear(ctx);
                ctx->src_now = 0u;
                return true;
            }
        }
    }
    int rc = ctx->ops.read_range(path, s->done, ctx->slice, ZVP_PB_TAG_SLICE, &got);
    size_t used = 0u;
    if (rc == 0) {
        for (size_t i = 0u; i < got; ++i) {
            if (ctx->slice[i] != '\n') continue;
            tag_index_line(ctx, (const char *)ctx->slice + used, i - used);
            used = i + 1u;
        }
        if (used == 0u && got == ZVP_PB_TAG_SLICE) used = got; /* junk without line ends */
    }
    if (used > 0u) {
        size_t t = used < ZVP_PB_TAG_TAIL ? used : ZVP_PB_TAG_TAIL;
        memcpy(s->tail, ctx->slice + used - t, t);
        s->tail_len = (uint8_t)t;
        s->done += used;
    }
    if (used == 0u || got < ZVP_PB_TAG_SLICE) {
        ctx->src_now++;
        ctx->src_checked = false;
    }
    return true;
}

/* ---- life cycle --------------------------------------------------------------- */

static void tag_log(zvp_pb_tag_ctx_t *ctx, const char *msg)
{
    if (ctx->ops.log_line && ctx->log_count < 40u) {
        ctx->log_count++;
        ctx->ops.log_line(msg);
    }
}

int zvp_pb_tag_init(zvp_pb_tag_ctx_t *ctx, const zvp_pb_tag_ops_t *ops)
{
    if (!ctx) return -EINVAL;
    memset(ctx, 0, sizeof(*ctx));
    if (ops) ctx->ops = *ops;
    tag_index_clear(ctx);
    ctx->src_now = ZVP_PB_TAG_SOURCES;
    ctx->initialized = true;
    return 0;
}

void zvp_pb_tag_shutdown(zvp_pb_tag_ctx_t *ctx)
{
    if (!ctx) return;
    free(ctx->rows);
    free(ctx->row_name);
    free(ctx->slice);
    memset(ctx, 0, sizeof(*ctx));
}

void zvp_pb_tag_refresh(zvp_pb_tag_ctx_t *ctx)
{
    if (!ctx || !ctx->initialized || !ctx->playback) return; /* entering playback reads it anyway */
    ctx->src_now = 0u;
    ctx->src_checked = false;
    if (!ctx->slice) ctx->slice = (uint8_t *)malloc(ZVP_PB_TAG_SLICE);
}

bool zvp_pb_tag_busy(const zvp_pb_tag_ctx_t *ctx)
{
    return ctx && ctx->initialized && ctx->playback && ctx->slice &&
           ctx->src_now < ZVP_PB_TAG_SOURCES;
}

const char *zvp_pb_tag_visible_name(const zvp_pb_tag_ctx_t *ctx)
{
    return ctx && ctx->initialized && ctx->playback && ctx->view && ctx->name[0] ? ctx->name : NULL;
}

bool zvp_pb_tag_tick(zvp_pb_tag_ctx_t *ctx, bool enabled, uint64_t now_ms)
{
    if (!ctx || !ctx->initialized) return false;
    const bool was_shown = zvp_pb_tag_visible_name(ctx) != NULL;
    char old[ZVP_PB_TAG_NAME_MAX];
    snprintf(old, sizeof(old), "%s", ctx->name);
    char msg[ZVP_PB_TAG_PATH_MAX + 96u];

    const bool was_in = ctx->in_playback;
    const bool poll = ctx->poll_ms == 0u || now_ms - ctx->poll_ms >= ZVP_PB_TAG_POLL_MS;
    if (poll) {
        ctx->poll_ms = now_ms;
        ctx->in_playback = ctx->ops.playback_open && ctx->ops.playback_open();
    }
    const bool playback = enabled && ctx->in_playback;
    /* The label for shooting is hidden in playback, so any switch needs a redraw. */
    const bool switched = was_in != ctx->in_playback;

    if (playback != ctx->playback) {
        ctx->playback = playback;
        ctx->key = 0u;
        ctx->name[0] = '\0';
        if (playback) {
            ctx->enter_ms = now_ms;
            zvp_pb_tag_refresh(ctx);
        } else {
            free(ctx->slice);
            ctx->slice = NULL;
            ctx->src_now = ZVP_PB_TAG_SOURCES;
            ctx->src_checked = false;
        }
    }
    if (!playback) return was_shown || switched;

    char path[ZVP_PB_TAG_PATH_MAX];
    bool opened = false;
    int mode = 0;
    uint64_t age = 0u;
    while (__sync_lock_test_and_set(&s_note.lock, 1)) {
    }
    if (s_note.seq != ctx->seen_seq) {
        ctx->seen_seq = s_note.seq;
        age = now_ms > s_note.ms ? now_ms - s_note.ms : 0u;
        opened = s_note.ms + ZVP_PB_TAG_EARLY_MS >= ctx->enter_ms;
        mode = s_note.mode;
        snprintf(path, sizeof(path), "%s", s_note.path);
    }
    __sync_lock_release(&s_note.lock);

    if (opened) {
        ctx->key = zvp_pb_tag_key(path);
        snprintf(msg, sizeof(msg), "[pbtag] open %s mode=%d age=%ums", path, mode, (unsigned)age);
        tag_log(ctx, msg);
    }
    bool was_busy = zvp_pb_tag_busy(ctx);
    (void)tag_load_step(ctx);
    bool done = was_busy && !zvp_pb_tag_busy(ctx);
    if (done) {
        snprintf(msg, sizeof(msg), "[pbtag] record: %u rows, %u films",
                 (unsigned)ctx->row_count, (unsigned)(ctx->name_count - 1u));
        tag_log(ctx, msg);
    }
    if (ctx->key != 0u && (opened || done)) {
        snprintf(ctx->name, sizeof(ctx->name), "%s", tag_index_find(ctx, ctx->key));
        snprintf(msg, sizeof(msg), "[pbtag] film: %s", ctx->name[0] ? ctx->name : "-");
        tag_log(ctx, msg);
    }

    if (poll) {
        bool view = ctx->ops.single_view ? ctx->ops.single_view() : true;
        if (view) ctx->view_seen = true;
        ctx->view = view || !ctx->view_seen; /* never recognised yet: do not hide the name */
    }

    bool shown = zvp_pb_tag_visible_name(ctx) != NULL;
    return switched || shown != was_shown || (shown && strcmp(old, ctx->name) != 0);
}
