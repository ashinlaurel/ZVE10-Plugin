#include "zvp_ui_internal.h"

#include <stdio.h>
#include <string.h>

/* ============================================================================
 * Quick panel: the switches used most, one screen, one press each. It is a view
 * of the filter drawer: the drawer is open, so keys, touch, power off and Menu
 * behave as they do there.
 *
 * Every tile with a value follows one rule: Centre switches between "off" and
 * the value used last, the wheel (or a swipe on the tile) picks another value.
 * ========================================================================== */

enum {
    QUICK_COLS     = 3,
    QUICK_X        = 12,
    QUICK_Y        = 14,
    QUICK_TILE_W   = 200,
    QUICK_TILE_H   = 84,
    QUICK_PITCH_X  = 208,
    QUICK_PITCH_Y  = 92,
    QUICK_FOOT_Y   = 384,
    QUICK_REST_MS  = 150,  /* the wheel has stopped: apply the value */
    QUICK_LIVE_MS  = 250,
    QUICK_MSG_MS   = 2500,
    QUICK_TAP_PX   = 16,
    QUICK_SWIPE_PX = 40,
    QUICK_QR       = 176,
};

typedef enum quick_item {
    QUICK_SHARE = 0,
    QUICK_BRIGHT,
    QUICK_FILTER,
    QUICK_SHUTTER,
    QUICK_WB_LOCK,
    QUICK_ASSIST,
    QUICK_FRAME,
    QUICK_DEXP,
    QUICK_METER,
    QUICK_USB,
    QUICK_MENU, /* the rest of the last row */
    QUICK_ITEM_COUNT
} quick_item_t;

typedef struct quick_ui {
    lv_obj_t *panel;
    lv_obj_t *tiles[QUICK_ITEM_COUNT];
    lv_obj_t *names[QUICK_ITEM_COUNT];
    lv_obj_t *vals[QUICK_ITEM_COUNT];
    lv_obj_t *lbl_hint;
    lv_obj_t *lbl_exit;

    lv_obj_t *share;     /* second screen: state and codes to scan */
    lv_obj_t *share_txt;
    lv_obj_t *share_btn;
    lv_obj_t *share_btn_lbl;
    lv_obj_t *share_dark; /* "screen off" button, while sharing runs */
    lv_obj_t *codes;     /* only while sharing runs */

    uint8_t    cursor;
    uint8_t    last[QUICK_ITEM_COUNT]; /* value Centre goes back to */
    bool       wanted;  /* the drawer opens, or is open, as this view */
    bool       opened;
    bool       in_share;
    bool       pend;    /* value picked with the wheel, not applied yet */
    uint8_t    pend_item;
    uint8_t    pend_val;
    uint64_t   pend_ms;
    uint64_t   live_ms;
    uint64_t   msg_until_ms;
    uint8_t    usb;         /* zvp_usb_mode_t, read when the panel opens and after a change */
    bool       usb_stream;  /* "Stream" is picked, Centre starts it */
    bool       usb_start;   /* start it when the panel is gone */
    char       msg[96];
    lv_point_t press;
} quick_ui_t;

static quick_ui_t s_quick;

bool zvp_ui_quick_active(void)
{
    return s_quick.wanted;
}

void zvp_ui_quick_request(bool on)
{
    s_quick.wanted = on;
}

bool zvp_ui_quick_share_open(void)
{
    return s_quick.opened && s_quick.in_share;
}

/* ---- the switches ------------------------------------------------------------ */

static bool quick_available(uint32_t item)
{
    switch (item) {
    case QUICK_SHARE:   return ZVP_FEAT_FILE_SHARE != 0;
    case QUICK_BRIGHT:
    case QUICK_ASSIST:  return ZVP_FEAT_COLOR_CAL != 0;
    case QUICK_METER:
    case QUICK_SHUTTER: return ZVP_FEAT_SAFETY_SHUTTER != 0;
    case QUICK_WB_LOCK: return ZVP_FEAT_REC_LOCK != 0;
    case QUICK_FRAME:   return ZVP_FEAT_ASPECT != 0;
    case QUICK_DEXP:    return ZVP_FEAT_DOUBLE_EXP != 0;
    case QUICK_USB:     return ZVP_FEAT_ZOOM_LEVER != 0; /* shares its way into the camera menu */
    default:            return item < QUICK_ITEM_COUNT;
    }
}

static const char *quick_name(uint32_t item)
{
    switch (item) {
    case QUICK_SHARE:   return ZVP_TR("文件共享", "File share", "Chia sẻ tệp", "ファイル共有", "แชร์ไฟล์", "Berbagi file");
    case QUICK_BRIGHT:  return ZVP_TR("屏幕亮度", "Screen", "Màn hình", "画面", "หน้าจอ", "Layar");
    case QUICK_FILTER:  return ZVP_TR("滤镜", "Filter", "Bộ lọc", "フィルタ", "ฟิลเตอร์", "Filter");
    case QUICK_SHUTTER: return ZVP_TR("安全快门", "Min shutter", "Màn trập", "シャッター", "ชัตเตอร์", "Shutter min");
    case QUICK_WB_LOCK: return ZVP_TR("AWB 锁定", "Lock WB", "Khóa AWB", "AWBロック", "ล็อค AWB", "Kunci AWB");
    case QUICK_ASSIST:  return ZVP_TR("监看还原", "View assist", "Xem log", "Log", "Log", "Bantu lihat");
    case QUICK_FRAME:   return ZVP_TR("构图", "Frame lines", "Khung hình", "フレーム", "เฟรม", "Garis bingkai");
    case QUICK_DEXP:    return ZVP_TR("双重曝光", "Double exp.", "Phơi sáng kép", "多重露光", "ซ้อนภาพ", "Eksposur ganda");
    case QUICK_METER:   return ZVP_TR("曝光表", "Exp. meter", "Đo sáng", "露出", "Exp. meter", "Meter");
    case QUICK_USB:     return "USB";
    default:            return ZVP_TR("菜单", "Full menu", "Menu", "メニュー", "เมนู", "Menu lengkap");
    }
}

