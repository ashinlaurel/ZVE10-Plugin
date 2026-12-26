#include "zvp_ui_internal.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ============================================================================
 * Photo editor, opened by holding REC on a photo in playback. Like the quick
 * panel it is a view of the filter drawer: the drawer is open, so keys, touch and
 * power off behave as they do there.
 *
 * Left / Right or top dial: setting. Lower dial: value. Down: back to 0. Tap or
 * zoom lever: 100%. Fn: before / after. Centre: save a copy. Up: leave.
 * State is told by words and position, never by colour.
 * ========================================================================== */

#if ZVP_FEAT_PHOTO_EDIT

#include "zvp_darkroom.h"

#define PE_TR(zh, en) ZVP_TR(zh, en, en, en, en, en)

enum {
    PE_X        = 14,
    PE_LINE_W   = ZVP_PE_VIEW_W - 2 * PE_X,
    PE_MSG_MS   = 5000,
    PE_CLOSE_MS = 2500,
    PE_ZOOM_MS  = 500, /* rest on Sharpness or Grain before the slow 100% view is read */
    PE_TAP_PX   = 16,
};

static struct {
    lv_obj_t *panel, *img, *name, *val, *line, *mid, *fill, *knob, *tag[5];
    lv_obj_t *help, *help_file, *note, *note_lbl;
    lv_image_dsc_t dsc;
    lv_point_t press;

    bool          opened;
    bool          ready;    /* the photo is on screen */
    bool          dirty;    /* picture must be worked out again */
    bool          before;
    bool          help_on;
    bool          leave_asked;
    bool          zoom;     /* wanted; shown once the part is there */
    uint8_t       item;
    int           zoom_x, zoom_y;
    uint64_t      zoom_ms;
    uint64_t      note_ms;  /* note goes away, 0 = stays */
    uint64_t      close_ms;
    int           shown_pct;
    uint32_t      before_seq, zoom_seq;
    uint32_t      paints;
    zvp_pe_set_t  set;
    zvp_pe_set_t  saved;
    uint8_t      *pic;      /* one block: rgb window, then ARGB screen */
} s_pe;

static const char *pe_name(uint32_t item)
{
    switch (item) {
    case ZVP_PE_BRIGHT:     return PE_TR("亮度", "Brightness");
    case ZVP_PE_HIGHLIGHTS: return PE_TR("高光", "Highlights");
    case ZVP_PE_SHADOWS:    return PE_TR("阴影", "Shadows");
    case ZVP_PE_CONTRAST:   return PE_TR("对比度", "Contrast");
    case ZVP_PE_WARMTH:     return PE_TR("冷暖", "Warmth");
    case ZVP_PE_SHARPNESS:  return PE_TR("锐度", "Sharpness");
    case ZVP_PE_GRAIN:      return PE_TR("颗粒", "Grain");
    default:                return PE_TR("颗粒大小", "Grain size");
    }
}

static const char *pe_error(int rc)
{
    switch (rc) {
    case -ENOSPC:    return PE_TR("存储卡已满", "The card is full");
    case -ENOMEM:    return PE_TR("内存不足", "Not enough memory right now");
    case -ECANCELED: return PE_TR("已取消", "Stopped");
    case -EEXIST:    return PE_TR("文件过多", "Too many copies of this photo");
    default:         return NULL;
    }
}

static void pe_say(const char *text, uint32_t ms)
{
    zvp_ui_set_label_if_changed(s_pe.note_lbl, text);
    lv_obj_center(s_pe.note_lbl);
    zvp_ui_set_hidden_if_changed(s_pe.note, false);
    s_pe.note_ms = ms ? zvp_monotonic_ms() + ms : 0u;
}

static void pe_quiet(void)
{
    zvp_ui_set_hidden_if_changed(s_pe.note, true);
    s_pe.note_ms = 0u;
}

static bool pe_zoom_shown(const zvp_pe_ctx_t *pe)
{
    return s_pe.zoom && pe->photo && pe->photo->crop_ok;
}

