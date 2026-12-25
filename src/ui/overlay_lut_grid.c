#include "zvp_ui_internal.h"
#include "zvp_darkroom.h"
#include "zvp_lut_grid.h"
#include "zvp_sample_scene.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ============================================================================
 * Full-screen filter picker. It is a view of the filter drawer: the drawer is
 * open, so keys, touch, power off and Menu behave as they do there.
 *
 * Each tile shows the sample scene through its filter. The camera has no
 * floating point unit, so a picture is worked out a few colours at a time from
 * the tick. If memory is short the tiles show names only.
 * ========================================================================== */

enum {
    GRID_TAB_H      = 40,
    GRID_X          = 12,
    GRID_Y          = 48,
    GRID_TILE_W     = 148,
    GRID_TILE_H     = 104,
    GRID_PITCH_X    = 156,
    GRID_PITCH_Y    = 110,
    GRID_FOOT_Y     = 384,
    GRID_COLOR_STEP = 32,
    GRID_BUDGET_MS  = 8,
    GRID_TAP_PX     = 16,
    GRID_SWIPE_PX   = 40,
};

#define GRID_NO_SLOT 0xFFFFu

typedef struct grid_pic {
    lv_image_dsc_t dsc;
    uint16_t       px[ZVP_SCENE_W * ZVP_SCENE_H];
    uint16_t       slot; /* finished picture of this slot */
} grid_pic_t;

/* Only exists while the picker is open. */
typedef struct grid_mem {
    grid_pic_t            pic[ZVP_LUT_GRID_TILES];
    float                 lin[ZVP_SCENE_COLORS][3];
    float                 res[ZVP_SCENE_COLORS][3];
    uint8_t               rgb[ZVP_SCENE_COLORS * 3];
    zvp_lut_slot_packet_t raw;
    zvp_lut_slot_packet_t pkt;
    uint32_t              undone; /* colours prepared so far */
    uint32_t              done;   /* colours of the picture being made */
    uint16_t              making; /* its slot */
} grid_mem_t;

typedef struct grid_ui {
    lv_obj_t *panel;
    lv_obj_t *tabs[ZVP_LUT_CAT_COUNT];
    lv_obj_t *tab_lbls[ZVP_LUT_CAT_COUNT];
    lv_obj_t *tab_bars[ZVP_LUT_CAT_COUNT];
    lv_obj_t *tiles[ZVP_LUT_GRID_TILES];
    lv_obj_t *imgs[ZVP_LUT_GRID_TILES];
    lv_obj_t *names[ZVP_LUT_GRID_TILES];
    lv_obj_t *marks[ZVP_LUT_GRID_TILES];
    lv_obj_t *stars[ZVP_LUT_GRID_TILES];
    lv_obj_t *lbl_full;
    lv_obj_t *lbl_pos;
    zvp_lut_grid_t g;
    grid_mem_t    *mem;
    bool           wanted;  /* the drawer opens, or is open, as this view */
    bool           opened;
    lv_point_t     press;
} grid_ui_t;

static grid_ui_t s_grid;

bool zvp_ui_lut_grid_active(void)
{
    return s_grid.wanted;
}

void zvp_ui_lut_grid_request(bool on)
{
    s_grid.wanted = on;
}

/* ---- pictures --------------------------------------------------------------- */

static grid_pic_t *grid_find_pic(uint32_t slot)
{
    if (!s_grid.mem) return NULL;
    for (uint32_t i = 0u; i < ZVP_LUT_GRID_TILES; ++i) {
        if (s_grid.mem->pic[i].slot == slot) return &s_grid.mem->pic[i];
    }
    return NULL;
}

static bool grid_slot_on_screen(uint32_t slot)
{
    for (uint32_t t = 0u; t < ZVP_LUT_GRID_TILES; ++t) {
        if (zvp_lut_grid_tile_slot(&s_grid.g, t) == (int)slot) return true;
    }
    return false;
}

/* There are as many pictures as tiles, so one that is off screen is always free. */
static grid_pic_t *grid_free_pic(void)
{
    for (uint32_t i = 0u; i < ZVP_LUT_GRID_TILES; ++i) {
        grid_pic_t *p = &s_grid.mem->pic[i];
        if (p->slot == GRID_NO_SLOT || !grid_slot_on_screen(p->slot)) return p;
    }
    return NULL;
}

