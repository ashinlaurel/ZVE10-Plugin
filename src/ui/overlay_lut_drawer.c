#include "zvp_ui_internal.h"
#include <stdio.h>
#include <string.h>

#include "zvp_lut_grid.h"

enum {
    ZVP_DRW_BRAND_COUNT    = 7,
    ZVP_DRW_FINE_COUNT     = 9,
    ZVP_DRW_RULER_W        = 300,
    ZVP_DRW_RULER_CENTER_X = 150,
    ZVP_DRW_RULER_MAX_TICKS = 25,
    ZVP_DRW_RULER_PEEK_DX  = 6,
    /* layout: group strip on top, list on the left, settings panel at the bottom */
    ZVP_DRW_STRIP_H        = 50,
    ZVP_DRW_SIDE_W         = 170, /* previous / next group and setting */
    ZVP_DRW_MID_W          = 300,
    ZVP_DRW_LIST_Y         = 54,
    ZVP_DRW_LIST_W         = 262,
    ZVP_DRW_ROW_H          = 44,
    ZVP_DRW_ROWS           = 7,   /* rows in view, one less while a setting is open */
    ZVP_DRW_NAME_MAX_W     = 206,
    ZVP_DRW_DOCK_Y         = ZVP_LUT_PANEL_TOP,
    ZVP_DRW_DOCK_H         = 44,
    ZVP_DRW_BOTTOM         = 428,
};

typedef struct zvp_lut_drawer_ctx {
    lv_obj_t *backdrop;

    /* 顶部无框分类栏 (收起 108x48 / 展开 640x48) */
    lv_obj_t *top_bar;
    lv_obj_t *btn_top_fav;
    lv_obj_t *ind_top_fav;
    lv_obj_t *btn_top_cat;
    lv_obj_t *lbl_top_cat;
    lv_obj_t *ind_top_cat;
    lv_obj_t *btn_top_prev;
    lv_obj_t *btn_top_next;
    lv_obj_t *btn_top_brands[ZVP_DRW_BRAND_COUNT];
    lv_obj_t *ind_top_brands[ZVP_DRW_BRAND_COUNT];
    lv_obj_t *btn_top_sd;
    lv_obj_t *ind_top_sd;

    lv_obj_t *left_panel;
    lv_obj_t *list;
    lv_obj_t *row_btns[ZVP_LUT_LIST_ROWS];
    lv_obj_t *row_names[ZVP_LUT_LIST_ROWS];
    lv_obj_t *row_favs[ZVP_LUT_LIST_ROWS];
    lv_obj_t *row_mod_dots[ZVP_LUT_LIST_ROWS];
    lv_obj_t *btn_off;
    lv_obj_t *lbl_off_ico;
    lv_obj_t *lbl_off_txt;

    /* 微调收起态右下极轻无框 [★ 收藏] 浮键 (540, 338, 100, 40) */
    lv_obj_t *btn_fav_float;
    lv_obj_t *lbl_fav_ico;
    lv_obj_t *lbl_fav_txt;
    lv_obj_t *btn_adjust;

    /* 右下 9 项微调底栏 (108, 378, 532, 50) */
    lv_obj_t *fine_dock;
    lv_obj_t *fine_btns[ZVP_DRW_FINE_COUNT];
    lv_obj_t *fine_vals[ZVP_DRW_FINE_COUNT];
    lv_obj_t *fine_dots[ZVP_DRW_FINE_COUNT];

    /* 展开横向刻度拨盘条 (108, 338, 532, 40) = 左(132) + 中(300) + 右重置(100) */
    lv_obj_t *ruler_bar;
    lv_obj_t *btn_single_rst;
    lv_obj_t *lbl_ruler_name;
    lv_obj_t *ruler_track;
    lv_obj_t *ruler_ticks[ZVP_DRW_RULER_MAX_TICKS];
    lv_obj_t *ruler_def_dot;
    lv_obj_t *ruler_ptr;
    lv_obj_t *soft_box;
    lv_obj_t *soft_btns[3];
    lv_obj_t *btn_group_rst;
    lv_obj_t *lbl_group_rst_ico;
    lv_obj_t *lbl_group_rst_txt;

    /* 状态变量 */
    uint8_t           cat;            /* ZVP_LUT_CAT_FAV .. ZVP_LUT_CAT_OTHER */
    uint8_t           last_brand_cat; /* 1..7 */
    uint8_t           visible_count;
    uint8_t           last_in_cat[ZVP_LUT_CAT_COUNT]; /* film last used in each group */
    uint8_t           row_slots[ZVP_LUT_LIST_ROWS];
    bool              sd_mode;
    uint8_t           sd_count;
    bool              sd_has_card_files;
    uint64_t          sd_scan_at_ms;  /* card list still to be read; 0 = no */
    zvp_lut_sd_item_t sd_items[ZVP_LUT_SD_MAX_ITEMS];

    bool              top_expanded;
    bool              ruler_open;
    bool              peeking;
    zvp_lut_param_t   fine_param;

    /* 差量刷新缓存，避免重复标脏 */
    int8_t            cache_top_expanded;
    bool              ruler_cache_valid;
    uint32_t          ruler_cache_sel;
    zvp_lut_param_t   ruler_cache_param;
    int               ruler_cache_cur;
    int               ruler_cache_def;
    bool              ruler_cache_mod;

    /* 刻度条拖动状态 */
    bool              drag_active;
    bool              drag_moved;
    int16_t           drag_start_x;
    int               drag_start_val;
    int               drag_px_per_step;
    bool              drag_preview_pending;
    int               drag_pending_val;
    zvp_lut_param_t   drag_pending_param;
    uint32_t          drag_pending_sel;
    uint64_t          drag_last_commit_ms;

    /* film when the drawer was opened, for Up = cancel */
    uint32_t          open_sel;
    bool              open_fav;
    char              open_id[ZVP_LUT_NAME_BYTES];
} zvp_lut_drawer_ctx_t;

static zvp_lut_drawer_ctx_t s_drw;

const char *zvp_ui_lut_category_label(uint8_t cat)
{
    static const char *const k_names[ZVP_LUT_CAT_COUNT] = {
        ZVP_TR("收藏", "Fav", "Lưu", "お気に入り", "โปรด", "Fav"),
        ZVP_TR("索尼", "Sony", "Sony", "Sony", "Sony", "Sony"),
        ZVP_TR("富士", "Fuji", "Fuji", "Fuji", "Fuji", "Fuji"),
        ZVP_TR("理光", "Ricoh", "Ricoh", "Ricoh", "Ricoh", "Ricoh"),
        ZVP_TR("松下", "Lumix", "Lumix", "Lumix", "Lumix", "Lumix"),
        ZVP_TR("哈徕", "Hs/Lc", "Hs/Lc", "Hs/Lc", "Hs/Lc", "Hs/Lc"),
        ZVP_TR("电影", "Cine", "Phim", "シネ", "หนัง", "Cine"),
        ZVP_TR("其他", "Other", "Khác", "他", "อื่น", "Lain"),
    };
    return k_names[cat < ZVP_LUT_CAT_COUNT ? cat : ZVP_LUT_CAT_OTHER];
}

static void rebuild_visible_rows(const zvp_lut_ctx_t *lut)
{
    if (!lut) return;
    uint32_t nslots = (lut->num_slots > 0u && lut->num_slots <= ZVP_LUT_NUM_SLOTS)
                          ? lut->num_slots
                          : 1u;
    if (s_drw.cat >= ZVP_LUT_CAT_COUNT) {
        s_drw.cat = ZVP_LUT_CAT_SONY;
    }
    uint8_t cnt = 0u;
    if (s_drw.cat == ZVP_LUT_CAT_FAV) {
        for (uint32_t s = 1u; s < nslots && cnt < ZVP_LUT_LIST_ROWS; s++) {
            if (zvp_lut_is_favorite(lut, s)) {
                s_drw.row_slots[cnt++] = (uint8_t)s;
            }
        }
        if (cnt == 0u) {
            s_drw.row_slots[cnt++] = 0xFFu;
        }
        s_drw.visible_count = cnt;
        return;
    }
    for (uint32_t s = 1u; s < nslots && cnt < ZVP_LUT_LIST_ROWS; s++) {
        if (zvp_lut_slot_category(lut, s) == s_drw.cat) {
            s_drw.row_slots[cnt++] = (uint8_t)s;
        }
    }
    if (cnt == 0u) {
        for (uint32_t s = 1u; s < nslots && cnt < ZVP_LUT_LIST_ROWS; s++) {
            s_drw.row_slots[cnt++] = (uint8_t)s;
        }
    }
    s_drw.visible_count = cnt;
}

static int find_row_for_slot(uint32_t slot)
{
    if (slot == 0u) return -1;
    for (uint32_t r = 0u; r < s_drw.visible_count; r++) {
        if (s_drw.row_slots[r] == slot) {
            return (int)r;
        }
    }
    return -1;
}

static uint32_t sd_visible_rows(void)
{
    if (!s_drw.sd_mode) return 0u;
    if (!s_drw.sd_has_card_files) {
        return (s_drw.sd_count > 0u) ? (uint32_t)(s_drw.sd_count + 1u) : 1u;
    }
    return s_drw.sd_count;
}

static int param_default_bound_val(const zvp_lut_ctx_t *lut, uint32_t sel, zvp_lut_param_t p)
{
    if (!lut || sel == 0u || sel >= lut->num_slots) return 0;
    const zvp_lut_adjust_t *d = &lut->default_adjust[sel];
    switch (p) {
        case ZVP_LUT_PARAM_STRENGTH:   return (int)d->strength10;
        case ZVP_LUT_PARAM_CONTRAST:   return (int)d->contrast;
        case ZVP_LUT_PARAM_HIGHLIGHTS: return (int)d->highlights;
        case ZVP_LUT_PARAM_SHADOWS:    return (int)d->shadows;
        case ZVP_LUT_PARAM_FADE:       return (int)d->fade;
        case ZVP_LUT_PARAM_SATURATION: return (int)d->saturation;
        case ZVP_LUT_PARAM_SHARPNESS:  return 0;
        case ZVP_LUT_PARAM_GRAIN:      return 0;
        case ZVP_LUT_PARAM_SOFT:       return 0;
        default:                       return 0;
    }
}

static void format_param_val_text(zvp_lut_param_t p, int val, char *out, size_t cap)
{
    switch (p) {
        case ZVP_LUT_PARAM_STRENGTH:
            snprintf(out, cap, "%u", (unsigned)((val < 0) ? 0 : val) * 10u);
            break;
        case ZVP_LUT_PARAM_FADE:
        case ZVP_LUT_PARAM_GRAIN:
        case ZVP_LUT_PARAM_SOFT:
            snprintf(out, cap, "%u", (unsigned)((val < 0) ? 0 : val));
            break;
        case ZVP_LUT_PARAM_CONTRAST:
        case ZVP_LUT_PARAM_HIGHLIGHTS:
        case ZVP_LUT_PARAM_SHADOWS:
        case ZVP_LUT_PARAM_SATURATION:
        case ZVP_LUT_PARAM_SHARPNESS:
            if (val == 0) {
                snprintf(out, cap, "0");
            } else {
                snprintf(out, cap, "%+d", val);
            }
            break;
        default:
            snprintf(out, cap, "0");
            break;
    }
}

static void format_param_dock_text(const zvp_lut_ctx_t *lut, uint32_t sel, zvp_lut_param_t p, char *out, size_t cap)
{
    const zvp_lut_adjust_t *adj = &lut->adjust[sel];
    switch (p) {
        case ZVP_LUT_PARAM_STRENGTH:   format_param_val_text(p, (int)adj->strength10, out, cap); break;
        case ZVP_LUT_PARAM_CONTRAST:   format_param_val_text(p, (int)adj->contrast, out, cap);   break;
        case ZVP_LUT_PARAM_HIGHLIGHTS: format_param_val_text(p, (int)adj->highlights, out, cap); break;
        case ZVP_LUT_PARAM_SHADOWS:    format_param_val_text(p, (int)adj->shadows, out, cap);    break;
        case ZVP_LUT_PARAM_FADE:       format_param_val_text(p, (int)adj->fade, out, cap);       break;
        case ZVP_LUT_PARAM_SATURATION: format_param_val_text(p, (int)adj->saturation, out, cap); break;
        case ZVP_LUT_PARAM_SHARPNESS:  format_param_val_text(p, (int)lut->sharpness[sel], out, cap); break;
        case ZVP_LUT_PARAM_GRAIN:      format_param_val_text(p, (int)lut->grain[sel], out, cap); break;
        case ZVP_LUT_PARAM_SOFT:       format_param_val_text(p, (int)lut->soft[sel], out, cap);  break;
        default: snprintf(out, cap, "0"); break;
    }
}

static const char *const k_soft_labels[3] = {
    ZVP_TR("原生", "Off", "Gốc", "標準", "เดิม", "Asli"),
    ZVP_TR("柔边", "Soft", "Mềm", "ソフト", "นุ่ม", "Lembut"),
    ZVP_TR("黑柔", "Mist", "Sương", "ミスト", "มิสต์", "Kabut"),
};