/* The picture as the settings make it. UI thread, only when something changed. */
static void pe_paint(zvp_runtime_t *rt)
{
    zvp_pe_ctx_t *pe = &rt->photo_edit;
    zvp_pe_photo_t *ph = pe->photo;
    if (!ph || !s_pe.pic) return;
    const uint64_t t0 = zvp_monotonic_ms();
    const bool swap = ph->orientation >= 5;
    const int uw = swap ? ph->h : ph->w, uh = swap ? ph->w : ph->h;
    const bool zoom = pe_zoom_shown(pe);
    static const zvp_pe_set_t none;
    const zvp_pe_set_t *set = s_pe.before ? &none : &s_pe.set;
    const uint8_t *src = zoom ? ph->crop : ph->fit;
    const int w = zoom ? ph->crop_w : ph->fit_w, h = zoom ? ph->crop_h : ph->fit_h;
    const int x = zoom ? ph->crop_x : 0, y = zoom ? ph->crop_y : 0;
    uint8_t *view = s_pe.pic, *part = view + ZVP_PE_VIEW_W * ZVP_PE_VIEW_H * 3;
    uint32_t *argb = (uint32_t *)(void *)(part + ZVP_PE_VIEW_W * ZVP_PE_VIEW_H * 3);
    zvp_pe_run_t run;
    int rc = zvp_pe_need_tile(pe, set);
    if (rc == 0) {
        rc = zvp_pe_run_begin(&run, set, &ph->map, pe->tile, zoom ? uw : w, zoom ? uh : h,
                              zoom ? 8 : uw * 8 / w, w);
    }
    if (rc == 0) {
        zvp_pe_apply(&run, src, x, y, w, h, x, y, w, h, part);
        zvp_pe_run_end(&run);
    } else {
        memcpy(part, src, (size_t)w * (size_t)h * 3u);
        pe_say(pe_error(-ENOMEM), PE_MSG_MS);
    }
    const uint64_t t1 = zvp_monotonic_ms();
    const int ox = (ZVP_PE_VIEW_W - w) / 2, oy = (ZVP_PE_VIEW_H - h) / 2;
    memset(view, 0, (size_t)ZVP_PE_VIEW_W * ZVP_PE_VIEW_H * 3u);
    for (int j = 0; j < h; ++j) {
        memcpy(view + ((size_t)(oy + j) * ZVP_PE_VIEW_W + (size_t)ox) * 3u, part + (size_t)j * (size_t)w * 3u,
               (size_t)w * 3u);
    }
    zvp_dr_dither_argb(view, argb, ZVP_PE_VIEW_W, ZVP_PE_VIEW_H);
    lv_obj_invalidate(s_pe.img);
    if (s_pe.paints++ < 40u) {
        zvp_logf("[edit] screen %s %s=%d: work=%ums convert=%ums", zoom ? "100%" : "fit",
                 pe_name(s_pe.item), s_pe.set.v[s_pe.item], (unsigned)(t1 - t0),
                 (unsigned)(zvp_monotonic_ms() - t1));
    }
}

static void pe_strip(const zvp_pe_ctx_t *pe)
{
    char b[24];
    const int v = s_pe.set.v[s_pe.item];
    const bool size = s_pe.item == ZVP_PE_GRAIN_SIZE, one_way = s_pe.item == ZVP_PE_GRAIN;
    zvp_ui_set_label_if_changed(s_pe.name, pe_name(s_pe.item));
    if (size) {
        snprintf(b, sizeof(b), "%s", v == 2 ? PE_TR("大", "Large") : (v == 1 ? PE_TR("中", "Medium") : PE_TR("小", "Small")));
    } else if (one_way && v == 0) {
        snprintf(b, sizeof(b), "%s", PE_TR("关闭", "Off"));
    } else {
        snprintf(b, sizeof(b), v > 0 && !one_way ? "+%d" : "%d", v);
    }
    zvp_ui_set_label_if_changed(s_pe.val, b);
    const int zero = one_way ? PE_X : ZVP_PE_VIEW_W / 2;
    const int at = one_way ? PE_X + v * (PE_LINE_W - 6) / 10 + 3 : zero + v * 30;
    zvp_ui_set_hidden_if_changed(s_pe.line, size);
    zvp_ui_set_hidden_if_changed(s_pe.fill, size);
    zvp_ui_set_hidden_if_changed(s_pe.knob, size);
    zvp_ui_set_hidden_if_changed(s_pe.mid, size || one_way);
    lv_obj_set_x(s_pe.fill, at < zero ? at : zero);
    lv_obj_set_width(s_pe.fill, at < zero ? zero - at : (at > zero ? at - zero : 1));
    lv_obj_set_x(s_pe.knob, at - 3);

    const char *t = "";
    if (s_pe.ready) {
        const bool z = pe_zoom_shown(pe);
        if (s_pe.before) t = z ? PE_TR("原图 100%", "Before 100%") : PE_TR("原图", "Before");
        else if (s_pe.zoom) t = z ? "100%" : "100% ...";
    }
    for (int i = 0; i < 5; ++i) zvp_ui_set_label_if_changed(s_pe.tag[i], t);
    zvp_ui_set_hidden_if_changed(s_pe.help, !(s_pe.help_on && s_pe.ready));
}

