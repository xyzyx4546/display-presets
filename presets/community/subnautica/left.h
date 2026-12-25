/* Subnautica Theme — Shared Left Info Canvas (62x126 pixels).
 * Included by both sharp_mip/preset.c and oled/preset.c via:
 *     #include "../left.h"
 *
 * Coordinate convention:
 *   x = 0..61, y = 0..125  (dark background: lit = 1 bright, lit = 0 dark)
 *   - Sharp MiP maps (x, y) -> (3 + x, 31 + y) with inverted polarity.
 *   - Wired OLED maps (x, y) -> (1 + x, 1 + y) with direct polarity.
 *
 * Freestanding C11: zero libc, zero <math.h>, zero dynamic allocation,
 * zero extra framebuffer RAM.
 */
#ifndef SUBNAUTICA_LEFT_H
#define SUBNAUTICA_LEFT_H

#include <stddef.h>
#include <stdint.h>

#define SUB_LEFT_W             62
#define SUB_LEFT_H             126

#define SUB_MOD_CTRL           (1u << 0)
#define SUB_MOD_SHIFT          (1u << 1)
#define SUB_MOD_ALT            (1u << 2)
#define SUB_MOD_GUI            (1u << 3)

#define SUB_LOCK_NUM           (1u << 0) /* unused (kept for caller compatibility) */
#define SUB_LOCK_CAPS          (1u << 1)
#define SUB_LOCK_SCROLL        (1u << 2) /* unused (kept for caller compatibility) */
#define SUB_LOCK_CAPS_WORD     (1u << 3)

#define SUB_WPM_MAX            140u
#define SUB_WPM_BLOCKS         8u

#define SUB_MAX_BUBBLES        32u
#define SUB_BUBBLE_COOLDOWN_MS 200u /* min ms between spawns (~24 avg at 78 px rise) */
#define SUB_BUBBLE_EVERY_N     1u   /* 1 = every eligible press, 2/3 = every 2nd/3rd */
#define SUB_LEFT_KEY_CAP       24u
#define SUB_WATER_TOP_Y        37   /* animated ocean surface baseline (wave spans 36..38) */
#define SUB_WAVE_PERIOD        20u
#define SUB_WAVE_STEP_MS       180u
#define SUB_TANK_Y0            113
#define SUB_BUBBLE_Y0          115  /* just above regulator valve wheel & neck collar */

#define SUB_HALFMOON_W         15
#define SUB_HALFMOON_H         13
#define SUB_FISH_CHANCE_PCT    6u   /* % chance per detected keypress when none is active */

typedef struct {
    uint32_t age_ms;
    uint8_t  profile;
    uint8_t  active;
} sub_left_bubble_t;

typedef struct {
    uint32_t age_ms;
    uint8_t  speed_px_s;
    int8_t   dir;       /* +1 = left->right, -1 = right->left */
    int8_t   y0;
    uint8_t  bob_phase;
    uint8_t  active;
} sub_left_fish_t;

typedef struct {
    sub_left_bubble_t items[SUB_MAX_BUBBLES];
    sub_left_fish_t   fish;
    uint32_t last_now_ms;
    uint32_t spawn_seq;
    uint32_t cooldown_ms;
    uint32_t rng_state;
    uint8_t  initialized;
    uint8_t  prev_mods;
    uint8_t  prev_locks;
    uint8_t  key_skip;
    char     prev_last_key[SUB_LEFT_KEY_CAP];
} sub_left_bubbles_t;

typedef struct {
    void *user;
    void (*px)(void *user, int x, int y, uint8_t lit);
    uint8_t (*get_px)(const void *user, int x, int y); /* kept for caller compatibility */
    const uint8_t *(*font5x7)(char c);
    sub_left_bubbles_t *bubbles; /* persistent per-display bubble, fish & keypress state */
} sub_left_ctx_t;

typedef struct {
    uint8_t layer;
    uint8_t mods;
    uint8_t locks;
    uint8_t wpm;
    uint32_t now_ms;
    uint8_t caps_word_blink; /* 1 = blink inner core from now_ms (OLED), 0 = steady (MiP) */
    const char *layer_name;
    const char *last_key;
} sub_left_state_t;

/* ---- Core pixel & shape helpers (clipped to 0..61 x 0..125) ---- */

static inline void sub_l_px(const sub_left_ctx_t *ctx, int x, int y, uint8_t lit) {
    if (x < 0 || x >= SUB_LEFT_W || y < 0 || y >= SUB_LEFT_H) {
        return;
    }
    ctx->px(ctx->user, x, y, lit ? 1u : 0u);
}

static inline uint8_t sub_l_get(const sub_left_ctx_t *ctx, int x, int y) {
    if (x < 0 || x >= SUB_LEFT_W || y < 0 || y >= SUB_LEFT_H) {
        return 1u;
    }
    return ctx->get_px(ctx->user, x, y) ? 1u : 0u;
}

static inline void sub_l_hline(const sub_left_ctx_t *ctx, int x, int y, int w, uint8_t lit) {
    for (int i = 0; i < w; i++) {
        sub_l_px(ctx, x + i, y, lit);
    }
}

static inline void sub_l_vline(const sub_left_ctx_t *ctx, int x, int y, int h, uint8_t lit) {
    for (int i = 0; i < h; i++) {
        sub_l_px(ctx, x, y + i, lit);
    }
}

static inline void sub_l_fill_rect(const sub_left_ctx_t *ctx, int x, int y,
                                   int w, int h, uint8_t lit) {
    for (int row = 0; row < h; row++) {
        sub_l_hline(ctx, x, y + row, w, lit);
    }
}

static inline void sub_l_blit_mask(const sub_left_ctx_t *ctx, int x, int y, int w, int h,
                                   const uint8_t *mask, uint8_t lit) {
    int stride = (w + 7) / 8;
    for (int row = 0; row < h; row++) {
        for (int col = 0; col < w; col++) {
            uint8_t byte = mask[row * stride + (col >> 3)];
            if (byte & (uint8_t)(0x80u >> (col & 7))) {
                sub_l_px(ctx, x + col, y + row, lit);
            }
        }
    }
}

/* Clear the interior (and any dark bezel gaps) between the leftmost and rightmost
 * lit pixels on each row of a closed ring mask so background art sits behind it. */
static inline void sub_l_clear_mask_interior(const sub_left_ctx_t *ctx, int x, int y,
                                             int w, int h, const uint8_t *mask) {
    int stride = (w + 7) / 8;
    for (int row = 0; row < h; row++) {
        int first = -1;
        int last = -1;
        for (int col = 0; col < w; col++) {
            uint8_t byte = mask[row * stride + (col >> 3)];
            if (byte & (uint8_t)(0x80u >> (col & 7))) {
                if (first < 0) {
                    first = col;
                }
                last = col;
            }
        }
        if (first >= 0) {
            sub_l_hline(ctx, x + first, y + row, last - first + 1, 0u);
        }
    }
}