static const char *txt_off(void)
{
    return ZVP_TR("关闭", "Off", "Tắt", "切", "ปิด", "Off");
}

static const char *txt_on(void)
{
    return ZVP_TR("开启", "On", "Bật", "入", "เปิด", "On");
}

#if ZVP_FEAT_COLOR_CAL
/* The three levels worth a button. Any other one, set elsewhere, is shown as it is. */
static const uint8_t k_bright[] = { ZVP_CAL_BRIGHT_0, ZVP_CAL_BRIGHT_P2, ZVP_CAL_BRIGHT_SUNNY };
#define QUICK_BRIGHT_N ((uint32_t)sizeof(k_bright))
#endif

/* How many values the wheel walks through; 0 = Centre only. */
static uint32_t quick_count(uint32_t item)
{
    switch (item) {
#if ZVP_FEAT_COLOR_CAL
    case QUICK_BRIGHT:  return QUICK_BRIGHT_N;
    case QUICK_ASSIST:  return (uint32_t)ZVP_CAL_MON_COUNT + 1u; /* the last one is false colour */
#endif
#if ZVP_FEAT_SAFETY_SHUTTER
    case QUICK_SHUTTER: return ZVP_SAFETY_PRESET_COUNT;
    case QUICK_METER:   return ZVP_EV_METER_MODE_COUNT;
#endif
#if ZVP_FEAT_ASPECT
    case QUICK_FRAME: {
        size_t n = 0u;
        (void)zvp_aspect_get_presets(&n);
        return (uint32_t)n + 1u;
    }
#endif
    case QUICK_USB:     return ZVP_USB_MODE_COUNT;
    case QUICK_FILTER:
    case QUICK_WB_LOCK: return 2u;
    default:            return 0u;
    }
}

/* The value that counts as "off". */
static uint32_t quick_neutral(uint32_t item)
{
    (void)item;
    return 0u;
}

static uint32_t quick_get(const zvp_runtime_t *rt, uint32_t item)
{
    switch (item) {
#if ZVP_FEAT_COLOR_CAL
    case QUICK_BRIGHT: {
        uint32_t i = 0u;
        while (i < QUICK_BRIGHT_N && k_bright[i] != rt->color_cal.active_bright) ++i;
        return i;
    }
    case QUICK_ASSIST:  return rt->color_cal.false_color ? (uint32_t)ZVP_CAL_MON_COUNT : rt->color_cal.monitor_lut;
#endif
#if ZVP_FEAT_SAFETY_SHUTTER
    case QUICK_SHUTTER: return (uint32_t)rt->safety.preset;
    case QUICK_METER:   return (uint32_t)rt->ev_meter.mode;
#endif
#if ZVP_FEAT_ASPECT
    case QUICK_FRAME:   return rt->aspect.enabled ? rt->aspect.preset_idx + 1u : 0u;
#endif
#if ZVP_FEAT_REC_LOCK
    case QUICK_WB_LOCK: return zvp_rec_lock_is_awb_locked(&rt->rec_lock) ? 1u : 0u;
#endif
    case QUICK_USB:     return s_quick.usb_stream ? (uint32_t)ZVP_USB_STREAM : s_quick.usb;
    case QUICK_FILTER:  return rt->lut.active_sel > 0u ? 1u : 0u;
    default:            return 0u;
    }
}

static uint32_t quick_shown(const zvp_runtime_t *rt, uint32_t item)
{
    return (s_quick.pend && s_quick.pend_item == item) ? s_quick.pend_val : quick_get(rt, item);
}

static void quick_say(const char *msg)
{
    snprintf(s_quick.msg, sizeof(s_quick.msg), "%s", msg ? msg : "");
    s_quick.msg_until_ms = zvp_monotonic_ms() + QUICK_MSG_MS;
}

static const char *txt_failed(void)
{
    return ZVP_TR("失败", "The camera did not accept that", "Lỗi", "失敗", "ผิดพลาด", "Kamera menolak");
}

