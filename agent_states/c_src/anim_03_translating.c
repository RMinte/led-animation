#include "agent_anim_common.h"

/* State 03: Translating (Butter-Cream Gold Scan-Bar Morph: 'A' <-> '文')
 * Exact 9x9 bitmaps for 'A' and '文' matched to source video RGB (#F0E670 / #F8F3AF).
 * Smooth sub-column scan-bar motion with gentle bright ignition wake as each column flips
 * from 'A' -> '文' (0..1500 ms) and back '文' -> 'A' (1500..3000 ms), avoiding stiff snapping. */

static const agent_rgb_t DEFAULT_COLOR = {246u, 224u, 96u};

static const uint16_t GLYPH_A[9] = {
    0x010u, /* y=0: . . . . # . . . . */
    0x028u, /* y=1: . . . # . # . . . */
    0x028u, /* y=2: . . . # . # . . . */
    0x044u, /* y=3: . . # . . . # . . */
    0x07Cu, /* y=4: . . # # # # # . . */
    0x082u, /* y=5: . # . . . . . # . */
    0x082u, /* y=6: . # . . . . . # . */
    0x101u, /* y=7: # . . . . . . . # */
    0x000u  /* y=8: . . . . . . . . . */
};

static const uint16_t GLYPH_WEN[9] = {
    0x010u, /* y=0: . . . . # . . . . */
    0x1FFu, /* y=1: # # # # # # # # # */
    0x082u, /* y=2: . # . . . . . # . */
    0x044u, /* y=3: . . # . . . # . . */
    0x028u, /* y=4: . . . # . # . . . */
    0x010u, /* y=5: . . . . # . . . . */
    0x028u, /* y=6: . . . # . # . . . */
    0x0C6u, /* y=7: . # # . . . # # . */
    0x101u  /* y=8: # . . . . . . . # */
};

void agent_anim_render_translating(uint32_t elapsed_ms,
                                   const agent_anim_params_t *params,
                                   agent_frame_9x9_t *out_frame) {
    if (out_frame == NULL) return;

    const agent_resolved_params_t rp = ag_resolve_params(params, DEFAULT_COLOR);
    const float phase = ag_wrap_phase(elapsed_ms, rp.speed, AGENT_ANIM_PERIOD_TRANSLATING_MS);

    /* Two symmetric halves: [0..0.5) A -> 文, [0.5..1.0) 文 -> A */
    const int to_wen = (phase < 0.5f) ? 1 : 0;
    const float local_p = to_wen ? (phase * 2.0f) : ((phase - 0.5f) * 2.0f);

    /* Continuous eased scan position x_scan sweeps -0.6 -> 9.2 over [0.00..0.76], hold [0.76..1.00] */
    const int sweeping = (local_p < 0.78f) ? 1 : 0;
    const float u_sweep = sweeping ? (local_p / 0.78f) : 1.0f;
    /* Subtle ease-in-out gives organic tactile glide instead of robotic metronome */
    const float eased = u_sweep * u_sweep * (3.0f - 2.0f * u_sweep);
    const float scan_x = -0.55f + 10.1f * (0.35f * eased + 0.65f * u_sweep);

    const uint16_t *src_glyph = to_wen ? GLYPH_A : GLYPH_WEN;
    const uint16_t *dst_glyph = to_wen ? GLYPH_WEN : GLYPH_A;

    /* Subtle warm breathing shimmer during glyph hold */
    const float hold_shimmer = sweeping ? 0.0f : (0.04f * sinf(AGENT_PI * ((local_p - 0.78f) / 0.22f)));

    ag_clear_frame(out_frame);

    for (int y = 0; y < AGENT_MATRIX_HEIGHT; ++y) {
        for (int x = 0; x < AGENT_MATRIX_WIDTH; ++x) {
            float dx = (float)x - scan_x;

            /* Crisp luminous vertical white scan bar (~0.55 col half-width for silky glide) */
            float bar = 0.0f;
            if (sweeping && fabsf(dx) < 0.72f) {
                bar = expf(-(dx * dx) / 0.16f);
            }

            if (bar > 0.78f) {
                out_frame->pixels[y][x] = ag_shade_white(rp.color, rp.brightness, 0.05f);
                continue;
            }

            const int lit = (((dx < 0.0f ? dst_glyph[y] : src_glyph[y]) & (1u << x)) != 0u) ? 1 : 0;
            float v = 0.0f;
            if (lit) {
                /* Warm creamy butter-gold (#F0E670) with bright ivory wake right behind scanbar */
                float wake = (sweeping && dx < 0.0f && dx > -1.8f)
                             ? (0.20f * expf(-(-dx) * 1.35f))
                             : 0.0f;
                v = 0.66f + wake + hold_shimmer;
            }

            /* Blend subtle scan-bar leading/trailing edge smoothly on non-glyph pixels */
            if (bar > 0.14f) {
                float edge_v = bar * 0.92f;
                if (edge_v > v) v = edge_v;
            }

            if (v > 0.015f) {
                out_frame->pixels[y][x] = ag_shade_hdr(
                    v, rp.color, rp.brightness, 0.58f, 0.96f);
            }
        }
    }
}
