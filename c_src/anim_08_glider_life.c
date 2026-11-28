#include "led_anim_common.h"

/* Slot 8 (Row 3, Col 1): Glider Life
 * Authentic Conway's Game of Life glider traversing a 9x9 toroidal grid.
 * Shifts (+1, +1) mod 9 every 4 generations -> exact 36-generation full loop
 * (333.33 ms/gen = 12000 ms period, matching source video cadence).
 * Live cells shine crisp white; recently-vacated cells fade through rose-crimson
 * phosphor afterglow over ~2 generations. */

static const led_rgb_t DEFAULT_COLOR = {224u, 82u, 108u};

/* 4 canonical Conway's Game of Life glider phases (5 live cells each, moving +x, +y).
 * At generation g:
 *   cycle = g / 4  (diagonal offset (+cycle, +cycle) mod 9)
 *   sub   = g % 4  (glider shape phase)
 * Verified bit-for-bit against B3/S23 Game of Life rules and source video frames. */
static const int8_t GLIDER_PHASES[4][5][2] = {
    /* sub 0:  . X . / . . X / X X X */
    {{1, 0}, {2, 1}, {0, 2}, {1, 2}, {2, 2}},
    /* sub 1:  X . X / . X X / . X . (shifted y+1) */
    {{0, 1}, {2, 1}, {1, 2}, {2, 2}, {1, 3}},
    /* sub 2:  . . X / X . X / . X X (shifted y+1) */
    {{2, 1}, {0, 2}, {2, 2}, {1, 3}, {2, 3}},
    /* sub 3:  X . . / . X X / X X . (shifted x+1, y+1) */
    {{1, 1}, {2, 2}, {3, 2}, {1, 3}, {2, 3}}
};

static int glider_is_alive(int gen, int x, int y) {
    int g = ((gen % 36) + 36) % 36;
    int offset = g / 4;
    int sub = g % 4;
    for (int i = 0; i < 5; ++i) {
        int gx = (GLIDER_PHASES[sub][i][0] + offset) % 9;
        int gy = (GLIDER_PHASES[sub][i][1] + offset) % 9;
        if (gx == x && gy == y) {
            return 1;
        }
    }
    return 0;
}

void led_anim_render_glider_life(uint32_t elapsed_ms,
                                 const led_anim_params_t *params,
                                 led_frame_9x9_t *out_frame) {
    if (out_frame == NULL) return;

    const led_resolved_params_t rp = led_resolve_params(params, DEFAULT_COLOR);
    const float phase = led_wrap_phase(elapsed_ms, rp.speed, LED_ANIM_PERIOD_GLIDER_LIFE_MS);
    const float gen_f = phase * 36.0f;
    const int cur_gen = (int)floorf(gen_f) % 36;
    const float frac = gen_f - floorf(gen_f); /* [0, 1) within current generation */

    led_clear_frame(out_frame);

    for (int y = 0; y < LED_MATRIX_HEIGHT; ++y) {
        for (int x = 0; x < LED_MATRIX_WIDTH; ++x) {
            if (glider_is_alive(cur_gen, x, y)) {
                /* Live cells: crisp warm pearl white matching HD source (#FDFCFB) */
                float r = led_lerpf((float)rp.color.r, 254.0f, 0.96f);
                float g = led_lerpf((float)rp.color.g, 252.0f, 0.96f);
                float b = led_lerpf((float)rp.color.b, 252.0f, 0.96f);
                out_frame->pixels[y][x].r = led_to_u8(r * rp.brightness);
                out_frame->pixels[y][x].g = led_to_u8(g * rp.brightness);
                out_frame->pixels[y][x].b = led_to_u8(b * rp.brightness);
            } else {
                /* Check how recently this cell was alive (1 to 3 generations ago) */
                float ghost_age = -1.0f;
                for (int back = 1; back <= 3; ++back) {
                    if (glider_is_alive(cur_gen - back, x, y)) {
                        ghost_age = (float)(back - 1) + frac;
                        break;
                    }
                }
                if (ghost_age >= 0.0f) {
                    /* Vivid rose-ruby ghost trail matching HD source (#933D4E -> #583037) */
                    float ghost = 0.60f * expf(-ghost_age * 1.05f);
                    out_frame->pixels[y][x] = led_shade_phosphor(
                        ghost, rp.color, rp.brightness, 0.92f, 0.0f);
                }
            }
        }
    }
}
