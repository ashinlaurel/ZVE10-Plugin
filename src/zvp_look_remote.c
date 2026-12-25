#include "zvp_look_remote.h"

#include <errno.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

#include "zvp_darkroom.h"
#include "zvp_core.h"
#include "zvp_sample_scene.h"

/* ---- answers ------------------------------------------------------------- */

/* Text that does not fit marks the answer as too long instead of cutting it. */
static void put(zvp_lr_req_t *r, const char *fmt, ...)
{
    if (r->len >= r->cap) return;
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(r->out + r->len, r->cap - r->len, fmt, ap);
    va_end(ap);
    r->len = (n < 0 || (size_t)n >= r->cap - r->len) ? r->cap : r->len + (size_t)n;
}

static void put_str(zvp_lr_req_t *r, const char *s, size_t max)
{
    put(r, "\"");
    for (size_t i = 0u; i < max && s[i]; ++i) {
        const unsigned char c = (unsigned char)s[i];
        if (c == '"' || c == '\\') put(r, "\\%c", c);
        else if (c < 0x20u) put(r, "\\u%04x", (unsigned)c);
        else put(r, "%c", c);
    }
    put(r, "\"");
}

static uint32_t slot_count(const zvp_lut_ctx_t *lut)
{
    return lut->num_slots < ZVP_LUT_NUM_SLOTS ? lut->num_slots : ZVP_LUT_NUM_SLOTS;
}

/* Changes when the list of filters does. */
static uint32_t list_rev(const zvp_lut_ctx_t *lut)
{
    return zvp_lut_crc32(lut->look_ids, (size_t)slot_count(lut) * ZVP_LUT_ID_BYTES) ^
           zvp_lut_content_id(lut->bundle_bytes, lut->bundle_size);
}

static int find_slot(const zvp_lut_ctx_t *lut, const char *id)
{
    if (!id[0]) return 0;
    for (uint32_t s = 1u; s < slot_count(lut); ++s) {
        if (strncmp(lut->look_ids[s], id, ZVP_LUT_ID_BYTES) == 0) return (int)s;
    }
    return -1;
}

static int param_default(const zvp_lut_ctx_t *lut, uint32_t slot, uint32_t p)
{
    const zvp_lut_adjust_t *d = &lut->default_adjust[slot];
    switch (p) {
    case ZVP_LUT_PARAM_STRENGTH:   return d->strength10;
    case ZVP_LUT_PARAM_CONTRAST:   return d->contrast;
    case ZVP_LUT_PARAM_HIGHLIGHTS: return d->highlights;
    case ZVP_LUT_PARAM_SHADOWS:    return d->shadows;
    case ZVP_LUT_PARAM_FADE:       return d->fade;
    case ZVP_LUT_PARAM_SATURATION: return d->saturation;
    default:                       return 0;
    }
}

static void put_state(const zvp_lut_ctx_t *lut, zvp_lr_req_t *r, const char *err)
{
    const uint32_t s = lut->active_sel < slot_count(lut) ? lut->active_sel : 0u;
    r->len = 0u;
    put(r, "{\"ok\":%s,\"err\":", err ? "false" : "true");
    put_str(r, err ? err : "", 64u);
    put(r, ",\"rev\":%u,\"frev\":%u,\"id\":", (unsigned)list_rev(lut),
        (unsigned)zvp_lut_crc32(lut->favorite, sizeof(lut->favorite)));
    put_str(r, s ? lut->look_ids[s] : "", ZVP_LUT_ID_BYTES);
    put(r, ",\"edited\":%d,\"params\":[", s && zvp_lut_slot_is_modified(lut, s) ? 1 : 0);
    for (uint32_t p = 0u; s && p < ZVP_LR_PARAMS; ++p) {
        int cur = 0, lo = 0, hi = 0;
        if (zvp_lut_get_param_bounds(lut, (zvp_lut_param_t)p, &cur, &lo, &hi, NULL, NULL) != 0) break;
        put(r, "%s[%d,%d,%d,%d]", p ? "," : "", cur, lo, hi, param_default(lut, s, p));
    }
    put(r, "]}");
}