static uint16_t grid_next_missing(void)
{
    const int first = zvp_lut_grid_tile_slot(
        &s_grid.g, (uint32_t)s_grid.g.cursor - (uint32_t)s_grid.g.top_row * ZVP_LUT_GRID_COLS);
    if (first >= 0 && !grid_find_pic((uint32_t)first)) return (uint16_t)first;
    for (uint32_t t = 0u; t < ZVP_LUT_GRID_TILES; ++t) {
        int slot = zvp_lut_grid_tile_slot(&s_grid.g, t);
        if (slot >= 0 && !grid_find_pic((uint32_t)slot)) return (uint16_t)slot;
    }
    return GRID_NO_SLOT;
}

static void grid_show_pics(void)
{
    for (uint32_t t = 0u; t < ZVP_LUT_GRID_TILES; ++t) {
        int slot = zvp_lut_grid_tile_slot(&s_grid.g, t);
        grid_pic_t *p = slot >= 0 ? grid_find_pic((uint32_t)slot) : NULL;
        if (p && lv_image_get_src(s_grid.imgs[t]) != &p->dsc) {
            lv_image_set_src(s_grid.imgs[t], &p->dsc);
        }
        zvp_ui_set_hidden_if_changed(s_grid.imgs[t], p == NULL);
    }
}