static void pe_touched(void)
{
    s_pe.help_on = false;
    s_pe.leave_asked = false;
    if (s_pe.close_ms == 0u) pe_quiet();
}

static void pe_set_zoom(bool on, uint32_t delay)
{
    if (on != s_pe.zoom) s_pe.dirty = true;
    s_pe.zoom = on;
    s_pe.zoom_ms = zvp_monotonic_ms() + delay;
}

static void pe_pick(int dir)
{
    s_pe.before = false;
    s_pe.dirty = true;
    s_pe.item = (uint8_t)(((int)s_pe.item + dir + ZVP_PE_ITEM_COUNT) % ZVP_PE_ITEM_COUNT);
    pe_set_zoom(s_pe.item >= ZVP_PE_SHARPNESS, PE_ZOOM_MS); /* not visible on a shrunk photo */
}

static void pe_value(int dir)
{
    const int v = s_pe.set.v[s_pe.item] + dir;
    if (v < zvp_pe_min(s_pe.item) || v > zvp_pe_max(s_pe.item)) return;
    s_pe.set.v[s_pe.item] = (int8_t)v;
    s_pe.before = false;
    s_pe.dirty = true;
}

static bool pe_saving(zvp_runtime_t *rt)
{
    return s_pe.shown_pct >= 0 && zvp_pe_busy(&rt->photo_edit);
}

/* Up or REC. Changes that were not saved need a second press. */
void zvp_ui_edit_leave(zvp_runtime_t *rt)
{
    if (!rt || !s_pe.opened) return;
    const bool unsaved = s_pe.ready && zvp_pe_changes(&s_pe.set) && memcmp(&s_pe.set, &s_pe.saved, sizeof(s_pe.set)) != 0;
    if (unsaved && !s_pe.leave_asked && !pe_saving(rt)) {
        s_pe.leave_asked = true;
        pe_say(PE_TR("未保存。再按一次离开", "Not saved. Up again: leave    Centre: save"), 0u);
        zvp_ui_sync_overlay(&rt->ui);
        return;
    }
    zvp_ui_lut_drawer_close(rt, "photo_edit");
}

static void pe_save(zvp_runtime_t *rt)
{
    if (!zvp_pe_changes(&s_pe.set)) {
        pe_say(PE_TR("尚无改动", "Nothing changed yet"), PE_MSG_MS);
        return;
    }
    if (memcmp(&s_pe.set, &s_pe.saved, sizeof(s_pe.set)) == 0) {
        pe_say(PE_TR("已保存", "Already saved"), PE_MSG_MS);
        return;
    }
    const int rc = zvp_pe_save(&rt->photo_edit, &s_pe.set);
    if (rc == 0) {
        s_pe.shown_pct = 0;
        pe_say(PE_TR("正在保存 0%", "Saving 0%"), 0u);
    } else {
        pe_say(rc == -EBUSY ? PE_TR("请稍候", "One moment, then press again") : PE_TR("无法保存", "Could not save"), PE_MSG_MS);
    }
}

