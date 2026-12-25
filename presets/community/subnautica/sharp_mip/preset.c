// Animation: balanced
/* Subnautica Theme — Wireless Sharp MiP display preset (68x160 portrait).
 * Place at: sharp_mip/preset.c
 */
#include "mip_canvas.h"
#include "../left.h"

#define SUB_BRIGHT 0u
#define SUB_DARK   1u

#define SUB_SHARED_X 3
#define SUB_SHARED_Y 3
#define SUB_SHARED_W ((int)KSM_WIDTH - 6)
#define SUB_SHARED_H ((int)KSM_HEIGHT - 6)

#define SUB_TOP_X    3
#define SUB_TOP_Y    3
#define SUB_TOP_W    62
#define SUB_TOP_H    27
#define SUB_DIV_Y    30

#define SUB_CANVAS_X 3
#define SUB_CANVAS_Y 31

/* 13x11 wireless link icons (MSB-first, 2 bytes per row) */
static const uint8_t SUB_ICON_WIFI_13X11[22] = {
    0x1fu, 0xc0u, 0x78u, 0xf0u, 0xc0u, 0x18u, 0x00u, 0x00u,
    0x0fu, 0x80u, 0x38u, 0xe0u, 0x20u, 0x20u, 0x00u, 0x00u,
    0x02u, 0x00u, 0x07u, 0x00u, 0x02u, 0x00u,
};

static const uint8_t SUB_ICON_USB_13X11[22] = {
    0x00u, 0x00u, 0x03u, 0x80u, 0x07u, 0x80u, 0x0cu, 0x00u,
    0x78u, 0x20u, 0xffu, 0xf8u, 0x74u, 0x20u, 0x03u, 0x00u,
    0x01u, 0xe0u, 0x00u, 0xc0u, 0x00u, 0x00u,
};

static const uint8_t SUB_ICON_OFF_13X11[22] = {
    0x00u, 0x00u, 0x30u, 0x60u, 0x38u, 0xe0u, 0x1du, 0xc0u,
    0x0fu, 0x80u, 0x07u, 0x00u, 0x0fu, 0x80u, 0x1du, 0xc0u,
    0x38u, 0xe0u, 0x30u, 0x60u, 0x00u, 0x00u,
};

static const uint8_t SUB_ICON_OPEN_13X11[22] = {
    0x0fu, 0x80u, 0x20u, 0x20u, 0x40u, 0x10u, 0x00u, 0x00u,
    0x87u, 0x08u, 0x87u, 0x08u, 0x87u, 0x08u, 0x00u, 0x00u,
    0x40u, 0x10u, 0x20u, 0x20u, 0x0fu, 0x80u,
};

/* Interior 62x154 drawing adapters (dark-bg polarity inversion). */
static inline void sub_shared_px(uint8_t fb[KSM_FB_BYTES], int x, int y, uint8_t lit) {
    if (x < 0 || x >= SUB_SHARED_W || y < 0 || y >= SUB_SHARED_H) return;
    ksm_px(fb, SUB_SHARED_X + x, SUB_SHARED_Y + y, lit ? SUB_BRIGHT : SUB_DARK);
}

static inline void sub_shared_hline(uint8_t fb[KSM_FB_BYTES], int x, int y, int w, uint8_t lit) {
    if (y < 0 || y >= SUB_SHARED_H || x >= SUB_SHARED_W || w <= 0) return;
    if (x < 0) { w += x; x = 0; }
    if (x + w > SUB_SHARED_W) w = SUB_SHARED_W - x;
    if (w > 0) ksm_hline(fb, SUB_SHARED_X + x, SUB_SHARED_Y + y, w, lit ? SUB_BRIGHT : SUB_DARK);
}

static inline void sub_shared_vline(uint8_t fb[KSM_FB_BYTES], int x, int y, int h, uint8_t lit) {
    if (x < 0 || x >= SUB_SHARED_W || y >= SUB_SHARED_H || h <= 0) return;
    if (y < 0) { h += y; y = 0; }
    if (y + h > SUB_SHARED_H) h = SUB_SHARED_H - y;
    if (h > 0) ksm_vline(fb, SUB_SHARED_X + x, SUB_SHARED_Y + y, h, lit ? SUB_BRIGHT : SUB_DARK);
}