static void format_param_ruler_text(const zvp_lut_ctx_t *lut, uint32_t sel, zvp_lut_param_t p, char *out, size_t cap)
{
    if (p == ZVP_LUT_PARAM_SOFT) {
        uint8_t sv = lut->soft[sel];
        snprintf(out, cap, "%s", k_soft_labels[sv < 3u ? sv : 0u]);
        return;
    }
    format_param_dock_text(lut, sel, p, out, cap);
}

static void set_obj_hidden(lv_obj_t *obj, bool hide)
{
    zvp_ui_set_hidden_if_changed(obj, hide);
}

static lv_obj_t *make_amber_bar(lv_obj_t *parent, int32_t x, int32_t y, int32_t w, int32_t h)
{
    lv_obj_t *bar = lv_obj_create(parent);
    lv_obj_remove_style_all(bar);
    lv_obj_add_flag(bar, LV_OBJ_FLAG_IGNORE_LAYOUT);
    lv_obj_set_pos(bar, x, y);
    lv_obj_set_size(bar, w, h);
    lv_obj_set_style_bg_color(bar, ZVP_COLOR_FOCUS_AMBER, 0);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
    lv_obj_clear_flag(bar, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(bar, LV_OBJ_FLAG_HIDDEN);
    return bar;
}

static lv_obj_t *make_top_brand_btn(lv_obj_t *parent, const char *txt, const lv_font_t *font,
                                    lv_event_cb_t cb, void *ud, lv_obj_t **out_ind)
{
    lv_obj_t *btn = lv_button_create(parent);
    zvp_ui_style_frameless_item(btn);
    lv_obj_set_height(btn, ZVP_DRW_STRIP_H);
    lv_obj_add_event_cb(btn, cb, LV_EVENT_CLICKED, ud);
    lv_obj_t *lbl = zvp_ui_make_label(btn, txt, font, ZVP_COLOR_TEXT_SUB_B1);
    lv_obj_center(lbl);
    if (out_ind) {
        lv_obj_t *ind = make_amber_bar(btn, 6, ZVP_DRW_STRIP_H - 5, 28, 3);
        *out_ind = ind;
    }
    return btn;
}

/* Dark edge around text, so it reads on any scene without a box behind it. */
static void on_text_edge(lv_event_t *e)
{
    if (lv_event_get_code(e) == LV_EVENT_REFR_EXT_DRAW_SIZE) {
        lv_event_set_ext_draw_size(e, 2);
        return;
    }
    lv_obj_t *lbl = lv_event_get_current_target(e);
    if (lv_color_eq(lv_obj_get_style_text_color(lbl, 0), ZVP_COLOR_BG_BLACK)) return; /* on the white bar */
    lv_draw_label_dsc_t d;
    lv_draw_label_dsc_init(&d);
    lv_obj_init_draw_label_dsc(lbl, LV_PART_MAIN, &d);
    d.text = lv_label_get_text(lbl);
    d.color = ZVP_COLOR_BG_BLACK;
    d.flag = LV_TEXT_FLAG_EXPAND; /* always one line */
    lv_area_t box;
    lv_obj_get_content_coords(lbl, &box);
    static const int8_t k_ofs[5][2] = { { -1, -1 }, { 1, -1 }, { -1, 1 }, { 1, 1 }, { 1, 2 } };
    for (size_t i = 0u; i < sizeof(k_ofs) / sizeof(k_ofs[0]); ++i) {
        lv_area_t a = box;
        lv_area_move(&a, k_ofs[i][0], k_ofs[i][1]);
        lv_draw_label(lv_event_get_layer(e), &d, &a);
    }
}

/* The one look for "this is the current one": black text on a solid white bar. */
static void style_white_bar(lv_obj_t *obj)
{
    lv_obj_set_style_bg_color(obj, ZVP_COLOR_WHITE, LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, LV_STATE_CHECKED);
    lv_obj_set_style_text_color(obj, ZVP_COLOR_BG_BLACK, LV_STATE_CHECKED);
}

static lv_obj_t *make_text(lv_obj_t *parent, const char *txt, const lv_font_t *font)
{
    lv_obj_t *l = zvp_ui_make_label(parent, txt, font, ZVP_COLOR_WHITE);
    lv_obj_set_style_pad_hor(l, 8, 0);
    lv_obj_set_style_pad_ver(l, 4, 0);
    style_white_bar(l);
    lv_obj_add_event_cb(l, on_text_edge, LV_EVENT_REFR_EXT_DRAW_SIZE, NULL);
    lv_obj_add_event_cb(l, on_text_edge, LV_EVENT_DRAW_MAIN_BEGIN, NULL);
    lv_obj_refresh_ext_draw_size(l);
    return l;
}

static void set_bar(lv_obj_t *obj, bool on)
{
    zvp_ui_set_state_if_changed(obj, LV_STATE_CHECKED, on);
}

/* No focus frame where the white bar already says it. */
static void no_ring_when_checked(lv_obj_t *obj)
{
    const lv_style_selector_t st = (lv_style_selector_t)LV_STATE_CHECKED | (lv_style_selector_t)LV_STATE_FOCUSED;
    lv_obj_set_style_border_width(obj, 0, st);
    lv_obj_set_style_outline_width(obj, 0, st);
}

/* Contents side by side, centred. */
static void as_row(lv_obj_t *obj, lv_flex_align_t main, int32_t gap)
{
    lv_obj_set_flex_flow(obj, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(obj, main, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(obj, gap, 0);
}

/* "Changed from the filter's own value". */
static lv_obj_t *make_mod_dot(lv_obj_t *parent)
{
    lv_obj_t *d = lv_obj_create(parent);
    lv_obj_remove_style_all(d);
    lv_obj_set_size(d, 9, 9);
    lv_obj_set_style_radius(d, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(d, ZVP_COLOR_WHITE, 0);
    lv_obj_set_style_bg_opa(d, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(d, ZVP_COLOR_BG_BLACK, 0);
    lv_obj_set_style_border_width(d, 1, 0);
    lv_obj_clear_flag(d, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(d, LV_OBJ_FLAG_HIDDEN);
    return d;
}

static const char *cat_long_label(uint8_t cat)
{
#if defined(ZVP_LANG_EN)
    switch (cat) {
    case ZVP_LUT_CAT_FAV:  return "Favourites";
    case ZVP_LUT_CAT_FUJI: return "Fujifilm";
    case ZVP_LUT_CAT_HASSEL_LEICA: return "Hasselblad / Leica";
    case ZVP_LUT_CAT_CINEMA: return "Cinema";
    default: break;
    }
#endif
    return zvp_ui_lut_category_label(cat);
}

/* Stops of the top dial: the groups that have films in them, then the list of sets,
 * which is always there. */
#define ZVP_DRW_STOP_SD ((uint8_t)ZVP_LUT_CAT_COUNT)
#define ZVP_DRW_SD_REST_MS 250u

static uint8_t cur_stop(void)
{
    return s_drw.sd_mode ? ZVP_DRW_STOP_SD : s_drw.cat;
}

static uint8_t stop_step(const zvp_lut_ctx_t *lut, uint8_t from, int dir)
{
    const uint32_t n = (uint32_t)ZVP_DRW_STOP_SD + 1u;
    uint32_t at = from < n ? from : (uint32_t)ZVP_LUT_CAT_SONY;
    do {
        at = (at + (dir > 0 ? 1u : n - 1u)) % n;
    } while (at != ZVP_DRW_STOP_SD && zvp_lut_grid_cat_empty(lut, (uint8_t)at));
    return (uint8_t)at;
}

static const char *stop_label(uint8_t stop)
{
    return stop == ZVP_DRW_STOP_SD ? "SD" : zvp_ui_lut_category_label(stop);
}

/* Name at its own width, so the white bar covers no more scene than it must. */
static void set_row_name(uint32_t r, const char *txt, bool current)
{
    lv_obj_t *l = s_drw.row_names[r];
    if (strcmp(lv_label_get_text(l), txt) != 0) {
        lv_point_t sz;
        lv_text_get_size(&sz, txt, lv_obj_get_style_text_font(l, 0), 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_EXPAND);
        lv_label_set_text(l, txt);
        const int32_t w = sz.x + 18;
        lv_obj_set_width(l, w < ZVP_DRW_NAME_MAX_W ? w : ZVP_DRW_NAME_MAX_W);
    }
    const lv_label_long_mode_t mode = current ? LV_LABEL_LONG_SCROLL : LV_LABEL_LONG_CLIP;
    if (lv_label_get_long_mode(l) != mode) lv_label_set_long_mode(l, mode);
    set_bar(l, current);
    set_bar(s_drw.row_btns[r], current);
}

static const char *const k_param_names[ZVP_DRW_FINE_COUNT] = {
    ZVP_TR("强度", "Strength", "Mức", "強さ", "แรง", "Kuat"),
    ZVP_TR("对比", "Contrast", "TP", "コントラスト", "คอน", "Kon"),
    ZVP_TR("高光", "Highlights", "Sáng", "ハイライト", "สว่าง", "Hi"),
    ZVP_TR("阴影", "Shadows", "Tối", "シャドウ", "เงา", "Byg"),
    ZVP_TR("褪色", "Fade", "Phai", "フェード", "เฟด", "Pudar"),
    ZVP_TR("饱和", "Saturation", "BH", "彩度", "สี", "Sat"),
    ZVP_TR("锐度", "Sharpness", "Nét", "シャープ", "คม", "Tajam"),
    ZVP_TR("颗粒", "Grain", "Hạt", "粒子", "เกรน", "Grain"),
    ZVP_TR("黑柔", "Softness", "Sương", "ミスト", "มิสต์", "Kabut"),
};

/* One setting in the middle with its value, its neighbours beside it. */
static void update_setting_tiles(const zvp_runtime_t *rt, const char *value)
{
    const zvp_lut_ctx_t *lut = &rt->lut;
    const int n = ZVP_DRW_FINE_COUNT;
    const int at = (uint32_t)s_drw.fine_param < (uint32_t)n ? (int)s_drw.fine_param : 0;
    for (int i = 0; i < n; ++i) {
        const int rel = i == at ? 0 : (i == (at + n - 1) % n ? -1 : (i == (at + 1) % n ? 1 : 2));
        set_obj_hidden(s_drw.fine_btns[i], rel == 2);
        if (rel == 2) continue;
        char buf[64];
        if (rel == 0)     snprintf(buf, sizeof(buf), "%s  %s", k_param_names[i], value);
        else if (rel < 0) snprintf(buf, sizeof(buf), "< %s", k_param_names[i]);
        else              snprintf(buf, sizeof(buf), "%s >", k_param_names[i]);
        const lv_font_t *font = rel == 0 ? &zvp_font_zh24 : &zvp_font_zh18;
        if (lv_obj_get_style_text_font(s_drw.fine_vals[i], 0) != font) {
            lv_obj_set_style_text_font(s_drw.fine_vals[i], font, 0);
        }
        zvp_ui_set_label_if_changed(s_drw.fine_vals[i], buf);
        zvp_ui_set_pos_if_changed(s_drw.fine_btns[i],
                                  rel < 0 ? 0 : (rel == 0 ? ZVP_DRW_SIDE_W : ZVP_DRW_SIDE_W + ZVP_DRW_MID_W), 0);
        zvp_ui_set_size_if_changed(s_drw.fine_btns[i], rel == 0 ? ZVP_DRW_MID_W : ZVP_DRW_SIDE_W, ZVP_DRW_DOCK_H);
        const bool current = rel == 0 && rt->ui.focused_obj != s_drw.btn_group_rst;
        set_bar(s_drw.fine_vals[i], current);
        set_bar(s_drw.fine_btns[i], current);

        int cur = 0, lo = 0, hi = 0, zero = 0;
        bool bp = false;
        const bool mod = zvp_lut_get_param_bounds(lut, (zvp_lut_param_t)i, &cur, &lo, &hi, &zero, &bp) == 0 &&
                         cur != param_default_bound_val(lut, lut->active_sel, (zvp_lut_param_t)i);
        set_obj_hidden(s_drw.fine_dots[i], !mod);
    }
}

static void update_ruler_visual(const zvp_runtime_t *rt)
{
    if (!rt || !s_drw.ruler_bar || !s_drw.ruler_open ||
        s_drw.sd_mode || rt->lut.active_sel == 0u || rt->lut.active_sel >= rt->lut.num_slots) {
        return;
    }

    uint32_t sel = rt->lut.active_sel;
    zvp_lut_param_t p = ((uint32_t)s_drw.fine_param < ZVP_DRW_FINE_COUNT)
                            ? s_drw.fine_param
                            : ZVP_LUT_PARAM_STRENGTH;
    bool pending_match = (s_drw.drag_preview_pending &&
                          s_drw.drag_pending_sel == sel &&
                          s_drw.drag_pending_param == p &&
                          p != ZVP_LUT_PARAM_SOFT);
    char vbuf[16];
    if (pending_match) {
        format_param_val_text(p, s_drw.drag_pending_val, vbuf, sizeof(vbuf));
    } else {
        format_param_ruler_text(&rt->lut, sel, p, vbuf, sizeof(vbuf));
    }
    update_setting_tiles(rt, vbuf);

    int cur = 0, lo = 0, hi = 1, zero_meta = 0;
    bool bipolar = false;
    bool has_bounds = (p != ZVP_LUT_PARAM_SOFT &&
                       zvp_lut_get_param_bounds(&rt->lut, p, &cur, &lo, &hi, &zero_meta, &bipolar) == 0 &&
                       hi > lo);
    if (pending_match && has_bounds) {
        cur = s_drw.drag_pending_val;
    }
    int def_val = param_default_bound_val(&rt->lut, sel, p);
    bool modified = zvp_lut_slot_is_modified(&rt->lut, sel) || (pending_match && cur != def_val);
    const bool on_reset = rt->ui.focused_obj == s_drw.btn_group_rst;
    lv_color_t rst_col = on_reset ? ZVP_COLOR_BG_BLACK : (modified ? ZVP_COLOR_WHITE : ZVP_COLOR_TEXT_DIS);
    set_bar(s_drw.btn_group_rst, on_reset);
    char dbuf[16], dtext[48];
    if (p == ZVP_LUT_PARAM_SOFT) snprintf(dbuf, sizeof(dbuf), "%s", k_soft_labels[0]);
    else format_param_val_text(p, def_val, dbuf, sizeof(dbuf));
    snprintf(dtext, sizeof(dtext), "%s %s", ZVP_TR("重置", "Default", "Đặt", "リセット", "รีเซ็ต", "Reset"), dbuf);
    zvp_ui_set_label_if_changed(s_drw.lbl_ruler_name, dtext);
    zvp_ui_set_text_color_if_changed(s_drw.lbl_group_rst_ico, rst_col);
    zvp_ui_set_text_color_if_changed(s_drw.lbl_group_rst_txt, rst_col);

    bool is_soft = (p == ZVP_LUT_PARAM_SOFT);
    set_obj_hidden(s_drw.ruler_track, is_soft);
    set_obj_hidden(s_drw.soft_box, !is_soft);

    if (is_soft) {
        s_drw.ruler_cache_valid = false;
        uint8_t sv = rt->lut.soft[sel];
        for (int i = 0; i < 3; i++) {
            set_bar(lv_obj_get_child(s_drw.soft_btns[i], 0), (int)sv == i);
        }
        return;
    }

    if (!has_bounds) {
        return;
    }
    if (s_drw.ruler_cache_valid &&
        s_drw.ruler_cache_sel == sel &&
        s_drw.ruler_cache_param == p &&
        s_drw.ruler_cache_cur == cur &&
        s_drw.ruler_cache_def == def_val &&
        s_drw.ruler_cache_mod == modified) {
        return;
    }
    s_drw.ruler_cache_valid = true;
    s_drw.ruler_cache_sel = sel;
    s_drw.ruler_cache_param = p;
    s_drw.ruler_cache_cur = cur;
    s_drw.ruler_cache_def = def_val;
    s_drw.ruler_cache_mod = modified;

    int total_steps = hi - lo;
    int px_step = (total_steps <= 12) ? 22 : 15;

    uint32_t used = 0u;
    bool def_dot_shown = false;
    for (int v = lo; v <= hi && used < ZVP_DRW_RULER_MAX_TICKS; v++) {
        int32_t tx = ZVP_DRW_RULER_CENTER_X + (v - cur) * px_step;
        if (tx < 2 || tx > (ZVP_DRW_RULER_W - 2)) {
            continue;
        }
        bool is_def = (v == def_val);
        bool is_major = is_def || ((v - ((p == ZVP_LUT_PARAM_STRENGTH) ? 0 : def_val)) % 5 == 0);
        int32_t tw = is_major ? 2 : 1;
        int32_t th = is_def ? 26 : (is_major ? 16 : 9);
        lv_obj_t *tk = s_drw.ruler_ticks[used++];
        zvp_ui_set_hidden_if_changed(tk, false);
        zvp_ui_set_pos_if_changed(tk, tx - (tw / 2), 20 - (th / 2));
        zvp_ui_set_size_if_changed(tk, tw, th);
        if (is_def) {
            zvp_ui_set_bg_color_if_changed(tk, ZVP_COLOR_FOCUS_AMBER);
            zvp_ui_set_bg_opa_if_changed(tk, LV_OPA_COVER);
            zvp_ui_set_hidden_if_changed(s_drw.ruler_def_dot, false);
            zvp_ui_set_pos_if_changed(s_drw.ruler_def_dot, tx - 2, 33);
            def_dot_shown = true;
        } else if (is_major) {
            zvp_ui_set_bg_color_if_changed(tk, ZVP_COLOR_WHITE);
            zvp_ui_set_bg_opa_if_changed(tk, 221);
        } else {
            zvp_ui_set_bg_color_if_changed(tk, ZVP_COLOR_TEXT_SUB_B1);
            zvp_ui_set_bg_opa_if_changed(tk, 136);
        }
    }
    while (used < ZVP_DRW_RULER_MAX_TICKS) {
        zvp_ui_set_hidden_if_changed(s_drw.ruler_ticks[used++], true);
    }
    if (!def_dot_shown) {
        zvp_ui_set_hidden_if_changed(s_drw.ruler_def_dot, true);
    }
}

void zvp_ui_lut_trigger_preview_slot(zvp_runtime_t *rt, uint32_t sel, bool flush_now, const char *src)
{
    if (!rt || sel >= rt->lut.num_slots) return;
    int rc = 0;
#if ZVP_FEAT_PALETTE
    if (!zvp_palette_is_neutral(&rt->palette)) {
        uint32_t prev_sel = rt->lut.active_sel;
        rt->lut.active_sel = sel;
        zvp_palette_mark_dirty(&rt->palette);
        rc = zvp_runtime_sync_palette(zvp_monotonic_ms(), true);
        if (rc != 0) {
            rt->lut.active_sel = prev_sel;
        } else {
            rt->lut.cfg_dirty = true;
            if (flush_now) {
                (void)zvp_lut_flush_pending_cfg(&rt->lut);
            }
        }
    } else {
        rc = zvp_lut_select_slot(&rt->lut, sel, flush_now, true);
    }
#else
    rc = zvp_lut_select_slot(&rt->lut, sel, flush_now, true);
#endif
    if (rc == 0 && sel > 0u) {
        rt->lut_last_nonzero_sel = sel;
        if (rt->input.lut_drawer_open) {
            rt->lut.browse_fav = !s_drw.sd_mode && s_drw.cat == ZVP_LUT_CAT_FAV;
        }
    }
    rt->lut_cfg_dirty_ms = (rc == 0 && !flush_now) ? zvp_monotonic_ms() : 0u;
    zvp_logf("[lut] ui preview slot=%u (%s) rc=%d hook=%d view=%d flush=%d src=%s",
             (unsigned)sel, rt->lut.look_names[sel], rc,
             rt->lut.hook_installed ? 1 : 0, rt->lut.last_preview.rc,
             flush_now ? 1 : 0, src ? src : "?");
    zvp_ui_sync_overlay(&rt->ui);
}

static void close_drawer(zvp_runtime_t *rt, const char *src)
{
    if (!rt) return;
    zvp_input_set_lut_drawer_open(&rt->input, false);
    s_drw.top_expanded = false;
    s_drw.peeking = false;
    (void)zvp_lut_flush_pending_cfg(&rt->lut);
    rt->lut_cfg_dirty_ms = 0u;
    if (rt->lvgl.initialized && rt->lvgl.indev_touch) {
        lv_indev_reset(rt->lvgl.indev_touch, NULL);
    }
    zvp_logf("[lut] drawer close src=%s", src ? src : "?");
    zvp_ui_sync_overlay(&rt->ui);
}

void zvp_ui_lut_drawer_close(zvp_runtime_t *rt, const char *src)
{
    close_drawer(rt, src);
}

static void set_list(uint8_t cat)
{
    if (cat >= ZVP_LUT_CAT_COUNT) return;
    s_drw.sd_mode = false;
    s_drw.cat = cat;
    if (cat != ZVP_LUT_CAT_FAV) s_drw.last_brand_cat = cat;
}

static void toggle_cur_favorite(zvp_runtime_t *rt, uint32_t slot, const char *src)
{
    if (!rt || slot == 0u || slot >= rt->lut.num_slots) return;
    bool fav = false;
    int rc = zvp_lut_toggle_favorite(&rt->lut, slot, &fav);
    zvp_logf("[lut] fav toggle(%s) slot=%u -> fav=%d rc=%d",
             src ? src : "?", (unsigned)slot, fav ? 1 : 0, rc);
    if (s_drw.cat == ZVP_LUT_CAT_FAV) {
        rebuild_visible_rows(&rt->lut);
        if (!fav && s_drw.row_slots[0] == 0xFFu &&
            rt->ui.focused_obj && lv_obj_get_parent(rt->ui.focused_obj) == s_drw.list) {
            zvp_ui_set_focus_obj(&rt->ui, s_drw.btn_top_cat);
        }
    }
    zvp_ui_overlay_lut_drawer_refresh(&rt->ui, rt);
}

static void step_fine_param(zvp_runtime_t *rt, int delta, const char *src)
{
    if (!rt || rt->lut.active_sel == 0u || rt->lut.active_sel >= rt->lut.num_slots) return;
    if ((uint32_t)s_drw.fine_param >= ZVP_DRW_FINE_COUNT) {
        s_drw.fine_param = ZVP_LUT_PARAM_STRENGTH;
    }
    int rc = zvp_lut_adjust_param_step(&rt->lut, s_drw.fine_param, delta);
    rt->lut_cfg_dirty_ms = zvp_monotonic_ms();
    rt->lut.cfg_dirty = true;
    zvp_logf("[lut] drawer fine step slot=%u p=%d d=%d rc=%d src=%s",
             (unsigned)rt->lut.active_sel, (int)s_drw.fine_param, delta, rc, src ? src : "?");
    zvp_ui_overlay_lut_drawer_refresh(&rt->ui, rt);
}

static void enter_sd_mode(zvp_runtime_t *rt, const char *src)
{
    if (!rt) return;
    uint32_t cnt = 0u;
    int rc = zvp_lut_scan_sd_bundles(&rt->lut, s_drw.sd_items, ZVP_LUT_SD_MAX_ITEMS, &cnt);
    s_drw.sd_count = (uint8_t)((cnt <= ZVP_LUT_SD_MAX_ITEMS) ? cnt : ZVP_LUT_SD_MAX_ITEMS);
    s_drw.sd_has_card_files = false;
    for (uint32_t i = 0u; i < s_drw.sd_count; i++) {
        if (!s_drw.sd_items[i].is_embedded) {
            s_drw.sd_has_card_files = true;
            break;
        }
    }
    s_drw.sd_mode = true;
    s_drw.sd_scan_at_ms = 0u;
    s_drw.top_expanded = false;
    s_drw.ruler_open = false;
    zvp_logf("[lut] drawer SD mode src=%s rc=%d cnt=%u", src ? src : "?", rc, (unsigned)s_drw.sd_count);
    zvp_ui_sync_overlay(&rt->ui);
    if (sd_visible_rows() > 0u && s_drw.row_btns[0]) {
        zvp_ui_set_focus_obj(&rt->ui, s_drw.row_btns[0]);
    }
}

/* The dial may only be passing through: show the page now, read the card once it rests. */
static void show_sd_soon(zvp_runtime_t *rt)
{
    s_drw.sd_count = 0u;
    s_drw.sd_has_card_files = false;
    s_drw.sd_scan_at_ms = zvp_monotonic_ms() + ZVP_DRW_SD_REST_MS;
    s_drw.sd_mode = true;
    s_drw.top_expanded = false;
    s_drw.ruler_open = false;
    zvp_ui_sync_overlay(&rt->ui);
    zvp_ui_set_focus_obj(&rt->ui, s_drw.row_btns[0]);
}

static void activate_sd_row(zvp_runtime_t *rt, uint32_t row_idx, const char *src)
{
    if (!rt) return;
    if (!s_drw.sd_has_card_files && row_idx == 0u) {
        enter_sd_mode(rt, "rescan");
        return;
    }
    uint32_t item_idx = s_drw.sd_has_card_files ? row_idx : (row_idx - 1u);
    if (item_idx >= s_drw.sd_count) return;
    const zvp_lut_sd_item_t *it = &s_drw.sd_items[item_idx];
    int rc = zvp_lut_hot_import_item(&rt->lut, it);
    zvp_logf("[lut] drawer hot import (%s) src=%s -> rc=%d", it->name, src ? src : "?", rc);
    if (rc == 0) {
        s_drw.sd_mode = false;
        if (rt->lut.active_sel > 0u) {
            s_drw.cat = zvp_lut_slot_category(&rt->lut, rt->lut.active_sel);
            if (s_drw.cat >= 1u) s_drw.last_brand_cat = s_drw.cat;
        }
        zvp_ui_overlay_lut_drawer_on_open(&rt->ui, rt);
    }
    zvp_ui_sync_overlay(&rt->ui);
}

static void set_top_expanded(zvp_runtime_t *rt, bool expanded, lv_obj_t *focus_after)
{
    s_drw.top_expanded = expanded;
    zvp_ui_overlay_lut_drawer_refresh(&rt->ui, rt);
    if (focus_after) {
        zvp_ui_set_focus_obj(&rt->ui, focus_after);
    }
}

static void on_backdrop_clicked(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (rt && rt->input.lut_drawer_open && !s_drw.peeking) {
        close_drawer(rt, "touch_backdrop");
    }
}

static void on_top_fav_clicked(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    s_drw.sd_mode = false;
    s_drw.cat = ZVP_LUT_CAT_FAV;
    s_drw.top_expanded = false;
    rebuild_visible_rows(&rt->lut);
    zvp_ui_set_focus_obj(&rt->ui, s_drw.btn_top_cat);
    zvp_ui_sync_overlay(&rt->ui);
}

static void on_top_cat_clicked(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    lv_obj_t *f = NULL;
    if (s_drw.sd_mode) {
        f = s_drw.btn_top_sd;
    } else if (s_drw.cat == ZVP_LUT_CAT_FAV) {
        f = s_drw.btn_top_fav;
    } else {
        uint32_t idx = (s_drw.cat >= 1u && s_drw.cat <= ZVP_DRW_BRAND_COUNT)
                           ? (uint32_t)(s_drw.cat - 1u)
                           : ((s_drw.last_brand_cat >= 1u && s_drw.last_brand_cat <= ZVP_DRW_BRAND_COUNT)
                                  ? (uint32_t)(s_drw.last_brand_cat - 1u)
                                  : 0u);
        f = s_drw.btn_top_brands[idx];
    }
    set_top_expanded(rt, true, f);
}

static void on_top_brand_clicked(lv_event_t *e)
{
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    uint32_t cid = (uint32_t)(uintptr_t)lv_event_get_user_data(e);
    if (cid < 1u || cid > ZVP_DRW_BRAND_COUNT) return;
    s_drw.sd_mode = false;
    s_drw.cat = (uint8_t)cid;
    s_drw.last_brand_cat = (uint8_t)cid;
    s_drw.top_expanded = false;
    rebuild_visible_rows(&rt->lut);
    zvp_ui_set_focus_obj(&rt->ui, s_drw.btn_top_cat);
    zvp_ui_sync_overlay(&rt->ui);
}

static void on_top_sd_clicked(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    enter_sd_mode(rt, "touch_top_sd");
}

static void on_off_clicked(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    s_drw.sd_mode = false;
    s_drw.top_expanded = false;
    s_drw.ruler_open = false;
    zvp_ui_set_focus_obj(&rt->ui, s_drw.btn_off);
    zvp_ui_lut_trigger_preview_slot(rt, 0u, true, "drawer_off");
}

static void on_row_clicked(lv_event_t *e)
{
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt) return;
    uint32_t row_idx = (uint32_t)(uintptr_t)lv_event_get_user_data(e);
    s_drw.top_expanded = false;
    if (s_drw.sd_mode) {
        if (row_idx < sd_visible_rows()) {
            zvp_ui_set_focus_obj(&rt->ui, s_drw.row_btns[row_idx]);
            activate_sd_row(rt, row_idx, "touch_sd");
        }
        return;
    }
    if (row_idx >= s_drw.visible_count) return;
    uint32_t sel = s_drw.row_slots[row_idx];
    if (sel == 0u || sel == 0xFFu || sel >= rt->lut.num_slots) return;
    zvp_ui_set_focus_obj(&rt->ui, s_drw.row_btns[row_idx]);
    zvp_ui_lut_trigger_preview_slot(rt, sel, true, "drawer_row");
}

static void on_fav_float_clicked(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt || s_drw.sd_mode || rt->lut.active_sel == 0u) return;
    s_drw.top_expanded = false;
    toggle_cur_favorite(rt, rt->lut.active_sel, "touch_fav_float");
}

static void close_settings(zvp_ui_t *ui, zvp_runtime_t *rt);
static void step_category(zvp_ui_t *ui, zvp_runtime_t *rt, int dir);

static void on_top_side_clicked(lv_event_t *e)
{
    zvp_runtime_t *rt = zvp_runtime_get();
    if (rt) step_category(&rt->ui, rt, lv_event_get_user_data(e) ? 1 : -1);
}

static void on_adjust_clicked(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt || s_drw.sd_mode || rt->lut.active_sel == 0u) return;
    if ((uint32_t)s_drw.fine_param >= ZVP_DRW_FINE_COUNT) s_drw.fine_param = ZVP_LUT_PARAM_STRENGTH;
    s_drw.ruler_open = true;
    zvp_ui_set_focus_obj(&rt->ui, s_drw.fine_btns[s_drw.fine_param]);
    zvp_ui_sync_overlay(&rt->ui);
}

static void on_fine_tile_clicked(lv_event_t *e)
{
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt || s_drw.sd_mode || rt->lut.active_sel == 0u) return;
    uint32_t idx = (uint32_t)(uintptr_t)lv_event_get_user_data(e);
    if (idx >= ZVP_DRW_FINE_COUNT) return;
    s_drw.top_expanded = false;

    if (s_drw.ruler_open && (uint32_t)s_drw.fine_param == idx && rt->ui.focused_obj == s_drw.fine_btns[idx]) {
        close_settings(&rt->ui, rt);
        return;
    }
    s_drw.fine_param = (zvp_lut_param_t)idx;
    s_drw.ruler_open = true;
    zvp_ui_set_focus_obj(&rt->ui, s_drw.fine_btns[idx]);
    zvp_ui_sync_overlay(&rt->ui);
}

static void on_single_reset_clicked(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt || rt->lut.active_sel == 0u || rt->lut.active_sel >= rt->lut.num_slots) return;
    int def_v = param_default_bound_val(&rt->lut, rt->lut.active_sel, s_drw.fine_param);
    (void)zvp_lut_set_param_value(&rt->lut, s_drw.fine_param, def_v);
    rt->lut_cfg_dirty_ms = zvp_monotonic_ms();
    rt->lut.cfg_dirty = true;
    zvp_ui_overlay_lut_drawer_refresh(&rt->ui, rt);
}

static void on_group_reset_clicked(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt || rt->lut.active_sel == 0u || rt->lut.active_sel >= rt->lut.num_slots) return;
    if (!zvp_lut_slot_is_modified(&rt->lut, rt->lut.active_sel)) return;
    (void)zvp_lut_reset_current_adjust(&rt->lut, true);
    rt->lut_cfg_dirty_ms = 0u;
    if (s_drw.fine_btns[s_drw.fine_param]) {
        zvp_ui_set_focus_obj(&rt->ui, s_drw.fine_btns[s_drw.fine_param]);
    }
    zvp_ui_overlay_lut_drawer_refresh(&rt->ui, rt);
}