static void put_camera(const zvp_lut_ctx_t *lut, const zvp_lr_ops_t *ops, zvp_lr_req_t *r)
{
    char name[ZVP_LUT_NAME_BYTES] = "";
    int pct = -1;
    bool usb = false;
    const uint32_t s = lut->bundle_ready && lut->active_sel < slot_count(lut) ? lut->active_sel : 0u;
    if (s) zvp_lut_full_display_name(lut->look_ids[s], lut->look_names[s], name, sizeof(name));
    if (ops->power) ops->power(ops->user, &pct, &usb);
    if (pct < 0 || pct > 100) pct = -1;
    put(r, "{\"ok\":true,\"batt\":%d,\"usb\":%d,\"rec\":%d,\"look\":", pct, usb ? 1 : 0,
        ops->recording && ops->recording(ops->user) ? 1 : 0);
    put_str(r, name, sizeof(name));
    put(r, "}");
}

static void put_list(const zvp_lut_ctx_t *lut, zvp_lr_req_t *r)
{
    char name[ZVP_LUT_NAME_BYTES];
    uint8_t q[2];
    put(r, "{\"ok\":true,\"rev\":%u,\"builtin\":%d,\"looks\":[", (unsigned)list_rev(lut),
        lut->active_embed_kind ? 1 : 0);
    for (uint32_t s = 1u; s < slot_count(lut); ++s) {
        zvp_lut_full_display_name(lut->look_ids[s], lut->look_names[s], name, sizeof(name));
        put(r, "%s{\"id\":", s > 1u ? "," : "");
        put_str(r, lut->look_ids[s], ZVP_LUT_ID_BYTES);
        put(r, ",\"n\":");
        put_str(r, name, sizeof(name));
        put(r, ",\"c\":%u,\"f\":%d,\"m\":%d,\"x\":%d", (unsigned)zvp_lut_slot_category(lut, s),
            zvp_lut_is_favorite(lut, s) ? 1 : 0, zvp_lut_slot_is_modified(lut, s) ? 1 : 0,
            zvp_lut_slot_in_set(lut, s) ? 0 : 1);
        if (zvp_lut_slot_accuracy(lut, s, q)) put(r, ",\"q\":[%u,%u]", (unsigned)q[0], (unsigned)q[1]);
        put(r, "}");
    }
    put(r, "]}");
}

/* Only one request runs at a time, always on the UI thread. */
static zvp_lut_sd_item_t s_sets[ZVP_LUT_SD_MAX_ITEMS];

static uint32_t scan_sets(zvp_lut_ctx_t *lut)
{
    uint32_t n = 0u;
    (void)zvp_lut_scan_sd_bundles(lut, s_sets, ZVP_LUT_SD_MAX_ITEMS, &n);
    return n < ZVP_LUT_SD_MAX_ITEMS ? n : ZVP_LUT_SD_MAX_ITEMS;
}

static void put_sets(zvp_lut_ctx_t *lut, zvp_lr_req_t *r)
{
    const uint32_t n = scan_sets(lut);
    put(r, "{\"ok\":true,\"sets\":[");
    for (uint32_t i = 0u; i < n; ++i) {
        put(r, "%s{\"n\":", i ? "," : "");
        put_str(r, s_sets[i].name, sizeof(s_sets[i].name));
        put(r, ",\"path\":");
        put_str(r, s_sets[i].path, sizeof(s_sets[i].path));
        put(r, ",\"count\":%u,\"builtin\":%d,\"on\":%d}", (unsigned)s_sets[i].look_count,
            s_sets[i].is_embedded ? 1 : 0, s_sets[i].is_current ? 1 : 0);
    }
    put(r, "]}");
}

typedef struct pic_head {
    uint32_t rev;
    uint32_t first;
    uint32_t count;
    uint32_t have; /* bit per packet */
} pic_head_t;