bool zvp_ui_edit_on_key(zvp_ui_t *ui, zvp_runtime_t *rt, uint32_t act)
{
    if (!ui || !rt || !s_pe.opened) return false;
    const bool dial = (act & (ZVP_ACT_DIAL_NEXT | ZVP_ACT_DIAL_PREV)) != 0u;
    const int dir = (act & (ZVP_ACT_DIAL_NEXT | ZVP_ACT_NAV_RIGHT)) ? 1 : -1;
    if (!dial && (act & ZVP_ACT_NAV_UP)) {
        zvp_ui_edit_leave(rt);
        return true;
    }
    if (!s_pe.ready || pe_saving(rt)) return true;
    if (!dial && !(act & (ZVP_ACT_NAV_LEFT | ZVP_ACT_NAV_RIGHT | ZVP_ACT_NAV_DOWN | ZVP_ACT_NAV_ENTER))) return true;
    pe_touched();
    if (dial) {
        if (ZVP_ACT_IS_TOP_DIAL(act)) pe_pick(dir);
        else pe_value(dir);
    } else if (act & (ZVP_ACT_NAV_LEFT | ZVP_ACT_NAV_RIGHT)) {
        pe_pick(dir);
    } else if (act & ZVP_ACT_NAV_ENTER) {
        pe_save(rt);
    } else {
        s_pe.set.v[s_pe.item] = 0;
        s_pe.before = false;
        s_pe.dirty = true;
    }
    pe_strip(&rt->photo_edit); /* the words at once, the picture on the next tick */
    return true;
}

static void on_pe_touch(lv_event_t *e)
{
    zvp_runtime_t *rt = zvp_runtime_get();
    lv_indev_t *in = lv_indev_active();
    if (!rt || !in || !s_pe.opened) return;
    lv_point_t p;
    lv_indev_get_point(in, &p);
    if (lv_event_get_code(e) == LV_EVENT_PRESSED) {
        s_pe.press = p;
        return;
    }
    if (LV_ABS(p.x - s_pe.press.x) > PE_TAP_PX || LV_ABS(p.y - s_pe.press.y) > PE_TAP_PX) return;
    if (!s_pe.ready || pe_saving(rt)) return;
    const bool help = s_pe.help_on;
    pe_touched();
    const zvp_pe_photo_t *ph = rt->photo_edit.photo;
    if (help || !ph || p.y >= ZVP_PE_VIEW_H) {
        pe_strip(&rt->photo_edit);
        return;
    }
    if (s_pe.zoom) {
        pe_set_zoom(false, 0u);
    } else if (p.x >= ph->fit_x && p.x < ph->fit_x + ph->fit_w && p.y >= ph->fit_y && p.y < ph->fit_y + ph->fit_h) {
        const bool swap = ph->orientation >= 5;
        s_pe.zoom_x = (p.x - ph->fit_x) * (swap ? ph->h : ph->w) / ph->fit_w;
        s_pe.zoom_y = (p.y - ph->fit_y) * (swap ? ph->w : ph->h) / ph->fit_h;
        rt->photo_edit.photo->crop_ok = false; /* no job touches it: checked by pe_saving and zoom */
        pe_set_zoom(true, 0u);
    }
    pe_strip(&rt->photo_edit);
}

/* ---- opening ------------------------------------------------------------------ */