static void on_soft_seg_clicked(lv_event_t *e)
{
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt || rt->lut.active_sel == 0u || rt->lut.active_sel >= rt->lut.num_slots) return;
    int lv = (int)(uintptr_t)lv_event_get_user_data(e);
    (void)zvp_lut_set_param_value(&rt->lut, ZVP_LUT_PARAM_SOFT, lv);
    rt->lut_cfg_dirty_ms = zvp_monotonic_ms();
    rt->lut.cfg_dirty = true;
    zvp_ui_overlay_lut_drawer_refresh(&rt->ui, rt);
}

static void apply_peeking_visibility(bool peeking)
{
    s_drw.peeking = peeking;
    set_obj_hidden(s_drw.top_bar, peeking);
    set_obj_hidden(s_drw.left_panel, peeking);
    if (peeking) {
        set_obj_hidden(s_drw.btn_fav_float, true);
        set_obj_hidden(s_drw.btn_adjust, true);
    }
}

enum {
    ZVP_DRW_RULER_PREVIEW_THROTTLE_MS = 80u,
};

static bool flush_drag_pending_preview(zvp_runtime_t *rt, uint64_t now_ms, bool force)
{
    if (!rt || !s_drw.drag_preview_pending) {
        return false;
    }
    if (!force && s_drw.drag_last_commit_ms != 0u && now_ms >= s_drw.drag_last_commit_ms &&
        (now_ms - s_drw.drag_last_commit_ms) < ZVP_DRW_RULER_PREVIEW_THROTTLE_MS) {
        return false;
    }
    bool committed = false;
    uint32_t sel = s_drw.drag_pending_sel;
    zvp_lut_param_t param = s_drw.drag_pending_param;
    int target = s_drw.drag_pending_val;
    s_drw.drag_preview_pending = false;

    if (sel > 0u && sel < rt->lut.num_slots && rt->lut.active_sel == sel) {
        int cur = 0, lo = 0, hi = 1, zero = 0;
        bool bipolar = false;
        if (zvp_lut_get_param_bounds(&rt->lut, param, &cur, &lo, &hi, &zero, &bipolar) == 0 &&
            (cur != target || force)) {
            (void)zvp_lut_set_param_value(&rt->lut, param, target);
            rt->lut_cfg_dirty_ms = now_ms;
            rt->lut.cfg_dirty = true;
            s_drw.drag_last_commit_ms = now_ms;
            committed = true;
        }
    }
    return committed;
}