static inline void sub_shared_fill_rect(uint8_t fb[KSM_FB_BYTES], int x, int y,
                                        int w, int h, uint8_t lit) {
    if (x >= SUB_SHARED_W || y >= SUB_SHARED_H || w <= 0 || h <= 0) return;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > SUB_SHARED_W) w = SUB_SHARED_W - x;
    if (y + h > SUB_SHARED_H) h = SUB_SHARED_H - y;
    if (w > 0 && h > 0) {
        ksm_fill_rect(fb, SUB_SHARED_X + x, SUB_SHARED_Y + y, w, h,
                      lit ? SUB_BRIGHT : SUB_DARK);
    }
}

/* Clipped top-bar adapters (local coords: tx = 0..61, ty = 0..26). */
static inline void sub_top_px(uint8_t fb[KSM_FB_BYTES], int tx, int ty, uint8_t lit) {
    if (tx < 0 || tx >= SUB_TOP_W || ty < 0 || ty >= SUB_TOP_H) return;
    ksm_px(fb, SUB_TOP_X + tx, SUB_TOP_Y + ty, lit ? SUB_BRIGHT : SUB_DARK);
}

static void sub_top_blit_mask(uint8_t fb[KSM_FB_BYTES], int tx, int ty, int w, int h,
                              const uint8_t *mask, uint8_t lit) {
    int stride = (w + 7) / 8;
    for (int row = 0; row < h; row++) {
        for (int col = 0; col < w; col++) {
            if (mask[row * stride + (col >> 3)] & (uint8_t)(0x80u >> (col & 7))) {
                sub_top_px(fb, tx + col, ty + row, lit);
            }
        }
    }
}

static void sub_top_text5x7(uint8_t fb[KSM_FB_BYTES], int tx, int ty, const char *s, uint8_t lit) {
    for (int i = 0; s[i] != '\0'; i++) {
        const uint8_t *cols = ksm_font5x7(s[i]);
        for (int col = 0; col < 5; col++) {
            uint8_t bits = cols[col];
            for (int row = 0; row < 7; row++) {
                if (bits & (uint8_t)(1u << row)) {
                    sub_top_px(fb, tx + i * 6 + col, ty + row, lit);
                }
            }
        }
    }
}

static void sub_top_glyph3x5(uint8_t fb[KSM_FB_BYTES], int tx, int ty, char c, uint8_t lit) {
    uint8_t rows[5] = {0, 0, 0, 0, 0};
    switch (c) {
        case '0': rows[0]=7; rows[1]=5; rows[2]=5; rows[3]=5; rows[4]=7; break;
        case '1': rows[0]=2; rows[1]=6; rows[2]=2; rows[3]=2; rows[4]=7; break;
        case '2': rows[0]=7; rows[1]=1; rows[2]=7; rows[3]=4; rows[4]=7; break;
        case '3': rows[0]=7; rows[1]=1; rows[2]=7; rows[3]=1; rows[4]=7; break;
        case '4': rows[0]=5; rows[1]=5; rows[2]=7; rows[3]=1; rows[4]=1; break;
        case '5': rows[0]=7; rows[1]=4; rows[2]=7; rows[3]=1; rows[4]=7; break;
        case '6': rows[0]=7; rows[1]=4; rows[2]=7; rows[3]=5; rows[4]=7; break;
        case '7': rows[0]=7; rows[1]=1; rows[2]=2; rows[3]=2; rows[4]=2; break;
        case '8': rows[0]=7; rows[1]=5; rows[2]=7; rows[3]=5; rows[4]=7; break;
        case '9': rows[0]=7; rows[1]=5; rows[2]=7; rows[3]=1; rows[4]=7; break;
        case '-': rows[0]=0; rows[1]=0; rows[2]=7; rows[3]=0; rows[4]=0; break;
        default: return;
    }
    for (int r = 0; r < 5; r++) {
        for (int col = 0; col < 3; col++) {
            if (rows[r] & (uint8_t)(4u >> col)) {
                sub_top_px(fb, tx + col, ty + r, lit);
            }
        }
    }
}

/* Pure-integer clockwise angle 0..255 starting at 12 o'clock (dx=0, dy<0). */
static uint32_t sub_atan2_256_cw(int dx, int dy) {
    int ax = -dy;
    int ay = dx;
    if (ax == 0 && ay == 0) {
        return 0u;
    }
    int abs_x = ax < 0 ? -ax : ax;
    int abs_y = ay < 0 ? -ay : ay;
    int mn = abs_x < abs_y ? abs_x : abs_y;
    int mx = abs_x > abs_y ? abs_x : abs_y;
    int ang = (mn * 32 + mx / 2) / mx + (mn * (mx - mn) * 9) / (mx * mx);
    if (abs_y > abs_x) ang = 64 - ang;
    if (ax < 0) ang = 128 - ang;
    if (ay < 0) ang = 256 - ang;
    return (uint32_t)ang & 255u;
}