/* REC held in playback. */
void zvp_ui_edit_request(zvp_runtime_t *rt)
{
    if (!rt || rt->input.lut_drawer_open || rt->input.menu_visible) return;
    char seen[ZVP_PE_PATH_MAX] = "", path[ZVP_PE_PATH_MAX];
    zvp_pb_tag_last_open(seen, sizeof(seen));
    int rc = -ENOENT;
    if (zvp_pe_jpeg_path(seen, path, sizeof(path))) rc = zvp_pe_open(&rt->photo_edit, path);
    zvp_logf("[edit] REC hold on %s single=%d rc=%d", seen[0] ? seen : "?",
             zvp_menu_touch_is_single_pb_preview() ? 1 : 0, rc);
    zvp_ui_quick_request(false);
    __atomic_store_n(&rt->input.photo_edit, true, __ATOMIC_RELEASE);
    zvp_input_set_lut_drawer_open(&rt->input, true);
    zvp_runtime_handle_action_mask(ZVP_ACT_TOGGLE_LUT_DRAWER);
    if (!s_pe.opened) { /* the screen could not be built */
        zvp_ui_lut_drawer_close(rt, "photo_edit_failed");
        return;
    }
    if (rc != 0) {
        pe_say(rc == -EBUSY    ? PE_TR("上一张仍在保存", "Still saving the last photo")
               : rc == -ENOMEM ? pe_error(rc)
                               : PE_TR("只能编辑照片", "Only photos can be edited"), 0u);
        s_pe.close_ms = zvp_monotonic_ms() + PE_CLOSE_MS;
    }
}

static void pe_opened(zvp_runtime_t *rt, int rc)
{
    const size_t px = (size_t)ZVP_PE_VIEW_W * ZVP_PE_VIEW_H;
    if (rc == 0 && !s_pe.pic) s_pe.pic = (uint8_t *)malloc(px * 10u);
    if (rc == 0 && !s_pe.pic) rc = -ENOMEM;
    if (rc != 0) {
        const char *t = pe_error(rc);
        pe_say(t ? t : PE_TR("无法打开这张照片", "This photo has no JPEG I can open"), 0u);
        s_pe.close_ms = zvp_monotonic_ms() + PE_CLOSE_MS;
        return;
    }
    const zvp_pe_photo_t *ph = rt->photo_edit.photo;
    const bool swap = ph->orientation >= 5;
    s_pe.zoom_x = (swap ? ph->h : ph->w) / 2;
    s_pe.zoom_y = (swap ? ph->w : ph->h) / 2;
    memset(&s_pe.dsc, 0, sizeof(s_pe.dsc));
    s_pe.dsc.header.magic = LV_IMAGE_HEADER_MAGIC;
    s_pe.dsc.header.cf = LV_COLOR_FORMAT_ARGB8888;
    s_pe.dsc.header.w = ZVP_PE_VIEW_W;
    s_pe.dsc.header.h = ZVP_PE_VIEW_H;
    s_pe.dsc.header.stride = ZVP_PE_VIEW_W * 4;
    s_pe.dsc.data_size = (uint32_t)(px * 4u);
    s_pe.dsc.data = s_pe.pic + px * 6u;
    memset(s_pe.pic, 0, px * 10u);
    lv_image_set_src(s_pe.img, &s_pe.dsc);
    zvp_ui_set_hidden_if_changed(s_pe.img, false);
    const char *base = strrchr(ph->path, '/');
    zvp_ui_set_label_if_changed(s_pe.help_file, base ? base + 1 : ph->path);
    s_pe.ready = true;
    s_pe.dirty = true;
    s_pe.help_on = true;
    pe_quiet();
}