static void quick_set(zvp_runtime_t *rt, uint32_t item, uint32_t v)
{
    if (v >= quick_count(item) || v == quick_get(rt, item)) return;
    const uint64_t now = zvp_monotonic_ms();
    int rc = 0;
    (void)now;
    switch (item) {
#if ZVP_FEAT_COLOR_CAL
    case QUICK_BRIGHT:
        rc = zvp_color_cal_select_bright(&rt->color_cal, k_bright[v], true, true, now);
        break;
    case QUICK_ASSIST:
        if (v == (uint32_t)ZVP_CAL_MON_COUNT) {
            rc = zvp_color_cal_set_false_color(&rt->color_cal, true, true, now);
        } else {
            if (rt->color_cal.false_color) {
                (void)zvp_color_cal_set_false_color(&rt->color_cal, false, false, now);
            }
            rc = zvp_color_cal_set_monitor_lut(&rt->color_cal, (uint8_t)v, true, now);
        }
        break;
#endif
#if ZVP_FEAT_SAFETY_SHUTTER
    case QUICK_METER:
        rc = zvp_runtime_set_ev_meter((zvp_ev_meter_mode_t)v);
        zvp_runtime_save_prefs();
        break;
    case QUICK_SHUTTER:
        rt->safety.preset = (zvp_safety_preset_t)v;
        rc = zvp_safety_apply(&rt->safety);
        zvp_runtime_save_prefs();
        break;
#endif
#if ZVP_FEAT_ASPECT
    case QUICK_FRAME:
        if (v > 0u) zvp_aspect_select_preset(&rt->aspect, (uint8_t)(v - 1u));
        zvp_aspect_set_enabled(&rt->aspect, v > 0u);
        zvp_aspect_recompute(&rt->aspect, zvp_input_is_ui_rotated_180(&rt->input));
        zvp_runtime_save_prefs();
        break;
#endif
#if ZVP_FEAT_REC_LOCK
    case QUICK_WB_LOCK:
        rc = zvp_rec_lock_toggle_manual_awb(&rt->rec_lock, now);
        if (rc < 0) {
            quick_say(ZVP_TR("AWB 锁定失败", "White balance must be on Auto", "Cần AWB", "AWBのみ", "AWB เท่านั้น", "WB harus Auto"));
            rc = 0;
        }
        break;
#endif
#if ZVP_FEAT_ZOOM_LEVER
    case QUICK_USB:
        s_quick.usb_stream = v == (uint32_t)ZVP_USB_STREAM; /* only picked; Centre starts it */
        if (s_quick.usb_stream || v == s_quick.usb) return;
        rc = zvp_bridge_usb_mode_set((zvp_usb_mode_t)v);
        s_quick.usb = (uint8_t)zvp_bridge_usb_mode_read();
        if (rc == 0) {
            quick_say(v == (uint32_t)ZVP_USB_FILES
                      ? ZVP_TR("重新插拔 USB 线", "Opens the card on a computer. Replug the cable", "Files", "Files", "Files", "Files")
                      : ZVP_TR("重新插拔 USB 线", "Power only, keeps shooting. Replug the cable", "Charge", "Charge", "Charge", "Charge"));
        }
        break;
#endif
    case QUICK_FILTER: {
        uint32_t sel = 0u;
        if (v > 0u) {
            sel = rt->lut_last_nonzero_sel;
            if (sel == 0u || sel >= rt->lut.num_slots) sel = rt->lut.num_slots > 1u ? 1u : 0u;
        } else {
            rt->lut_last_nonzero_sel = rt->lut.active_sel;
        }
        const bool fav = rt->lut.browse_fav; /* the drawer's list has nothing to do with this */
        zvp_ui_lut_trigger_preview_slot(rt, sel, true, "quick");
        rt->lut.browse_fav = fav;
        break;
    }
    default:
        return;
    }
    if (rc < 0) quick_say(txt_failed());
    zvp_logf("[quick] item=%u -> %u rc=%d", (unsigned)item, (unsigned)v, rc);
    if (quick_get(rt, item) != quick_neutral(item)) s_quick.last[item] = (uint8_t)quick_get(rt, item);
}

static void quick_commit(zvp_runtime_t *rt)
{
    if (!s_quick.pend) return;
    s_quick.pend = false;
    quick_set(rt, s_quick.pend_item, s_quick.pend_val);
}

static void quick_value_text(const zvp_runtime_t *rt, uint32_t item, uint32_t v, char *out, size_t cap)
{
    const char *t = v > 0u ? txt_on() : txt_off();
    switch (item) {
#if ZVP_FEAT_FILE_SHARE
    case QUICK_SHARE: {
        const zvp_share_ctx_t *sh = &rt->share;
        t = sh->busy ? ZVP_TR("处理中", "Wait...", "Đang xử lý", "処理中", "กำลังทำงาน", "Tunggu...")
            : sh->state == ZVP_SHARE_READY ? txt_on() : txt_off();
        break;
    }
#endif
#if ZVP_FEAT_COLOR_CAL
    case QUICK_BRIGHT:
        t = zvp_cal_bright_label(v < QUICK_BRIGHT_N ? k_bright[v] : rt->color_cal.active_bright, true);
        break;
    case QUICK_ASSIST:
        if (v == (uint32_t)ZVP_CAL_MON_COUNT) {
            t = ZVP_TR("伪色", "False color", "Màu giả", "偽色", "สีหลอก", "False color");
        } else if (v > 0u) {
            t = zvp_cal_monitor_label((uint8_t)v, false);
        }
        break;
#endif
#if ZVP_FEAT_SAFETY_SHUTTER
    case QUICK_METER:
        t = zvp_ui_ev_meter_mode_label((zvp_ev_meter_mode_t)v);
        break;
    case QUICK_SHUTTER: {
        if (v == (uint32_t)ZVP_SAFETY_PRESET_STEADY || v == (uint32_t)ZVP_SAFETY_PRESET_ACTION) {
            const zvp_safety_speed_item_t *sp = zvp_safety_speed_at(
                v == (uint32_t)ZVP_SAFETY_PRESET_STEADY ? rt->safety.steady_speed_idx : rt->safety.action_speed_idx);
            if (sp) t = sp->label;
        } else if (v > 0u) {
            t = ZVP_TR("焦距联动", "By lens", "Theo tiêu cự", "焦点連動", "ตามทางยาว", "Oto lensa");
        }
        break;
    }
#endif
#if ZVP_FEAT_ASPECT
    case QUICK_FRAME:
        if (v > 0u) {
            size_t n = 0u;
            const zvp_aspect_preset_t *p = zvp_aspect_get_presets(&n);
            if (p && v <= n) t = p[v - 1u].label;
        }
        break;
#endif
#if ZVP_FEAT_DOUBLE_EXP
    case QUICK_DEXP:
        t = zvp_dexp_is_active(&rt->dexp) ? txt_on() : txt_off();
        break;
#endif
    case QUICK_FILTER:
        if (rt->lut.active_sel > 0u && rt->lut.active_sel < rt->lut.num_slots && v > 0u) {
            zvp_lut_full_display_name(rt->lut.look_ids[rt->lut.active_sel],
                                      rt->lut.look_names[rt->lut.active_sel], out, cap);
            return;
        }
        break;
    case QUICK_USB:
        switch (v) {
        case ZVP_USB_FILES:  t = ZVP_TR("存储", "Files", "Files", "Files", "Files", "Files"); break;
        case ZVP_USB_CHARGE: t = ZVP_TR("充电", "Charge", "Charge", "Charge", "Charge", "Charge"); break;
        case ZVP_USB_STREAM: t = ZVP_TR("直播", "Stream >", "Stream >", "Stream >", "Stream >", "Stream >"); break;
        case ZVP_USB_AUTO:   t = "Auto"; break;
        case ZVP_USB_MTP:    t = "MTP"; break;
        case ZVP_USB_REMOTE: t = "PC Remote"; break;
        default:             t = "-"; break;
        }
        break;
    case QUICK_MENU:
        t = "C1";
        break;
    default:
        break;
    }
    snprintf(out, cap, "%s", t);
}