static void draw_top_battery_ring(uint8_t fb[KSM_FB_BYTES], int cx, int cy,
                                  uint8_t level, uint8_t charging) {
    uint32_t cutoff = 0u;
    if (level <= 100u) {
        cutoff = (level >= 100u) ? 256u : (((uint32_t)level * 256u + 50u) / 100u);
        if (level > 0u && cutoff == 0u) {
            cutoff = 1u;
        }
    }
    for (int dy = -10; dy <= 10; dy++) {
        for (int dx = -10; dx <= 10; dx++) {
            int d2 = dx * dx + dy * dy;
            uint32_t ang = sub_atan2_256_cw(dx, dy);
            if (level <= 100u && ang < cutoff) {
                if (d2 >= 62 && d2 <= 106) {
                    sub_top_px(fb, cx + dx, cy + dy, 1u);
                }
            } else {
                if (d2 >= 80 && d2 <= 100) {
                    sub_top_px(fb, cx + dx, cy + dy, 1u);
                }
            }
        }
    }

    int digit_y = cy - 2;
    if (charging) {
        static const uint8_t BOLT[5] = {0x2u, 0x6u, 0xfu, 0x6u, 0x4u}; /* 4x5 */
        for (int r = 0; r < 5; r++) {
            for (int c = 0; c < 4; c++) {
                if (BOLT[r] & (uint8_t)(8u >> c)) {
                    sub_top_px(fb, cx - 2 + c, cy - 6 + r, 1u);
                }
            }
        }
        digit_y = cy;
    }

    char txt[4];
    int n = 0;
    if (level <= 100u) {
        if (level >= 100u) {
            txt[n++] = '1'; txt[n++] = '0'; txt[n++] = '0';
        } else if (level >= 10u) {
            txt[n++] = (char)('0' + (level / 10u));
            txt[n++] = (char)('0' + (level % 10u));
        } else {
            txt[n++] = (char)('0' + level);
        }
    } else {
        txt[n++] = '-';
    }
    txt[n] = '\0';

    int tw = n * 4 - 1;
    int tx0 = cx - tw / 2;
    for (int i = 0; i < n; i++) {
        sub_top_glyph3x5(fb, tx0 + i * 4, digit_y, txt[i], 1u);
    }
}

static void draw_top_bt_box(uint8_t fb[KSM_FB_BYTES], int bx, int by, uint8_t idx,
                            uint8_t selected, uint8_t connected, uint8_t bonded,
                            uint8_t is_usb) {
    char digit = (char)('1' + idx);
    if (selected && !is_usb) {
        for (int r = 0; r < 9; r++) {
            int x0 = (r == 0 || r == 8) ? bx + 1 : bx;
            int w = (r == 0 || r == 8) ? 5 : 7;
            for (int dx = 0; dx < w; dx++) {
                sub_top_px(fb, x0 + dx, by + r, 1u);
            }
        }
        sub_top_glyph3x5(fb, bx + 2, by + 2, digit, 0u);
    } else {
        if (connected) {
            for (int dx = 1; dx <= 5; dx++) {
                sub_top_px(fb, bx + dx, by, 1u);
                sub_top_px(fb, bx + dx, by + 8, 1u);
            }
            for (int dy = 1; dy <= 7; dy++) {
                sub_top_px(fb, bx, by + dy, 1u);
                sub_top_px(fb, bx + 6, by + dy, 1u);
            }
        } else if (bonded) {
            static const uint8_t TOP_COLS[4] = {1u, 2u, 4u, 5u};
            static const uint8_t SIDE_ROWS[4] = {1u, 2u, 6u, 7u};
            for (size_t k = 0; k < 4u; k++) {
                sub_top_px(fb, bx + (int)TOP_COLS[k], by, 1u);
                sub_top_px(fb, bx + (int)TOP_COLS[k], by + 8, 1u);
                sub_top_px(fb, bx, by + (int)SIDE_ROWS[k], 1u);
                sub_top_px(fb, bx + 6, by + (int)SIDE_ROWS[k], 1u);
            }
        }
        sub_top_glyph3x5(fb, bx + 2, by + 2, digit, 1u);
        if (selected && is_usb) {
            for (int dx = 2; dx <= 4; dx++) {
                sub_top_px(fb, bx + dx, by + 7, 1u);
            }
        }
    }
}

