#include "zvp_ui_internal.h"

#include <string.h>

/* ============================================================================
 * Screen off while sharing. With a sharing screen open and no button used for a
 * while, a black sheet covers the picture and the backlight goes to its lowest
 * step. The next press or tap only brings the screen back: the input thread
 * swallows it (share_dark_eats in zvp_entry.c).
 *
 * The camera stores its brightness by itself, so the level to return to is kept
 * in a small file until it is back: an empty battery must not leave it dim.
 * ========================================================================== */

#if ZVP_FEAT_FILE_SHARE

enum {
    DARK_AFTER_VISIT_MS = 20000, /* a phone has opened the page: codes are done */
    DARK_AFTER_IDLE_MS  = 60000, /* nobody yet: leave time to scan */
    DARK_MSG_MS         = 3000,
    DARK_RETRY_MS       = 1000,
    DARK_RETRIES        = 10,
};

static struct {
    lv_obj_t *cover;
    lv_obj_t *msg;
    bool      asked;
    bool      was_open;
    bool      visited;
    uint32_t  requests;
    uint64_t  since_ms;  /* sharing screen opened, or first visit */
    uint64_t  dark_ms;
#if ZVP_FEAT_COLOR_CAL
    bool      file_read;
    bool      dimmed;
    bool      restore;
    bool      file_there;
    uint8_t   level;
    uint8_t   tries;
    uint64_t  try_ms;
#endif
} s_dark;

void zvp_ui_share_dark_now(void)
{
    s_dark.asked = true;
}

/* ---- backlight ---------------------------------------------------------------- */

#if ZVP_FEAT_COLOR_CAL
#define DARK_FILE "/setting/zvp/zvp_dim.cfg"

static void dark_dim(zvp_runtime_t *rt)
{
    zvp_color_cal_ctx_t *cal = &rt->color_cal;
    uint8_t lv = ZVP_CAL_BRIGHT_M2;
    if (s_dark.dimmed || s_dark.restore || cal->hw_bright_sync_pending ||
        !cal->ops.get_bright_level || !cal->ops.set_bright_level ||
        !cal->ops.atomic_write_file || cal->ops.get_bright_level(&lv) != 0 ||
        lv == ZVP_CAL_BRIGHT_M2 || lv >= ZVP_CAL_BRIGHT_COUNT) {
        return;
    }
    const uint8_t rec[4] = { 'D', 'M', lv, (uint8_t)~lv };
    if (cal->ops.atomic_write_file("/setting/zvp", DARK_FILE, rec, sizeof(rec)) != 0) return;
    s_dark.file_there = true;
    s_dark.level = lv;
    s_dark.dimmed = true;
    cal->bright_hold = true; /* not the user's choice: do not learn it */
    const int rc = cal->ops.set_bright_level(ZVP_CAL_BRIGHT_M2);
    zvp_logf("[dark] backlight %u -> 0 rc=%d", (unsigned)lv, rc);
}

static void dark_backlight_tick(zvp_runtime_t *rt, uint64_t now)
{
    zvp_color_cal_ctx_t *cal = &rt->color_cal;
    if (!s_dark.file_read && rt->guard_cleared) {
        s_dark.file_read = true;
        uint8_t rec[4] = { 0 };
        size_t got = 0u;
        if (cal->ops.read_file && cal->ops.read_file(DARK_FILE, rec, sizeof(rec), &got) == 0) {
            s_dark.file_there = true;
            if (got == sizeof(rec) && rec[0] == 'D' && rec[1] == 'M' &&
                rec[2] == (uint8_t)~rec[3] && rec[2] < ZVP_CAL_BRIGHT_COUNT) {
                s_dark.level = rec[2];
                s_dark.restore = true;
            }
        }
    }
    if (s_dark.restore) {
        if (now < s_dark.try_ms) return;
        s_dark.try_ms = now + DARK_RETRY_MS;
        cal->bright_hold = false;
        if (s_dark.level == ZVP_CAL_BRIGHT_SUNNY && cal->ops.set_bright_level) {
            (void)cal->ops.set_bright_level(ZVP_CAL_BRIGHT_0); /* the step under Sunny */
        }
        const int rc = zvp_color_cal_select_bright(cal, s_dark.level, true, false, now);
        zvp_logf("[dark] backlight back to %u rc=%d", (unsigned)s_dark.level, rc);
        if (rc >= 0 || ++s_dark.tries >= DARK_RETRIES) {
            s_dark.restore = false;
            s_dark.tries = 0u;
            s_dark.try_ms = 0u;
        }
        return;
    }
    if (s_dark.file_there && !s_dark.dimmed && !cal->hw_bright_sync_pending) {
        s_dark.file_there = false;
        if (cal->ops.remove_file) (void)cal->ops.remove_file(DARK_FILE);
    }
}
#endif