/* 4 bits per colour on this screen: ordered dither, exact steps. */
static void grid_paint(uint16_t *dst, const uint8_t *rgb)
{
    static const uint8_t bayer[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
    const uint8_t *src = k_zvp_scene_px;
    for (uint32_t y = 0u; y < ZVP_SCENE_H; ++y) {
        for (uint32_t x = 0u; x < ZVP_SCENE_W; ++x) {
            const uint8_t *c = &rgb[(uint32_t)*src++ * 3u];
            const uint32_t t = ((uint32_t)bayer[y & 3u][x & 3u] * 2u + 1u) * 17u;
            const uint32_t r = ((uint32_t)c[0] * 32u + t) / (17u * 32u) * 17u;
            const uint32_t g = ((uint32_t)c[1] * 32u + t) / (17u * 32u) * 17u;
            const uint32_t b = ((uint32_t)c[2] * 32u + t) / (17u * 32u) * 17u;
            *dst++ = (uint16_t)((r >> 3) << 11 | (g >> 2) << 5 | b >> 3);
        }
    }
}

static bool grid_load_look(const zvp_lut_ctx_t *lut, uint32_t slot)
{
    grid_mem_t *m = s_grid.mem;
    if (!zvp_lut_get_base_slot_packet(lut, slot, &m->raw)) return false;
    zvp_lut_apply_adjust_ext_to_packet(&m->raw, lut->adjust[slot], &lut->ext_adjust[slot], &m->pkt);
    return true;
}

/* A few milliseconds of work. */
void zvp_ui_lut_grid_tick(zvp_runtime_t *rt)
{
    grid_mem_t *m = s_grid.mem;
    if (!rt || !m || !s_grid.opened) return;
    const uint64_t t0 = zvp_monotonic_ms();
    bool finished = false;
    do {
        if (m->undone < ZVP_SCENE_COLORS) {
            zvp_dr_colors_undo(&k_zvp_scene_rgb[m->undone * 3u], GRID_COLOR_STEP,
                               &m->lin[m->undone], &m->res[m->undone]);
            m->undone += GRID_COLOR_STEP;
            continue;
        }
        if (m->making == GRID_NO_SLOT || !grid_slot_on_screen(m->making)) {
            m->making = grid_next_missing();
            m->done = 0u;
            if (m->making == GRID_NO_SLOT) break;
            if (m->making != 0u && !grid_load_look(&rt->lut, m->making)) {
                /* Unreadable look: show the plain scene rather than try forever. */
                memcpy(m->rgb, k_zvp_scene_rgb, sizeof(m->rgb));
                m->done = ZVP_SCENE_COLORS;
            }
        }
        if (m->done < ZVP_SCENE_COLORS) {
            zvp_dr_colors_look(m->making ? &m->pkt : NULL, &k_zvp_scene_rgb[m->done * 3u],
                               GRID_COLOR_STEP, (const float (*)[3])&m->lin[m->done],
                               (const float (*)[3])&m->res[m->done], &m->rgb[m->done * 3u]);
            m->done += GRID_COLOR_STEP;
            continue;
        }
        grid_pic_t *p = grid_free_pic();
        if (!p) break;
        grid_paint(p->px, m->rgb);
        p->slot = m->making;
        m->making = GRID_NO_SLOT;
        finished = true;
    } while (zvp_monotonic_ms() - t0 < GRID_BUDGET_MS);

    if (finished) {
        grid_show_pics();
        lv_obj_invalidate(s_grid.panel);
    }
}

static void grid_mem_open(void)
{
    if (s_grid.mem) return;
    grid_mem_t *m = (grid_mem_t *)calloc(1u, sizeof(*m));
    if (!m) {
        zvp_logf("[lutgrid] no memory for pictures (%u B), names only", (unsigned)sizeof(*m));
        return;
    }
    for (uint32_t i = 0u; i < ZVP_LUT_GRID_TILES; ++i) {
        grid_pic_t *p = &m->pic[i];
        p->slot = GRID_NO_SLOT;
        p->dsc.header.magic = LV_IMAGE_HEADER_MAGIC;
        p->dsc.header.cf = LV_COLOR_FORMAT_RGB565;
        p->dsc.header.w = ZVP_SCENE_W;
        p->dsc.header.h = ZVP_SCENE_H;
        p->dsc.header.stride = ZVP_SCENE_W * 2u;
        p->dsc.data_size = sizeof(p->px);
        p->dsc.data = (const uint8_t *)p->px;
    }
    m->making = GRID_NO_SLOT;
    s_grid.mem = m;
}

static void grid_mem_close(void)
{
    if (!s_grid.mem) return;
    for (uint32_t t = 0u; t < ZVP_LUT_GRID_TILES; ++t) {
        zvp_ui_set_hidden_if_changed(s_grid.imgs[t], true);
        lv_image_set_src(s_grid.imgs[t], NULL); /* before the memory goes */
    }
    free(s_grid.mem);
    s_grid.mem = NULL;
}

/* ---- actions ---------------------------------------------------------------- */

static void grid_pick(zvp_runtime_t *rt, const char *src)
{
    const uint32_t slot = s_grid.g.slots[s_grid.g.cursor];
    zvp_ui_lut_drawer_set_list(s_grid.g.cat);
    zvp_ui_lut_trigger_preview_slot(rt, slot, true, src);
    zvp_ui_lut_drawer_close(rt, src);
}

static void on_grid_touch(lv_event_t *e)
{
    zvp_runtime_t *rt = zvp_runtime_get();
    lv_indev_t *in = lv_indev_active();
    if (!rt || !in || !s_grid.opened) return;
    lv_point_t p;
    lv_indev_get_point(in, &p);
    if (lv_event_get_code(e) == LV_EVENT_PRESSED) {
        s_grid.press = p;
        return;
    }
    const int dx = (int)p.x - (int)s_grid.press.x;
    const int dy = (int)p.y - (int)s_grid.press.y;
    if (LV_ABS(dy) >= GRID_SWIPE_PX && LV_ABS(dy) > LV_ABS(dx)) {
        const int page = (int)ZVP_LUT_GRID_ROWS;
        zvp_lut_grid_scroll(&s_grid.g, dy < 0 ? page : -page);
        zvp_ui_lut_grid_refresh(&rt->ui, rt);
        return;
    }
    const uint32_t tile = (uint32_t)(uintptr_t)lv_event_get_user_data(e); /* 1 based, 0 = panel */
    if (tile == 0u || LV_ABS(dx) > GRID_TAP_PX || LV_ABS(dy) > GRID_TAP_PX ||
        zvp_lut_grid_tile_slot(&s_grid.g, tile - 1u) < 0) {
        return;
    }
    s_grid.g.cursor = (uint8_t)((uint32_t)s_grid.g.top_row * ZVP_LUT_GRID_COLS + tile - 1u);
    grid_pick(rt, "grid_touch");
}

static void on_grid_tab(lv_event_t *e)
{
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt || !s_grid.opened) return;
    zvp_lut_grid_set_cat(&s_grid.g, &rt->lut, (uint8_t)(uintptr_t)lv_event_get_user_data(e));
    zvp_ui_lut_grid_refresh(&rt->ui, rt);
}