static void draw_mip_top_bar_left(uint8_t fb[KSM_FB_BYTES], const ksm_state_t *s) {
    draw_top_battery_ring(fb, 11, 13, s->central_battery, s->central_charging);

    const uint8_t *icon = SUB_ICON_OFF_13X11;
    const char *tag = "OFF";
    if (s->transport == KSM_TRANSPORT_USB) {
        icon = SUB_ICON_USB_13X11;
        tag = "USB";
    } else if (s->transport == KSM_TRANSPORT_BLE) {
        uint8_t prof = (s->active_profile < KSM_PROFILE_COUNT) ? s->active_profile : 0u;
        uint8_t bit = (uint8_t)(1u << prof);
        if (s->profiles_connected & bit) {
            icon = SUB_ICON_WIFI_13X11;
        } else if (s->profiles_bonded & bit) {
            icon = SUB_ICON_OFF_13X11;
        } else {
            icon = SUB_ICON_OPEN_13X11;
        }
        tag = "BLE";
    }
    sub_top_blit_mask(fb, 26, 3, 13, 11, icon, 1u);
    sub_top_text5x7(fb, 42, 5, tag, 1u);

    for (int tx = 23; tx <= 60; tx++) {
        sub_top_px(fb, tx, 15, 1u);
    }
    sub_top_px(fb, 22, 16, 1u);

    uint8_t is_usb = (s->transport == KSM_TRANSPORT_USB) ? 1u : 0u;
    uint8_t has_tx = (s->transport != KSM_TRANSPORT_NONE) ? 1u : 0u;
    for (uint8_t i = 0; i < KSM_PROFILE_COUNT; i++) {
        uint8_t bit = (uint8_t)(1u << i);
        draw_top_bt_box(fb, 22 + (int)i * 8, 17, i,
                        (uint8_t)(has_tx && i == s->active_profile),
                        (uint8_t)((s->profiles_connected & bit) != 0u),
                        (uint8_t)((s->profiles_bonded & bit) != 0u),
                        is_usb);
    }
}

static void draw_mip_top_bar_right(uint8_t fb[KSM_FB_BYTES], const ksm_state_t *s) {
    draw_top_battery_ring(fb, 11, 13, s->peripheral_battery, s->peripheral_charging);

    if (s->peripheral_connected) {
        sub_top_blit_mask(fb, 26, 3, 13, 11, SUB_ICON_WIFI_13X11, 1u);
        sub_top_text5x7(fb, 42, 5, "LNK", 1u);
    } else {
        sub_top_blit_mask(fb, 26, 3, 13, 11, SUB_ICON_OFF_13X11, 1u);
        sub_top_text5x7(fb, 42, 5, "OFF", 1u);
    }

    for (int tx = 23; tx <= 60; tx++) {
        sub_top_px(fb, tx, 15, 1u);
    }
    sub_top_px(fb, 22, 16, 1u);

    /* Sonar pulse trace (mirrors BT slot height, zero redundant battery info) */
    if (s->peripheral_connected) {
        for (int tx = 22; tx <= 60; tx++) {
            if (tx < 38 || tx > 44) {
                sub_top_px(fb, tx, 21, 1u);
            }
        }
        sub_top_px(fb, 38, 20, 1u); sub_top_px(fb, 38, 22, 1u);
        sub_top_px(fb, 39, 19, 1u); sub_top_px(fb, 39, 23, 1u);
        sub_top_px(fb, 40, 18, 1u); sub_top_px(fb, 40, 24, 1u);
        sub_top_px(fb, 41, 17, 1u); sub_top_px(fb, 41, 25, 1u);
        sub_top_px(fb, 42, 18, 1u); sub_top_px(fb, 42, 24, 1u);
        sub_top_px(fb, 43, 19, 1u); sub_top_px(fb, 43, 23, 1u);
        sub_top_px(fb, 44, 20, 1u); sub_top_px(fb, 44, 22, 1u);
        sub_top_px(fb, 41, 21, 1u);
    } else {
        for (int tx = 22; tx <= 60; tx += 3) {
            sub_top_px(fb, tx, 21, 1u);
            sub_top_px(fb, tx + 1, 21, 1u);
        }
    }
}