static bool quick_is_on(const zvp_runtime_t *rt, uint32_t item, uint32_t v)
{
#if ZVP_FEAT_FILE_SHARE
    if (item == QUICK_SHARE) return rt->share.state == ZVP_SHARE_READY;
#endif
#if ZVP_FEAT_DOUBLE_EXP
    if (item == QUICK_DEXP) return zvp_dexp_is_active(&rt->dexp);
#endif
    if (item == QUICK_USB) return v == (uint32_t)ZVP_USB_CHARGE || v == (uint32_t)ZVP_USB_STREAM;
    (void)rt;
    return quick_count(item) > 0u && v != quick_neutral(item);
}

/* ---- file sharing screen ------------------------------------------------------ */

#if ZVP_FEAT_FILE_SHARE
static void quick_code(lv_obj_t *parent, int32_t x, const char *data, const char *title, const char *text)
{
    lv_obj_t *l = zvp_ui_make_label(parent, title, &zvp_font_zh20, ZVP_COLOR_WHITE);
    lv_obj_set_pos(l, x, 0);
    lv_obj_t *q = lv_qrcode_create(parent);
    lv_qrcode_set_size(q, QUICK_QR);
    lv_qrcode_set_dark_color(q, lv_color_hex(0x000000));
    lv_qrcode_set_light_color(q, lv_color_hex(0xFFFFFF));
    lv_obj_set_style_border_color(q, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_border_width(q, 8, 0);
    lv_obj_set_pos(q, x, 32);
    (void)lv_qrcode_update(q, data, (uint32_t)strlen(data));
    l = zvp_ui_make_label(parent, text, &zvp_font_zh18, ZVP_COLOR_TEXT_SUB_B1);
    lv_obj_set_pos(l, x, 32 + QUICK_QR + 24);
    lv_obj_set_width(l, 290);
}

static void quick_codes_show(const zvp_share_ctx_t *sh, bool on)
{
    if (!on && s_quick.codes) {
        lv_obj_delete(s_quick.codes);
        s_quick.codes = NULL;
    }
    if (!on || s_quick.codes) return;
    lv_obj_t *c = lv_obj_create(s_quick.share);
    lv_obj_remove_style_all(c);
    lv_obj_set_pos(c, 24, 56);
    lv_obj_set_size(c, 600, 300);
    lv_obj_clear_flag(c, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    s_quick.codes = c;

    char data[256], text[160];
    int32_t x = 0;
    if (sh->cfg.wifi_mode == ZVP_SHARE_WIFI_AP) {
        zvp_share_format_wifi_qr(sh, data, sizeof(data));
        const char *pass = strlen(sh->cfg.ap_pass) >= 8u ? sh->cfg.ap_pass : "12345678";
        snprintf(text, sizeof(text), "%s\n%s",
                 sh->active_ssid[0] ? sh->active_ssid : sh->cfg.ap_ssid, pass);
        quick_code(c, x, data, ZVP_TR("1. Wi-Fi", "1. Join the Wi-Fi", "1. Wi-Fi", "1. Wi-Fi", "1. Wi-Fi", "1. Wi-Fi"), text);
        x = 306;
    }
    zvp_share_format_url_qr(sh, data, sizeof(data));
    quick_code(c, x, data, x > 0 ? ZVP_TR("2. 打开", "2. Open the page", "2. Mở", "2. 開く", "2. เปิด", "2. Buka")
                                 : ZVP_TR("打开", "Open the page", "Mở", "開く", "เปิด", "Buka"), data);
}

static void quick_share_refresh(zvp_ui_t *ui, const zvp_runtime_t *rt)
{
    const zvp_share_ctx_t *sh = &rt->share;
    const bool ready = sh->state == ZVP_SHARE_READY && !sh->busy;
    const char *state = sh->status_text;
    if (sh->cfg.wifi_mode == ZVP_SHARE_WIFI_STA && !sh->cfg.sta_ssid[0] && !ready) {
        state = ZVP_TR("未设置 Wi-Fi", "No Wi-Fi chosen: Full menu > File share", "Wi-Fi: chưa cài", "Wi-Fi: 未設定", "Wi-Fi: -", "Wi-Fi belum dipilih");
    }
    zvp_ui_set_label_if_changed(s_quick.share_txt, state);
    zvp_ui_set_label_if_changed(s_quick.share_btn_lbl,
                                sh->busy ? ZVP_TR("处理中", "Wait...", "Đang xử lý", "処理中", "กำลังทำงาน", "Tunggu...")
                                : ready  ? ZVP_TR("关闭", "Stop sharing", "Tắt", "停止", "ปิด", "Henti")
                                         : ZVP_TR("开启", "Start again", "Bật", "開始", "เปิด", "Mulai lagi"));
    quick_codes_show(sh, ready);
    zvp_ui_set_hidden_if_changed(s_quick.share_dark, !ready);
    zvp_ui_set_focus_obj(ui, s_quick.share_btn);
}

static void quick_share_open(zvp_runtime_t *rt)
{
    s_quick.in_share = true;
    if (rt->share.state != ZVP_SHARE_READY && !rt->share.busy) {
        (void)zvp_share_set_enabled(&rt->share, true); /* says itself what went wrong */
    }
}

/* The big button. */
static void quick_share_press(zvp_runtime_t *rt)
{
    if (rt->share.busy) return;
    const bool stop = rt->share.state == ZVP_SHARE_READY;
    (void)zvp_share_set_enabled(&rt->share, !stop);
    if (stop) s_quick.in_share = false;
}
#endif

/* ---- actions ------------------------------------------------------------------ */

static void quick_press(zvp_runtime_t *rt, const char *src)
{
    quick_commit(rt);
#if ZVP_FEAT_FILE_SHARE
    if (s_quick.in_share) {
        quick_share_press(rt);
        zvp_ui_quick_refresh(&rt->ui, rt);
        return;
    }
#endif
    const uint32_t item = s_quick.cursor;
    zvp_logf("[quick] press item=%u src=%s", (unsigned)item, src);
    switch (item) {
#if ZVP_FEAT_FILE_SHARE
    case QUICK_SHARE:
        quick_share_open(rt);
        break;
#endif
#if ZVP_FEAT_DOUBLE_EXP
    case QUICK_DEXP:
        if (zvp_dexp_is_active(&rt->dexp)) {
            (void)zvp_dexp_cancel(&rt->dexp, ZVP_DEXP_ERR_CANCELED);
        } else if (zvp_dexp_arm(&rt->dexp, zvp_monotonic_ms()) == 0) {
            zvp_ui_lut_drawer_close(rt, "quick_dexp");
            return;
        } else {
            quick_say(rt->dexp.last_err == ZVP_DEXP_ERR_IN_PLAYBACK
                      ? ZVP_TR("请退出回放", "Leave playback first", "Lỗi", "再生中", "ผิดพลาด", "Keluar dari pemutaran")
                      : txt_failed());
            zvp_logf("[quick] dexp refused: %s", zvp_dexp_err_name(rt->dexp.last_err));
        }
        break;
#endif
    case QUICK_USB:
        if (s_quick.usb_stream) {
            zvp_ui_lut_drawer_close(rt, "quick_stream");
            s_quick.usb_start = true;
            return;
        }
        quick_set(rt, item, s_quick.usb == ZVP_USB_FILES ? ZVP_USB_CHARGE : ZVP_USB_FILES);
        break;
    case QUICK_MENU:
        zvp_ui_lut_drawer_close(rt, "quick_menu");
        rt->input.menu_visible = true;
        zvp_runtime_handle_action_mask(ZVP_ACT_TOGGLE_MENU);
        return;
    default: {
        if (item == QUICK_BRIGHT) { /* no "off": Centre goes round */
            const uint32_t next = quick_get(rt, item) + 1u;
            quick_set(rt, item, next < quick_count(item) ? next : 0u);
            break;
        }
        const uint32_t off = quick_neutral(item);
        quick_set(rt, item, quick_get(rt, item) != off ? off : s_quick.last[item]);
        break;
    }
    }
    zvp_ui_quick_refresh(&rt->ui, rt);
}

static void quick_wheel(zvp_runtime_t *rt, int dir)
{
    const uint32_t item = s_quick.cursor;
    const uint32_t n = quick_count(item);
    if (n == 0u || s_quick.in_share) return;
    int v = (int)quick_shown(rt, item) + dir;
    if (item == QUICK_BRIGHT || item == QUICK_USB) {
        v = quick_shown(rt, item) >= n ? (dir < 0 && item == QUICK_USB ? (int)n - 1 : 0) : (v + (int)n) % (int)n;
    }
    if (v < 0 || v >= (int)n) return;
    s_quick.pend = true;
    s_quick.pend_item = (uint8_t)item;
    s_quick.pend_val = (uint8_t)v;
    s_quick.pend_ms = zvp_monotonic_ms() + QUICK_REST_MS;
}

static void quick_move(zvp_runtime_t *rt, int dx, int dy)
{
    quick_commit(rt);
    int at = s_quick.cursor;
    if (dy != 0) {
        for (at += dy * QUICK_COLS; at >= 0 && at < QUICK_ITEM_COUNT; at += dy * QUICK_COLS) {
            if (quick_available((uint32_t)at)) {
                s_quick.cursor = (uint8_t)at;
                return;
            }
        }
        if (dy > 0) s_quick.cursor = QUICK_MENU; /* the last tile is wider */
        return;
    }
    do {
        at = (at + dx + QUICK_ITEM_COUNT) % QUICK_ITEM_COUNT;
    } while (!quick_available((uint32_t)at)); /* the filter tile always is */
    s_quick.cursor = (uint8_t)at;
}

bool zvp_ui_quick_on_key(zvp_ui_t *ui, zvp_runtime_t *rt, uint32_t act)
{
    if (!ui || !rt || !s_quick.opened) return false;
    if (act & ZVP_ACT_NAV_ENTER) {
        quick_press(rt, "key");
        return true;
    }
    if (s_quick.in_share) {
        if (act & (ZVP_ACT_NAV_UP | ZVP_ACT_NAV_LEFT) && !(act & (ZVP_ACT_DIAL_NEXT | ZVP_ACT_DIAL_PREV))) {
            s_quick.in_share = false; /* sharing goes on */
        }
#if ZVP_FEAT_FILE_SHARE
        else if (act & ZVP_ACT_NAV_DOWN) {
            zvp_ui_share_dark_now();
        }
#endif
    } else if (act & (ZVP_ACT_DIAL_NEXT | ZVP_ACT_DIAL_PREV)) {
        const int dir = (act & ZVP_ACT_DIAL_NEXT) ? 1 : -1;
        if (ZVP_ACT_IS_TOP_DIAL(act)) quick_move(rt, dir, 0);
        else quick_wheel(rt, dir);
    } else if (act & ZVP_ACT_NAV_LEFT) {
        quick_move(rt, -1, 0);
    } else if (act & ZVP_ACT_NAV_RIGHT) {
        quick_move(rt, 1, 0);
    } else if (act & ZVP_ACT_NAV_UP) {
        quick_move(rt, 0, -1);
    } else if (act & ZVP_ACT_NAV_DOWN) {
        quick_move(rt, 0, 1);
    }
    zvp_ui_quick_refresh(ui, rt);
    return true;
}

static void on_quick_touch(lv_event_t *e)
{
    zvp_runtime_t *rt = zvp_runtime_get();
    lv_indev_t *in = lv_indev_active();
    if (!rt || !in || !s_quick.opened || s_quick.in_share) return;
    lv_point_t p;
    lv_indev_get_point(in, &p);
    if (lv_event_get_code(e) == LV_EVENT_PRESSED) {
        s_quick.press = p;
        return;
    }
    const uint32_t item = (uint32_t)(uintptr_t)lv_event_get_user_data(e);
    const int dx = (int)p.x - (int)s_quick.press.x;
    const int dy = (int)p.y - (int)s_quick.press.y;
    const bool tap = LV_ABS(dx) <= QUICK_TAP_PX && LV_ABS(dy) <= QUICK_TAP_PX;
    const bool swipe = LV_ABS(dx) >= QUICK_SWIPE_PX && LV_ABS(dx) > LV_ABS(dy);
    if (!tap && !swipe) return;
    if (item != s_quick.cursor) quick_commit(rt);
    s_quick.cursor = (uint8_t)item;
    if (tap) {
        quick_press(rt, "touch");
        return;
    }
    quick_wheel(rt, dx > 0 ? 1 : -1);
    zvp_ui_quick_refresh(&rt->ui, rt);
}

static void on_quick_share_btn(lv_event_t *e)
{
    (void)e;
    zvp_runtime_t *rt = zvp_runtime_get();
    if (rt && s_quick.opened && s_quick.in_share) quick_press(rt, "touch");
}

#if ZVP_FEAT_FILE_SHARE
static void on_quick_share_dark(lv_event_t *e)
{
    zvp_ui_set_state_if_changed(lv_event_get_target_obj(e), LV_STATE_FOCUSED, false);
    if (s_quick.opened && s_quick.in_share) zvp_ui_share_dark_now();
}
#endif

static void on_quick_share_back(lv_event_t *e)
{
    zvp_runtime_t *rt = zvp_runtime_get();
    if (!rt || !s_quick.opened) return;
    zvp_ui_set_state_if_changed(lv_event_get_target_obj(e), LV_STATE_FOCUSED, false);
    s_quick.in_share = false;
    zvp_ui_quick_refresh(&rt->ui, rt);
}

/* Long names: smaller letters first, then dots. The box always fits the text. */
static void quick_val_text(lv_obj_t *l, const char *txt)
{
    if (strcmp(lv_label_get_text(l), txt) == 0) return;
    const int32_t max_w = QUICK_TILE_W - 24 - 16;
    const lv_font_t *font = &zvp_font_zh24;
    lv_point_t sz;
    lv_text_get_size(&sz, txt, font, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    if (sz.x > max_w) {
        font = &zvp_font_zh20;
        lv_text_get_size(&sz, txt, font, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    }
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_size(l, LV_MIN(sz.x, max_w) + 17, lv_font_get_line_height(font) + 6);
    lv_label_set_text(l, txt);
}

/* ---- screen ------------------------------------------------------------------- */

void zvp_ui_quick_refresh(zvp_ui_t *ui, zvp_runtime_t *rt)
{
    if (!ui || !rt || !s_quick.panel || !s_quick.opened) return;
    zvp_ui_set_hidden_if_changed(s_quick.share, !s_quick.in_share);
#if ZVP_FEAT_FILE_SHARE
    if (s_quick.in_share) {
        quick_share_refresh(ui, rt);
        return;
    }
    quick_codes_show(&rt->share, false);
#endif
    char buf[ZVP_LUT_NAME_BYTES + 32u];
    for (uint32_t i = 0u; i < QUICK_ITEM_COUNT; ++i) {
        if (!quick_available(i)) continue;
        const uint32_t v = quick_shown(rt, i);
        const bool on = quick_is_on(rt, i, v);
        quick_value_text(rt, i, v, buf, sizeof(buf));
        quick_val_text(s_quick.vals[i], buf);
        /* On is a white block with black text: no colour to tell apart. */
        zvp_ui_set_bg_opa_if_changed(s_quick.vals[i], on ? LV_OPA_COVER : LV_OPA_TRANSP);
        zvp_ui_set_text_color_if_changed(s_quick.vals[i], on ? ZVP_COLOR_BG_BLACK : ZVP_COLOR_TEXT_SUB);
        zvp_ui_set_text_color_if_changed(s_quick.names[i], i == s_quick.cursor ? ZVP_COLOR_WHITE : ZVP_COLOR_TEXT_SUB_B1);
    }
    zvp_ui_set_focus_obj(ui, s_quick.tiles[s_quick.cursor]);

    const char *hint;
    if (s_quick.msg_until_ms != 0u) {
        hint = s_quick.msg;
    } else if (s_quick.cursor == QUICK_BRIGHT) {
        hint = ZVP_TR("OK / 拨轮: 0, +2, 晴朗", "Centre or lower dial: 0, +2, Sunny", "OK: 0, +2, Nắng", "OK: 0, +2, 屋外晴天", "OK: 0, +2, แดดจ้า", "OK: 0, +2, Cerah");
    } else if (s_quick.cursor == QUICK_USB && quick_shown(rt, QUICK_USB) == (uint32_t)ZVP_USB_STREAM) {
        hint = ZVP_TR("OK: 开始直播", "Centre: start streaming. Centre again ends it", "OK: Stream", "OK: Stream", "OK: Stream", "OK: Stream");
    } else if (s_quick.cursor == QUICK_USB) {
        hint = ZVP_TR("拨轮: 存储 / 充电 / 直播", "Lower dial: Files, Charge, Stream", "Files, Charge, Stream", "Files, Charge, Stream", "Files, Charge, Stream", "Files, Charge, Stream");
    } else if (quick_count(s_quick.cursor) > 2u) {
        hint = ZVP_TR("OK: 开启 / 关闭", "Lower dial: change    Centre: on / off", "OK: Bật / Tắt", "OK: 入 / 切", "OK: เปิด / ปิด", "Dial: ubah    OK: on / off");
    } else {
        hint = "";
    }
    zvp_ui_set_label_if_changed(s_quick.lbl_hint, hint);
}

void zvp_ui_quick_usb_tick(zvp_runtime_t *rt)
{
#if ZVP_FEAT_ZOOM_LEVER
    if (!rt || !s_quick.usb_start || s_quick.opened || rt->input.lut_drawer_open) return;
    s_quick.usb_start = false;
    if (zvp_bridge_usb_mode_set(ZVP_USB_STREAM) == 0) return;
    zvp_ui_quick_request(true); /* back to the panel, to say so */
    zvp_input_set_lut_drawer_open(&rt->input, true);
    zvp_runtime_handle_action_mask(ZVP_ACT_TOGGLE_LUT_DRAWER);
    quick_say(txt_failed());
    zvp_ui_quick_refresh(&rt->ui, rt);
#else
    (void)rt;
#endif
}

void zvp_ui_quick_tick(zvp_runtime_t *rt)
{
    if (!rt || !s_quick.opened) return;
    const uint64_t now = zvp_monotonic_ms();
    bool fresh = false;
    if (s_quick.pend && now >= s_quick.pend_ms) {
        quick_commit(rt);
        fresh = true;
    }
    if (s_quick.msg_until_ms != 0u && now >= s_quick.msg_until_ms) {
        s_quick.msg_until_ms = 0u;
        fresh = true;
    }
    if (fresh || now - s_quick.live_ms >= QUICK_LIVE_MS) { /* sharing starts in the background */
        s_quick.live_ms = now;
        zvp_ui_quick_refresh(&rt->ui, rt);
    }
}

void zvp_ui_quick_sync(zvp_ui_t *ui, zvp_runtime_t *rt, bool open)
{
    if (!ui || !rt || !s_quick.panel) return;
    if (open && !s_quick.opened) {
        s_quick.opened = true;
        s_quick.in_share = false;
        s_quick.pend = false;
        s_quick.msg_until_ms = 0u;
        s_quick.usb_stream = false;
        s_quick.usb_start = false;
#if ZVP_FEAT_ZOOM_LEVER
        s_quick.usb = (uint8_t)zvp_bridge_usb_mode_read();
#endif
#if ZVP_FEAT_COLOR_CAL
        (void)zvp_color_cal_sync_external_bright(&rt->color_cal, zvp_monotonic_ms());
#endif
        for (uint32_t i = 0u; i < QUICK_ITEM_COUNT; ++i) {
            const uint32_t v = quick_get(rt, i);
            if (v != quick_neutral(i)) s_quick.last[i] = (uint8_t)v;
        }
        zvp_logf("[quick] open");
    } else if (!open && s_quick.opened) {
        s_quick.opened = false;
        quick_commit(rt);
        s_quick.in_share = false;
#if ZVP_FEAT_FILE_SHARE
        quick_codes_show(&rt->share, false);
#endif
        if (ui->focused_obj == s_quick.share_btn || ui->focused_obj == s_quick.tiles[s_quick.cursor]) {
            zvp_ui_set_focus_obj(ui, NULL);
        }
    }
    zvp_ui_set_hidden_if_changed(s_quick.panel, !open);
    if (open) zvp_ui_quick_refresh(ui, rt);
}

static lv_obj_t *quick_screen(lv_obj_t *parent)
{
    lv_obj_t *p = lv_obj_create(parent);
    lv_obj_remove_style_all(p);
    lv_obj_set_pos(p, 0, 0);
    lv_obj_set_size(p, ZVP_SCREEN_WIDTH, ZVP_SCREEN_HEIGHT);
    lv_obj_set_style_bg_color(p, ZVP_COLOR_BG_BLACK, 0);
    lv_obj_set_style_bg_opa(p, LV_OPA_COVER, 0);
    lv_obj_clear_flag(p, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(p, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_HIDDEN);
    return p;
}

static lv_obj_t *quick_button(lv_obj_t *parent, int32_t x, int32_t y, int32_t w, int32_t h)
{
    lv_obj_t *b = lv_button_create(parent);
    zvp_ui_style_frameless_item(b);
    lv_obj_set_style_bg_color(b, ZVP_COLOR_M1_CARD, 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    /* Same width as the focus frame, so nothing moves when it appears. */
    lv_obj_set_style_border_width(b, 3, 0);
    lv_obj_set_style_border_color(b, ZVP_COLOR_M1_CARD, 0);
    lv_obj_set_pos(b, x, y);
    lv_obj_set_size(b, w, h);
    lv_obj_clear_flag(b, LV_OBJ_FLAG_SCROLLABLE);
    return b;
}

void zvp_ui_quick_build(lv_obj_t *scr)
{
    const bool wanted = s_quick.wanted; /* the first opening builds the screen */
    memset(&s_quick, 0, sizeof(s_quick));
    s_quick.wanted = wanted;
    memset(s_quick.last, 1, sizeof(s_quick.last));
#if ZVP_FEAT_SAFETY_SHUTTER
    s_quick.last[QUICK_SHUTTER] = ZVP_SAFETY_PRESET_STEADY;
#endif

    lv_obj_t *p = quick_screen(scr);
    s_quick.panel = p;
    for (uint32_t i = 0u; i < QUICK_ITEM_COUNT; ++i) {
        lv_obj_t *b = quick_button(p, QUICK_X + (int32_t)(i % QUICK_COLS) * QUICK_PITCH_X,
                                   QUICK_Y + (int32_t)(i / QUICK_COLS) * QUICK_PITCH_Y,
                                   i == QUICK_MENU ? QUICK_TILE_W + QUICK_PITCH_X : QUICK_TILE_W,
                                   QUICK_TILE_H);
        lv_obj_add_flag(b, LV_OBJ_FLAG_PRESS_LOCK);
        lv_obj_add_event_cb(b, on_quick_touch, LV_EVENT_PRESSED, (void *)(uintptr_t)i);
        lv_obj_add_event_cb(b, on_quick_touch, LV_EVENT_RELEASED, (void *)(uintptr_t)i);
        if (!quick_available(i)) lv_obj_add_flag(b, LV_OBJ_FLAG_HIDDEN);
        s_quick.tiles[i] = b;
        s_quick.names[i] = zvp_ui_make_label(b, quick_name(i), &zvp_font_zh20, ZVP_COLOR_TEXT_SUB_B1);
        lv_obj_align(s_quick.names[i], LV_ALIGN_TOP_LEFT, 12, 7);
        lv_obj_t *v = zvp_ui_make_label(b, "", &zvp_font_zh24, ZVP_COLOR_TEXT_SUB);
        lv_label_set_long_mode(v, LV_LABEL_LONG_DOT);
        lv_obj_set_style_bg_color(v, ZVP_COLOR_WHITE, 0);
        lv_obj_set_style_pad_hor(v, 8, 0);
        lv_obj_set_style_pad_ver(v, 3, 0);
        lv_obj_align(v, LV_ALIGN_BOTTOM_LEFT, 6, -5);
        s_quick.vals[i] = v;
    }
    s_quick.lbl_hint = zvp_ui_make_label(p, "", &zvp_font_zh18, ZVP_COLOR_TEXT_SUB_B1);
    lv_obj_set_pos(s_quick.lbl_hint, QUICK_X, QUICK_FOOT_Y);
    s_quick.lbl_exit = zvp_ui_make_label(p, ZVP_TR("REC: 关闭", "REC: close", "REC: đóng", "REC: 閉じる", "REC: ปิด", "REC: tutup"),
                                         &zvp_font_zh18, ZVP_COLOR_TEXT_SUB_B1);
    lv_obj_align(s_quick.lbl_exit, LV_ALIGN_TOP_RIGHT, -QUICK_X, QUICK_FOOT_Y);

    s_quick.share = quick_screen(p);
    s_quick.share_txt = zvp_ui_make_label(s_quick.share, "", &zvp_font_zh20, ZVP_COLOR_WHITE);
    lv_obj_set_pos(s_quick.share_txt, 24, 16);
    lv_obj_set_width(s_quick.share_txt, 592);
    lv_label_set_long_mode(s_quick.share_txt, LV_LABEL_LONG_CLIP);
    s_quick.share_btn = quick_button(s_quick.share, 24, 368, 190, 52);
    lv_obj_add_event_cb(s_quick.share_btn, on_quick_share_btn, LV_EVENT_CLICKED, NULL);
    s_quick.share_btn_lbl = zvp_ui_make_label(s_quick.share_btn, "", &zvp_font_zh20, ZVP_COLOR_WHITE);
    lv_obj_center(s_quick.share_btn_lbl);
    lv_obj_t *back = quick_button(s_quick.share, 225, 368, 190, 52);
    lv_obj_add_event_cb(back, on_quick_share_back, LV_EVENT_CLICKED, NULL);
    lv_obj_center(zvp_ui_make_label(back, ZVP_TR("返回", "Up: back", "Quay lại", "戻る", "กลับ", "Atas: kembali"),
                                    &zvp_font_zh20, ZVP_COLOR_WHITE));
#if ZVP_FEAT_FILE_SHARE
    s_quick.share_dark = quick_button(s_quick.share, 426, 368, 190, 52);
    lv_obj_add_event_cb(s_quick.share_dark, on_quick_share_dark, LV_EVENT_CLICKED, NULL);
    lv_obj_center(zvp_ui_make_label(s_quick.share_dark,
                                    ZVP_TR("下: 关屏", "Down: screen off", "Xuống: tắt MH", "下: 画面オフ", "ลง: ปิดจอ", "Bawah: layar mati"),
                                    &zvp_font_zh20, ZVP_COLOR_WHITE));
#endif
}