void zvp_ui_edit_tick(zvp_runtime_t *rt, uint64_t now)
{
    if (!rt || !s_pe.opened) return;
    zvp_pe_ctx_t *pe = &rt->photo_edit;
    if (!rt->pb_tag.in_playback) { /* half-press: the camera is shooting again */
        zvp_ui_lut_drawer_close(rt, "photo_edit_playback_left");
        return;
    }
    if (s_pe.close_ms != 0u) {
        if (now >= s_pe.close_ms) zvp_ui_lut_drawer_close(rt, "photo_edit_message");
        return;
    }
    if (s_pe.note_ms != 0u && now >= s_pe.note_ms) pe_quiet();

    int rc = 0;
    const zvp_pe_job_t done = zvp_pe_take_done(pe, &rc);
    if (done == ZVP_PE_JOB_OPEN) {
        pe_opened(rt, rc);
    } else if (done == ZVP_PE_JOB_ZOOM) {
        if (rc != 0) s_pe.zoom = false;
        s_pe.dirty = true;
    } else if (done == ZVP_PE_JOB_SAVE) {
        char b[96];
        s_pe.shown_pct = -1;
        if (rc == 0) {
            s_pe.saved = pe->save_set;
            snprintf(b, sizeof(b), "%s %s", PE_TR("已保存", "Saved as"), pe->saved);
        } else {
            const char *t = pe_error(rc);
            snprintf(b, sizeof(b), "%s (%d)", t ? t : PE_TR("无法保存", "Could not save"), rc);
        }
        pe_say(b, PE_MSG_MS);
    }
    const uint32_t bs = __atomic_load_n(&rt->input.edit_before_seq, __ATOMIC_ACQUIRE);
    const uint32_t zs = __atomic_load_n(&rt->input.edit_zoom_seq, __ATOMIC_ACQUIRE);
    if (s_pe.ready) {
        if (pe_saving(rt)) {
            const int pct = __atomic_load_n(&pe->progress, __ATOMIC_ACQUIRE);
            if (pct != s_pe.shown_pct) {
                char b[48];
                s_pe.shown_pct = pct;
                snprintf(b, sizeof(b), "%s %d%%", PE_TR("正在保存", "Saving"), pct);
                pe_say(b, 0u);
            }
        } else {
            if (bs != s_pe.before_seq) {
                pe_touched();
                s_pe.before = !s_pe.before;
                s_pe.dirty = true;
            }
            if (zs != s_pe.zoom_seq) {
                pe_touched();
                pe_set_zoom(rt->input.edit_zoom_in, 0u);
            }
            if (s_pe.zoom && !pe->photo->crop_ok && now >= s_pe.zoom_ms && !zvp_pe_busy(pe)) {
                (void)zvp_pe_zoom(pe, s_pe.zoom_x, s_pe.zoom_y);
            }
        }
    }
    s_pe.before_seq = bs;
    s_pe.zoom_seq = zs;
    if (s_pe.ready && s_pe.dirty) {
        s_pe.dirty = false;
        pe_paint(rt);
        pe_strip(pe);
    }
}

void zvp_ui_edit_sync(zvp_ui_t *ui, zvp_runtime_t *rt, bool open)
{
    if (!ui || !rt || !s_pe.panel) return;
    if (open && !s_pe.opened) {
        s_pe.opened = true;
        s_pe.ready = s_pe.dirty = s_pe.before = s_pe.help_on = s_pe.leave_asked = s_pe.zoom = false;
        s_pe.item = ZVP_PE_HIGHLIGHTS;
        s_pe.close_ms = 0u;
        s_pe.shown_pct = -1;
        s_pe.paints = 0u;
        s_pe.before_seq = __atomic_load_n(&rt->input.edit_before_seq, __ATOMIC_ACQUIRE);
        s_pe.zoom_seq = __atomic_load_n(&rt->input.edit_zoom_seq, __ATOMIC_ACQUIRE);
        memset(&s_pe.set, 0, sizeof(s_pe.set));
        s_pe.set.v[ZVP_PE_GRAIN_SIZE] = 1;
        memset(&s_pe.saved, 0, sizeof(s_pe.saved));
        zvp_ui_set_hidden_if_changed(s_pe.img, true);
        pe_strip(&rt->photo_edit);
        pe_say(PE_TR("正在打开", "Opening..."), 0u);
    } else if (!open && s_pe.opened) {
        s_pe.opened = false;
        s_pe.ready = false;
        lv_image_set_src(s_pe.img, NULL);
        free(s_pe.pic);
        s_pe.pic = NULL;
        zvp_pe_close(&rt->photo_edit);
        zvp_logf("[edit] closed");
    }
    zvp_ui_set_hidden_if_changed(s_pe.panel, !open);
}

static lv_obj_t *pe_box(lv_obj_t *parent, int x, int y, int w, int h, lv_color_t c, lv_opa_t opa)
{
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_obj_set_style_bg_color(o, c, 0);
    lv_obj_set_style_bg_opa(o, opa, 0);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    return o;
}