/* ---- the black sheet ------------------------------------------------------------ */

static void dark_enter(zvp_runtime_t *rt, uint64_t now)
{
    lv_obj_t *c = lv_obj_create(rt->ui.scr);
    if (!c) return;
    lv_obj_remove_style_all(c);
    lv_obj_set_size(c, ZVP_SCREEN_WIDTH, ZVP_SCREEN_HEIGHT);
    lv_obj_set_style_bg_color(c, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(c, LV_OPA_COVER, 0);
    lv_obj_clear_flag(c, LV_OBJ_FLAG_SCROLLABLE);
    s_dark.cover = c;
    s_dark.msg = zvp_ui_make_label(c, ZVP_TR("屏幕已关闭，共享继续\n按任意键恢复",
                                             "Screen off, still sharing\nPress any button to bring it back",
                                             "Tắt màn hình, vẫn chia sẻ\nNhấn nút bất kỳ để bật lại",
                                             "画面オフ、共有は継続中\nボタンを押すと戻ります",
                                             "ปิดหน้าจอ ยังแชร์อยู่\nกดปุ่มใดก็ได้เพื่อเปิด",
                                             "Layar mati, tetap berbagi\nTekan tombol apa saja"),
                                   &zvp_font_zh20, ZVP_COLOR_TEXT_SUB_B1);
    lv_obj_set_style_text_align(s_dark.msg, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_center(s_dark.msg);
    s_dark.dark_ms = now;
    __atomic_store_n(&rt->share_dark_wake, false, __ATOMIC_RELEASE);
    __atomic_store_n(&rt->share_dark, true, __ATOMIC_RELEASE);
    zvp_logf("[dark] screen off");
}

static void dark_leave(zvp_runtime_t *rt, const char *why)
{
    if (s_dark.cover) lv_obj_delete(s_dark.cover);
    s_dark.cover = NULL;
    s_dark.msg = NULL;
    __atomic_store_n(&rt->share_dark, false, __ATOMIC_RELEASE);
#if ZVP_FEAT_COLOR_CAL
    if (s_dark.dimmed) {
        s_dark.dimmed = false;
        s_dark.restore = true;
        s_dark.try_ms = 0u;
    }
#endif
    zvp_logf("[dark] screen on (%s)", why);
}

void zvp_ui_share_dark_tick(zvp_runtime_t *rt, uint64_t now)
{
    if (!rt) return;
    const bool ready = rt->share.state == ZVP_SHARE_READY && !rt->share.busy;
    bool open = rt->input.menu_visible && zvp_ui_share_subpage_is_open();
#if ZVP_FEAT_LUT
    open = open || (rt->input.lut_drawer_open && zvp_ui_quick_share_open());
#endif
    open = open && ready;

    const uint32_t req = rt->share.http_requests;
    if (!ready) {
        s_dark.visited = false;
        s_dark.requests = req;
    } else if (!s_dark.visited && req != s_dark.requests) {
        s_dark.visited = true;
        s_dark.since_ms = now;
    }
    if (open && !s_dark.was_open) s_dark.since_ms = now;
    s_dark.was_open = open;
    const bool asked = s_dark.asked;
    s_dark.asked = false;

    if (s_dark.cover) {
        if (__atomic_load_n(&rt->share_dark_wake, __ATOMIC_ACQUIRE)) {
            dark_leave(rt, "button");
        } else if (!open) {
            dark_leave(rt, "sharing");
        } else if (now - s_dark.dark_ms >= DARK_MSG_MS) {
            zvp_ui_set_hidden_if_changed(s_dark.msg, true);
        }
    } else if (open && rt->ui.built) {
        const uint64_t key_ms = __atomic_load_n(&rt->last_input_ms, __ATOMIC_ACQUIRE);
        const uint64_t from = key_ms > s_dark.since_ms ? key_ms : s_dark.since_ms;
        const uint64_t limit = s_dark.visited ? DARK_AFTER_VISIT_MS : DARK_AFTER_IDLE_MS;
        if (asked || (now > from && now - from >= limit)) dark_enter(rt, now);
    }

#if ZVP_FEAT_COLOR_CAL
    /* The stock display code must be left alone right after waking up. */
    if (rt->wake_quiet_until_ms != 0u && now < rt->wake_quiet_until_ms) return;
    if (s_dark.cover && now - s_dark.dark_ms >= DARK_MSG_MS) dark_dim(rt);
    dark_backlight_tick(rt, now);
#endif
}

#endif /* ZVP_FEAT_FILE_SHARE */