bool zvp_ui_lut_grid_on_key(zvp_ui_t *ui, zvp_runtime_t *rt, uint32_t act)
{
    if (!ui || !rt || !s_grid.opened) return false;
    zvp_lut_grid_t *g = &s_grid.g;
    if (act & (ZVP_ACT_DIAL_NEXT | ZVP_ACT_DIAL_PREV)) { /* top dial: group, wheel: film */
        const int dir = (act & ZVP_ACT_DIAL_NEXT) ? 1 : -1;
        if (ZVP_ACT_IS_TOP_DIAL(act)) zvp_lut_grid_step_cat(g, &rt->lut, dir);
        else zvp_lut_grid_move(g, dir, 0);
        zvp_ui_lut_grid_refresh(ui, rt);
        return true;
    }
    if (act & ZVP_ACT_NAV_ENTER) {
        grid_pick(rt, "grid_ok");
        return true;
    }
    if (act & ZVP_ACT_NAV_LEFT) zvp_lut_grid_move(g, -1, 0);
    else if (act & ZVP_ACT_NAV_RIGHT) zvp_lut_grid_move(g, 1, 0);
    else if (act & ZVP_ACT_NAV_UP) zvp_lut_grid_move(g, 0, -1);
    else if (act & ZVP_ACT_NAV_DOWN) zvp_lut_grid_move(g, 0, 1);
    zvp_ui_lut_grid_refresh(ui, rt);
    return true;
}

void zvp_ui_lut_grid_toggle_favorite(zvp_ui_t *ui, zvp_runtime_t *rt)
{
    if (!ui || !rt || !s_grid.opened) return;
    zvp_lut_grid_t *g = &s_grid.g;
    const uint8_t at = g->cursor;
    bool fav = false;
    const int rc = zvp_lut_toggle_favorite(&rt->lut, g->slots[at], &fav); /* refuses "no filter" */
    zvp_logf("[lutgrid] fav slot=%u -> %d rc=%d", (unsigned)g->slots[at], fav ? 1 : 0, rc);
    if (rc == 0 && g->cat == ZVP_LUT_CAT_FAV) { /* it left this list: stay near it */
        zvp_lut_grid_set_cat(g, &rt->lut, ZVP_LUT_CAT_FAV);
        g->cursor = at < g->count ? at : (uint8_t)(g->count - 1u);
        zvp_lut_grid_scroll(g, (int)(g->cursor / ZVP_LUT_GRID_COLS) - (int)ZVP_LUT_GRID_ROWS + 1);
    }
    zvp_ui_lut_grid_refresh(ui, rt);
}

/* ---- screen ------------------------------------------------------------------ */

static void grid_name(const zvp_lut_ctx_t *lut, uint32_t slot, char *out, size_t cap)
{
    if (slot == 0u) {
        snprintf(out, cap, "%s", ZVP_TR("无滤镜", "No filter", "Không lọc", "フィルタなし", "ไม่มีฟิลเตอร์", "Tanpa filter"));
        return;
    }
    zvp_lut_full_display_name(lut->look_ids[slot], lut->look_names[slot], out, cap);
}

void zvp_ui_lut_grid_refresh(zvp_ui_t *ui, zvp_runtime_t *rt)
{
    if (!ui || !rt || !s_grid.panel || !s_grid.opened) return;
    const zvp_lut_grid_t *g = &s_grid.g;
    char buf[ZVP_LUT_NAME_BYTES + 24u];
    for (uint32_t c = 0u; c < ZVP_LUT_CAT_COUNT; ++c) {
        const bool on = c == g->cat;
        const bool empty = zvp_lut_grid_cat_empty(&rt->lut, (uint8_t)c);
        zvp_ui_set_hidden_if_changed(s_grid.tab_bars[c], !on);
        zvp_ui_set_text_color_if_changed(s_grid.tab_lbls[c], on ? ZVP_COLOR_WHITE
                                         : empty ? ZVP_COLOR_M1_BTN_BD : ZVP_COLOR_TEXT_SUB);
    }
    for (uint32_t t = 0u; t < ZVP_LUT_GRID_TILES; ++t) {
        const int slot = zvp_lut_grid_tile_slot(g, t);
        zvp_ui_set_hidden_if_changed(s_grid.tiles[t], slot < 0);
        if (slot < 0) continue;
        grid_name(&rt->lut, (uint32_t)slot, buf, sizeof(buf));
        zvp_ui_set_label_if_changed(s_grid.names[t], buf);
        const bool cur = (uint32_t)g->top_row * ZVP_LUT_GRID_COLS + t == g->cursor;
        zvp_ui_set_text_color_if_changed(s_grid.names[t], cur ? ZVP_COLOR_WHITE : ZVP_COLOR_TEXT_SUB);
        zvp_ui_set_hidden_if_changed(s_grid.marks[t], (uint32_t)slot != rt->lut.active_sel);
        zvp_ui_set_hidden_if_changed(s_grid.stars[t], !zvp_lut_is_favorite(&rt->lut, (uint32_t)slot));
        if (cur) zvp_ui_set_focus_obj(ui, s_grid.tiles[t]);
    }
    grid_show_pics();
    grid_name(&rt->lut, g->slots[g->cursor], buf, sizeof(buf));
    zvp_ui_set_label_if_changed(s_grid.lbl_full, buf);
    if (g->count <= 1u) {
        snprintf(buf, sizeof(buf), "%s", ZVP_TR("此处暂无滤镜", "Nothing here yet", "Chưa có gì", "まだありません", "ยังไม่มี", "Belum ada"));
    } else if (g->cursor == 0u) {
        buf[0] = '\0';
    } else {
        snprintf(buf, sizeof(buf), "%u / %u", (unsigned)g->cursor, (unsigned)g->count - 1u);
    }
    zvp_ui_set_label_if_changed(s_grid.lbl_pos, buf);
}

