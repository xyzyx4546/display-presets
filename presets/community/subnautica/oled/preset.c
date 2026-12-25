/* Subnautica Theme — Wired OLED display preset (64x128 portrait).
 * Place at: oled/preset.c
 */
#include "oled_canvas.h"
#include "../left.h"

#define SUB_SHARED_X 1
#define SUB_SHARED_Y 1
#define SUB_SHARED_W ((int)KSO_WIDTH - 2)
#define SUB_SHARED_H ((int)KSO_HEIGHT - 2)

/* Shared-canvas drawing adapters (local coords: x = 0..61, y = 0..125). */
static inline void sub_shared_px(kso_canvas_t *c, int x, int y, bool lit) {
    if (x < 0 || x >= SUB_SHARED_W || y < 0 || y >= SUB_SHARED_H) return;
    kso_px(c, SUB_SHARED_X + x, SUB_SHARED_Y + y, lit);
}

static inline void sub_shared_hline(kso_canvas_t *c, int x, int y, int w, bool lit) {
    if (y < 0 || y >= SUB_SHARED_H || x >= SUB_SHARED_W || w <= 0) return;
    if (x < 0) { w += x; x = 0; }
    if (x + w > SUB_SHARED_W) w = SUB_SHARED_W - x;
    if (w > 0) kso_hline(c, SUB_SHARED_X + x, SUB_SHARED_Y + y, w, lit);
}

static inline void sub_shared_vline(kso_canvas_t *c, int x, int y, int h, bool lit) {
    if (x < 0 || x >= SUB_SHARED_W || y >= SUB_SHARED_H || h <= 0) return;
    if (y < 0) { h += y; y = 0; }
    if (y + h > SUB_SHARED_H) h = SUB_SHARED_H - y;
    if (h > 0) kso_vline(c, SUB_SHARED_X + x, SUB_SHARED_Y + y, h, lit);
}

static inline void sub_shared_fill_rect(kso_canvas_t *c, int x, int y, int w, int h, bool lit) {
    if (x >= SUB_SHARED_W || y >= SUB_SHARED_H || w <= 0 || h <= 0) return;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > SUB_SHARED_W) w = SUB_SHARED_W - x;
    if (y + h > SUB_SHARED_H) h = SUB_SHARED_H - y;
    if (w > 0 && h > 0) {
        kso_fill_rect(c, SUB_SHARED_X + x, SUB_SHARED_Y + y, w, h, lit);
    }
}

/* 1 px border strictly on x = 0, 63 and y = 0, 127. */
static void draw_oled_border(kso_canvas_t *c) {
    const int w = (int)KSO_WIDTH;
    const int h = (int)KSO_HEIGHT;
    kso_round_rect(c, 0, 0, w, h, 1, true);

    static const uint8_t h_gaps[2][2] = {{15, 4}, {29, 2}};
    for (size_t i = 0; i < 2; i++) {
        int x = h_gaps[i][0];
        int gw = h_gaps[i][1];
        kso_hline(c, x, 0, gw, false);
        kso_hline(c, w - x - gw, 0, gw, false);
        kso_hline(c, x, h - 1, gw, false);
        kso_hline(c, w - x - gw, h - 1, gw, false);
    }

    static const uint8_t v_gaps[4][2] = {{15, 3}, {30, 2}, {43, 2}, {55, 2}};
    for (size_t i = 0; i < 4; i++) {
        int y = v_gaps[i][0];
        int gh = v_gaps[i][1];
        kso_vline(c, 0, y, gh, false);
        kso_vline(c, 0, h - y - gh, gh, false);
        kso_vline(c, w - 1, y, gh, false);
        kso_vline(c, w - 1, h - y - gh, gh, false);
    }
}

/* Adapter callbacks binding ../left.h (62x126, logical lit=1) to OLED at (1, 1). */
static void oled_left_px(void *user, int x, int y, uint8_t lit) {
    kso_canvas_t *c = (kso_canvas_t *)user;
    kso_px(c, SUB_SHARED_X + x, SUB_SHARED_Y + y, lit != 0u);
}

static uint8_t oled_left_get_px(const void *user, int x, int y) {
    const kso_canvas_t *c = (const kso_canvas_t *)user;
    return kso_get_px(c, SUB_SHARED_X + x, SUB_SHARED_Y + y) ? 1u : 0u;
}

static const uint8_t *oled_font5x7(char ch) {
    if (ch < 32 || ch > 126) {
        return KSO_FONT_5X7[0];
    }
    return KSO_FONT_5X7[(int)ch - 32];
}

static sub_left_bubbles_t s_oled_left_bubbles;

static void sub_render_shared_left(kso_canvas_t *c, const kso_state_t *s) {
    sub_left_ctx_t ctx = {
        .user = c,
        .px = oled_left_px,
        .get_px = oled_left_get_px,
        .font5x7 = oled_font5x7,
        .bubbles = &s_oled_left_bubbles,
    };
    sub_left_state_t ls = {
        .layer = s->layer,
        .mods = s->mods,
        .locks = s->locks,
        .wpm = s->wpm,
        .now_ms = s->now_ms,
        .caps_word_blink = 1u,
        .layer_name = s->layer_name,
        .last_key = s->last_key,
    };
    sub_left_render(&ctx, &ls);
}

/* TODO: Shared 62x126 right-side art stub. */
static void sub_render_shared_right(kso_canvas_t *c, const kso_state_t *s) {
    (void)c;
    (void)s;
}

void kso_preset_render(kso_canvas_t *canvas, const kso_state_t *state) {
    kso_clear(canvas);
    draw_oled_border(canvas);

    if (state->is_left) {
        sub_render_shared_left(canvas, state);
    } else {
        sub_render_shared_right(canvas, state);
    }
}
