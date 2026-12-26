#include "zvp_ev_meter.h"

#include <stdio.h>
#include <string.h>

void zvp_ev_meter_init(zvp_ev_meter_t *m)
{
    if (!m) {
        return;
    }
    memset(m, 0, sizeof(*m));
    m->mode = ZVP_EV_METER_AUTO;
}

static int thirds_of(int32_t q8)
{
    const int32_t v = q8 * 3;
    return (int)((v >= 0 ? v + 128 : v - 128) / 256);
}

static zvp_ev_meter_why_t why_of(const zvp_safety_still_stat_t *st, int thirds,
                                 bool held_limit_on, uint32_t limit_tv)
{
    if (thirds == 0) {
        return ZVP_EV_WHY_OK;
    }
    if (st->last_exp == 3u && st->last_iso != 0u) {
        return thirds < 0 ? ZVP_EV_WHY_UNDER : ZVP_EV_WHY_OVER;
    }
    if (thirds > 0) {
        return ZVP_EV_WHY_BRIGHT;
    }
    if (held_limit_on && limit_tv != 0u && st->last_exp == 1u && st->last_iso == 0u &&
        st->last_slow_tv == limit_tv) {
        return ZVP_EV_WHY_HELD;
    }
    return ZVP_EV_WHY_DARK;
}

static bool hide_now(zvp_ev_meter_t *m)
{
    const bool was = m->visible;
    m->visible = false;
    m->have = false;
    m->changing = false;
    return was;
}

bool zvp_ev_meter_update(zvp_ev_meter_t *m, const zvp_safety_still_stat_t *st,
                         bool held_limit_on, uint32_t limit_tv, uint64_t now_ms)
{
    if (!m) {
        return false;
    }
    if (!st || m->mode == ZVP_EV_METER_OFF) {
        m->seen = false;
        return hide_now(m);
    }
    if (!m->seen || st->still_hits != m->hits) {
        /* The first look only says where the counter is: it may have stopped long ago. */
        const bool fresh = m->seen;
        m->seen = true;
        m->hits = st->still_hits;
        m->hits_ms = now_ms;
        if (!fresh) {
            return false;
        }
    } else {
        return (now_ms - m->hits_ms >= ZVP_EV_METER_STALE_MS) ? hide_now(m) : false;
    }
    if (st->last_mode >= 1u && st->last_mode <= 3u) { /* movie, S&Q */
        return hide_now(m);
    }

    const int32_t gap = st->ev_gap;
    if (!m->have) {
        m->have = true;
        m->avg = gap;
    } else {
        m->avg += (gap - m->avg) / 2;
        if (gap - m->avg <= 1 && m->avg - gap <= 1) {
            m->avg = gap;
        }
    }

    /* A value on the border between two steps must not flicker: leave a step only when
     * the reading is clearly out of it (0.7 of a third from its middle). */
    int thirds = thirds_of(m->avg);
    const int32_t off = m->avg * 3 - (int32_t)m->thirds * 256;
    if (m->visible && off > -180 && off < 180) {
        thirds = m->thirds;
    }
    const zvp_ev_meter_why_t why = why_of(st, thirds, held_limit_on, limit_tv);

    const bool want = m->mode == ZVP_EV_METER_ALWAYS || thirds != 0;
    bool changed = false;
    if (want == m->visible) {
        m->changing = false;
    } else if (m->mode == ZVP_EV_METER_ALWAYS) {
        m->visible = true;
        changed = true;
    } else if (!m->changing) {
        m->changing = true;
        m->change_ms = now_ms;
    } else if (now_ms - m->change_ms >= (want ? ZVP_EV_METER_SHOW_MS : ZVP_EV_METER_HIDE_MS)) {
        m->changing = false;
        m->visible = want;
        changed = true;
    }
    if (thirds != m->thirds || why != m->why) {
        m->thirds = thirds;
        m->why = why;
        changed = changed || m->visible;
    }
    return changed;
}

void zvp_ev_meter_format(int thirds, char *out, size_t cap)
{
    static const char k_frac[3] = { '0', '3', '7' };
    if (!out || cap == 0u) {
        return;
    }
    const int a = thirds < 0 ? -thirds : thirds;
    snprintf(out, cap, "%s%d.%c", thirds < 0 ? "-" : (thirds > 0 ? "+" : ""), a / 3, k_frac[a % 3]);
}