/* 3 px Alterra titanium bulkhead border on a dark background. */
static void draw_mip_border(uint8_t fb[KSM_FB_BYTES]) {
    const int w = (int)KSM_WIDTH;
    const int h = (int)KSM_HEIGHT;

    ksm_fill_rect(fb, 0, 0, w, h, SUB_DARK);

    /* Layer 0: Outer chamfered hull edge */
    ksm_round_rect(fb, 0, 0, w, h, SUB_BRIGHT);

    /* Layer 1: Recessed bulkhead channel with corner gussets, rivets, and depth ticks */
    static const uint8_t GUSSET_TOP[6][2] = {
        {2, 1}, {3, 1}, {4, 1}, {1, 2}, {1, 3}, {1, 4},
    };
    for (size_t i = 0; i < 6; i++) {
        int gx = GUSSET_TOP[i][0];
        int gy = GUSSET_TOP[i][1];
        ksm_px(fb, gx, gy, SUB_BRIGHT);
        ksm_px(fb, w - 1 - gx, gy, SUB_BRIGHT);
        ksm_px(fb, gx, h - 1 - gy, SUB_BRIGHT);
        ksm_px(fb, w - 1 - gx, h - 1 - gy, SUB_BRIGHT);
    }

    static const uint8_t RIVETS_X[6] = {14, 24, 33, 34, 43, 53};
    for (size_t i = 0; i < 6; i++) {
        ksm_px(fb, RIVETS_X[i], 1, SUB_BRIGHT);
        ksm_px(fb, RIVETS_X[i], h - 2, SUB_BRIGHT);
    }

    static const uint8_t DEPTH_TICKS_Y[12] = {
        16, 30, 44, 58, 72, 79, 80, 87, 101, 115, 129, 143,
    };
    for (size_t i = 0; i < 12; i++) {
        ksm_px(fb, 1, DEPTH_TICKS_Y[i], SUB_BRIGHT);
        ksm_px(fb, w - 2, DEPTH_TICKS_Y[i], SUB_BRIGHT);
    }

    /* Layer 2: Inner viewport bezel rim */
    ksm_rect(fb, 2, 2, w - 4, h - 4, SUB_BRIGHT);
}

/* Adapter callbacks binding ../left.h (62x126, logical lit=1) to MiP fb at (3, 31). */
static void mip_left_px(void *user, int x, int y, uint8_t lit) {
    uint8_t *fb = (uint8_t *)user;
    ksm_px(fb, SUB_CANVAS_X + x, SUB_CANVAS_Y + y, lit ? SUB_BRIGHT : SUB_DARK);
}

static uint8_t mip_left_get_px(const void *user, int x, int y) {
    const uint8_t *fb = (const uint8_t *)user;
    return (ksm_get_px(fb, SUB_CANVAS_X + x, SUB_CANVAS_Y + y) == SUB_BRIGHT) ? 1u : 0u;
}

static sub_left_bubbles_t s_mip_left_bubbles;

static void sub_render_shared_left(uint8_t fb[KSM_FB_BYTES], const ksm_state_t *s) {
    sub_left_ctx_t ctx = {
        .user = fb,
        .px = mip_left_px,
        .get_px = mip_left_get_px,
        .font5x7 = ksm_font5x7,
        .bubbles = &s_mip_left_bubbles,
    };
    sub_left_state_t ls = {
        .layer = s->layer,
        .mods = s->mods,
        .locks = s->locks,
        .wpm = s->wpm,
        .now_ms = s->now_ms,
        .caps_word_blink = 0u,
        .layer_name = s->layer_name,
        .last_key = s->last_key,
    };
    sub_left_render(&ctx, &ls);
}

/* TODO: Shared 62x126 right-side art stub (y = 31..156, x = 3..64). */
static void sub_render_shared_right(uint8_t fb[KSM_FB_BYTES], const ksm_state_t *s) {
    (void)fb;
    (void)s;
}

void ksm_preset_render_left(uint8_t fb[KSM_FB_BYTES], const ksm_state_t *s) {
    draw_mip_border(fb);
    draw_mip_top_bar_left(fb, s);
    ksm_hline(fb, SUB_TOP_X, SUB_DIV_Y, SUB_TOP_W, SUB_BRIGHT);
    sub_render_shared_left(fb, s);
}

void ksm_preset_render_right(uint8_t fb[KSM_FB_BYTES], const ksm_state_t *s) {
    draw_mip_border(fb);
    draw_mip_top_bar_right(fb, s);
    ksm_hline(fb, SUB_TOP_X, SUB_DIV_Y, SUB_TOP_W, SUB_BRIGHT);
    sub_render_shared_right(fb, s);
}
