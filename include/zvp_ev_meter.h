#ifndef ZVP_EV_METER_H
#define ZVP_EV_METER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "zvp_safety_shutter.h"

/* Exposure meter: how far the photo will be from the exposure the camera wants, once the
 * shutter, aperture and ISO limits are reached. The camera works the number out for every
 * frame (AE state + 0x134, Q8.8 stops); the still hook copies it into its report line and
 * this module only turns it into something to read. No drawing and no camera access here. */

typedef enum zvp_ev_meter_mode {
    ZVP_EV_METER_OFF = 0,
    ZVP_EV_METER_AUTO,    /* only when the photo is off by a third of a stop or more */
    ZVP_EV_METER_ALWAYS,
    ZVP_EV_METER_MODE_COUNT
} zvp_ev_meter_mode_t;

typedef enum zvp_ev_meter_why {
    ZVP_EV_WHY_OK = 0,
    ZVP_EV_WHY_HELD,      /* ISO at its maximum, shutter held by Never Slower (A) */
    ZVP_EV_WHY_DARK,
    ZVP_EV_WHY_BRIGHT,
    ZVP_EV_WHY_UNDER,     /* M with a fixed ISO: the settings are the photographer's */
    ZVP_EV_WHY_OVER
} zvp_ev_meter_why_t;

#define ZVP_EV_METER_POLL_MS   200u
#define ZVP_EV_METER_STALE_MS  1000u /* no new frame measured: menu, playback, screen off */
#define ZVP_EV_METER_SHOW_MS   400u
#define ZVP_EV_METER_HIDE_MS   800u
#define ZVP_EV_METER_RANGE     9     /* the scale ends at 3 stops = 9 thirds */

typedef struct zvp_ev_meter {
    zvp_ev_meter_mode_t mode;

    bool               visible;
    int                thirds;  /* shown value, thirds of a stop; negative = dark */
    zvp_ev_meter_why_t why;

    bool     seen;
    uint32_t hits;
    uint64_t hits_ms;
    bool     have;
    int32_t  avg;               /* smoothed, Q8.8 stops */
    bool     changing;
    uint64_t change_ms;
} zvp_ev_meter_t;

void zvp_ev_meter_init(zvp_ev_meter_t *m);

/* Takes one report line (NULL = could not be read, or not on the shooting screen).
 * Returns true when what is on screen has to change. */
bool zvp_ev_meter_update(zvp_ev_meter_t *m, const zvp_safety_still_stat_t *st,
                         bool held_limit_on, uint32_t limit_tv, uint64_t now_ms);

/* "-1.7", "0.0", "+2.3" */
void zvp_ev_meter_format(int thirds, char *out, size_t cap);

#endif /* ZVP_EV_METER_H */
