    /* LVGL's copy of TJpgDec left the scaling out (R0.03 has it): put back here. */
    if(jd->scale == 3) {                    /* 1/8: one pixel per block, from its DC value */
        pix = (uint8_t *)jd->workbuf;
        pc = jd->mcubuf + mx * my;
        cb = pc[0] - 128;
        cr = pc[64] - 128;
        for(iy = 0; iy < my; iy += 8) {
            py = jd->mcubuf + (iy == 8 ? 64 * 2 : 0);
            for(ix = 0; ix < mx; ix += 8) {
                yy = *py;
                py += 64;
                *pix++ = /*B*/ BYTECLIP(yy + ((int)(1.772 * CVACC) * cb) / CVACC);
                *pix++ = /*G*/ BYTECLIP(yy - ((int)(0.344 * CVACC) * cb + (int)(0.714 * CVACC) * cr) / CVACC);
                *pix++ = /*R*/ BYTECLIP(yy + ((int)(1.402 * CVACC) * cr) / CVACC);
            }
        }
    }
    else if(jd->scale != 0) {               /* 1/2, 1/4: average of each square */
        const unsigned int sc = jd->scale, side = 1u << sc, half = 1u << (2 * sc - 1);
        uint8_t * d = (uint8_t *)jd->workbuf;
        for(iy = 0; iy < my; iy += side) {
            for(ix = 0; ix < mx; ix += side) {
                const uint8_t * s = (const uint8_t *)jd->workbuf + (iy * mx + ix) * 3;
                unsigned int sum[3] = {0, 0, 0}, i, j;
                for(j = 0; j < side; j++, s += (mx - side) * 3) {
                    for(i = 0; i < side; i++, s += 3) {
                        sum[0] += s[0];
                        sum[1] += s[1];
                        sum[2] += s[2];
                    }
                }
                *d++ = (uint8_t)((sum[0] + half) >> (2 * sc));
                *d++ = (uint8_t)((sum[1] + half) >> (2 * sc));
                *d++ = (uint8_t)((sum[2] + half) >> (2 * sc));
            }
        }
    }