static void on_ruler_track_event(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt || !s_drw.ruler_track || s_drw.sd_mode ||
        rt->lut.active_sel == 0u || rt->lut.active_sel >= rt->lut.num_slots) {
        return;
    }

    lv_indev_t *indev = lv_indev_active();
    lv_point_t pt = {0, 0};
    lv_area_t area = {0, 0, 0, 0};
    if (indev) {
        lv_indev_get_point(indev, &pt);
    }
    lv_obj_get_coords(s_drw.ruler_track, &area);
    int16_t local_x = (int16_t)(pt.x - area.x1);

    if (code == LV_EVENT_PRESSED) {
        int cur = 0, lo = 0, hi = 1, zero = 0;
        bool bipolar = false;
        if (zvp_lut_get_param_bounds(&rt->lut, s_drw.fine_param, &cur, &lo, &hi, &zero, &bipolar) != 0) {
            return;
        }
        int total_steps = hi - lo;
        s_drw.drag_active = true;
        s_drw.drag_moved = false;
        s_drw.drag_preview_pending = false;
        s_drw.drag_start_x = local_x;
        s_drw.drag_start_val = cur;
        s_drw.drag_px_per_step = (total_steps <= 12) ? 22 : 15;
        return;
    }

    if (code == LV_EVENT_PRESSING && s_drw.drag_active) {
        int dx = (int)local_x - (int)s_drw.drag_start_x;
        if (!s_drw.drag_moved && (dx >= ZVP_DRW_RULER_PEEK_DX || dx <= -ZVP_DRW_RULER_PEEK_DX)) {
            s_drw.drag_moved = true;
            if (!s_drw.peeking) {
                apply_peeking_visibility(true);
            }
        }
        if (s_drw.drag_moved) {
            uint64_t now_ms = zvp_monotonic_ms();
            int diff = (int)s_drw.drag_start_x - (int)local_x; /* 物理滚轮：左滑增、右滑减 */
            int half = s_drw.drag_px_per_step / 2;
            int delta_steps = (diff >= 0) ? ((diff + half) / s_drw.drag_px_per_step)
                                          : ((diff - half) / s_drw.drag_px_per_step);
            int cur = 0, lo = 0, hi = 1, zero = 0;
            bool bipolar = false;
            if (zvp_lut_get_param_bounds(&rt->lut, s_drw.fine_param, &cur, &lo, &hi, &zero, &bipolar) == 0) {
                int target = s_drw.drag_start_val + delta_steps;
                if (target < lo) target = lo;
                if (target > hi) target = hi;
                int shown_cur = (s_drw.drag_preview_pending &&
                                 s_drw.drag_pending_sel == rt->lut.active_sel &&
                                 s_drw.drag_pending_param == s_drw.fine_param)
                                    ? s_drw.drag_pending_val
                                    : cur;
                if (target != shown_cur) {
                    s_drw.drag_preview_pending = true;
                    s_drw.drag_pending_val = target;
                    s_drw.drag_pending_param = s_drw.fine_param;
                    s_drw.drag_pending_sel = rt->lut.active_sel;
                    (void)flush_drag_pending_preview(rt, now_ms, false);
                    update_ruler_visual(rt);
                } else if (s_drw.drag_preview_pending) {
                    (void)flush_drag_pending_preview(rt, now_ms, false);
                }
            }
        }
        return;
    }

    if ((code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) && s_drw.drag_active) {
        bool moved = s_drw.drag_moved;
        s_drw.drag_active = false;
        s_drw.drag_moved = false;
        if (s_drw.drag_preview_pending) {
            (void)flush_drag_pending_preview(rt, zvp_monotonic_ms(), true);
        }
        if (s_drw.peeking) {
            apply_peeking_visibility(false);
            zvp_ui_overlay_lut_drawer_refresh(&rt->ui, rt);
        } else if (!moved && code == LV_EVENT_RELEASED) {
            int step = (local_x < ZVP_DRW_RULER_CENTER_X) ? -1 : 1;
            step_fine_param(rt, step, (step < 0) ? "ruler_tap_dec" : "ruler_tap_inc");
        }
    }
}

static lv_obj_t *make_strip_btn(int32_t w, const lv_font_t *font, lv_event_cb_t cb, void *ud)
{
    lv_obj_t *b = lv_button_create(s_drw.top_bar);
    zvp_ui_style_frameless_item(b);
    lv_obj_set_size(b, w, ZVP_DRW_STRIP_H);
    lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, ud);
    lv_obj_center(make_text(b, "", font));
    return b;
}