void zvp_ui_lut_grid_on_open(zvp_ui_t *ui, zvp_runtime_t *rt)
{
    if (!ui || !rt || !s_grid.panel) return;
    zvp_lut_grid_open(&s_grid.g, &rt->lut);
    zvp_ui_lut_grid_refresh(ui, rt);
}

void zvp_ui_lut_grid_sync(zvp_ui_t *ui, zvp_runtime_t *rt, bool open)
{
    if (!ui || !rt || !s_grid.panel) return;
    if (open && !s_grid.opened) {
        s_grid.opened = true;
        grid_mem_open();
        zvp_lut_grid_open(&s_grid.g, &rt->lut);
        zvp_logf("[lutgrid] open cat=%u films=%u", (unsigned)s_grid.g.cat, (unsigned)s_grid.g.count - 1u);
    } else if (!open && s_grid.opened) {
        s_grid.opened = false;
        for (uint32_t t = 0u; t < ZVP_LUT_GRID_TILES; ++t) {
            if (ui->focused_obj == s_grid.tiles[t]) {
                zvp_ui_set_focus_obj(ui, NULL);
                break;
            }
        }
        grid_mem_close();
    }
    zvp_ui_set_hidden_if_changed(s_grid.panel, !open);
    if (open) zvp_ui_lut_grid_refresh(ui, rt);
}