void zvp_ui_edit_build(lv_obj_t *scr)
{
    free(s_pe.pic);
    memset(&s_pe, 0, sizeof(s_pe));
    s_pe.shown_pct = -1;
    const int y = ZVP_PE_VIEW_H;
    lv_obj_t *p = pe_box(scr, 0, 0, ZVP_SCREEN_WIDTH, ZVP_SCREEN_HEIGHT, ZVP_COLOR_BG_BLACK, LV_OPA_COVER);
    lv_obj_add_flag(p, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_HIDDEN | LV_OBJ_FLAG_PRESS_LOCK);
    lv_obj_add_event_cb(p, on_pe_touch, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(p, on_pe_touch, LV_EVENT_RELEASED, NULL);
    s_pe.panel = p;
    s_pe.img = lv_image_create(p);
    lv_obj_set_pos(s_pe.img, 0, 0);
    lv_obj_clear_flag(s_pe.img, LV_OBJ_FLAG_CLICKABLE);
    s_pe.name = zvp_ui_make_label(p, "", &zvp_font_zh24, ZVP_COLOR_WHITE);
    lv_obj_set_pos(s_pe.name, PE_X, y + 4);
    s_pe.val = zvp_ui_make_label(p, "", &zvp_font_zh24, ZVP_COLOR_WHITE);
    lv_obj_align(s_pe.val, LV_ALIGN_TOP_RIGHT, -PE_X, y + 4);
    s_pe.line = pe_box(p, PE_X, y + 43, PE_LINE_W, 2, lv_color_hex(0x777777), LV_OPA_COVER);
    s_pe.mid = pe_box(p, ZVP_PE_VIEW_W / 2 - 1, y + 38, 2, 12, lv_color_hex(0x999999), LV_OPA_COVER);
    s_pe.fill = pe_box(p, ZVP_PE_VIEW_W / 2, y + 42, 1, 4, ZVP_COLOR_WHITE, LV_OPA_COVER);
    s_pe.knob = pe_box(p, 0, y + 37, 6, 14, ZVP_COLOR_WHITE, LV_OPA_COVER);
    static const int8_t dx[5] = { -1, 1, 0, 0, 0 }, dy[5] = { 0, 0, -1, 1, 0 };
    for (int i = 0; i < 5; ++i) { /* white on a thin black edge: readable on any photo */
        s_pe.tag[i] = zvp_ui_make_label(p, "", &zvp_font_zh18, i == 4 ? ZVP_COLOR_WHITE : ZVP_COLOR_BG_BLACK);
        lv_obj_align(s_pe.tag[i], LV_ALIGN_TOP_RIGHT, -12 + dx[i], 8 + dy[i]);
    }
    s_pe.help = pe_box(p, 90, 160, 460, 250, ZVP_COLOR_BG_BLACK, 215);
    s_pe.help_file = zvp_ui_make_label(s_pe.help, "", &zvp_font_zh18, ZVP_COLOR_WHITE);
    lv_obj_set_pos(s_pe.help_file, 40, 10);
    lv_obj_t *k = zvp_ui_make_label(s_pe.help, PE_TR("左 / 右\n下拨轮\n下\n点按\nFn\nOK\n上",
                                                     "Left / Right\nLower dial\nDown\nTap\nFn\nCentre\nUp"),
                                    &zvp_font_zh18, ZVP_COLOR_WHITE);
    lv_obj_set_pos(k, 40, 42);
    lv_obj_set_style_text_line_space(k, 3, 0);
    k = zvp_ui_make_label(s_pe.help, PE_TR("选择项目\n调整\n归零\n放大 100%\n原图\n保存\n关闭",
                                           "choose a setting\nchange it\nback to 0\nzoom to 100% there\nsee before / after\nsave a copy\nleave"),
                          &zvp_font_zh18, ZVP_COLOR_TEXT_SUB_B1);
    lv_obj_set_pos(k, 200, 42);
    lv_obj_set_style_text_line_space(k, 3, 0);
    s_pe.note = pe_box(p, 40, 366, 560, 46, ZVP_COLOR_BG_BLACK, 225);
    s_pe.note_lbl = zvp_ui_make_label(s_pe.note, "", &zvp_font_zh18, ZVP_COLOR_WHITE);
    lv_obj_center(s_pe.note_lbl);
}

#endif /* ZVP_FEAT_PHOTO_EDIT */
