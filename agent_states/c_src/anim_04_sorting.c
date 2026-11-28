#include "agent_anim_common.h"

/* State 04: Sorting (Fiery Burnt-Orange Bubble-Sort Bar Chart)
 * Exact initial bar permutation from source video: [5, 2, 8, 3, 9, 1, 6, 4, 7].
 * Liveliness & exact color details matched to video:
 *   - Snappy 33-step bubble sort (~48 ms/step = 1584 ms) with smooth cool-down afterglow
 *     on columns the white comparison highlight just passed over.
 *   - Resting bars glow rich deep fiery orange (#B84901 -> #CA5202).
 *   - Upon completing ascending [1..9], a crisp celebratory golden-white wave sweeps
 *     left-to-right across the staircase, turning all bars luminous champagne-apricot (#FFCE73)! */

static const agent_rgb_t DEFAULT_COLOR = {255u, 102u, 2u};

typedef struct {
    uint8_t heights[9];
    int8_t  hi_a;
    int8_t  hi_b;
    int8_t  prev_hi;
    uint8_t sorted;
} sort_state_t;

static void eval_bubble_step(int target_step, sort_state_t *st) {
    uint8_t arr[9] = {5u, 2u, 8u, 3u, 9u, 1u, 6u, 4u, 7u};
    int step = 0;
    int8_t last_a = -1;
    st->hi_a = -1;
    st->hi_b = -1;
    st->prev_hi = -1;
    st->sorted = 0u;

    for (int pass = 0; pass < 6; ++pass) {
        int limit = 8 - pass;
        for (int j = 0; j < limit; ++j) {
            if (step == target_step) {
                memcpy(st->heights, arr, 9);
                st->hi_a = (int8_t)j;
                st->hi_b = (int8_t)(j + 1);
                st->prev_hi = last_a;
                return;
            }
            if (arr[j] > arr[j + 1]) {
                uint8_t tmp = arr[j];
                arr[j] = arr[j + 1];
                arr[j + 1] = tmp;
            }
            last_a = (int8_t)j;
            step++;
        }
    }

    memcpy(st->heights, arr, 9);
    st->sorted = 1u;
}

void agent_anim_render_sorting(uint32_t elapsed_ms,
                               const agent_anim_params_t *params,
                               agent_frame_9x9_t *out_frame) {
    if (out_frame == NULL) return;

    const agent_resolved_params_t rp = ag_resolve_params(params, DEFAULT_COLOR);
    const float phase = ag_wrap_phase(elapsed_ms, rp.speed, AGENT_ANIM_PERIOD_SORTING_MS);

    /* Snappy 33 steps over [0.00..0.68] (~49.5 ms/step), celebratory sweep over [0.68..1.00] */
    sort_state_t st;
    float step_frac = 0.0f;
    float celeb_u = 0.0f;

    if (phase < 0.68f) {
        float sf = (phase / 0.68f) * 33.0f;
        int idx = (int)floorf(sf);
        if (idx > 32) idx = 32;
        step_frac = sf - (float)idx;
        eval_bubble_step(idx, &st);
    } else {
        eval_bubble_step(99, &st);
        celeb_u = (phase - 0.68f) / 0.32f; /* [0..1] */
    }

    ag_clear_frame(out_frame);

    for (int x = 0; x < AGENT_MATRIX_WIDTH; ++x) {
        int h = (int)st.heights[x];
        int is_active = (!st.sorted && (x == (int)st.hi_a || x == (int)st.hi_b)) ? 1 : 0;
        int is_prev = (!st.sorted && x == (int)st.prev_hi && !is_active) ? 1 : 0;

        for (int y = 0; y < AGENT_MATRIX_HEIGHT; ++y) {
            int row_from_bottom = 8 - y;
            if (row_from_bottom >= h) continue;

            if (is_active) {
                out_frame->pixels[y][x] = ag_shade_white(rp.color, rp.brightness, 0.02f);
            } else if (st.sorted) {
                /* Celebratory warm champagne-apricot sweep (#FFCE73) with crisp white leading edge */
                float sweep_x = celeb_u * 11.0f - 1.0f;
                float dx = (float)x - sweep_x;
                float env = ag_smoothstep(0.0f, 0.12f, celeb_u) * (1.0f - ag_smoothstep(0.72f, 1.0f, celeb_u));
                float v;
                if (fabsf(dx) < 0.65f && celeb_u < 0.78f) {
                    /* Leading bright white-cream flourish bar */
                    v = 0.94f;
                } else if (dx < 0.0f) {
                    /* Swept columns glow luminous champagne-apricot (#FFCE73, bin 8) */
                    v = 0.48f + 0.38f * env;
                } else {
                    v = 0.48f;
                }
                out_frame->pixels[y][x] = ag_shade_hdr(
                    v, rp.color, rp.brightness, 0.62f, 0.96f);
            } else {
                /* Rich fiery burnt-orange (#B84901) + smooth post-comparison warm cool-down */
                float cool = is_prev ? (0.16f * expf(-step_frac * 2.8f)) : 0.0f;
                float top_edge = (row_from_bottom == h - 1) ? 0.03f : 0.0f;
                out_frame->pixels[y][x] = ag_shade_hdr(
                    0.46f + cool + top_edge, rp.color, rp.brightness, 0.62f, 0.96f);
            }
        }
    }
}