static void put_packets(const zvp_lut_ctx_t *lut, zvp_lr_req_t *r)
{
    static zvp_lut_slot_packet_t raw; /* UI thread only */
    pic_head_t h = {list_rev(lut), r->first, 0u, 0u};
    zvp_lut_slot_packet_t *to = (zvp_lut_slot_packet_t *)(void *)(r->out + sizeof(h));
    const uint32_t fit = r->cap < sizeof(h) ? 0u : (uint32_t)((r->cap - sizeof(h)) / sizeof(*to));
    const uint32_t end = slot_count(lut);
    uint32_t want = r->count < ZVP_LR_PICS_PER_CALL ? r->count : ZVP_LR_PICS_PER_CALL;
    if (want > fit) want = fit;
    for (uint32_t s = r->first; s < end && h.count < want; ++s, ++h.count) {
        if (s == 0u || !zvp_lut_get_base_slot_packet(lut, s, &raw)) continue;
        zvp_lut_apply_adjust_ext_to_packet(&raw, lut->adjust[s], &lut->ext_adjust[s], &to[h.count]);
        h.have |= 1u << h.count;
    }
    if (r->cap >= sizeof(h)) {
        memcpy(r->out, &h, sizeof(h));
        r->len = sizeof(h) + (size_t)h.count * sizeof(*to);
    }
}

/* ---- files on the card --------------------------------------------------- */

static int read_card(const zvp_lut_ctx_t *lut, const char *path, void *buf, size_t cap, size_t *len)
{
    *len = 0u;
    return lut->ops.read_sd_file ? lut->ops.read_sd_file(path, buf, cap, len) : -ENOSYS;
}

static bool on_card(const zvp_lut_ctx_t *lut, const char *path)
{
    uint8_t b[16];
    size_t n = 0u;
    const int rc = read_card(lut, path, b, sizeof(b), &n);
    return rc == 0 || rc == -EFBIG;
}

/* The listed set at this path; only those can be read, replaced or deleted. */
static const zvp_lut_sd_item_t *find_card_set(uint32_t n, const char *path)
{
    for (uint32_t i = 0u; i < n; ++i) {
        if (!s_sets[i].is_embedded && strncmp(s_sets[i].path, path, sizeof(s_sets[i].path)) == 0) return &s_sets[i];
    }
    return NULL;
}

/* Writes a file and reads it back; a bad copy is not left behind. */
static int write_checked(const zvp_lut_ctx_t *lut, const zvp_lr_ops_t *ops, const char *path,
                         const uint8_t *in, size_t len, uint8_t *tmp)
{
    char dir[ZVP_LUT_SD_PATH_LEN];
    snprintf(dir, sizeof(dir), "%s", path);
    char *slash = strrchr(dir, '/');
    if (!slash) return -EINVAL;
    *slash = '\0';
    const int rc = ops->write_file(ops->user, dir, path, in, len);
    if (rc != 0) return rc;
    size_t got = 0u;
    if (read_card(lut, path, tmp, ZVP_LUT_BUNDLE_MAX_BYTES, &got) == 0 && got == len &&
        memcmp(tmp, in, len) == 0) {
        return 0;
    }
    (void)ops->remove_file(ops->user, path);
    return -EIO;
}

/* The card's file system cannot rename. So the new version is first written under a
 * spare name: at every moment one whole version is on the card, and if the camera
 * loses power the spare one shows up in the list of sets. */
static const char *replace_set(const zvp_lut_ctx_t *lut, const zvp_lr_ops_t *ops, const char *path,
                               const uint8_t *in, size_t len, uint8_t *tmp)
{
    char spare[ZVP_LUT_SD_PATH_LEN];
    const char *slash = strrchr(path, '/');
    if (!slash) return "failed";
    uint32_t k = 0u;
    for (; k < 10u; ++k) {
        const int n = snprintf(spare, sizeof(spare), "%.*s/ZVPSAVE%u.ZPL", (int)(slash - path), path, (unsigned)k);
        if (n <= 0 || (size_t)n >= sizeof(spare)) return "failed";
        if (!on_card(lut, spare)) break;
    }
    if (k == 10u || write_checked(lut, ops, spare, in, len, tmp) != 0) return "nosave";
    if (ops->remove_file(ops->user, path) != 0) {
        (void)ops->remove_file(ops->user, spare);
        return "nosave";
    }
    if (write_checked(lut, ops, path, in, len, tmp) != 0) return "spare";
    (void)ops->remove_file(ops->user, spare);
    return NULL;
}

