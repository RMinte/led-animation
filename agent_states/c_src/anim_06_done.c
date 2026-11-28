#include "agent_anim_common.h"

/* State 06: Done (Tranquil Pearl-White Checkmark + Razor-Thin Emerald Droplet Ripple)
 * Exact radial profile verified against source video:
 *   - Crisp 7-pixel pearl-white checkmark (#F4F4F3) stays calm and prominent in foreground.
 *   - Every 1500 ms, a delicate 1-pixel-thin emerald water-droplet ring expands from center (4,4):
 *       r=0.0 (#2FD3A1) -> r=1.4 (#28DA9C) -> r=2.0 (#17BA85) -> r=2.8 (#0A865A) -> r=3.6 (#075136) -> black.
 *   - Leaves ~420 ms of peaceful pure-black stillness behind the checkmark before the next breath. */

static const agent_rgb_t DEFAULT_COLOR = {28u, 224u, 152u};

static const uint16_t CHECKMARK_MASK[9] = {
    0x000u, /* y=0 */
    0x000u, /* y=1 */
    0x080u, /* y=2: (7,2) */
    0x040u, /* y=3: (6,3) */
    0x022u, /* y=4: (1,4), (5,4) */
    0x014u, /* y=5: (2,5), (4,5) */
    0x008u, /* y=6: (3,6) */
    0x000u, /* y=7 */
    0x000u  /* y=8 */
};

void agent_anim_render_done(uint32_t elapsed_ms,
                            const agent_anim_params_t *params,
                            agent_frame_9x9_t *out_frame) {
    if (out_frame == NULL) return;

    const agent_resolved_params_t rp = ag_resolve_params(params, DEFAULT_COLOR);
    const float phase = ag_wrap_phase(elapsed_ms, rp.speed, AGENT_ANIM_PERIOD_DONE_MS);

    /* Delicate emerald droplet expands over [0.05..0.72] (~1000 ms), peaceful stillness [0.72..1.00] */
    const int active = (phase >= 0.05f && phase <= 0.72f) ? 1 : 0;
    const float u = active ? ((phase - 0.05f) / 0.67f) : 0.0f;
    /* Smooth deceleration like a real water ripple */
    const float ring_r = 4.3f * (1.0f - (1.0f - u) * (1.0f - u) * 0.45f) * u / 0.85f;
    /* Peak brightness right near center (r=0..1.5), attenuating gracefully as ring expands */
    const float amp = active
                      ? (ag_smoothstep(0.0f, 0.06f, u) * expf(-u * 1.95f) * (1.0f - ag_smoothstep(0.75f, 1.0f, u)))
                      : 0.0f;

    ag_clear_frame(out_frame);

    for (int y = 0; y < AGENT_MATRIX_HEIGHT; ++y) {
        for (int x = 0; x < AGENT_MATRIX_WIDTH; ++x) {
            if ((CHECKMARK_MASK[y] & (1u << x)) != 0u) {
                out_frame->pixels[y][x] = ag_shade_white(rp.color, rp.brightness, 0.02f);
                continue;
            }

            if (active && amp > 0.015f) {
                float dx = (float)x - 4.0f;
                float dy = (float)y - 4.0f;
                float r = sqrtf(dx * dx + dy * dy);
                float dr = r - ring_r;
                /* Razor-thin 1-dot emerald ring (sigma2 = 0.24) — zero heavy donut bloat! */
                float ring = expf(-(dr * dr) / 0.24f);
                float v = ring * amp * 0.64f;
                if (v > 0.02f) {
                    out_frame->pixels[y][x] = ag_shade_hdr(
                        v, rp.color, rp.brightness, 0.62f, 0.78f);
                }
            }
        }
    }
}