void zvp_ui_lut_grid_build(lv_obj_t *scr)
{
    const bool wanted = s_grid.wanted; /* the first opening builds the screen */
    free(s_grid.mem);
    memset(&s_grid, 0, sizeof(s_grid));
    s_grid.wanted = wanted;

    lv_obj_t *p = lv_obj_create(scr);
    lv_obj_remove_style_all(p);
    lv_obj_set_pos(p, 0, 0);
    lv_obj_set_size(p, ZVP_SCREEN_WIDTH, ZVP_SCREEN_HEIGHT);
    lv_obj_set_style_bg_color(p, ZVP_COLOR_BG_BLACK, 0);
    lv_obj_set_style_bg_opa(p, LV_OPA_COVER, 0);
    lv_obj_clear_flag(p, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(p, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(p, on_grid_touch, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(p, on_grid_touch, LV_EVENT_RELEASED, NULL);
    s_grid.panel = p;

    const int32_t tab_w = ZVP_SCREEN_WIDTH / (int32_t)ZVP_LUT_CAT_COUNT;
    for (uint32_t c = 0u; c < ZVP_LUT_CAT_COUNT; ++c) {
        lv_obj_t *b = lv_button_create(p);
        zvp_ui_style_frameless_item(b);
        lv_obj_set_pos(b, (int32_t)c * tab_w, 0);
        lv_obj_set_size(b, tab_w, GRID_TAB_H);
        lv_obj_add_event_cb(b, on_grid_tab, LV_EVENT_CLICKED, (void *)(uintptr_t)c);
        s_grid.tabs[c] = b;
        s_grid.tab_lbls[c] = zvp_ui_make_label(b, zvp_ui_lut_category_label((uint8_t)c),
                                               &zvp_font_zh20, ZVP_COLOR_TEXT_SUB);
        lv_obj_center(s_grid.tab_lbls[c]);
        s_grid.tab_bars[c] = lv_obj_create(b);
        lv_obj_remove_style_all(s_grid.tab_bars[c]);
        lv_obj_set_pos(s_grid.tab_bars[c], 10, GRID_TAB_H - 4);
        lv_obj_set_size(s_grid.tab_bars[c], tab_w - 20, 3);
        lv_obj_set_style_bg_color(s_grid.tab_bars[c], ZVP_COLOR_FOCUS_AMBER, 0);
        lv_obj_set_style_bg_opa(s_grid.tab_bars[c], LV_OPA_COVER, 0);
        lv_obj_clear_flag(s_grid.tab_bars[c], LV_OBJ_FLAG_CLICKABLE);
    }

    for (uint32_t t = 0u; t < ZVP_LUT_GRID_TILES; ++t) {
        lv_obj_t *b = lv_button_create(p);
        zvp_ui_style_frameless_item(b);
        lv_obj_set_style_bg_color(b, ZVP_COLOR_M1_CARD, 0);
        lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
        /* Same width as the focus frame, so nothing moves when it appears. */
        lv_obj_set_style_border_width(b, 3, 0);
        lv_obj_set_style_border_color(b, ZVP_COLOR_M1_CARD, 0);
        lv_obj_set_pos(b, GRID_X + (int32_t)(t % ZVP_LUT_GRID_COLS) * GRID_PITCH_X,
                       GRID_Y + (int32_t)(t / ZVP_LUT_GRID_COLS) * GRID_PITCH_Y);
        lv_obj_set_size(b, GRID_TILE_W, GRID_TILE_H);
        lv_obj_clear_flag(b, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_flag(b, LV_OBJ_FLAG_PRESS_LOCK);
        lv_obj_add_event_cb(b, on_grid_touch, LV_EVENT_PRESSED, (void *)(uintptr_t)(t + 1u));
        lv_obj_add_event_cb(b, on_grid_touch, LV_EVENT_RELEASED, (void *)(uintptr_t)(t + 1u));
        s_grid.tiles[t] = b;

        s_grid.imgs[t] = lv_image_create(b);
        lv_obj_align(s_grid.imgs[t], LV_ALIGN_TOP_MID, 0, 1);
        lv_obj_add_flag(s_grid.imgs[t], LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(s_grid.imgs[t], LV_OBJ_FLAG_CLICKABLE);

        s_grid.names[t] = zvp_ui_make_label(b, "", &zvp_font_zh18, ZVP_COLOR_TEXT_SUB);
        lv_obj_set_width(s_grid.names[t], ZVP_SCENE_W - 4);
        lv_obj_set_height(s_grid.names[t], lv_font_get_line_height(&zvp_font_zh18));
        lv_label_set_long_mode(s_grid.names[t], LV_LABEL_LONG_CLIP);
        lv_obj_align(s_grid.names[t], LV_ALIGN_BOTTOM_MID, 0, -1);

        lv_obj_t *mk = zvp_ui_make_label(b, ZVP_TR("使用中", "In use", "Đang dùng", "使用中", "ใช้อยู่", "Dipakai"),
                                         &zvp_font_zh18, ZVP_COLOR_BG_BLACK);
        lv_obj_set_style_bg_color(mk, ZVP_COLOR_WHITE, 0);
        lv_obj_set_style_bg_opa(mk, LV_OPA_COVER, 0);
        lv_obj_set_style_pad_hor(mk, 5, 0);
        lv_obj_align(mk, LV_ALIGN_TOP_LEFT, 3, 3);
        lv_obj_add_flag(mk, LV_OBJ_FLAG_HIDDEN);
        s_grid.marks[t] = mk;

        lv_obj_t *st = zvp_ui_make_label(b, "\xee\x80\x8a", &zvp_font_lut_icons, ZVP_COLOR_WHITE);
        lv_obj_set_style_bg_color(st, ZVP_COLOR_BG_BLACK, 0);
        lv_obj_set_style_bg_opa(st, LV_OPA_COVER, 0);
        lv_obj_set_style_pad_all(st, 3, 0);
        lv_obj_align(st, LV_ALIGN_TOP_RIGHT, -3, 3);
        lv_obj_add_flag(st, LV_OBJ_FLAG_HIDDEN);
        s_grid.stars[t] = st;
    }

    s_grid.lbl_full = zvp_ui_make_label(p, "", &zvp_font_zh24, ZVP_COLOR_WHITE);
    lv_obj_set_pos(s_grid.lbl_full, GRID_X, GRID_FOOT_Y);
    lv_obj_set_size(s_grid.lbl_full, 440, lv_font_get_line_height(&zvp_font_zh24));
    lv_label_set_long_mode(s_grid.lbl_full, LV_LABEL_LONG_CLIP);
    s_grid.lbl_pos = zvp_ui_make_label(p, "", &zvp_font_zh18, ZVP_COLOR_TEXT_SUB);
    lv_obj_align(s_grid.lbl_pos, LV_ALIGN_TOP_RIGHT, -GRID_X, GRID_FOOT_Y + 4);
}