void zvp_ui_overlay_lut_drawer_build(zvp_ui_t *ui, lv_obj_t *scr)
{
    (void)ui;
    memset(&s_drw, 0, sizeof(s_drw));
    s_drw.cat = ZVP_LUT_CAT_SONY;
    s_drw.last_brand_cat = ZVP_LUT_CAT_SONY;
    s_drw.cache_top_expanded = -1;

    /* 0. 空白取景关闭遮罩层 (放在最底层，点击空白关抽屉且防 AF 穿透) */
    s_drw.backdrop = lv_obj_create(scr);
    lv_obj_remove_style_all(s_drw.backdrop);
    lv_obj_set_pos(s_drw.backdrop, 0, 0);
    lv_obj_set_size(s_drw.backdrop, ZVP_SCREEN_WIDTH, ZVP_SCREEN_HEIGHT);
    lv_obj_set_style_bg_opa(s_drw.backdrop, LV_OPA_TRANSP, 0);
    lv_obj_add_flag(s_drw.backdrop, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(s_drw.backdrop, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(s_drw.backdrop, on_backdrop_clicked, LV_EVENT_CLICKED, NULL);

    /* 1. 顶部无框分类栏 (收起 108x56 / 展开 640x56, B1 opa=68) */
    s_drw.top_bar = lv_obj_create(scr);
    lv_obj_remove_style_all(s_drw.top_bar);
    lv_obj_set_pos(s_drw.top_bar, 0, 0);
    lv_obj_set_size(s_drw.top_bar, ZVP_SCREEN_WIDTH, ZVP_DRW_STRIP_H);
    lv_obj_set_style_bg_color(s_drw.top_bar, ZVP_COLOR_BG_BLACK, 0);
    lv_obj_set_flex_flow(s_drw.top_bar, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(s_drw.top_bar, 0, 0);
    lv_obj_clear_flag(s_drw.top_bar, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);

    s_drw.btn_top_fav = make_top_brand_btn(s_drw.top_bar, "\xee\x80\x8a", &zvp_font_lut_top_icons,
                                           on_top_fav_clicked, NULL, &s_drw.ind_top_fav);
    lv_obj_set_width(s_drw.btn_top_fav, 64);
    lv_obj_set_pos(s_drw.ind_top_fav, 10, ZVP_DRW_STRIP_H - 5);
    lv_obj_set_size(s_drw.ind_top_fav, 44, 3);
    lv_obj_add_flag(s_drw.btn_top_fav, LV_OBJ_FLAG_HIDDEN);

    s_drw.btn_top_prev = make_strip_btn(ZVP_DRW_SIDE_W, &zvp_font_zh18, on_top_side_clicked, NULL);
    s_drw.btn_top_cat = make_strip_btn(ZVP_DRW_MID_W, &zvp_font_zh20, on_top_cat_clicked, NULL);
    s_drw.btn_top_next = make_strip_btn(ZVP_DRW_SIDE_W, &zvp_font_zh18, on_top_side_clicked, (void *)1);
    s_drw.lbl_top_cat = lv_obj_get_child(s_drw.btn_top_cat, 0);
    s_drw.ind_top_cat = make_amber_bar(s_drw.btn_top_cat, 90, ZVP_DRW_STRIP_H - 6, 120, 3);
    lv_obj_set_style_bg_color(s_drw.ind_top_cat, ZVP_COLOR_WHITE, 0);

    for (int i = 0; i < ZVP_DRW_BRAND_COUNT; i++) {
        lv_obj_t *b = make_top_brand_btn(s_drw.top_bar, zvp_ui_lut_category_label((uint8_t)(i + 1)), &zvp_font_zh20,
                                         on_top_brand_clicked, (void *)(uintptr_t)(i + 1),
                                         &s_drw.ind_top_brands[i]);
        lv_obj_set_flex_grow(b, 1);
        lv_obj_set_pos(s_drw.ind_top_brands[i], 10, ZVP_DRW_STRIP_H - 5);
        lv_obj_set_size(s_drw.ind_top_brands[i], 50, 3);
        lv_obj_add_flag(b, LV_OBJ_FLAG_HIDDEN);
        s_drw.btn_top_brands[i] = b;
    }

    s_drw.btn_top_sd = make_top_brand_btn(s_drw.top_bar, "\xee\x80\x89", &zvp_font_lut_top_icons,
                                          on_top_sd_clicked, NULL, &s_drw.ind_top_sd);
    lv_obj_set_width(s_drw.btn_top_sd, 64);
    lv_obj_set_pos(s_drw.ind_top_sd, 10, ZVP_DRW_STRIP_H - 5);
    lv_obj_set_size(s_drw.ind_top_sd, 44, 3);
    lv_obj_add_flag(s_drw.btn_top_sd, LV_OBJ_FLAG_HIDDEN);

    s_drw.left_panel = lv_obj_create(scr);
    lv_obj_remove_style_all(s_drw.left_panel);
    lv_obj_set_pos(s_drw.left_panel, 0, ZVP_DRW_LIST_Y);
    lv_obj_set_size(s_drw.left_panel, ZVP_DRW_LIST_W, ZVP_DRW_BOTTOM - ZVP_DRW_LIST_Y);
    lv_obj_clear_flag(s_drw.left_panel, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);

    s_drw.list = lv_obj_create(s_drw.left_panel);
    lv_obj_remove_style_all(s_drw.list);
    lv_obj_set_pos(s_drw.list, 0, 0);
    lv_obj_set_size(s_drw.list, ZVP_DRW_LIST_W, ZVP_DRW_ROWS * ZVP_DRW_ROW_H);
    lv_obj_set_flex_flow(s_drw.list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(s_drw.list, 0, 0);
    lv_obj_set_style_bg_opa(s_drw.list, LV_OPA_TRANSP, 0);
    lv_obj_add_flag(s_drw.list, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(s_drw.list, LV_DIR_VER);
    lv_obj_clear_flag(s_drw.list, LV_OBJ_FLAG_SCROLL_ELASTIC);
    lv_obj_set_scrollbar_mode(s_drw.list, LV_SCROLLBAR_MODE_AUTO);
    lv_obj_set_style_width(s_drw.list, 3, LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_color(s_drw.list, ZVP_COLOR_WHITE, LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_opa(s_drw.list, 136, LV_PART_SCROLLBAR);

    for (uint32_t i = 0u; i < ZVP_LUT_LIST_ROWS; i++) {
        lv_obj_t *row = lv_button_create(s_drw.list);
        zvp_ui_style_frameless_item(row);
        lv_obj_set_size(row, ZVP_DRW_LIST_W - 6, ZVP_DRW_ROW_H);
        lv_obj_set_style_pad_left(row, 6, 0);
        as_row(row, LV_FLEX_ALIGN_START, 6);
        no_ring_when_checked(row);
        lv_obj_add_event_cb(row, on_row_clicked, LV_EVENT_CLICKED, (void *)(uintptr_t)i);

        s_drw.row_names[i] = make_text(row, "", &zvp_font_zh20);
        lv_obj_set_style_anim_duration(s_drw.row_names[i], 3200, 0);
        s_drw.row_favs[i] = make_text(row, "\xee\x80\x8a", &zvp_font_lut_icons);
        lv_obj_set_style_pad_hor(s_drw.row_favs[i], 0, 0);
        lv_obj_add_flag(s_drw.row_favs[i], LV_OBJ_FLAG_HIDDEN);
        s_drw.row_mod_dots[i] = make_mod_dot(row);

        s_drw.row_btns[i] = row;
    }

    /* 左底独占动作键 [⊘ 原厂] (107x50, y=322..372 -> 屏 y=378..428) */
    s_drw.btn_off = lv_button_create(s_drw.left_panel);
    zvp_ui_style_frameless_item(s_drw.btn_off);
    lv_obj_set_pos(s_drw.btn_off, 6, ZVP_DRW_ROWS * ZVP_DRW_ROW_H + 18);
    lv_obj_set_size(s_drw.btn_off, 100, 42);
    style_white_bar(s_drw.btn_off);
    no_ring_when_checked(s_drw.btn_off);
    as_row(s_drw.btn_off, LV_FLEX_ALIGN_CENTER, 0);
    lv_obj_add_event_cb(s_drw.btn_off, on_off_clicked, LV_EVENT_CLICKED, NULL);
    s_drw.lbl_off_ico = make_text(s_drw.btn_off, "\xee\x80\x88", &zvp_font_lut_top_icons);
    s_drw.lbl_off_txt = make_text(s_drw.btn_off, ZVP_TR("原厂", "Off", "Gốc", "OFF", "ปิด", "Asli"), &zvp_font_zh20);
    lv_obj_set_style_pad_hor(s_drw.lbl_off_ico, 3, 0);
    lv_obj_set_style_pad_hor(s_drw.lbl_off_txt, 3, 0);

    /* 3. 微调收起态右下极轻 [★ 收藏] 浮键 (540, 338, 100, 40, B1 opa=68) */
    s_drw.btn_fav_float = lv_button_create(scr);
    zvp_ui_style_frameless_item(s_drw.btn_fav_float);
    lv_obj_set_pos(s_drw.btn_fav_float, 520, 380);
    lv_obj_set_size(s_drw.btn_fav_float, 120, 42);
    as_row(s_drw.btn_fav_float, LV_FLEX_ALIGN_CENTER, 0);
    lv_obj_add_event_cb(s_drw.btn_fav_float, on_fav_float_clicked, LV_EVENT_CLICKED, NULL);
    s_drw.lbl_fav_ico = make_text(s_drw.btn_fav_float, "\xee\x80\x8a", &zvp_font_lut_top_icons);
    s_drw.lbl_fav_txt = make_text(s_drw.btn_fav_float, "", &zvp_font_zh20);
    lv_obj_set_style_pad_hor(s_drw.lbl_fav_ico, 3, 0);
    lv_obj_set_style_pad_hor(s_drw.lbl_fav_txt, 3, 0);

    s_drw.btn_adjust = lv_button_create(scr);
    zvp_ui_style_frameless_item(s_drw.btn_adjust);
    lv_obj_set_pos(s_drw.btn_adjust, 390, 380);
    lv_obj_set_size(s_drw.btn_adjust, 120, 42);
    lv_obj_add_event_cb(s_drw.btn_adjust, on_adjust_clicked, LV_EVENT_CLICKED, NULL);
    lv_obj_center(make_text(s_drw.btn_adjust, ZVP_TR("+/-", "Adjust", "+/-", "+/-", "+/-", "+/-"), &zvp_font_zh20));

    /* 4. 展开横向刻度拨盘条 (108, 338, 532, 40, B1 opa=119; 132 + 300 + 100) */
    s_drw.ruler_bar = lv_obj_create(scr);
    lv_obj_remove_style_all(s_drw.ruler_bar);
    lv_obj_set_pos(s_drw.ruler_bar, 0, ZVP_DRW_DOCK_Y + ZVP_DRW_DOCK_H);
    lv_obj_set_size(s_drw.ruler_bar, ZVP_SCREEN_WIDTH, ZVP_DRW_BOTTOM - ZVP_DRW_DOCK_Y - ZVP_DRW_DOCK_H);
    lv_obj_set_style_bg_color(s_drw.ruler_bar, ZVP_COLOR_BG_BLACK, 0);
    lv_obj_set_style_bg_opa(s_drw.ruler_bar, ZVP_OPA_HUD_DOCK, 0);
    lv_obj_clear_flag(s_drw.ruler_bar, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);

    s_drw.btn_single_rst = lv_button_create(s_drw.ruler_bar);
    zvp_ui_style_frameless_item(s_drw.btn_single_rst);
    lv_obj_set_pos(s_drw.btn_single_rst, 0, 2);
    lv_obj_set_size(s_drw.btn_single_rst, ZVP_DRW_SIDE_W, 42);
    lv_obj_add_event_cb(s_drw.btn_single_rst, on_single_reset_clicked, LV_EVENT_CLICKED, NULL);
    s_drw.lbl_ruler_name = make_text(s_drw.btn_single_rst, "", &zvp_font_zh18);
    lv_obj_center(s_drw.lbl_ruler_name);

    s_drw.ruler_track = lv_obj_create(s_drw.ruler_bar);
    lv_obj_remove_style_all(s_drw.ruler_track);
    lv_obj_set_pos(s_drw.ruler_track, ZVP_DRW_SIDE_W, 3);
    lv_obj_set_size(s_drw.ruler_track, ZVP_DRW_RULER_W, 39);
    lv_obj_add_flag(s_drw.ruler_track, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_PRESS_LOCK);
    lv_obj_clear_flag(s_drw.ruler_track, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(s_drw.ruler_track, on_ruler_track_event, LV_EVENT_ALL, NULL);

    for (uint32_t i = 0u; i < ZVP_DRW_RULER_MAX_TICKS; i++) {
        lv_obj_t *tk = lv_obj_create(s_drw.ruler_track);
        lv_obj_remove_style_all(tk);
        lv_obj_set_style_bg_color(tk, ZVP_COLOR_TEXT_SUB_B1, 0);
        lv_obj_set_style_bg_opa(tk, 136, 0);
        lv_obj_clear_flag(tk, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_flag(tk, LV_OBJ_FLAG_HIDDEN);
        s_drw.ruler_ticks[i] = tk;
    }
    s_drw.ruler_def_dot = make_amber_bar(s_drw.ruler_track, ZVP_DRW_RULER_CENTER_X - 2, 33, 4, 4);

    s_drw.ruler_ptr = lv_obj_create(s_drw.ruler_track);
    lv_obj_remove_style_all(s_drw.ruler_ptr);
    lv_obj_set_pos(s_drw.ruler_ptr, ZVP_DRW_RULER_CENTER_X - 1, 4);
    lv_obj_set_size(s_drw.ruler_ptr, 3, 31);
    lv_obj_set_style_bg_color(s_drw.ruler_ptr, ZVP_COLOR_WHITE, 0);
    lv_obj_set_style_bg_opa(s_drw.ruler_ptr, LV_OPA_COVER, 0);
    lv_obj_clear_flag(s_drw.ruler_ptr, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);

    /* 黑柔三段直选区 */
    s_drw.soft_box = lv_obj_create(s_drw.ruler_bar);
    lv_obj_remove_style_all(s_drw.soft_box);
    lv_obj_set_pos(s_drw.soft_box, ZVP_DRW_SIDE_W, 3);
    lv_obj_set_size(s_drw.soft_box, ZVP_DRW_RULER_W, 39);
    lv_obj_set_flex_flow(s_drw.soft_box, LV_FLEX_FLOW_ROW);
    lv_obj_clear_flag(s_drw.soft_box, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    for (int i = 0; i < 3; i++) {
        lv_obj_t *sb = lv_button_create(s_drw.soft_box);
        zvp_ui_style_frameless_item(sb);
        lv_obj_set_height(sb, 39);
        lv_obj_set_flex_grow(sb, 1);
        lv_obj_add_event_cb(sb, on_soft_seg_clicked, LV_EVENT_CLICKED, (void *)(uintptr_t)i);
        lv_obj_center(make_text(sb, k_soft_labels[i], &zvp_font_zh20));
        s_drw.soft_btns[i] = sb;
    }
    lv_obj_add_flag(s_drw.soft_box, LV_OBJ_FLAG_HIDDEN);

    /* 整组重置键 (100x39, 左边界对齐 x=540 与 [★ 收藏] 同宽) */
    s_drw.btn_group_rst = lv_button_create(s_drw.ruler_bar);
    zvp_ui_style_frameless_item(s_drw.btn_group_rst);
    lv_obj_set_pos(s_drw.btn_group_rst, ZVP_DRW_SIDE_W + ZVP_DRW_MID_W + 15, 3);
    lv_obj_set_size(s_drw.btn_group_rst, 140, 38);
    style_white_bar(s_drw.btn_group_rst);
    no_ring_when_checked(s_drw.btn_group_rst);
    as_row(s_drw.btn_group_rst, LV_FLEX_ALIGN_CENTER, 6);
    lv_obj_add_event_cb(s_drw.btn_group_rst, on_group_reset_clicked, LV_EVENT_CLICKED, NULL);
    s_drw.lbl_group_rst_ico = zvp_ui_make_label(s_drw.btn_group_rst, "\xee\x80\x87", &zvp_font_lut_icons, ZVP_COLOR_TEXT_DIS);
    s_drw.lbl_group_rst_txt = zvp_ui_make_label(s_drw.btn_group_rst, ZVP_TR("重置", "Reset all", "Đặt", "リセット", "รีเซ็ต", "Reset"), &zvp_font_zh18, ZVP_COLOR_TEXT_DIS);

    /* 5. 底栏 9 图标无框条 (108, 378, 532, 50, B1 opa=119; 9*56 + gap 2 = 520 居中) */
    s_drw.fine_dock = lv_obj_create(scr);
    lv_obj_remove_style_all(s_drw.fine_dock);
    lv_obj_set_pos(s_drw.fine_dock, 0, ZVP_DRW_DOCK_Y);
    lv_obj_set_size(s_drw.fine_dock, ZVP_SCREEN_WIDTH, ZVP_DRW_DOCK_H);
    lv_obj_set_style_bg_color(s_drw.fine_dock, ZVP_COLOR_BG_BLACK, 0);
    lv_obj_set_style_bg_opa(s_drw.fine_dock, ZVP_OPA_HUD_DOCK, 0);
    lv_obj_clear_flag(s_drw.fine_dock, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);

    for (uint32_t i = 0u; i < ZVP_DRW_FINE_COUNT; i++) {
        lv_obj_t *tile = lv_button_create(s_drw.fine_dock);
        zvp_ui_style_frameless_item(tile);
        no_ring_when_checked(tile);
        as_row(tile, LV_FLEX_ALIGN_CENTER, 4);
        lv_obj_add_event_cb(tile, on_fine_tile_clicked, LV_EVENT_CLICKED, (void *)(uintptr_t)i);

        s_drw.fine_vals[i] = make_text(tile, "", &zvp_font_zh18);
        s_drw.fine_dots[i] = make_mod_dot(tile);
        s_drw.fine_btns[i] = tile;
    }

    zvp_ui_quick_build(scr);
#if ZVP_FEAT_PHOTO_EDIT
    zvp_ui_edit_build(scr);
#endif
    zvp_ui_overlay_lut_drawer_sync(ui, zvp_runtime_get(), false);
}

static void show_current(zvp_ui_t *ui, zvp_runtime_t *rt)
{
    s_drw.sd_mode = false;
    s_drw.top_expanded = false;
    s_drw.ruler_open = false;
    s_drw.peeking = false;
    if (rt->lut.active_sel > 0u && rt->lut.active_sel < rt->lut.num_slots) {
        if (!(s_drw.cat == ZVP_LUT_CAT_FAV && zvp_lut_is_favorite(&rt->lut, rt->lut.active_sel))) {
            s_drw.cat = zvp_lut_slot_category(&rt->lut, rt->lut.active_sel);
            s_drw.last_brand_cat = s_drw.cat;
        }
        rebuild_visible_rows(&rt->lut);
        zvp_ui_overlay_lut_drawer_refresh(ui, rt);
        int row = find_row_for_slot(rt->lut.active_sel);
        if (row >= 0 && s_drw.row_btns[row]) {
            zvp_ui_set_focus_obj(ui, s_drw.row_btns[row]);
            return;
        }
    } else if (s_drw.cat == ZVP_LUT_CAT_FAV && zvp_lut_favorite_count(&rt->lut) == 0u) {
        s_drw.cat = ZVP_LUT_CAT_SONY;
        s_drw.last_brand_cat = ZVP_LUT_CAT_SONY;
    }
    rebuild_visible_rows(&rt->lut);
    zvp_ui_overlay_lut_drawer_refresh(ui, rt);
    if (s_drw.btn_off) {
        zvp_ui_set_focus_obj(ui, s_drw.btn_off);
    }
}

/* Also after another set was loaded: there is no way back to the old one. */
void zvp_ui_overlay_lut_drawer_on_open(zvp_ui_t *ui, zvp_runtime_t *rt)
{
    if (!ui || !rt || rt->input.photo_edit) return;
    if (zvp_ui_quick_active()) {
        zvp_ui_quick_refresh(ui, rt);
        return;
    }
    s_drw.open_sel = rt->lut.active_sel < rt->lut.num_slots ? rt->lut.active_sel : 0u;
    s_drw.open_fav = rt->lut.browse_fav;
    snprintf(s_drw.open_id, sizeof(s_drw.open_id), "%s",
             s_drw.open_sel > 0u ? rt->lut.look_ids[s_drw.open_sel] : "");
    show_current(ui, rt);
}

void zvp_ui_overlay_lut_drawer_refresh(zvp_ui_t *ui, zvp_runtime_t *rt)
{
    if (!ui || !rt || !s_drw.top_bar || rt->input.photo_edit) return;
    if (zvp_ui_quick_active()) {
        zvp_ui_quick_refresh(ui, rt);
        return;
    }

    uint32_t nslots = (rt->lut.num_slots > 0u && rt->lut.num_slots <= ZVP_LUT_NUM_SLOTS)
                          ? rt->lut.num_slots
                          : 1u;
    uint32_t cur_sel = (rt->lut.active_sel < nslots) ? rt->lut.active_sel : 0u;

    /* 1. group strip, or every group when it was tapped open */
    int8_t exp_flag = s_drw.top_expanded ? 1 : 0;
    if (s_drw.cache_top_expanded != exp_flag) {
        s_drw.cache_top_expanded = exp_flag;
        lv_obj_set_style_bg_opa(s_drw.top_bar, s_drw.top_expanded ? 200 : LV_OPA_TRANSP, 0);
    }

    bool fav_sel = (!s_drw.sd_mode && s_drw.cat == ZVP_LUT_CAT_FAV);
    set_obj_hidden(s_drw.btn_top_fav, !s_drw.top_expanded);
    set_obj_hidden(s_drw.ind_top_fav, !fav_sel);
    set_obj_hidden(s_drw.btn_top_cat, s_drw.top_expanded);
    set_obj_hidden(s_drw.btn_top_prev, s_drw.top_expanded);
    set_obj_hidden(s_drw.btn_top_next, s_drw.top_expanded);
    for (int i = 0; i < ZVP_DRW_BRAND_COUNT; i++) {
        set_obj_hidden(s_drw.btn_top_brands[i], !s_drw.top_expanded);
        bool b_sel = !s_drw.sd_mode && (s_drw.cat == (uint8_t)(i + 1));
        set_obj_hidden(s_drw.ind_top_brands[i], !b_sel);
        zvp_ui_set_text_color_if_changed(lv_obj_get_child(s_drw.btn_top_brands[i], 0),
                                         b_sel ? ZVP_COLOR_WHITE : ZVP_COLOR_TEXT_SUB);
    }
    set_obj_hidden(s_drw.btn_top_sd, !s_drw.top_expanded);
    set_obj_hidden(s_drw.ind_top_sd, !s_drw.sd_mode);

    if (!s_drw.top_expanded) {
        char buf[64];
        if (s_drw.sd_mode) {
            snprintf(buf, sizeof(buf), "SD");
        } else {
            rebuild_visible_rows(&rt->lut);
            const int at = find_row_for_slot(cur_sel);
            if (at >= 0) snprintf(buf, sizeof(buf), "%s  %d/%u", cat_long_label(s_drw.cat), at + 1, (unsigned)s_drw.visible_count);
            else         snprintf(buf, sizeof(buf), "%s", cat_long_label(s_drw.cat));
        }
        zvp_ui_set_label_if_changed(s_drw.lbl_top_cat, buf);
        set_obj_hidden(s_drw.ind_top_cat, false);
        snprintf(buf, sizeof(buf), "< %s", stop_label(stop_step(&rt->lut, cur_stop(), -1)));
        zvp_ui_set_label_if_changed(lv_obj_get_child(s_drw.btn_top_prev, 0), buf);
        snprintf(buf, sizeof(buf), "%s >", stop_label(stop_step(&rt->lut, cur_stop(), 1)));
        zvp_ui_set_label_if_changed(lv_obj_get_child(s_drw.btn_top_next, 0), buf);
    }

    /* 2. 左侧列表与左底 [⊘ 原厂] */
    const bool settings = s_drw.ruler_open && !s_drw.sd_mode && cur_sel > 0u;
    const int32_t list_h = (ZVP_DRW_ROWS - (settings ? 1 : 0)) * ZVP_DRW_ROW_H;
    if (lv_obj_get_style_height(s_drw.list, 0) != list_h) {
        lv_obj_set_height(s_drw.list, list_h);
        lv_obj_set_height(s_drw.left_panel, settings ? list_h : ZVP_DRW_BOTTOM - ZVP_DRW_LIST_Y);
        lv_obj_update_layout(s_drw.list);
        const int at = s_drw.sd_mode ? -1 : find_row_for_slot(cur_sel);
        if (at >= 0) lv_obj_scroll_to_view(s_drw.row_btns[at], LV_ANIM_OFF);
    }
    set_obj_hidden(s_drw.btn_off, settings);
    if (s_drw.sd_mode) {
        uint32_t sd_vis = sd_visible_rows();
        for (uint32_t r = 0u; r < ZVP_LUT_LIST_ROWS; r++) {
            lv_obj_t *row = s_drw.row_btns[r];
            if (!row) continue;
            if (r >= sd_vis) {
                set_obj_hidden(row, true);
                continue;
            }
            set_obj_hidden(row, false);
            char row_buf[80], badge_buf[16], line[104];
            bool is_cur = false;
            if (s_drw.sd_scan_at_ms != 0u) {
                snprintf(row_buf, sizeof(row_buf), "%s", ZVP_TR("扫描SD", "Reading card", "Quét SD", "SD読込", "สแกน SD", "Pindai SD"));
                snprintf(badge_buf, sizeof(badge_buf), "...");
            } else if (!s_drw.sd_has_card_files && r == 0u) {
                snprintf(row_buf, sizeof(row_buf), "%s", ZVP_TR("无SD包", "No SD", "Thiếu thẻ", "SDなし", "ไม่มี SD", "No SD"));
                snprintf(badge_buf, sizeof(badge_buf), "%s", ZVP_TR("重扫", "Scan", "Quét", "再スキャン", "สแกน", "Pindai"));
            } else {
                uint32_t idx = s_drw.sd_has_card_files ? r : (r - 1u);
                const zvp_lut_sd_item_t *it = &s_drw.sd_items[idx];
                snprintf(row_buf, sizeof(row_buf), "%s", it->name);
                if (!it->is_embedded) {
                    size_t nlen = strlen(row_buf);
                    if (nlen > 7u &&
                        (strcmp(row_buf + nlen - 7u, ".zplook") == 0 ||
                         strcmp(row_buf + nlen - 7u, ".ZPLOOK") == 0)) {
                        row_buf[nlen - 7u] = '\0';
                    }
                }
                snprintf(badge_buf, sizeof(badge_buf), "%u", (unsigned)it->look_count);
                is_cur = it->is_current;
            }
            snprintf(line, sizeof(line), "%s  %s", row_buf, badge_buf);
            set_row_name(r, line, is_cur);
            set_obj_hidden(s_drw.row_favs[r], true);
            set_obj_hidden(s_drw.row_mod_dots[r], true);
        }
    } else {
        rebuild_visible_rows(&rt->lut);
        for (uint32_t r = 0u; r < ZVP_LUT_LIST_ROWS; r++) {
            lv_obj_t *row = s_drw.row_btns[r];
            if (!row) continue;
            if (r >= s_drw.visible_count) {
                set_obj_hidden(row, true);
                continue;
            }
            set_obj_hidden(row, false);
            uint32_t slot = s_drw.row_slots[r];
            if (slot == 0xFFu) {
                set_row_name(r, ZVP_TR("暂无收藏", "No favourites yet", "Trống", "登録なし", "ว่าง", "Kosong"), false);
                set_obj_hidden(s_drw.row_favs[r], true);
                set_obj_hidden(s_drw.row_mod_dots[r], true);
                continue;
            }
            char name[ZVP_LUT_NAME_BYTES] = "LUT";
            if (slot < nslots) {
                zvp_lut_full_display_name(rt->lut.look_ids[slot], rt->lut.look_names[slot], name, sizeof(name));
            }
            set_row_name(r, name, slot > 0u && slot == cur_sel);
            set_obj_hidden(s_drw.row_favs[r], !zvp_lut_is_favorite(&rt->lut, slot));
            set_obj_hidden(s_drw.row_mod_dots[r], !zvp_lut_slot_is_modified(&rt->lut, slot));
        }
    }

    /* 切换分类/SD时复位滚动并保证当前焦点可见 */
    {
        static uint8_t s_prev_cat = 0xFFu;
        static uint8_t s_prev_sd = 0xFFu;
        static uint32_t s_prev_vis = 0xFFFFFFFFu;
        uint8_t cur_sd = s_drw.sd_mode ? 1u : 0u;
        uint32_t cur_vis = s_drw.sd_mode ? sd_visible_rows() : s_drw.visible_count;
        if (s_prev_sd != cur_sd || (!s_drw.sd_mode && s_prev_cat != s_drw.cat) || s_prev_vis != cur_vis) {
            s_prev_sd = cur_sd;
            s_prev_cat = s_drw.cat;
            s_prev_vis = cur_vis;
            lv_obj_update_layout(s_drw.list);
            lv_obj_scroll_to_y(s_drw.list, 0, LV_ANIM_OFF);
            if (ui->focused_obj && lv_obj_get_parent(ui->focused_obj) == s_drw.list &&
                !lv_obj_has_flag(ui->focused_obj, LV_OBJ_FLAG_HIDDEN)) {
                lv_obj_scroll_to_view(ui->focused_obj, LV_ANIM_OFF);
            }
        }
    }

    bool off_sel = (!s_drw.sd_mode && cur_sel == 0u);
    set_bar(s_drw.btn_off, off_sel);
    zvp_ui_set_text_color_if_changed(s_drw.lbl_off_txt, off_sel ? ZVP_COLOR_BG_BLACK : ZVP_COLOR_WHITE);
    zvp_ui_set_text_color_if_changed(s_drw.lbl_off_ico, off_sel ? ZVP_COLOR_BG_BLACK : ZVP_COLOR_WHITE);

    /* 3. [★ 收藏] 浮键与微调底栏/刻度条互斥刷新 */
    bool show_fine = (!s_drw.sd_mode && cur_sel > 0u);
    bool show_fav_float = show_fine && !s_drw.ruler_open && !s_drw.peeking;
    set_obj_hidden(s_drw.btn_fav_float, !show_fav_float);
    set_obj_hidden(s_drw.btn_adjust, !show_fav_float);
    if (show_fav_float) {
        bool is_fav = zvp_lut_is_favorite(&rt->lut, cur_sel);
        zvp_ui_set_label_if_changed(s_drw.lbl_fav_txt,
                                    is_fav ? ZVP_TR("已藏", "Saved", "Đã lưu", "登録済", "บันทึกแล้ว", "Tersmpn")
                                           : ZVP_TR("收藏", "Fav", "Lưu", "お気に入り", "โปรด", "Fav"));
    }

    set_obj_hidden(s_drw.fine_dock, !show_fine || !s_drw.ruler_open);
    set_obj_hidden(s_drw.ruler_bar, !show_fine || !s_drw.ruler_open);

    if (show_fine) {
        update_ruler_visual(rt);
    }
}

void zvp_ui_overlay_lut_drawer_sync(zvp_ui_t *ui, zvp_runtime_t *rt, bool open)
{
    if (!ui || !rt || !s_drw.top_bar) return;

#if ZVP_FEAT_PHOTO_EDIT
    const bool edit = open && rt->input.photo_edit;
    zvp_ui_edit_sync(ui, rt, edit);
    if (!open && !rt->input.lut_drawer_open) {
        __atomic_store_n(&rt->input.photo_edit, false, __ATOMIC_RELEASE);
    }
#else
    const bool edit = false;
#endif
    const bool quick = open && !edit && zvp_ui_quick_active();
    zvp_ui_quick_sync(ui, rt, quick);
    if (!open && !rt->input.lut_drawer_open) {
        zvp_ui_quick_request(false); /* the next opening is the drawer unless asked again */
    }
    if (!open || quick || edit) {
        if (s_drw.drag_preview_pending) {
            (void)flush_drag_pending_preview(rt, zvp_monotonic_ms(), true);
        }
        s_drw.top_expanded = false;
        s_drw.ruler_open = false;
        s_drw.peeking = false;
        s_drw.drag_active = false;
        s_drw.drag_preview_pending = false;
        zvp_input_set_lut_ruler_active(&rt->input, false);
        set_obj_hidden(s_drw.backdrop, true);
        set_obj_hidden(s_drw.top_bar, true);
        set_obj_hidden(s_drw.left_panel, true);
        set_obj_hidden(s_drw.btn_fav_float, true);
        set_obj_hidden(s_drw.fine_dock, true);
        set_obj_hidden(s_drw.ruler_bar, true);
        set_obj_hidden(s_drw.btn_adjust, true);
        return;
    }

    bool show_fine = (!s_drw.sd_mode && rt->lut.active_sel > 0u && rt->lut.active_sel < rt->lut.num_slots);
    zvp_input_set_lut_ruler_active(&rt->input, show_fine && s_drw.ruler_open);

    set_obj_hidden(s_drw.backdrop, false);
    set_obj_hidden(s_drw.top_bar, s_drw.peeking);
    set_obj_hidden(s_drw.left_panel, s_drw.peeking);
    zvp_ui_overlay_lut_drawer_refresh(ui, rt);
}

static void focus_list_row_from_edge(zvp_ui_t *ui, zvp_runtime_t *rt,
                                     uint32_t row_idx, uint32_t vis,
                                     lv_obj_t *fallback_obj, const char *src)
{
    if (vis == 0u || row_idx >= vis || !s_drw.row_btns[row_idx]) {
        if (fallback_obj) {
            zvp_ui_set_focus_obj(ui, fallback_obj);
        }
        zvp_ui_sync_overlay(ui);
        return;
    }
    zvp_ui_set_focus_obj(ui, s_drw.row_btns[row_idx]);
    if (!s_drw.sd_mode) {
        uint32_t slot = s_drw.row_slots[row_idx];
        if (slot > 0u && slot != 0xFFu && slot < rt->lut.num_slots) {
            zvp_ui_lut_trigger_preview_slot(rt, slot, false, src);
            return;
        }
    }
    zvp_ui_sync_overlay(ui);
}

/* ---- drawer keys: top dial = group, wheel = film, Down = settings, Up = cancel,
 * Centre = keep. In the settings Left/Right = setting, wheel = value, Up or
 * Centre = back to the films. ---------------------------------------------- */

/* Another group, from anywhere. Lands on the film in use if it is in there, else
 * on the one last used there, else on the first. */
static void step_category(zvp_ui_t *ui, zvp_runtime_t *rt, int dir)
{
    if (!s_drw.sd_mode && s_drw.cat < ZVP_LUT_CAT_COUNT && find_row_for_slot(rt->lut.active_sel) >= 0) {
        s_drw.last_in_cat[s_drw.cat] = (uint8_t)rt->lut.active_sel;
    }
    const uint8_t cat = stop_step(&rt->lut, cur_stop(), dir);
    if (cat == ZVP_DRW_STOP_SD) {
        if (!s_drw.sd_mode) show_sd_soon(rt); /* else there are no films at all */
        return;
    }
    s_drw.top_expanded = false;
    set_list(cat);
    rebuild_visible_rows(&rt->lut);
    int row = find_row_for_slot(rt->lut.active_sel);
    if (row < 0) row = find_row_for_slot(s_drw.last_in_cat[cat]);
    if (row < 0) row = 0;
    const uint32_t slot = s_drw.row_slots[row];
    zvp_ui_set_focus_obj(ui, s_drw.row_btns[row]);
    if (slot != rt->lut.active_sel) {
        zvp_ui_lut_trigger_preview_slot(rt, slot, false, "drawer_dial_group");
    } else {
        rt->lut.browse_fav = cat == ZVP_LUT_CAT_FAV;
        zvp_ui_sync_overlay(ui);
    }
    if (s_drw.ruler_open) {
        zvp_ui_set_focus_obj(ui, s_drw.fine_btns[s_drw.fine_param]);
    }
}

/* The wheel in the list, from anywhere and round the ends: the films, then "Off".
 * In the list of sets it only moves the focus, and there is no "Off". */
static void step_row(zvp_ui_t *ui, zvp_runtime_t *rt, uint32_t vis, int dir)
{
    const bool sd = s_drw.sd_mode;
    const int films = (!sd && s_drw.row_slots[0] == 0xFFu) ? 0 : (int)vis;
    const int n = films + (sd ? 0 : 1);
    if (n == 0) return;
    int at = -1;
    for (int r = 0; r < films; r++) {
        if (ui->focused_obj == s_drw.row_btns[r]) at = r;
    }
    if (at < 0 && !sd) {
        if (ui->focused_obj == s_drw.btn_off) at = films;
        else if (ui->focused_obj != s_drw.btn_top_cat) at = find_row_for_slot(rt->lut.active_sel);
    }
    at = at < 0 ? (dir > 0 ? 0 : n - 1) : (at + dir + n) % n;
    s_drw.top_expanded = false;
    zvp_ui_set_focus_obj(ui, at < films ? s_drw.row_btns[at] : s_drw.btn_off);
    if (sd) {
        zvp_ui_sync_overlay(ui);
    } else {
        zvp_ui_lut_trigger_preview_slot(rt, at < films ? s_drw.row_slots[at] : 0u, false, "drawer_wheel");
    }
}

/* Left/Right walk through the open settings. "Reset" comes after the last one when
 * there is something to reset. */
static void step_setting(zvp_ui_t *ui, zvp_runtime_t *rt, int dir)
{
    if ((uint32_t)s_drw.fine_param >= ZVP_DRW_FINE_COUNT) s_drw.fine_param = ZVP_LUT_PARAM_STRENGTH;
    s_drw.top_expanded = false;
    const bool can_reset = zvp_lut_slot_is_modified(&rt->lut, rt->lut.active_sel);
    const int last = ZVP_DRW_FINE_COUNT - 1;
    int i = (int)s_drw.fine_param;
    if (ui->focused_obj == s_drw.btn_group_rst) {
        i = dir > 0 ? 0 : last;
    } else if (dir > 0 ? i == last : i == 0) {
        i = can_reset ? -1 : (dir > 0 ? 0 : last);
    } else {
        i += dir;
    }
    if (i >= 0) s_drw.fine_param = (zvp_lut_param_t)i;
    zvp_ui_set_focus_obj(ui, i >= 0 ? s_drw.fine_btns[i] : s_drw.btn_group_rst);
    zvp_ui_sync_overlay(ui);
}

/* The wheel is fast and every new value is worked out again for the picture, so it
 * goes through the same brake as dragging the scale. */
static void wheel_value(zvp_ui_t *ui, zvp_runtime_t *rt, int dir)
{
    if (ui->focused_obj == s_drw.btn_group_rst) return;
    int cur = 0, lo = 0, hi = 1, zero = 0;
    bool bipolar = false;
    if (zvp_lut_get_param_bounds(&rt->lut, s_drw.fine_param, &cur, &lo, &hi, &zero, &bipolar) != 0) return;
    int val = (s_drw.drag_preview_pending ? s_drw.drag_pending_val : cur) + dir;
    val = val < lo ? lo : (val > hi ? hi : val);
    s_drw.drag_preview_pending = true;
    s_drw.drag_pending_val = val;
    s_drw.drag_pending_param = s_drw.fine_param;
    s_drw.drag_pending_sel = rt->lut.active_sel;
    (void)flush_drag_pending_preview(rt, zvp_monotonic_ms(), false);
    zvp_ui_overlay_lut_drawer_refresh(ui, rt);
}

/* Up: back to the film from before, wherever it is now: removing a favourite of another
 * set moves the ones after it. Changed settings stay, they belong to each film. */
static void cancel_drawer(zvp_runtime_t *rt)
{
    uint32_t sel = s_drw.open_sel;
    if (sel > 0u && (sel >= rt->lut.num_slots || strcmp(rt->lut.look_ids[sel], s_drw.open_id) != 0)) {
        for (sel = rt->lut.num_slots - 1u; sel > 0u; sel--) {
            if (strcmp(rt->lut.look_ids[sel], s_drw.open_id) == 0) break;
        }
        if (sel == 0u) sel = rt->lut.active_sel; /* gone: keep the one in use */
    }
    if (sel != rt->lut.active_sel) {
        zvp_ui_lut_trigger_preview_slot(rt, sel, true, "drawer_cancel");
    }
    rt->lut.browse_fav = s_drw.open_fav && zvp_lut_is_favorite(&rt->lut, rt->lut.active_sel);
    close_drawer(rt, "drawer_cancel");
}

/* Opens on the setting used last. */
static void open_settings(zvp_ui_t *ui)
{
    if ((uint32_t)s_drw.fine_param >= ZVP_DRW_FINE_COUNT) s_drw.fine_param = ZVP_LUT_PARAM_STRENGTH;
    s_drw.top_expanded = false;
    s_drw.ruler_open = true;
    zvp_ui_set_focus_obj(ui, s_drw.fine_btns[s_drw.fine_param]);
    zvp_ui_sync_overlay(ui);
}

static void close_settings(zvp_ui_t *ui, zvp_runtime_t *rt)
{
    (void)zvp_lut_flush_pending_cfg(&rt->lut);
    rt->lut_cfg_dirty_ms = 0u;
    s_drw.ruler_open = false;
    const int row = find_row_for_slot(rt->lut.active_sel);
    zvp_ui_set_focus_obj(ui, row >= 0 ? s_drw.row_btns[row] : s_drw.btn_off);
    zvp_ui_sync_overlay(ui);
}

/* REC held while the drawer is open. */
void zvp_ui_lut_toggle_shown_favorite(zvp_runtime_t *rt)
{
    if (!rt || !rt->input.lut_drawer_open || !rt->ui.built) return;
    if (!zvp_ui_quick_active() && !s_drw.sd_mode) {
        toggle_cur_favorite(rt, rt->lut.active_sel, "rec_hold");
    }
}

bool zvp_ui_overlay_lut_drawer_on_key(zvp_ui_t *ui, zvp_runtime_t *rt, uint32_t act_mask)
{
    if (!ui || !rt || !rt->input.lut_drawer_open) {
        return false;
    }
#if ZVP_FEAT_PHOTO_EDIT
    if (rt->input.photo_edit) {
        return zvp_ui_edit_on_key(ui, rt, act_mask);
    }
#endif
    if (zvp_ui_quick_active()) {
        return zvp_ui_quick_on_key(ui, rt, act_mask);
    }
    if (s_drw.drag_preview_pending && (ZVP_ACT_IS_TOP_DIAL(act_mask) ||
                                       !(act_mask & (ZVP_ACT_DIAL_NEXT | ZVP_ACT_DIAL_PREV)))) {
        (void)flush_drag_pending_preview(rt, zvp_monotonic_ms(), true); /* before anything moves on */
    }
    lv_obj_t *cur = ui->focused_obj;
    rebuild_visible_rows(&rt->lut);
    uint32_t vis = s_drw.sd_mode ? sd_visible_rows() : s_drw.visible_count;
    bool show_fine = (!s_drw.sd_mode && rt->lut.active_sel > 0u && rt->lut.active_sel < rt->lut.num_slots);

    if (act_mask & (ZVP_ACT_DIAL_NEXT | ZVP_ACT_DIAL_PREV)) {
        const int dir = (act_mask & ZVP_ACT_DIAL_NEXT) ? 1 : -1;
        if (ZVP_ACT_IS_TOP_DIAL(act_mask)) {
            step_category(ui, rt, dir);
            return true;
        }
        if (show_fine && s_drw.ruler_open) {
            wheel_value(ui, rt, dir);
            return true;
        }
        if (!s_drw.sd_mode || !s_drw.top_expanded) {
            step_row(ui, rt, vis, dir);
            return true;
        }
    }
    if (show_fine && s_drw.ruler_open) {
        if (act_mask & (ZVP_ACT_NAV_LEFT | ZVP_ACT_NAV_RIGHT)) {
            step_setting(ui, rt, (act_mask & ZVP_ACT_NAV_RIGHT) ? 1 : -1);
            return true;
        }
        if (act_mask & ZVP_ACT_NAV_UP) {
            close_settings(ui, rt);
            return true;
        }
        if (act_mask & ZVP_ACT_NAV_DOWN) return true;
    } else if (act_mask & ZVP_ACT_NAV_UP) {
        cancel_drawer(rt);
        return true;
    } else if (!s_drw.top_expanded &&
               (act_mask & (ZVP_ACT_NAV_DOWN | ZVP_ACT_NAV_LEFT | ZVP_ACT_NAV_RIGHT))) {
        if ((act_mask & ZVP_ACT_NAV_DOWN) && show_fine) open_settings(ui);
        return true; /* Left/Right are only used in the settings */
    }
    /* A setting is open but a touch moved the focus. */
    if (show_fine && s_drw.ruler_open && !s_drw.top_expanded && cur != s_drw.btn_group_rst &&
        cur != s_drw.btn_off && cur != s_drw.btn_top_cat && cur != s_drw.btn_top_fav) {
        zvp_ui_set_focus_obj(ui, s_drw.fine_btns[s_drw.fine_param]);
        cur = ui->focused_obj;
    }

    /* 1. 顶部收起态：统一合并单键 btn_top_cat */
    if (!s_drw.top_expanded && (cur == s_drw.btn_top_cat || cur == s_drw.btn_top_fav)) {
        if (act_mask & ZVP_ACT_NAV_ENTER) {
            on_top_cat_clicked(NULL);
        }
        return true;
    }

    /* 1B. 顶部横向品牌抽屉展开态 */
    if (s_drw.top_expanded) {
        enum { k_exp_cnt = ZVP_DRW_BRAND_COUNT + 2 };
        lv_obj_t *exp_btns[k_exp_cnt];
        exp_btns[0] = s_drw.btn_top_fav;
        for (int i = 0; i < ZVP_DRW_BRAND_COUNT; i++) exp_btns[1 + i] = s_drw.btn_top_brands[i];
        exp_btns[ZVP_DRW_BRAND_COUNT + 1] = s_drw.btn_top_sd;
        for (int e = 0; e < k_exp_cnt; e++) {
            if (cur != exp_btns[e]) continue;
            if (act_mask & ZVP_ACT_NAV_LEFT) {
                if (e == 0) {
                    set_top_expanded(rt, false, s_drw.btn_top_cat);
                    zvp_ui_sync_overlay(ui);
                } else if (e == 1) {
                    s_drw.sd_mode = false;
                    s_drw.cat = ZVP_LUT_CAT_FAV;
                    zvp_ui_set_focus_obj(ui, exp_btns[0]);
                    zvp_ui_sync_overlay(ui);
                } else {
                    int prev = e - 1;
                    s_drw.sd_mode = false;
                    s_drw.cat = (uint8_t)prev;
                    s_drw.last_brand_cat = (uint8_t)prev;
                    zvp_ui_set_focus_obj(ui, exp_btns[prev]);
                    zvp_ui_sync_overlay(ui);
                }
            } else if (act_mask & (ZVP_ACT_NAV_RIGHT | ZVP_ACT_DIAL_NEXT)) {
                int next = (act_mask & ZVP_ACT_DIAL_NEXT) ? ((e + 1) % k_exp_cnt) : ((e + 1 < k_exp_cnt) ? (e + 1) : e);
                if (next == 0) { s_drw.sd_mode = false; s_drw.cat = ZVP_LUT_CAT_FAV; }
                else if (next <= ZVP_DRW_BRAND_COUNT) { s_drw.sd_mode = false; s_drw.cat = (uint8_t)next; s_drw.last_brand_cat = (uint8_t)next; }
                else { enter_sd_mode(rt, "key_exp_sd"); return true; }
                zvp_ui_set_focus_obj(ui, exp_btns[next]);
                zvp_ui_sync_overlay(ui);
            } else if (act_mask & ZVP_ACT_DIAL_PREV) {
                int prev = (e + k_exp_cnt - 1) % k_exp_cnt;
                if (prev == 0) { s_drw.sd_mode = false; s_drw.cat = ZVP_LUT_CAT_FAV; }
                else if (prev <= ZVP_DRW_BRAND_COUNT) { s_drw.sd_mode = false; s_drw.cat = (uint8_t)prev; s_drw.last_brand_cat = (uint8_t)prev; }
                else { enter_sd_mode(rt, "key_exp_sd_dial"); return true; }
                zvp_ui_set_focus_obj(ui, exp_btns[prev]);
                zvp_ui_sync_overlay(ui);
            } else if (act_mask & ZVP_ACT_NAV_ENTER) {
                if (e == 0) on_top_fav_clicked(NULL);
                else if (e <= ZVP_DRW_BRAND_COUNT) {
                    s_drw.sd_mode = false;
                    s_drw.cat = (uint8_t)e;
                    s_drw.last_brand_cat = (uint8_t)e;
                    set_top_expanded(rt, false, s_drw.btn_top_cat);
                    zvp_ui_sync_overlay(ui);
                } else {
                    enter_sd_mode(rt, "key_sd_enter");
                }
            } else if (act_mask & ZVP_ACT_NAV_DOWN) {
                set_top_expanded(rt, false, NULL);
                uint32_t cur_vis = s_drw.sd_mode ? sd_visible_rows() : s_drw.visible_count;
                focus_list_row_from_edge(ui, rt, 0u, cur_vis, s_drw.btn_off, "drawer_exp_down");
            }
            return true;
        }
    }

    /* 2. Centre on whatever has the focus */
    if (!(act_mask & ZVP_ACT_NAV_ENTER)) return true;
    for (uint32_t r = 0u; r < vis; r++) {
        if (cur != s_drw.row_btns[r]) continue;
        if (s_drw.sd_mode) {
            activate_sd_row(rt, r, "key_sd_row");
        } else if (s_drw.row_slots[r] != 0xFFu) {
            zvp_ui_lut_trigger_preview_slot(rt, s_drw.row_slots[r], true, "drawer_ok_sel");
            close_drawer(rt, "drawer_ok_sel");
        }
        return true;
    }
    if (cur == s_drw.btn_off) {
        on_off_clicked(NULL);
        close_drawer(rt, "drawer_ok_off");
        return true;
    }
    if (show_fine && s_drw.ruler_open) {
        if (cur == s_drw.btn_group_rst) on_group_reset_clicked(NULL);
        else close_settings(ui, rt);
        return true;
    }

    show_current(ui, rt);
    return true;
}

void zvp_ui_overlay_lut_drawer_tick(zvp_runtime_t *rt, uint64_t now_ms)
{
    zvp_ui_quick_usb_tick(rt);
#if ZVP_FEAT_PHOTO_EDIT
    if (rt && rt->input.lut_drawer_open && rt->input.photo_edit) {
        zvp_ui_edit_tick(rt, now_ms);
        return;
    }
#endif
    if (rt && rt->input.lut_drawer_open && zvp_ui_quick_active()) {
        zvp_ui_quick_tick(rt);
        return;
    }
    if (rt && rt->input.lut_drawer_open && s_drw.sd_mode && s_drw.sd_scan_at_ms != 0u &&
        now_ms >= s_drw.sd_scan_at_ms) {
        enter_sd_mode(rt, "dial_sd");
    }
    if (!rt || !rt->input.lut_drawer_open || !s_drw.drag_preview_pending) {
        return;
    }
    if (flush_drag_pending_preview(rt, now_ms, false) && !s_drw.drag_active) {
        zvp_ui_overlay_lut_drawer_refresh(&rt->ui, rt);
    }
}

void zvp_ui_overlay_lut_drawer_reset_state(void)
{
    s_drw.sd_scan_at_ms = 0u;
    s_drw.sd_mode = false;
    s_drw.top_expanded = false;
    s_drw.ruler_open = false;
    s_drw.peeking = false;
    s_drw.drag_active = false;
    s_drw.drag_preview_pending = false;
    s_drw.drag_last_commit_ms = 0u;
    s_drw.cache_top_expanded = -1;
    s_drw.ruler_cache_valid = false;
    s_drw.cat = ZVP_LUT_CAT_SONY;
    s_drw.last_brand_cat = ZVP_LUT_CAT_SONY;
    s_drw.fine_param = ZVP_LUT_PARAM_STRENGTH;
}
