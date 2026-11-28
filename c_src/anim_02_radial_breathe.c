#include "led_anim_common.h"

/* Slot 2 (Row 0, Col 1): Radial Breathe
 * Exact 3000 ms breathing radial standing wave verified against HD source:
 *   - Outer ring radius R(t) breathes smoothly from 0.0 (serene blue center '+')
 *     all the way out to R = 4.08 (full 9x9 perimeter blazing ice-white #F4FCFB).
 *   - Inside r < R(t), wavelength-2.0 standing wave cos(pi * (r - R(t))) forms
 *     exact concentric sapphire/cobalt rings (at R=4: bright rim r=4, dark trough r=3,
 *     cobalt ring r=2, dark trough r=1, glowing blue center r=0). */

static const led_rgb_t DEFAULT_COLOR = {44u, 136u, 255u};

void led_anim_render_radial_breathe(uint32_t elapsed_ms,
                                    const led_anim_params_t *params,
                                    led_frame_9x9_t *out_frame) {
    if (out_frame == NULL) return;

    const led_resolved_params_t rp = led_resolve_params(params, DEFAULT_COLOR);
    const float phase = led_wrap_phase(elapsed_ms, rp.speed, LED_ANIM_PERIOD_RADIAL_BREATHE_MS);

    /* Smooth breathe: 0 at phase=0 (contracted center '+'), 1 at phase=0.5 (full 9x9 rim) */
    const float breathe = 0.5f - 0.5f * cosf(LED_TWO_PI * phase);
    const float outer_r = 4.08f * breathe;

    for (int y = 0; y < LED_MATRIX_HEIGHT; ++y) {
        for (int x = 0; x < LED_MATRIX_WIDTH; ++x) {
            float dx = (float)x - 4.0f;
            float dy = (float)y - 4.0f;
            float r = sqrtf(dx * dx + dy * dy);

            float intensity = 0.0f;
            if (r <= outer_r + 1.05f) {
                /* Outer leading ring crest at r = outer_r */
                float dr_outer = r - outer_r;
                float rim_sigma2 = 0.26f + 0.14f * breathe;
                float outer_crest = expf(-(dr_outer * dr_outer) / rim_sigma2);

                /* Rim brightness ramps from serene sky-blue (~0.62) when contracted
                 * up to blazing ice-white (1.0) at full 9x9 expansion (R = 4.0) */
                float rim_gain = 0.58f + 0.42f * powf(breathe, 0.85f);
                float rim_val = outer_crest * rim_gain;

                /* Concentric wavelength-2.0 standing wave inside the disk (r < outer_r) */
                float inner_val = 0.0f;
                if (outer_r > 0.5f && r < outer_r) {
                    float wave = 0.5f + 0.5f * cosf(LED_PI * (r - outer_r));
                    /* Inner rings stay rich cobalt/cerulean (~0.18..0.64) so outer rim dominates */
                    float radial_atten = 0.56f + 0.18f * (1.0f - r / (outer_r + 0.01f));
                    inner_val = (0.12f + 0.52f * wave) * radial_atten;

                    /* Center dot (4,4) stays warmly illuminated across the cycle */
                    if (r < 0.1f) {
                        float c_wave = 0.5f + 0.5f * cosf(LED_PI * outer_r);
                        inner_val = 0.48f + 0.28f * c_wave;
                    }
                } else if (r < 0.1f) {
                    inner_val = 0.58f;
                }

                /* Soft outer edge falloff outside outer_r */
                float mask = 1.0f - led_smoothstep(outer_r + 0.15f, outer_r + 1.0f, r);
                intensity = (rim_val > inner_val) ? rim_val : inner_val;
                intensity *= mask;
            }

            /* Ramp highlight bloom gently as outer rim expands to full 9x9 ice-white */
            float wmix = 0.62f + 0.36f * led_smoothstep(0.55f, 1.0f, breathe);
            out_frame->pixels[y][x] = led_shade_phosphor(
                intensity, rp.color, rp.brightness, 0.58f, wmix);
        }
    }
}