static bool name_ok(const char *s)
{
    size_t n = 0u;
    for (; s[n]; ++n) {
        const char c = s[n];
        const bool plain = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
        if (!plain && (n == 0u || (c != ' ' && c != '-' && c != '_'))) return false;
    }
    return n > 0u && n <= ZVP_LR_NAME_MAX && s[n - 1u] != ' ';
}

static bool same_name(const char *file, const char *name)
{
    const char *dot = strrchr(file, '.');
    const size_t n = dot ? (size_t)(dot - file) : strlen(file);
    return n == strlen(name) && strncasecmp(file, name, n) == 0;
}

/* Cards with FAT32 only take 8+3 characters. */
static bool short_path(const zvp_lut_ctx_t *lut, char drive, const char *name, char *out, size_t cap)
{
    char base[9];
    size_t n = 0u;
    for (; *name && n < 8u; ++name) {
        const char c = *name;
        if (c == ' ' || c == '-') continue;
        base[n++] = (c >= 'a' && c <= 'z') ? (char)(c - 'a' + 'A') : c;
    }
    base[n] = '\0';
    for (uint32_t k = 0u; k < 10u; ++k) {
        if (k) snprintf(out, cap, "%c:/ZVP/%.7s%u.ZPL", drive, base, (unsigned)k);
        else snprintf(out, cap, "%c:/ZVP/%s.ZPL", drive, base);
        if (!on_card(lut, out)) return true;
    }
    return false;
}

static const char *save_new(const zvp_lut_ctx_t *lut, const zvp_lr_ops_t *ops, uint32_t n,
                            zvp_lr_req_t *r, uint8_t *tmp)
{
    if (!name_ok(r->name)) return "badname";
    uint32_t cards = 0u;
    char drive = 0;
    for (uint32_t i = 0u; i < n; ++i) {
        if (s_sets[i].is_embedded) continue;
        if (same_name(s_sets[i].name, r->name)) return "exists";
        if (!drive && s_sets[i].path[1] == ':') drive = s_sets[i].path[0];
        cards++;
    }
    /* The list on the camera has no room for more. */
    if (n >= ZVP_LUT_SD_MAX_ITEMS && cards > 0u) return "many";
    if (!drive) drive = ops->card(ops->user);
    if (!drive) return "nocard";
    snprintf(r->path, sizeof(r->path), "%c:/ZVP/%s.zplook", drive, r->name);
    if (on_card(lut, r->path)) return "exists"; /* a damaged file, or no set at all */
    int rc = write_checked(lut, ops, r->path, r->in, r->in_len, tmp);
    if (rc == ZVP_FSYS_ERR_INVALID_PATH) {
        if (!short_path(lut, drive, r->name, r->path, sizeof(r->path))) return "exists";
        rc = write_checked(lut, ops, r->path, r->in, r->in_len, tmp);
    }
    return rc == 0 ? NULL : "nosave";
}

static const char *save_set(zvp_lut_ctx_t *lut, const zvp_lr_ops_t *ops, zvp_lr_req_t *r)
{
    if (!r->in || zvp_lut_validate_bundle(r->in, r->in_len, NULL, NULL) != 0) return "badset";
    const uint32_t n = scan_sets(lut);
    if (r->path[0] && !find_card_set(n, r->path)) return "gone";
    uint8_t *tmp = (uint8_t *)malloc(ZVP_LUT_BUNDLE_MAX_BYTES);
    if (!tmp) return "failed";
    const char *err = r->path[0] ? replace_set(lut, ops, r->path, r->in, r->in_len, tmp)
                                 : save_new(lut, ops, n, r, tmp);
    free(tmp);
    return err;
}

static void put_set_file(zvp_lut_ctx_t *lut, zvp_lr_req_t *r)
{
    size_t got = 0u;
    if (find_card_set(scan_sets(lut), r->path) && read_card(lut, r->path, r->out, r->cap, &got) == 0) {
        r->len = got;
    }
}

