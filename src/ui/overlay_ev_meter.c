#include "zvp_ui_internal.h"

#include <string.h>

/* Exposure meter. At the left edge a short line, the right exposure, and a dot for every
 * stop the photo will be off: above the line = too bright, below = too dark. A smaller last
 * dot is a part of a stop. The exact number is at the right end of the camera's
 * own bottom bar.
 * White with a dark outline: nothing depends on colour. No touch. */

enum {
    EVM_DOTS   = ZVP_EV_METER_RANGE / 3 + 1, /* 3 stops and a small one for "more" */
    EVM_BIG    = 10,
    EVM_SMALL  = 6,
    EVM_PITCH  = 15,
    EVM_LINE_W = 12,
    EVM_LINE_H = 2,
    EVM_W      = 16,
    EVM_MID    = EVM_DOTS * EVM_PITCH + 8,
    EVM_H      = 2 * EVM_MID,
    EVM_X      = 6,
    EVM_Y      = ZVP_SCREEN_HEIGHT / 2 - EVM_MID, /* middle of a 16:9 picture (y 60..420) */
    /* Measured on the camera: "ISO AUTO" ends at x 569, five digits would end near 583. */
    EVM_NUM_W  = 48,
    EVM_NUM_H  = 26,
    EVM_NUM_X  = ZVP_SCREEN_WIDTH - EVM_NUM_W - 2,
    EVM_NUM_Y  = 428 + (ZVP_SCREEN_HEIGHT - 428 - EVM_NUM_H) / 2,
    EVM_COPIES = 5,   /* four dark copies around the white one */
};

static const int8_t k_dx[EVM_COPIES] = { -1, 1, 0, 0, 0 };
static const int8_t k_dy[EVM_COPIES] = { 0, 0, -1, 1, 0 };

static struct {
    lv_obj_t *win;
    lv_obj_t *num_win;
    lv_obj_t *dot[EVM_DOTS];
    lv_obj_t *num[EVM_COPIES];
    bool      shown;
    int       thirds;
} s_evm;

static lv_obj_t *evm_window(lv_obj_t *scr, int32_t x, int32_t y, int32_t w, int32_t h)
{
    lv_obj_t *o = lv_obj_create(scr);
    lv_obj_remove_style_all(o);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    return o;
}

static lv_obj_t *evm_shape(int32_t w, int32_t h, int32_t mid_y)
{
    lv_obj_t *o = evm_window(s_evm.win, (EVM_W - w) / 2, mid_y - h / 2, w, h);
    lv_obj_set_style_bg_color(o, ZVP_COLOR_WHITE, 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_set_style_outline_color(o, ZVP_COLOR_BG_BLACK, 0);
    lv_obj_set_style_outline_width(o, 1, 0);
    lv_obj_set_style_outline_opa(o, LV_OPA_70, 0);
    return o;
}

static void evm_draw(int thirds)
{
    s_evm.thirds = thirds;
    const int n = LV_MIN(LV_ABS(thirds), ZVP_EV_METER_RANGE + 1);
    for (int i = 0; i < EVM_DOTS; ++i) {
        const int left = n - i * 3; /* thirds that this dot has to show */
        if (left <= 0) {
            lv_obj_add_flag(s_evm.dot[i], LV_OBJ_FLAG_HIDDEN);
            continue;
        }
        const int32_t d = left >= 3 ? EVM_BIG : EVM_SMALL;
        const int32_t y = EVM_MID + (thirds > 0 ? -1 : 1) * (i + 1) * EVM_PITCH;
        lv_obj_set_size(s_evm.dot[i], d, d);
        lv_obj_set_pos(s_evm.dot[i], (EVM_W - d) / 2, y - d / 2);
        lv_obj_clear_flag(s_evm.dot[i], LV_OBJ_FLAG_HIDDEN);
    }
    char num[16];
    zvp_ev_meter_format(thirds, num, sizeof(num));
    for (int i = 0; i < EVM_COPIES; ++i) {
        lv_label_set_text(s_evm.num[i], num);
        lv_obj_align(s_evm.num[i], LV_ALIGN_RIGHT_MID, -2 + k_dx[i], k_dy[i]);
    }
}

void zvp_ui_overlay_ev_meter_build(zvp_ui_t *ui, lv_obj_t *scr)
{
    (void)ui;
    memset(&s_evm, 0, sizeof(s_evm));
    s_evm.win = evm_window(scr, EVM_X, EVM_Y, EVM_W, EVM_H);
    s_evm.num_win = evm_window(scr, EVM_NUM_X, EVM_NUM_Y, EVM_NUM_W, EVM_NUM_H);
    lv_obj_add_flag(s_evm.win, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(s_evm.num_win, LV_OBJ_FLAG_HIDDEN);
    (void)evm_shape(EVM_LINE_W, EVM_LINE_H, EVM_MID);
    for (int i = 0; i < EVM_DOTS; ++i) {
        s_evm.dot[i] = evm_shape(EVM_BIG, EVM_BIG, EVM_MID);
        lv_obj_set_style_radius(s_evm.dot[i], LV_RADIUS_CIRCLE, 0);
    }
    for (int i = 0; i < EVM_COPIES; ++i) {
        s_evm.num[i] = zvp_ui_make_label(s_evm.num_win, "", &zvp_font_zh18,
                                         i == EVM_COPIES - 1 ? ZVP_COLOR_WHITE : ZVP_COLOR_BG_BLACK);
    }
    evm_draw(0);
}

void zvp_ui_overlay_ev_meter_sync(zvp_ui_t *ui, bool show, const zvp_runtime_t *rt)
{
    (void)ui;
    if (!s_evm.win) {
        return;
    }
    if (show != s_evm.shown) {
        s_evm.shown = show;
        zvp_ui_set_hidden_if_changed(s_evm.win, !show);
        zvp_ui_set_hidden_if_changed(s_evm.num_win, !show);
        zvp_ui_overlay_status_mark_dirty();
    }
    if (show && rt && rt->ev_meter.thirds != s_evm.thirds) {
        evm_draw(rt->ev_meter.thirds);
        zvp_ui_overlay_status_mark_dirty();
    }
}