static inline uint32_t sub_l_xorshift32(uint32_t *state) {
    uint32_t x = *state;
    if (x == 0u) {
        x = 0x6d2b79f5u;
    }
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

/* ---- Shared 3x5 micro font (digits, uppercase, common symbols) ---- */

static inline void sub_l_glyph3x5(const sub_left_ctx_t *ctx, int x, int y, char c, uint8_t lit) {
    if (c >= 'a' && c <= 'z') {
        c = (char)(c - 'a' + 'A');
    }
    uint8_t r[5] = {0, 0, 0, 0, 0};
    switch (c) {
        case '0': r[0]=7; r[1]=5; r[2]=5; r[3]=5; r[4]=7; break;
        case '1': r[0]=2; r[1]=6; r[2]=2; r[3]=2; r[4]=7; break;
        case '2': r[0]=7; r[1]=1; r[2]=7; r[3]=4; r[4]=7; break;
        case '3': r[0]=7; r[1]=1; r[2]=7; r[3]=1; r[4]=7; break;
        case '4': r[0]=5; r[1]=5; r[2]=7; r[3]=1; r[4]=1; break;
        case '5': r[0]=7; r[1]=4; r[2]=7; r[3]=1; r[4]=7; break;
        case '6': r[0]=7; r[1]=4; r[2]=7; r[3]=5; r[4]=7; break;
        case '7': r[0]=7; r[1]=1; r[2]=2; r[3]=2; r[4]=2; break;
        case '8': r[0]=7; r[1]=5; r[2]=7; r[3]=5; r[4]=7; break;
        case '9': r[0]=7; r[1]=5; r[2]=7; r[3]=1; r[4]=7; break;
        case 'A': r[0]=2; r[1]=5; r[2]=7; r[3]=5; r[4]=5; break;
        case 'B': r[0]=6; r[1]=5; r[2]=6; r[3]=5; r[4]=6; break;
        case 'C': r[0]=7; r[1]=4; r[2]=4; r[3]=4; r[4]=7; break;
        case 'D': r[0]=6; r[1]=5; r[2]=5; r[3]=5; r[4]=6; break;
        case 'E': r[0]=7; r[1]=4; r[2]=6; r[3]=4; r[4]=7; break;
        case 'F': r[0]=7; r[1]=4; r[2]=6; r[3]=4; r[4]=4; break;
        case 'G': r[0]=7; r[1]=4; r[2]=5; r[3]=5; r[4]=7; break;
        case 'H': r[0]=5; r[1]=5; r[2]=7; r[3]=5; r[4]=5; break;
        case 'I': r[0]=7; r[1]=2; r[2]=2; r[3]=2; r[4]=7; break;
        case 'J': r[0]=1; r[1]=1; r[2]=1; r[3]=5; r[4]=7; break;
        case 'K': r[0]=5; r[1]=5; r[2]=6; r[3]=5; r[4]=5; break;
        case 'L': r[0]=4; r[1]=4; r[2]=4; r[3]=4; r[4]=7; break;
        case 'M': r[0]=5; r[1]=7; r[2]=7; r[3]=5; r[4]=5; break;
        case 'N': r[0]=6; r[1]=5; r[2]=5; r[3]=5; r[4]=5; break;
        case 'O': r[0]=7; r[1]=5; r[2]=5; r[3]=5; r[4]=7; break;
        case 'P': r[0]=7; r[1]=5; r[2]=7; r[3]=4; r[4]=4; break;
        case 'Q': r[0]=7; r[1]=5; r[2]=5; r[3]=7; r[4]=1; break;
        case 'R': r[0]=6; r[1]=5; r[2]=6; r[3]=5; r[4]=5; break;
        case 'S': r[0]=7; r[1]=4; r[2]=7; r[3]=1; r[4]=7; break;
        case 'T': r[0]=7; r[1]=2; r[2]=2; r[3]=2; r[4]=2; break;
        case 'U': r[0]=5; r[1]=5; r[2]=5; r[3]=5; r[4]=7; break;
        case 'V': r[0]=5; r[1]=5; r[2]=5; r[3]=5; r[4]=2; break;
        case 'W': r[0]=5; r[1]=5; r[2]=7; r[3]=7; r[4]=5; break;
        case 'X': r[0]=5; r[1]=5; r[2]=2; r[3]=5; r[4]=5; break;
        case 'Y': r[0]=5; r[1]=5; r[2]=2; r[3]=2; r[4]=2; break;
        case 'Z': r[0]=7; r[1]=1; r[2]=2; r[3]=4; r[4]=7; break;
        case '%': r[0]=5; r[1]=1; r[2]=2; r[3]=4; r[4]=5; break;
        case '-': r[0]=0; r[1]=0; r[2]=7; r[3]=0; r[4]=0; break;
        case '.': r[0]=0; r[1]=0; r[2]=0; r[3]=0; r[4]=2; break;
        case ':': r[0]=0; r[1]=2; r[2]=0; r[3]=2; r[4]=0; break;
        case '+': r[0]=0; r[1]=2; r[2]=7; r[3]=2; r[4]=0; break;
        case '/': r[0]=1; r[1]=1; r[2]=2; r[3]=4; r[4]=4; break;
        case '&': r[0]=2; r[1]=5; r[2]=2; r[3]=5; r[4]=3; break;
        case '_': r[0]=0; r[1]=0; r[2]=0; r[3]=0; r[4]=7; break;
        case '!': r[0]=2; r[1]=2; r[2]=2; r[3]=0; r[4]=2; break;
        case '?': r[0]=7; r[1]=1; r[2]=2; r[3]=0; r[4]=2; break;
        default: return;
    }
    for (int row = 0; row < 5; row++) {
        for (int col = 0; col < 3; col++) {
            if (r[row] & (uint8_t)(4u >> col)) {
                sub_l_px(ctx, x + col, y + row, lit);
            }
        }
    }
}

static inline size_t sub_l_strlen(const char *s) {
    size_t n = 0;
    if (!s) {
        return 0;
    }
    while (s[n] != '\0' && n < 64u) {
        n++;
    }
    return n;
}

static inline void sub_l_copy_key(char dst[SUB_LEFT_KEY_CAP], const char *src) {
    size_t i = 0u;
    if (src) {
        while (src[i] != '\0' && i + 1u < SUB_LEFT_KEY_CAP) {
            dst[i] = src[i];
            i++;
        }
    }
    dst[i] = '\0';
}

static inline uint8_t sub_l_streq_raw(const char *a, const char *b) {
    size_t i = 0u;
    while (a[i] != '\0' && b[i] != '\0' && i + 1u < SUB_LEFT_KEY_CAP) {
        if (a[i] != b[i]) {
            return 0u;
        }
        i++;
    }
    return (uint8_t)(a[i] == '\0' && b[i] == '\0');
}

static inline uint8_t sub_l_streq_ci(const char *a, const char *b) {
    size_t i = 0;
    while (a[i] != '\0' && b[i] != '\0' && i < 32u) {
        char ca = a[i];
        char cb = b[i];
        if (ca >= 'a' && ca <= 'z') {
            ca = (char)(ca - 'a' + 'A');
        }
        if (cb >= 'a' && cb <= 'z') {
            cb = (char)(cb - 'a' + 'A');
        }
        if (ca != cb) {
            return 0u;
        }
        i++;
    }
    return (uint8_t)(a[i] == '\0' && b[i] == '\0');
}

/* Map verbose key names to clean compact labels so they keep clean padding
 * inside the 25x25 hero ring instead of getting truncated with '.'. */
static inline const char *sub_l_shorten_key(const char *src) {
    if (!src || src[0] == '\0') {
        return src;
    }
    if (sub_l_streq_ci(src, "CONTROL"))     return "CTRL";
    if (sub_l_streq_ci(src, "LCONTROL"))    return "LCTL";
    if (sub_l_streq_ci(src, "RCONTROL"))    return "RCTL";
    if (sub_l_streq_ci(src, "BACKSPACE"))   return "BKSP";
    if (sub_l_streq_ci(src, "LSHIFT"))      return "LSHF";
    if (sub_l_streq_ci(src, "RSHIFT"))      return "RSHF";
    if (sub_l_streq_ci(src, "CAPSLOCK"))    return "CAPS";
    if (sub_l_streq_ci(src, "CAPSWORD"))    return "CWRD";
    if (sub_l_streq_ci(src, "NUMLOCK"))     return "NUM";
    if (sub_l_streq_ci(src, "SCROLLLOCK"))  return "SCRL";
    if (sub_l_streq_ci(src, "SCRLLOCK"))    return "SCRL";
    if (sub_l_streq_ci(src, "PRINTSCREEN")) return "PRSC";
    if (sub_l_streq_ci(src, "PRINTSCR"))    return "PRSC";
    if (sub_l_streq_ci(src, "ESCAPE"))      return "ESC";
    if (sub_l_streq_ci(src, "DELETE"))      return "DEL";
    if (sub_l_streq_ci(src, "INSERT"))      return "INS";
    if (sub_l_streq_ci(src, "RETURN"))      return "RET";
    if (sub_l_streq_ci(src, "PAGEUP"))      return "PGUP";
    if (sub_l_streq_ci(src, "PAGEDOWN"))    return "PGDN";
    if (sub_l_streq_ci(src, "SPACEBAR"))    return "SPACE";
    if (sub_l_streq_ci(src, "COMMAND"))     return "CMD";
    if (sub_l_streq_ci(src, "OPTION"))      return "OPT";
    if (sub_l_streq_ci(src, "WINDOWS"))     return "GUI";
    if (sub_l_streq_ci(src, "SUPER"))       return "GUI";
    return src;
}

static inline void sub_l_text3x5(const sub_left_ctx_t *ctx, int x, int y,
                                 const char *s, uint8_t lit) {
    if (!s) {
        return;
    }
    for (int i = 0; s[i] != '\0'; i++) {
        sub_l_glyph3x5(ctx, x + i * 4, y, s[i], lit);
    }
}

static inline void sub_l_text5x7(const sub_left_ctx_t *ctx, int x, int y,
                                 const char *s, uint8_t lit) {
    if (!s || !ctx->font5x7) {
        return;
    }
    for (int i = 0; s[i] != '\0'; i++) {
        const uint8_t *cols = ctx->font5x7(s[i]);
        for (int col = 0; col < 5; col++) {
            uint8_t bits = cols[col];
            for (int row = 0; row < 7; row++) {
                if (bits & (uint8_t)(1u << row)) {
                    sub_l_px(ctx, x + i * 6 + col, y + row, lit);
                }
            }
        }
    }
}

/* Fit text centered in [box_x, box_x + box_w):
 * Uses 5x7 up to max_5x7 chars (set to 0 to always use 3x5), falls back to 3x5 up to max_3x5. */
static inline void sub_l_draw_label_fit(const sub_left_ctx_t *ctx, int box_x, int box_w,
                                        int y5x7, int y3x5, const char *src,
                                        size_t max_5x7, size_t max_3x5, uint8_t lit) {
    char buf[16];
    size_t len = sub_l_strlen(src);
    if (len == 0) {
        return;
    }
    if (len <= max_5x7) {
        int tw = (int)(len * 6u - 1u);
        sub_l_text5x7(ctx, box_x + (box_w - tw) / 2, y5x7, src, lit);
        return;
    }
    if (max_3x5 >= sizeof(buf)) {
        max_3x5 = sizeof(buf) - 1u;
    }
    if (len <= max_3x5) {
        for (size_t i = 0; i < len; i++) {
            buf[i] = src[i];
        }
        buf[len] = '\0';
    } else if (max_3x5 >= 2u) {
        for (size_t i = 0; i < max_3x5 - 1u; i++) {
            buf[i] = src[i];
        }
        buf[max_3x5 - 1u] = '.';
        buf[max_3x5] = '\0';
        len = max_3x5;
    } else {
        buf[0] = src[0];
        buf[1] = '\0';
        len = 1u;
    }
    int tw = (int)(len * 4u - 1u);
    sub_l_text3x5(ctx, box_x + (box_w - tw) / 2, y3x5, buf, lit);
}

static inline void sub_l_format_u8(char out[4], uint8_t v) {
    int p = 0;
    if (v >= 100u) {
        out[p++] = (char)('0' + (v / 100u));
        out[p++] = (char)('0' + ((v / 10u) % 10u));
        out[p++] = (char)('0' + (v % 10u));
    } else if (v >= 10u) {
        out[p++] = (char)('0' + (v / 10u));
        out[p++] = (char)('0' + (v % 10u));
    } else {
        out[p++] = (char)('0' + v);
    }
    out[p] = '\0';
}

/* ---- Compact thin-stroke bitmaps (MSB-first) ---- */

/* Exact midpoint circle, radius 12 (25x25, 4 bytes/row) */
static const uint8_t SUB_HERO_RING_25X25[100] = {
    0x00u, 0x7fu, 0x00u, 0x00u, /* .........#######......... */
    0x01u, 0x80u, 0xc0u, 0x00u, /* .......##.......##....... */
    0x06u, 0x00u, 0x30u, 0x00u, /* .....##...........##..... */
    0x08u, 0x00u, 0x08u, 0x00u, /* ....#...............#.... */
    0x10u, 0x00u, 0x04u, 0x00u, /* ...#.................#... */
    0x20u, 0x00u, 0x02u, 0x00u, /* ..#...................#.. */
    0x20u, 0x00u, 0x02u, 0x00u, /* ..#...................#.. */
    0x40u, 0x00u, 0x01u, 0x00u, /* .#.....................#. */
    0x40u, 0x00u, 0x01u, 0x00u, /* .#.....................#. */
    0x80u, 0x00u, 0x00u, 0x80u, /* #.......................# */
    0x80u, 0x00u, 0x00u, 0x80u, /* #.......................# */
    0x80u, 0x00u, 0x00u, 0x80u, /* #.......................# */
    0x80u, 0x00u, 0x00u, 0x80u, /* #.......................# */
    0x80u, 0x00u, 0x00u, 0x80u, /* #.......................# */
    0x80u, 0x00u, 0x00u, 0x80u, /* #.......................# */
    0x80u, 0x00u, 0x00u, 0x80u, /* #.......................# */
    0x40u, 0x00u, 0x01u, 0x00u, /* .#.....................#. */
    0x40u, 0x00u, 0x01u, 0x00u, /* .#.....................#. */
    0x20u, 0x00u, 0x02u, 0x00u, /* ..#...................#.. */
    0x20u, 0x00u, 0x02u, 0x00u, /* ..#...................#.. */
    0x10u, 0x00u, 0x04u, 0x00u, /* ...#.................#... */
    0x08u, 0x00u, 0x08u, 0x00u, /* ....#...............#.... */
    0x06u, 0x00u, 0x30u, 0x00u, /* .....##...........##..... */
    0x01u, 0x80u, 0xc0u, 0x00u, /* .......##.......##....... */
    0x00u, 0x7fu, 0x00u, 0x00u, /* .........#######......... */
};

static const uint8_t SUB_MOD_RING_13X13[26] = {
    0x0fu, 0x80u, /* ....#####.... */
    0x30u, 0x60u, /* ..##.....##.. */
    0x40u, 0x10u, /* .#.........#. */
    0x40u, 0x10u, /* .#.........#. */
    0x80u, 0x08u, /* #...........# */
    0x80u, 0x08u, /* #...........# */
    0x80u, 0x08u, /* #...........# */
    0x80u, 0x08u, /* #...........# */
    0x80u, 0x08u, /* #...........# */
    0x40u, 0x10u, /* .#.........#. */
    0x40u, 0x10u, /* .#.........#. */
    0x30u, 0x60u, /* ..##.....##.. */
    0x0fu, 0x80u, /* ....#####.... */
};

static const uint8_t SUB_MOD_DISC_13X13[26] = {
    0x0fu, 0x80u, /* ....#####.... */
    0x3fu, 0xe0u, /* ..#########.. */
    0x7fu, 0xf0u, /* .###########. */
    0x7fu, 0xf0u, /* .###########. */
    0xffu, 0xf8u, /* ############# */
    0xffu, 0xf8u, /* ############# */
    0xffu, 0xf8u, /* ############# */
    0xffu, 0xf8u, /* ############# */
    0xffu, 0xf8u, /* ############# */
    0x7fu, 0xf0u, /* .###########. */
    0x7fu, 0xf0u, /* .###########. */
    0x3fu, 0xe0u, /* ..#########.. */
    0x0fu, 0x80u, /* ....#####.... */
};

/* Compact modifier & caps pixel icons */
static const uint8_t SUB_ICON_SHIFT_7X6[6] = {
    0x10u, /* ...#... */
    0x28u, /* ..#.#.. */
    0x44u, /* .#...#. */
    0xeeu, /* ###.### */
    0x28u, /* ..#.#.. */
    0x38u, /* ..###.. */
};

static const uint8_t SUB_ICON_CTRL_7X4[4] = {
    0x10u, /* ...#... */
    0x28u, /* ..#.#.. */
    0x44u, /* .#...#. */
    0x82u, /* #.....# */
};

static const uint8_t SUB_ICON_ALT_7X5[5] = {
    0xe6u, /* ###..## */
    0x20u, /* ..#.... */
    0x10u, /* ...#... */
    0x08u, /* ....#.. */
    0x0eu, /* ....### */
};

static const uint8_t SUB_ICON_GUI_7X7[7] = {
    0x44u, /* .#...#. */
    0xaau, /* #.#.#.# */
    0x7cu, /* .#####. */
    0x28u, /* ..#.#.. */
    0x7cu, /* .#####. */
    0xaau, /* #.#.#.# */
    0x44u, /* .#...#. */
};

static const uint8_t SUB_ICON_CAPS_5X5[5] = {
    0x20u, /* ..#.. */
    0x70u, /* .###. */
    0xf8u, /* ##### */
    0x00u, /* ..... */
    0x70u, /* .###. */
};

/* Shared bubble flight profiles (spawn x, horizontal drift, rise speed, target r, sway dir) */
static const struct {
    int8_t  spawn_x;
    int8_t  vx_px_s;
    uint8_t vy_px_s;
    uint8_t target_r;
    int8_t  sway_dir;
} SUB_BUBBLE_PROFILES[12] = {
    {4,   8, 17u, 1u,  1},
    {3,  -3, 15u, 0u, -1},
    {5,  12, 19u, 2u,  1},
    {4,  -1, 14u, 1u, -1},
    {4,   5, 18u, 0u,  1},
    {3,  -6, 16u, 1u, -1},
    {5,  10, 15u, 2u,  1},
    {4,   2, 20u, 0u, -1},
    {3,  -4, 14u, 2u,  1},
    {5,  11, 18u, 1u, -1},
    {4,   6, 16u, 0u,  1},
    {4,  -2, 19u, 1u, -1},
};

/* ---- Sub-components ---- */

/* Pure-integer ocean surface height (oscillates 36..38, drifting smoothly right) */
static inline int sub_l_wave_y(int x, uint32_t now_ms) {
    static const int8_t WAVE_DY[SUB_WAVE_PERIOD] = {
         0,  0, -1, -1, -1, -1, -1, -1,  0,  0,
         0,  0,  1,  1,  1,  1,  1,  1,  0,  0
    };
    uint32_t phase = (now_ms / SUB_WAVE_STEP_MS) % SUB_WAVE_PERIOD;
    uint32_t ux = (x >= 0) ? (uint32_t)x : 0u;
    uint32_t idx = (ux + SUB_WAVE_PERIOD - phase) % SUB_WAVE_PERIOD;
    return SUB_WATER_TOP_Y + (int)WAVE_DY[idx];
}

static inline void sub_l_draw_ocean_surface(const sub_left_ctx_t *ctx, uint32_t now_ms) {
    for (int x = 0; x < SUB_LEFT_W; x++) {
        sub_l_px(ctx, x, sub_l_wave_y(x, now_ms), 1u);
    }
}

/* Subnautica 2-style compass ruler (y = 1..9, fixed) + layer label & depth gauge:
 *   y =  1.. 9 : fixed center pointer notch, scrolling layer ticks & indices (cx = 30)
 *   y = 15..21 : bold active layer name readout (5x7 up to 5 chars, 3x5 up to 7 chars; cx = 30)
 *   y = 23..27 : shallow curved cradle rim (x = 12..48, 37 px, cx = 30) w/ recessed pill & chin */
static inline void sub_l_draw_layer_depth_gauge(const sub_left_ctx_t *ctx,
                                                const sub_left_state_t *s) {
    sub_l_hline(ctx, 29, 1, 3, 1u); /* fixed center pointer notch */
    for (int off = -2; off <= 2; off++) {
        int cx = 30 + off * 12;
        sub_l_vline(ctx, cx, 2, 2, 1u); /* major ticks: 6, 18, 30, 42, 54 */
        if (off < 2) {
            sub_l_px(ctx, cx + 6, 2, 1u); /* minor ticks: 12, 24, 36, 48 */
        }
        int idx = (int)s->layer + off;
        if (idx < 0) {
            sub_l_px(ctx, cx, 7, 1u); /* placeholder dot before layer 0 */
        } else if (idx <= 255) {
            char lbuf[4];
            sub_l_format_u8(lbuf, (uint8_t)idx);
            int lw = (int)(sub_l_strlen(lbuf) * 4u - 1u);
            sub_l_text3x5(ctx, cx - lw / 2, 5, lbuf, 1u);
        }
    }

    const char *lname = (s->layer_name && s->layer_name[0] != '\0') ? s->layer_name : "BASE";
    sub_l_draw_label_fit(ctx, 1, 60, 15, 16, lname, 5u, 7u, 1u);

    /* Curved outer visor rim (y = 23..27, 37 px wide, centered on x = 30) */
    sub_l_hline(ctx, 12, 23, 2, 1u);
    sub_l_hline(ctx, 47, 23, 2, 1u);
    sub_l_hline(ctx, 14, 24, 4, 1u);
    sub_l_hline(ctx, 43, 24, 4, 1u);
    sub_l_hline(ctx, 18, 25, 4, 1u);
    sub_l_hline(ctx, 39, 25, 4, 1u);
    sub_l_hline(ctx, 22, 26, 3, 1u);
    sub_l_hline(ctx, 36, 26, 3, 1u);
    sub_l_hline(ctx, 25, 27, 11, 1u); /* stepped bottom chin lip */

    /* Solid recessed center pill (chamfered 2 px bar, 1 px moat above chin, centered on x = 30) */
    sub_l_hline(ctx, 26, 24, 9, 1u);
    sub_l_hline(ctx, 25, 25, 11, 1u);
}

static inline void sub_l_draw_mod_circle(const sub_left_ctx_t *ctx, int cx, int cy,
                                         uint8_t active, const uint8_t *icon,
                                         int iw, int ih) {
    if (active) {
        sub_l_blit_mask(ctx, cx - 6, cy - 6, 13, 13, SUB_MOD_DISC_13X13, 1u);
        sub_l_blit_mask(ctx, cx - iw / 2, cy - ih / 2, iw, ih, icon, 0u);
    } else {
        sub_l_clear_mask_interior(ctx, cx - 6, cy - 6, 13, 13, SUB_MOD_RING_13X13);
        sub_l_blit_mask(ctx, cx - 6, cy - 6, 13, 13, SUB_MOD_RING_13X13, 1u);
        sub_l_blit_mask(ctx, cx - iw / 2, cy - ih / 2, iw, ih, icon, 1u);
    }
}

/* Caps Lock orbital circle (13x13):
 *   - caps = 1             : solid disc, dark 5x5 icon
 *   - caps = 0, cw_show = 1: outer ring + 7x7 lit inner core, dark 5x5 icon (Caps Word)
 *   - caps = 0, cw_show = 0: hollow outer ring, lit 5x5 icon */
static inline void sub_l_draw_caps_circle(const sub_left_ctx_t *ctx, int cx, int cy,
                                          uint8_t caps, uint8_t cw_show) {
    if (caps || !cw_show) {
        sub_l_draw_mod_circle(ctx, cx, cy, caps, SUB_ICON_CAPS_5X5, 5, 5);
        return;
    }
    sub_l_clear_mask_interior(ctx, cx - 6, cy - 6, 13, 13, SUB_MOD_RING_13X13);
    sub_l_blit_mask(ctx, cx - 6, cy - 6, 13, 13, SUB_MOD_RING_13X13, 1u);
    for (int dy = -3; dy <= 3; dy++) {
        int ady = dy < 0 ? -dy : dy;
        int half_w = (ady == 3) ? 2 : 3;
        sub_l_hline(ctx, cx - half_w, cy + dy, 2 * half_w + 1, 1u);
    }
    sub_l_blit_mask(ctx, cx - 2, cy - 2, 5, 5, SUB_ICON_CAPS_5X5, 0u);
}

/* Subnautica-style horizontal scuba O2 tank gauge (x = 2..59, 2 px L/R margins; y = y0..y0+10):
 *   x =  2.. 5 : regulator valve wheel & neck collar
 *   x =  6..43 : domed cylinder shell w/ twin harness clamps (16..18, 33..35)
 *   x =  9..39 : 8 straight 3x5 pressure cells (2 px L/R cavity margin; dot for empty slots)
 *   x = 42..59 : solid bright rounded pressure pod w/ inverted dark WPM digits */
static inline void sub_l_draw_wpm_tank(const sub_left_ctx_t *ctx, int y0, uint8_t wpm) {
    /* Valve wheel & neck collar */
    sub_l_vline(ctx, 2, y0 + 3, 5, 1u);
    sub_l_px(ctx, 3, y0 + 3, 1u);
    sub_l_px(ctx, 3, y0 + 7, 1u);
    sub_l_hline(ctx, 3, y0 + 5, 2, 1u);
    sub_l_vline(ctx, 5, y0 + 4, 3, 1u);

    /* Horizontal cylinder top/bottom walls seamlessly joining readout pod */
    sub_l_hline(ctx, 9, y0 + 1, 35, 1u);
    sub_l_hline(ctx, 9, y0 + 9, 35, 1u);

    /* Domed left nose cap */
    sub_l_px(ctx, 8, y0 + 1, 1u);
    sub_l_px(ctx, 7, y0 + 2, 1u);
    sub_l_px(ctx, 6, y0 + 3, 1u);
    sub_l_vline(ctx, 6, y0 + 4, 3, 1u);
    sub_l_px(ctx, 6, y0 + 7, 1u);
    sub_l_px(ctx, 7, y0 + 8, 1u);
    sub_l_px(ctx, 8, y0 + 9, 1u);

    /* Symmetric twin mounting-strap clamp brackets */
    sub_l_hline(ctx, 16, y0, 3, 1u);
    sub_l_hline(ctx, 16, y0 + 10, 3, 1u);
    sub_l_hline(ctx, 33, y0, 3, 1u);
    sub_l_hline(ctx, 33, y0 + 10, 3, 1u);

    /* Solid bright rounded pressure readout pod (x = 42..59, w = 18) */
    for (int dy = 0; dy <= 10; dy++) {
        int ad = dy - 5;
        if (ad < 0) {
            ad = -ad;
        }
        int inset = (ad == 5) ? 4 : ((ad == 4) ? 2 : ((ad == 3) ? 1 : 0));
        sub_l_hline(ctx, 42 + inset, y0 + dy, 18 - 2 * inset, 1u);
    }

    /* Inverted dark numeric readout centered inside pod */
    char wbuf[4];
    sub_l_format_u8(wbuf, wpm);
    int ww = (int)(sub_l_strlen(wbuf) * 4u - 1u);
    sub_l_text3x5(ctx, 42 + (18 - ww) / 2, y0 + 3, wbuf, 0u);

    /* 8 straight 3x5 pressure cells centered in x = 7..41 (midline dot for empty slots) */
    uint32_t blocks = ((uint32_t)wpm * SUB_WPM_BLOCKS + (SUB_WPM_MAX / 2u)) / SUB_WPM_MAX;
    if (wpm > 0u && blocks == 0u) {
        blocks = 1u;
    }
    if (blocks > SUB_WPM_BLOCKS) {
        blocks = SUB_WPM_BLOCKS;
    }
    for (uint32_t b = 0; b < SUB_WPM_BLOCKS; b++) {
        int bx = 8 + (int)b * 4;
        if (b < blocks) {
            sub_l_fill_rect(ctx, bx + 1, y0 + 3, 3, 5, 1u);
        } else {
            sub_l_px(ctx, bx + 2, y0 + 5, 1u);
        }
    }
}

static inline void sub_l_bubble_px(const sub_left_ctx_t *ctx, int x, int y, int min_y) {
    if (y >= min_y) {
        sub_l_px(ctx, x, y, 1u);
    }
}

static inline void sub_l_bubble_px_wave(const sub_left_ctx_t *ctx, int x, int y,
                                        uint32_t now_ms) {
    if (y > sub_l_wave_y(x, now_ms)) {
        sub_l_px(ctx, x, y, 1u);
    }
}

static inline void sub_l_draw_bubble_clipped(const sub_left_ctx_t *ctx,
                                             int bx, int by, int r, int min_y) {
    if (r == 0) {
        sub_l_bubble_px(ctx, bx, by, min_y);
    } else if (r == 1) {
        sub_l_bubble_px(ctx, bx, by - 1, min_y);
        sub_l_bubble_px(ctx, bx - 1, by, min_y);
        sub_l_bubble_px(ctx, bx + 1, by, min_y);
        sub_l_bubble_px(ctx, bx, by + 1, min_y);
    } else {
        for (int i = -1; i <= 1; i++) {
            sub_l_bubble_px(ctx, bx + i, by - 2, min_y);
            sub_l_bubble_px(ctx, bx + i, by + 2, min_y);
            sub_l_bubble_px(ctx, bx - 2, by + i, min_y);
            sub_l_bubble_px(ctx, bx + 2, by + i, min_y);
        }
        sub_l_bubble_px(ctx, bx - 1, by - 1, min_y); /* specular glint */
    }
}

static inline void sub_l_draw_bubble_under_wave(const sub_left_ctx_t *ctx,
                                                int bx, int by, int r, uint32_t now_ms) {
    if (r == 0) {
        sub_l_bubble_px_wave(ctx, bx, by, now_ms);
    } else if (r == 1) {
        sub_l_bubble_px_wave(ctx, bx, by - 1, now_ms);
        sub_l_bubble_px_wave(ctx, bx - 1, by, now_ms);
        sub_l_bubble_px_wave(ctx, bx + 1, by, now_ms);
        sub_l_bubble_px_wave(ctx, bx, by + 1, now_ms);
    } else {
        for (int i = -1; i <= 1; i++) {
            sub_l_bubble_px_wave(ctx, bx + i, by - 2, now_ms);
            sub_l_bubble_px_wave(ctx, bx + i, by + 2, now_ms);
            sub_l_bubble_px_wave(ctx, bx - 2, by + i, now_ms);
            sub_l_bubble_px_wave(ctx, bx + 2, by + i, now_ms);
        }
        sub_l_bubble_px_wave(ctx, bx - 1, by - 1, now_ms); /* specular glint */
    }
}

static inline void sub_l_draw_bubble(const sub_left_ctx_t *ctx, int bx, int by, int r) {
    sub_l_draw_bubble_clipped(ctx, bx, by, r, 0);
}

/* Softly reflect x back and forth inside [lo, hi] so bubbles drift left/right cleanly. */
static inline int sub_l_reflect_x(int x, int lo, int hi) {
    int span = hi - lo;
    if (span <= 0) {
        return lo;
    }
    int d = x - lo;
    int period = 2 * span;
    d %= period;
    if (d < 0) {
        d += period;
    }
    return (d <= span) ? (lo + d) : (hi - (d - span));
}

/* Bubbles emerge tiny right out of the valve nozzle and grow as they rise. */
static inline int sub_l_bubble_radius(uint32_t dy, uint8_t target_r) {
    if (target_r == 0u || dy < 3u) {
        return 0;
    }
    if (target_r == 1u || dy < 10u) {
        return 1;
    }
    return 2;
}

static inline void sub_l_step_effects(const sub_left_ctx_t *ctx,
                                      const sub_left_state_t *s) {
    const size_t profile_count = sizeof(SUB_BUBBLE_PROFILES) / sizeof(SUB_BUBBLE_PROFILES[0]);
    sub_left_bubbles_t *b = ctx->bubbles;

    if (!b->initialized) {
        for (size_t i = 0u; i < SUB_MAX_BUBBLES; i++) {
            b->items[i].age_ms = 0u;
            b->items[i].profile = 0u;
            b->items[i].active = 0u;
        }
        b->fish.age_ms = 0u;
        b->fish.speed_px_s = 0u;
        b->fish.dir = 1;
        b->fish.y0 = 0;
        b->fish.bob_phase = 0u;
        b->fish.active = 0u;
        b->last_now_ms = s->now_ms;
        b->spawn_seq = 0u;
        b->cooldown_ms = 0u;
        b->rng_state = s->now_ms ^ 0x9e3779b9u;
        if (b->rng_state == 0u) {
            b->rng_state = 0x6d2b79f5u;
        }
        b->prev_mods = s->mods;
        b->prev_locks = s->locks;
        b->key_skip = 0u;
        sub_l_copy_key(b->prev_last_key, s->last_key);
        b->initialized = 1u;
        return;
    }

    uint32_t dt_ms = 0u;
    if (s->now_ms >= b->last_now_ms) {
        dt_ms = s->now_ms - b->last_now_ms;
        if (dt_ms > 20000u) {
            dt_ms = 20000u;
        }
    } else {
        uint32_t wrap_dt = s->now_ms - b->last_now_ms;
        if (wrap_dt <= 20000u) {
            dt_ms = wrap_dt;
        } else {
            dt_ms = 0u; /* clock jumped backwards (e.g., preview reset) */
        }
    }
    b->last_now_ms = s->now_ms;

    if (b->cooldown_ms >= dt_ms) {
        b->cooldown_ms -= dt_ms;
    } else {
        b->cooldown_ms = 0u;
    }

    /* Advance existing bubbles and retire any that passed through the ocean surface */
    for (size_t i = 0u; i < SUB_MAX_BUBBLES; i++) {
        if (!b->items[i].active) {
            continue;
        }
        uint32_t new_age = b->items[i].age_ms + dt_ms;
        uint8_t prof = b->items[i].profile;
        uint32_t dy = (new_age * (uint32_t)SUB_BUBBLE_PROFILES[prof].vy_px_s) / 1000u;
        int by = SUB_BUBBLE_Y0 - (int)dy;
        int r_cur = sub_l_bubble_radius(dy, SUB_BUBBLE_PROFILES[prof].target_r);
        if (new_age > 20000u || by + r_cur < SUB_WATER_TOP_Y - 1) {
            b->items[i].active = 0u;
        } else {
            b->items[i].age_ms = new_age;
        }
    }

    /* Advance swimming Halfmoon fish and retire once it clears the far edge */
    if (b->fish.active) {
        uint32_t new_age = b->fish.age_ms + dt_ms;
        uint32_t dist = (new_age * (uint32_t)b->fish.speed_px_s) / 1000u;
        if (new_age > 12000u || dist >= (uint32_t)(SUB_LEFT_W + SUB_HALFMOON_W)) {
            b->fish.active = 0u;
        } else {
            b->fish.age_ms = new_age;
        }
    }

    /* Detect keypresses (never fires on idle or key release) */
    char cur_key[SUB_LEFT_KEY_CAP];
    sub_l_copy_key(cur_key, s->last_key);

    uint8_t key_changed = (uint8_t)(cur_key[0] != '\0' &&
                                    !sub_l_streq_raw(cur_key, b->prev_last_key));
    uint8_t mod_pressed = (uint8_t)((s->mods & (uint8_t)(~b->prev_mods)) != 0u);
    uint8_t caps_toggled = (uint8_t)(((s->locks ^ b->prev_locks) & SUB_LOCK_CAPS) != 0u);
    uint8_t cw_entered = (uint8_t)(((s->locks & (uint8_t)(~b->prev_locks)) & SUB_LOCK_CAPS_WORD) != 0u);
    uint8_t pressed = (uint8_t)(key_changed || mod_pressed || caps_toggled || cw_entered);

    if (pressed) {
        /* Mix keypress entropy into PRNG for Halfmoon spawns */
        b->rng_state ^= s->now_ms ^ ((uint32_t)s->mods << 8) ^
                        ((uint32_t)s->locks << 16) ^ ((uint32_t)s->wpm << 24);
        for (size_t k = 0u; k < 4u && cur_key[k] != '\0'; k++) {
            b->rng_state ^= ((uint32_t)(uint8_t)cur_key[k]) << (k * 8u);
        }
        (void)sub_l_xorshift32(&b->rng_state);

        /* Spawn a bubble when cooldown has elapsed */
        if (b->cooldown_ms == 0u) {
            b->key_skip++;
            if (b->key_skip >= SUB_BUBBLE_EVERY_N) {
                b->key_skip = 0u;
                size_t slot = 0u;
                uint32_t oldest_age = 0u;
                for (size_t i = 0u; i < SUB_MAX_BUBBLES; i++) {
                    if (!b->items[i].active) {
                        slot = i;
                        break;
                    }
                    if (b->items[i].age_ms >= oldest_age) {
                        oldest_age = b->items[i].age_ms;
                        slot = i;
                    }
                }
                b->items[slot].age_ms = 0u;
                b->items[slot].profile = (uint8_t)(b->spawn_seq % profile_count);
                b->items[slot].active = 1u;
                b->spawn_seq++;
                b->cooldown_ms = SUB_BUBBLE_COOLDOWN_MS;
            }
        }

        /* Small chance to spawn a swimming Halfmoon behind the circles (1 at a time) */
        if (!b->fish.active && SUB_FISH_CHANCE_PCT > 0u) {
            if ((sub_l_xorshift32(&b->rng_state) % 100u) < SUB_FISH_CHANCE_PCT) {
                static const int8_t FISH_LANES[6] = {46, 55, 64, 72, 81, 89};
                uint32_t pick = sub_l_xorshift32(&b->rng_state);
                b->fish.active = 1u;
                b->fish.age_ms = 0u;
                b->fish.dir = (pick & 1u) ? 1 : -1;
                b->fish.speed_px_s = (uint8_t)(14u + ((pick >> 1) % 5u)); /* 14..18 px/s */
                b->fish.y0 = FISH_LANES[(pick >> 4) % 6u];
                b->fish.bob_phase = (uint8_t)((pick >> 8) & 7u);
            }
        }
    }

    b->prev_mods = s->mods;
    b->prev_locks = s->locks;
    sub_l_copy_key(b->prev_last_key, cur_key);
}

/* 15x13 Halfmoon fish (MSB-first per row, facing right; mirrored when dir < 0):
 * sweeping crescent leading horns, enclosed dark 3x3 eye w/ bright pupil,
 * small rear finlets, and twin animated forked tail streamers. */
static inline void sub_l_draw_fish(const sub_left_ctx_t *ctx, const sub_left_state_t *s) {
    static const uint16_t HALFMOON_F0[SUB_HALFMOON_H] = {
        0x00c0u, /* ........##..... */
        0x0060u, /* .........##.... */
        0x8070u, /* #........###... */
        0x6438u, /* .##..#....###.. */
        0x36fcu, /* ..##.##.######. */
        0x1f1cu, /* ...#####...###. */
        0x0f5eu, /* ....####.#.#### */
        0x1f1cu, /* ...#####...###. */
        0x36fcu, /* ..##.##.######. */
        0x6438u, /* .##..#....###.. */
        0x8070u, /* #........###... */
        0x0060u, /* .........##.... */
        0x00c0u, /* ........##..... */
    };
    static const uint16_t HALFMOON_F1[SUB_HALFMOON_H] = {
        0x00c0u, /* ........##..... */
        0x0060u, /* .........##.... */
        0x0070u, /* .........###... */
        0xc438u, /* ##...#....###.. */
        0x36fcu, /* ..##.##.######. */
        0x1f1cu, /* ...#####...###. */
        0x0f5eu, /* ....####.#.#### */
        0x1f1cu, /* ...#####...###. */
        0x36fcu, /* ..##.##.######. */
        0xc438u, /* ##...#....###.. */
        0x0070u, /* .........###... */
        0x0060u, /* .........##.... */
        0x00c0u, /* ........##..... */
    };
    static const int8_t BOB[8] = {0, 0, 1, 1, 0, 0, -1, -1};
    const sub_left_bubbles_t *b = ctx->bubbles;
    if (!b || !b->fish.active) {
        return;
    }

    uint32_t age_ms = b->fish.age_ms;
    int dist = (int)((age_ms * (uint32_t)b->fish.speed_px_s) / 1000u);
    int fx = (b->fish.dir > 0) ? (-SUB_HALFMOON_W + dist) : (SUB_LEFT_W - dist);
    int fy = (int)b->fish.y0 + (int)BOB[((age_ms / 520u) + (uint32_t)b->fish.bob_phase) & 7u];
    const uint16_t *sprite = (((age_ms / 280u) & 1u) != 0u) ? HALFMOON_F1 : HALFMOON_F0;

    for (int row = 0; row < SUB_HALFMOON_H; row++) {
        uint16_t bits = sprite[row];
        int py = fy + row;
        for (int col = 0; col < SUB_HALFMOON_W; col++) {
            if (bits & (uint16_t)(0x8000u >> col)) {
                int px = (b->fish.dir > 0) ? (fx + col) : (fx + (SUB_HALFMOON_W - 1 - col));
                sub_l_bubble_px_wave(ctx, px, py, s->now_ms);
            }
        }
    }
}

static inline void sub_l_draw_bubbles(const sub_left_ctx_t *ctx, const sub_left_state_t *s) {
    static const int8_t SWAY[8] = {0, 1, 2, 1, 0, -1, -2, -1};
    const sub_left_bubbles_t *b = ctx->bubbles;

    for (size_t i = 0u; i < SUB_MAX_BUBBLES; i++) {
        if (!b->items[i].active) {
            continue;
        }
        uint8_t prof = b->items[i].profile;
        uint32_t age_ms = b->items[i].age_ms;
        uint32_t dy = (age_ms * (uint32_t)SUB_BUBBLE_PROFILES[prof].vy_px_s) / 1000u;
        int by = SUB_BUBBLE_Y0 - (int)dy;
        int target_r = (int)SUB_BUBBLE_PROFILES[prof].target_r;
        int r_cur = sub_l_bubble_radius(dy, (uint8_t)target_r);
        int lo = 1 + target_r;
        int hi = SUB_LEFT_W - 2 - target_r;
        int drift = (int)(((int32_t)age_ms * (int32_t)SUB_BUBBLE_PROFILES[prof].vx_px_s) / 1000);
        int sway = (int)SWAY[(age_ms / 450u) & 7u] * (int)SUB_BUBBLE_PROFILES[prof].sway_dir;
        int bx = sub_l_reflect_x((int)SUB_BUBBLE_PROFILES[prof].spawn_x + drift + sway, lo, hi);
        int wy = sub_l_wave_y(bx, s->now_ms);
        sub_l_draw_bubble_under_wave(ctx, bx, by, r_cur, s->now_ms);
        if (by == wy || by == wy + 1) {
            sub_l_px(ctx, bx, wy - 1, 1u); /* brief surface-pop glint */
        }
    }
}

/* ---- Main shared 62x126 renderer ---- */

static inline void sub_left_render(const sub_left_ctx_t *ctx, const sub_left_state_t *s) {
    /* 1. Update keypress effects, then draw Halfmoon & bubbles behind foreground elements */
    if (ctx->bubbles) {
        sub_l_step_effects(ctx, s);
        sub_l_draw_fish(ctx, s);
        sub_l_draw_bubbles(ctx, s);
    }

    /* 2. Animated ocean surface line (y = 36..38) */
    sub_l_draw_ocean_surface(ctx, s->now_ms);

    /* 3. Fixed compass ruler (y = 1..9) + lowered layer label & depth gauge (y = 15..27) */
    sub_l_draw_layer_depth_gauge(ctx, s);

    /* 4. Compact 6-circle Subnautica orbital cluster (x = 4..57, y = 48..101; no connector lines).
     *    5 small 13x13 circles sit 48 deg apart (-52 deg to +140 deg, r = 22.8-23.4 px)
     *    around the 25x25 hero at (28, 72) with 4 px L/R margins, 9 px below wave, 11 px above tank. */
    const int hero_cx = 28;
    const int hero_cy = 72;

    uint8_t caps = (uint8_t)((s->locks & SUB_LOCK_CAPS) != 0u);
    uint8_t caps_word = (uint8_t)((s->locks & SUB_LOCK_CAPS_WORD) != 0u);
    uint8_t cw_show = (uint8_t)(!caps && caps_word);
    if (cw_show && s->caps_word_blink && (((s->now_ms / 420u) & 1u) != 0u)) {
        cw_show = 0u;
    }

    sub_l_draw_mod_circle(ctx, 42, 54, (uint8_t)((s->mods & SUB_MOD_SHIFT) != 0u),
                          SUB_ICON_SHIFT_7X6, 7, 6);
    sub_l_draw_mod_circle(ctx, 51, 70, (uint8_t)((s->mods & SUB_MOD_CTRL) != 0u),
                          SUB_ICON_CTRL_7X4, 7, 4);
    sub_l_draw_mod_circle(ctx, 45, 88, (uint8_t)((s->mods & SUB_MOD_ALT) != 0u),
                          SUB_ICON_ALT_7X5, 7, 5);
    sub_l_draw_mod_circle(ctx, 27, 95, (uint8_t)((s->mods & SUB_MOD_GUI) != 0u),
                          SUB_ICON_GUI_7X7, 7, 7);
    sub_l_draw_caps_circle(ctx, 10, 87, caps, cw_show);

    /* Hero Last-Key ring (25x25 at hero_cx = 28, hero_cy = 72) — interior always stays dark.
     * Always uses 3x5 micro font (max 5 chars) for balanced proportion and clean padding. */
    sub_l_clear_mask_interior(ctx, hero_cx - 12, hero_cy - 12, 25, 25, SUB_HERO_RING_25X25);
    sub_l_blit_mask(ctx, hero_cx - 12, hero_cy - 12, 25, 25, SUB_HERO_RING_25X25, 1u);
    if (s->last_key && s->last_key[0] != '\0') {
        const char *klabel = sub_l_shorten_key(s->last_key);
        sub_l_draw_label_fit(ctx, hero_cx - 10, 21, hero_cy - 3, hero_cy - 2,
                             klabel, 0u, 5u, 1u);
    } else {
        sub_l_fill_rect(ctx, hero_cx - 5, hero_cy - 1, 2, 2, 1u);
        sub_l_fill_rect(ctx, hero_cx - 1, hero_cy - 1, 2, 2, 1u);
        sub_l_fill_rect(ctx, hero_cx + 3, hero_cy - 1, 2, 2, 1u);
    }

    /* 5. Scuba O2 tank WPM gauge (y = 113..123; fixed) */
    sub_l_draw_wpm_tank(ctx, SUB_TANK_Y0, s->wpm);
}

#endif /* SUBNAUTICA_LEFT_H */