/* ---- one request, on the UI thread --------------------------------------- */

static const char *change(zvp_lut_ctx_t *lut, const zvp_lr_ops_t *ops, zvp_lr_req_t *r)
{
    if (r->op == ZVP_LR_SAVE_SET) return save_set(lut, ops, r);
    if (r->op == ZVP_LR_DELETE_SET) {
        if (!find_card_set(scan_sets(lut), r->path)) return "gone";
        return ops->remove_file(ops->user, r->path) == 0 ? NULL : "failed";
    }
    const int slot = find_slot(lut, r->id);
    int rc = -1;
    if (r->op != ZVP_LR_LOAD_SET && slot < 0) return "gone";
    if (r->op == ZVP_LR_SELECT) {
        rc = ops->select(ops->user, (uint32_t)slot);
    } else if (r->op == ZVP_LR_FAVORITE) {
        const bool on = r->value != 0;
        rc = zvp_lut_is_favorite(lut, (uint32_t)slot) == on
                 ? 0 : zvp_lut_toggle_favorite(lut, (uint32_t)slot, NULL);
    } else if (r->op == ZVP_LR_LOAD_SET) {
        const uint32_t n = scan_sets(lut);
        for (uint32_t i = 0u; i < n; ++i) {
            if (strncmp(s_sets[i].path, r->path, sizeof(s_sets[i].path)) == 0) {
                rc = zvp_lut_hot_import_item(lut, &s_sets[i]);
                return rc == 0 ? NULL : "badset";
            }
        }
        return "gone";
    } else {
        /* A setting is only changed on the filter the page showed. */
        if (slot == 0 || (uint32_t)slot != lut->active_sel) return "gone";
        if (r->op == ZVP_LR_RESET) rc = zvp_lut_reset_current_adjust(lut, false);
        else if (r->param < ZVP_LR_PARAMS) rc = zvp_lut_set_param_value(lut, (zvp_lut_param_t)r->param, r->value);
    }
    return rc == 0 ? NULL : "failed";
}

void zvp_lr_run(zvp_lut_ctx_t *lut, const zvp_lr_ops_t *ops, zvp_lr_req_t *r)
{
    if (!r) return;
    r->len = 0u;
    if (!lut || !ops || !r->out) return;
    if (r->op == ZVP_LR_CAMERA) { /* works without filters too */
        put_camera(lut, ops, r);
        if (r->len >= r->cap) r->len = 0u;
        return;
    }
    if (!lut->bundle_ready) return;
    if (r->op >= ZVP_LR_CHANGES) {
        const char *err = ops->blocked(ops->user);
        if (!err && lut->fine_editing) err = "busy";
        if (!err) {
            ops->before(ops->user, r->op);
            err = change(lut, ops, r);
            ops->after(ops->user, r->op);
        }
        put_state(lut, r, err);
        if (r->op == ZVP_LR_SAVE_SET && r->len > 0u && r->len < r->cap) {
            r->len--; /* one more field, before the closing brace */
            put(r, ",\"path\":");
            put_str(r, err ? "" : r->path, sizeof(r->path));
            put(r, "}");
        }
    } else if (r->op == ZVP_LR_LIST) {
        put_list(lut, r);
    } else if (r->op == ZVP_LR_SETS) {
        put_sets(lut, r);
    } else if (r->op == ZVP_LR_PACKETS) {
        put_packets(lut, r);
    } else if (r->op == ZVP_LR_READ_SET) {
        put_set_file(lut, r);
    } else {
        put_state(lut, r, NULL);
    }
    if (r->len >= r->cap) r->len = 0u;
}

/* ---- handing over between threads ---------------------------------------- */

enum { BOX_EMPTY = 0, BOX_WAITING, BOX_RUNNING, BOX_DONE };
static int s_box = BOX_EMPTY;
static zvp_lr_req_t *s_box_req = NULL;
static pthread_mutex_t s_box_lock = PTHREAD_MUTEX_INITIALIZER; /* web threads queue here */

