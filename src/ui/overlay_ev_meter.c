#include "zvp_ui_internal.h"

#include <stdio.h>
#include <string.h>

/* Exposure meter: a scale of -3..+3 stops above the camera's bottom bar. Everything is
 * told by position, number and words, nothing by colour alone. It takes no touch. */

enum {
    EVM_W      = 372,
    EVM_H      = 66,
    EVM_X      = (ZVP_SCREEN_WIDTH - EVM_W) / 2,
    EVM_Y      = 332,
    EVM_MID    = EVM_W / 2,
    EVM_STEP   = 18,  /* px per third of a stop */
    EVM_SCALE  = 44,  /* y of the scale's foot */
    EVM_MARK_W = 8,
};

static struct {
    lv_obj_t *win;
    lv_obj_t *txt;
    lv_obj_t *why;
    lv_obj_t *mark;
    lv_obj_t *fill; /* from 0 to the marker */
    bool      shown;
    int       thirds;
    char      last[96];
} s_evm;

static lv_obj_t *evm_bar(lv_obj_t *p, int32_t x, int32_t y, int32_t w, int32_t h)
{
    lv_obj_t *o = lv_obj_create(p);
    lv_obj_remove_style_all(o);
    lv_obj_set_style_bg_color(o, ZVP_COLOR_WHITE, 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    return o;
}

void zvp_ui_overlay_ev_meter_build(zvp_ui_t *ui, lv_obj_t *scr)
{
    (void)ui;
    memset(&s_evm, 0, sizeof(s_evm));
    lv_obj_t *w = lv_obj_create(scr);
    lv_obj_remove_style_all(w);
    lv_obj_set_style_bg_color(w, ZVP_COLOR_BG_BLACK, 0);
    lv_obj_set_style_bg_opa(w, LV_OPA_60, 0);
    lv_obj_set_pos(w, EVM_X, EVM_Y);
    lv_obj_set_size(w, EVM_W, EVM_H);
    lv_obj_clear_flag(w, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(w, LV_OBJ_FLAG_HIDDEN);
    s_evm.win = w;

    s_evm.txt = zvp_ui_make_label(w, "", &zvp_font_zh20, ZVP_COLOR_WHITE);
    lv_obj_set_pos(s_evm.txt, 10, 3);
    s_evm.why = zvp_ui_make_label(w, "", &zvp_font_zh18, ZVP_COLOR_WHITE);
    lv_obj_align(s_evm.why, LV_ALIGN_TOP_RIGHT, -10, 4);

    for (int i = -ZVP_EV_METER_RANGE; i <= ZVP_EV_METER_RANGE; ++i) {
        const int32_t h = i == 0 ? 14 : (i % 3 == 0 ? 10 : 4);
        const int32_t tw = i % 3 == 0 ? 2 : 1;
        (void)evm_bar(w, EVM_MID + i * EVM_STEP - tw / 2, EVM_SCALE - h, tw, h);
    }
    s_evm.mark = evm_bar(w, EVM_MID - EVM_MARK_W / 2, EVM_SCALE + 3, EVM_MARK_W, 14);
    s_evm.fill = evm_bar(w, EVM_MID, EVM_SCALE + 7, 1, 6);
    s_evm.thirds = 0;
}

static const char *evm_why_text(const zvp_runtime_t *rt, char *buf, size_t cap)
{
    switch (rt->ev_meter.why) {
    case ZVP_EV_WHY_HELD:
        snprintf(buf, cap, ZVP_TR("ISO 上限 · 保持 %u/%u", "ISO MAX · %u/%u HELD", "ISO MAX · %u/%u",
                                  "ISO MAX · %u/%u", "ISO MAX · %u/%u", "ISO MAX · %u/%u"),
                 (unsigned)rt->safety.eff_still_numer, (unsigned)rt->safety.eff_still_denom);
        return buf;
    case ZVP_EV_WHY_DARK:   return ZVP_TR("过暗", "TOO DARK", "TỐI", "暗", "มืด", "GELAP");
    case ZVP_EV_WHY_BRIGHT: return ZVP_TR("过亮", "TOO BRIGHT", "SÁNG", "明", "สว่าง", "TERANG");
    case ZVP_EV_WHY_UNDER:  return ZVP_TR("过暗", "UNDER", "TỐI", "暗", "มืด", "GELAP");
    case ZVP_EV_WHY_OVER:   return ZVP_TR("过亮", "OVER", "SÁNG", "明", "สว่าง", "TERANG");
    default:                return "OK";
    }
}

void zvp_ui_overlay_ev_meter_sync(zvp_ui_t *ui, bool show, const zvp_runtime_t *rt)
{
    (void)ui;
    if (!s_evm.win) {
        return;
    }
    if (show != s_evm.shown) {
        s_evm.shown = show;
        if (show) lv_obj_clear_flag(s_evm.win, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(s_evm.win, LV_OBJ_FLAG_HIDDEN);
        zvp_ui_overlay_status_mark_dirty();
    }
    if (!show || !rt) {
        return;
    }
    char num[16], why[48], both[96];
    zvp_ev_meter_format(rt->ev_meter.thirds, num, sizeof(num));
    const char *w = evm_why_text(rt, why, sizeof(why));
    snprintf(both, sizeof(both), "%s EV|%s", num, w);
    if (strcmp(both, s_evm.last) == 0) {
        return;
    }
    snprintf(s_evm.last, sizeof(s_evm.last), "%s", both);
    lv_label_set_text(s_evm.why, w);
    lv_obj_align(s_evm.why, LV_ALIGN_TOP_RIGHT, -10, 4);
    *strchr(both, '|') = '\0';
    lv_label_set_text(s_evm.txt, both);
    /* Beyond the end of the scale the marker stands just outside it; the number goes on. */
    const int t = LV_CLAMP(-ZVP_EV_METER_RANGE - 1, rt->ev_meter.thirds, ZVP_EV_METER_RANGE + 1);
    if (t != s_evm.thirds) {
        s_evm.thirds = t;
        lv_obj_set_x(s_evm.mark, EVM_MID + t * EVM_STEP - EVM_MARK_W / 2);
        lv_obj_set_pos(s_evm.fill, EVM_MID + (t < 0 ? t * EVM_STEP : 0), EVM_SCALE + 7);
        lv_obj_set_width(s_evm.fill, LV_MAX(LV_ABS(t) * EVM_STEP, 1));
    }
    zvp_ui_overlay_status_mark_dirty();
}