bool zvp_lr_pending(void)
{
    return __atomic_load_n(&s_box, __ATOMIC_ACQUIRE) == BOX_WAITING;
}

void zvp_lr_serve(zvp_lut_ctx_t *lut, const zvp_lr_ops_t *ops)
{
    int want = BOX_WAITING;
    if (!__atomic_compare_exchange_n(&s_box, &want, BOX_RUNNING, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
        return;
    }
    zvp_lr_run(lut, ops, s_box_req);
    __atomic_store_n(&s_box, BOX_DONE, __ATOMIC_RELEASE);
}

bool zvp_lr_call(zvp_lr_req_t *req, const volatile bool *stop)
{
    if (!req || !req->out) return false;
    bool done = false;
    pthread_mutex_lock(&s_box_lock);
    if (!stop || !*stop) {
        s_box_req = req;
        __atomic_store_n(&s_box, BOX_WAITING, __ATOMIC_RELEASE);
        for (uint32_t ms = 0u; !done; ms += 4u) {
            usleep(4000);
            done = __atomic_load_n(&s_box, __ATOMIC_ACQUIRE) == BOX_DONE;
            if (!done && (ms >= ZVP_LR_WAIT_MS || (stop && *stop))) {
                /* Take it back, unless it is being answered right now: then
                 * the answer still goes into req, so wait for it. */
                int want = BOX_WAITING;
                if (__atomic_compare_exchange_n(&s_box, &want, BOX_EMPTY, false,
                                                __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
                    break;
                }
            }
        }
        s_box_req = NULL;
        __atomic_store_n(&s_box, BOX_EMPTY, __ATOMIC_RELEASE);
    }
    pthread_mutex_unlock(&s_box_lock);
    return done && req->len > 0u;
}

/* ---- sample pictures, on a web thread ------------------------------------ */

const uint8_t *zvp_lr_scene(size_t *out_len)
{
    if (out_len) *out_len = sizeof(k_zvp_scene_px);
    return k_zvp_scene_px;
}

size_t zvp_lr_pics(uint32_t first, uint32_t count, uint8_t *buf, size_t cap,
                   const volatile bool *stop)
{
    static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
    static float lin[ZVP_SCENE_COLORS][3], res[ZVP_SCENE_COLORS][3];
    static bool undone = false;
    /* First half: colour data from the camera. Second half: the pictures. */
    const size_t half = (cap / 2u) & ~(size_t)7u;
    const size_t need = 8u + ZVP_LR_PICS_PER_CALL * ZVP_LR_PIC_BYTES;
    if (!buf || half < need) return 0u;
    zvp_lr_req_t r;
    memset(&r, 0, sizeof(r));
    r.op = ZVP_LR_PACKETS;
    r.first = first;
    r.count = count;
    r.out = (char *)buf;
    r.cap = half;
    if (!zvp_lr_call(&r, stop)) return 0u;

    pthread_mutex_lock(&lock);
    if (!undone) {
        zvp_dr_colors_undo(k_zvp_scene_rgb, ZVP_SCENE_COLORS, lin, res);
        undone = true;
    }
    pthread_mutex_unlock(&lock);

    pic_head_t h;
    memcpy(&h, buf, sizeof(h));
    const zvp_lut_slot_packet_t *pkt = (const zvp_lut_slot_packet_t *)(const void *)(buf + sizeof(h));
    uint8_t *out = buf + half;
    memcpy(out, &h.rev, 4u);
    memcpy(out + 4u, &h.count, 4u);
    for (uint32_t i = 0u; i < h.count && !(stop && *stop); ++i) {
        zvp_dr_colors_look((h.have >> i) & 1u ? &pkt[i] : NULL, k_zvp_scene_rgb, ZVP_SCENE_COLORS,
                           (const float (*)[3])lin, (const float (*)[3])res,
                           out + 8u + (size_t)i * ZVP_LR_PIC_BYTES);
        usleep(1000); /* the camera comes first */
    }
    const size_t len = 8u + (size_t)h.count * ZVP_LR_PIC_BYTES;
    memmove(buf, out, len);
    return len;
}
